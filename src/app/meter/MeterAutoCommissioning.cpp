// MeterAutoCommissioning.cpp
// Conservative auto-commissioning that REUSES existing SML/D0 parsers.
// No duplicate OBIS parser, GPIO scanner or meter-value model.

#ifndef IR_TRACKER_AMALGAMATED_BUILD
#error "Compile this module through main.cpp"
#endif

struct AutoSerialCandidate {
  uint32_t baud;
  uint32_t mode;
  bool rxInverted;
  // -1 preserves the configured Solakon-compatible input. GPIO9 is an
  // optional alternate for boards that physically route RX to that pin.
  int8_t rxPin;
};

constexpr AutoSerialCandidate kAutoSerialCandidates[] = {
    // Passive SML profiles used by optical heads in the field.
    {9600, SERIAL_8N1, false, -1}, {9600, SERIAL_8N1, false, 9},
    {4800, SERIAL_8N1, false, -1}, {4800, SERIAL_8N1, false, 9},
    {19200, SERIAL_8N1, false, -1}, {19200, SERIAL_8N1, false, 9},
    {38400, SERIAL_8N1, false, -1}, {38400, SERIAL_8N1, false, 9},
    {9600, SERIAL_7E1, false, -1}, {9600, SERIAL_7E1, false, 9},
    {300, SERIAL_7E1, false, -1}, {300, SERIAL_7E1, false, 9},
    {600, SERIAL_7E1, false, -1}, {600, SERIAL_7E1, false, 9},
    {1200, SERIAL_7E1, false, -1}, {1200, SERIAL_7E1, false, 9},
    {2400, SERIAL_7E1, false, -1}, {2400, SERIAL_7E1, false, 9},
    {4800, SERIAL_7E1, false, -1}, {4800, SERIAL_7E1, false, 9},
    // Repeat the exact profiles with an inverted optical receiver level.
    {9600, SERIAL_8N1, true, -1}, {9600, SERIAL_8N1, true, 9},
    {4800, SERIAL_8N1, true, -1}, {4800, SERIAL_8N1, true, 9},
    {19200, SERIAL_8N1, true, -1}, {19200, SERIAL_8N1, true, 9},
    {38400, SERIAL_8N1, true, -1}, {38400, SERIAL_8N1, true, 9},
    {9600, SERIAL_7E1, true, -1}, {9600, SERIAL_7E1, true, 9},
    {300, SERIAL_7E1, true, -1}, {300, SERIAL_7E1, true, 9},
    {600, SERIAL_7E1, true, -1}, {600, SERIAL_7E1, true, 9},
    {1200, SERIAL_7E1, true, -1}, {1200, SERIAL_7E1, true, 9},
    {2400, SERIAL_7E1, true, -1}, {2400, SERIAL_7E1, true, 9},
    {4800, SERIAL_7E1, true, -1}, {4800, SERIAL_7E1, true, 9},
};

constexpr uint32_t kAutoSerialStartMs = 18UL * 1000UL;
constexpr uint32_t kAutoSerialWindowMs = 4800;
constexpr uint8_t kAutoSerialConfirmFrames = 2;
constexpr uint32_t kAutoSerialRapidRetryWindowMs = 10UL * 60UL * 1000UL;
constexpr uint32_t kAutoSerialRapidRetryMs = 60UL * 1000UL;
constexpr uint32_t kAutoSerialNormalRetryMs = 5UL * 60UL * 1000UL;

struct MeterCommissioningState {
  bool started = false;
  bool active = false;
  bool finished = false;
  bool found = false;
  bool suggestGpioScan = false;
  uint8_t candidate = 0;
  uint32_t candidateStartedMs = 0;
  uint32_t firstAttemptMs = 0;
  uint32_t finishedMs = 0;
  uint32_t baselineTelegrams = 0;
  MeterProtocol foundProtocol = MeterProtocol::Auto;
  uint32_t foundBaud = 0;
  String message;
} meterCommissioning;

bool meterCommissioningOwnsSerial() { return meterCommissioning.active; }

MeterProtocol meterCommissioningProtocol() {
  return kAutoSerialCandidates[meterCommissioning.candidate].mode == SERIAL_8N1
             ? MeterProtocol::Sml : MeterProtocol::Iec62056;
}

int meterCommissioningRxPin(const AutoSerialCandidate &candidate) {
  return candidate.rxPin >= 0 ? candidate.rxPin : config.rxPin;
}

void finishMeterCommissioning(bool found);

void beginMeterCommissioningCandidate() {
  // Never temporarily map the UART receiver to a LAN SPI pin or an output.
  while (meterCommissioning.candidate <
         sizeof(kAutoSerialCandidates) / sizeof(kAutoSerialCandidates[0])) {
    const int pin = meterCommissioningRxPin(
        kAutoSerialCandidates[meterCommissioning.candidate]);
    if (kAutoSerialCandidates[meterCommissioning.candidate].rxPin >= 0 &&
        !config.autoScanGpio9) {
      ++meterCommissioning.candidate;
      continue;
    }
    if (trackerGpioAvailable(pin) && pin != config.txPin && pin != config.ledPin)
      break;
    ++meterCommissioning.candidate;
  }
  if (meterCommissioning.candidate >=
      sizeof(kAutoSerialCandidates) / sizeof(kAutoSerialCandidates[0])) {
    finishMeterCommissioning(false);
    return;
  }
  const AutoSerialCandidate &candidate =
      kAutoSerialCandidates[meterCommissioning.candidate];
  meterSerial.end();
  resetMeterParsers();
  meterSerial.begin(candidate.baud, candidate.mode,
                    meterCommissioningRxPin(candidate), config.txPin);
  meterSerial.setRxInvert(candidate.rxInverted);
  meterCommissioning.baselineTelegrams = meter.telegrams;
  meterCommissioning.candidateStartedMs = millis();
  requestCpuBoost("meter_auto");
}

void finishMeterCommissioning(bool found) {
  meterCommissioning.active = false;
  meterCommissioning.finished = true;
  meterCommissioning.found = found;
  meterCommissioning.finishedMs = millis();

  if (!found) {
    restoreConfiguredMeterSerial();
    meterCommissioning.suggestGpioScan = true;
    meterCommissioning.message =
        "Zaehler am konfigurierten IR-Eingang nicht automatisch erkannt";
    eventLog.add("WARN", "METER_AUTO_NONE", meterCommissioning.message);
    return;
  }

  const AutoSerialCandidate &candidate =
      kAutoSerialCandidates[meterCommissioning.candidate];
  meterCommissioning.foundProtocol = meter.detectedProtocol;
  meterCommissioning.foundBaud = candidate.baud;

  if (meter.detectedProtocol == MeterProtocol::Sml &&
      candidate.mode == SERIAL_8N1) {
    config.meterProtocol = MeterProtocol::Sml;
    config.baud = candidate.baud;
  } else if (meter.detectedProtocol == MeterProtocol::Iec62056 &&
             candidate.mode == SERIAL_7E1) {
    config.meterProtocol = MeterProtocol::Iec62056;
    config.baud = candidate.baud;
  } else {
    restoreConfiguredMeterSerial();
    meterCommissioning.found = false;
    meterCommissioning.suggestGpioScan = true;
    meterCommissioning.message =
        "Telegramm erkannt, automatische Konfiguration aber nicht eindeutig";
    eventLog.add("WARN", "METER_AUTO_AMBIGUOUS", meterCommissioning.message);
    return;
  }

  config.meterRxInverted = candidate.rxInverted;
  config.rxPin = meterCommissioningRxPin(candidate);
  saveConfig(); // exactly one persistent write after verified detection
  restoreConfiguredMeterSerial();

  meterCommissioning.message =
      "Zaehler automatisch erkannt: " +
      String(meterProtocolName(config.meterProtocol)) + ", " +
      String(config.baud) + " Baud";
  eventLog.add("INFO", "METER_AUTO_FOUND", meterCommissioning.message);
}

void startMeterCommissioning() {
#if IR_TRACKER_ENABLE_FACTORY_TEST
  if (factoryTest.running) return;
#endif
#if IR_TRACKER_ENABLE_DEVELOPER_IO
  if (config.bridgeEnabled) return;
#endif
  if (meterCommissioning.started || productSafeRecoveryActive() ||
      config.meterProtocol != MeterProtocol::Auto || gpioScan.active ||
      irPulse.active || apatorUnlock.active || activeD0.active ||
      meterRawCapture.available)
    return;

  const uint32_t firstAttempt = meterCommissioning.firstAttemptMs
                                    ? meterCommissioning.firstAttemptMs
                                    : millis();
  meterCommissioning = MeterCommissioningState{};
  meterCommissioning.started = true;
  meterCommissioning.active = true;
  meterCommissioning.firstAttemptMs = firstAttempt;
  beginMeterCommissioningCandidate();
  eventLog.add("INFO", "METER_AUTO_START",
               "Automatische Zaehlererkennung gestartet");
}

bool restartMeterCommissioning() {
  if (meterCommissioning.active || config.meterProtocol != MeterProtocol::Auto ||
      productSafeRecoveryActive() || gpioScan.active || irPulse.active ||
      apatorUnlock.active || activeD0.active)
    return false;
  meterCommissioning = MeterCommissioningState{};
  startMeterCommissioning();
  return meterCommissioning.active;
}

void manageMeterCommissioning() {
  if (!meterCommissioning.started) {
    // Existing Auto parser always gets first chance.
    if (meter.lastTelegramMs &&
        millis() - meter.lastTelegramMs < kReadingStaleMs)
      return;
    if (millis() >= kAutoSerialStartMs) startMeterCommissioning();
    return;
  }

  if (!meterCommissioning.active) {
    // A meter may start sending after a failed scan while the configured
    // parser is listening. Do not interrupt that newly healthy data stream.
    if (meter.lastTelegramMs &&
        millis() - meter.lastTelegramMs < kReadingStaleMs)
      return;
    if (!meterCommissioning.found && meterCommissioning.finished) {
      const uint32_t elapsed = millis() - meterCommissioning.firstAttemptMs;
      const uint32_t retryAfter = elapsed < kAutoSerialRapidRetryWindowMs
                                      ? kAutoSerialRapidRetryMs
                                      : kAutoSerialNormalRetryMs;
      if (millis() - meterCommissioning.finishedMs >= retryAfter) {
        // Preserve the original retry window when a busy UART defers a scan.
        meterCommissioning.started = false;
        startMeterCommissioning();
        if (!meterCommissioning.active) meterCommissioning.started = true;
      }
    }
    return;
  }

  const uint32_t accepted =
      meter.telegrams - meterCommissioning.baselineTelegrams;

  if (accepted >= kAutoSerialConfirmFrames &&
      meter.lastTelegramMs >= meterCommissioning.candidateStartedMs &&
      meter.lastCrcValid) {
    finishMeterCommissioning(true);
    return;
  }

  if (millis() - meterCommissioning.candidateStartedMs <
      kAutoSerialWindowMs)
    return;

  ++meterCommissioning.candidate;
  if (meterCommissioning.candidate >=
      sizeof(kAutoSerialCandidates) / sizeof(kAutoSerialCandidates[0])) {
    finishMeterCommissioning(false);
    return;
  }

  beginMeterCommissioningCandidate();
}

String meterCommissioningJson() {
  const size_t allCandidateCount =
      sizeof(kAutoSerialCandidates) / sizeof(kAutoSerialCandidates[0]);
  const size_t candidateCount =
      config.autoScanGpio9 ? allCandidateCount : allCandidateCount / 2;
  const bool candidateActive = meterCommissioning.active &&
                               meterCommissioning.candidate < allCandidateCount;
  const size_t candidateIndex = config.autoScanGpio9
                                    ? meterCommissioning.candidate
                                    : meterCommissioning.candidate / 2;
  const AutoSerialCandidate *candidate =
      candidateActive ? &kAutoSerialCandidates[meterCommissioning.candidate]
                      : nullptr;
  String json;
  json.reserve(560);
  json = "{\"started\":";
  json += meterCommissioning.started ? "true" : "false";
  json += ",\"active\":";
  json += meterCommissioning.active ? "true" : "false";
  json += ",\"finished\":";
  json += meterCommissioning.finished ? "true" : "false";
  json += ",\"found\":";
  json += meterCommissioning.found ? "true" : "false";
  json += ",\"suggest_gpio_scan\":";
  json += meterCommissioning.suggestGpioScan ? "true" : "false";
    json += ",\"candidate_index\":" +
      String(candidateActive ? static_cast<int>(candidateIndex) : -1);
    json += ",\"candidate_count\":" + String(candidateCount);
    json += ",\"candidate_rx_gpio\":" +
      String(candidate ? meterCommissioningRxPin(*candidate) : -1);
    json += ",\"candidate_baud\":" +
      String(candidate ? candidate->baud : 0);
    json += ",\"candidate_framing\":\"";
    json += candidate ? (candidate->mode == SERIAL_8N1 ? "8N1" : "7E1") : "idle";
    json += "\",\"candidate_rx_inverted\":";
    json += candidate ? (candidate->rxInverted ? "true" : "false") : "null";
    json += ",\"configured_rx_gpio\":" + String(config.rxPin);
    json += ",\"configured_rx_inverted\":";
    json += config.meterRxInverted ? "true" : "false";
    json += ",\"scan_gpio9_enabled\":";
    json += config.autoScanGpio9 ? "true" : "false";
  json += ",\"protocol\":\"" +
          String(meterProtocolName(meterCommissioning.foundProtocol)) + "\"";
  json += ",\"baud\":" + String(meterCommissioning.foundBaud);
  json += ",\"message\":\"" + jsonEscape(meterCommissioning.message) + "\"}";
  return json;
}
