// Passive IR reception test for the assembled board. Included by main.cpp.
#ifndef IR_TRACKER_AMALGAMATED_BUILD
#error "Compile through main.cpp"
#endif

struct IrHardwareTestState {
  bool started = false;
  bool transmitter = false;
  uint32_t sinceMs = 0;
  uint32_t bytesBefore = 0;
  uint32_t telegramsBefore = 0;
  uint32_t errorsBefore = 0;
  uint16_t transmittedBytes = 0;
};
IrHardwareTestState irHardwareTest;
constexpr uint32_t kIrHardwareTestDurationMs = 15000;
constexpr uint8_t kIrPeerTestPattern[] = {'I', 'R', 'T', 'E', 'S', 'T', '-',
                                          'B', '1', '3', 0x55, 0x2a};

String irHardwareTestJson();

void startIrHardwareTest() {
  irHardwareTest.started = true;
  irHardwareTest.sinceMs = millis();
  irHardwareTest.bytesBefore = meter.bytes;
  irHardwareTest.telegramsBefore = meter.telegrams;
  irHardwareTest.errorsBefore = meter.parseErrors + meter.crcErrors;
}

bool startIrPeerTransmitterTest() {
  // A manually requested peer test takes precedence over the temporary
  // automatic UART scan.  Stop the scan without saving a guessed setup, then
  // restore the configured meter UART immediately after the test pattern.
  if (meterCommissioningOwnsSerial()) finishMeterCommissioning(false);
  if (config.txPin < 0 || config.txPin == config.rxPin || irPulse.active ||
      gpioScan.active || meterRawCapture.available)
    return false;
  if (activeD0.active) finishActiveD0Attempt();
  meterSerial.end();
  // This is an intentionally non-meter frame. It can prove a direct 3.3 V
  // TX/RX cable without being accepted as an SML or IEC meter telegram.
  meterSerial.begin(config.baud, SERIAL_8N1, -1, config.txPin);
  for (uint8_t repeat = 0; repeat < 4; ++repeat)
    meterSerial.write(kIrPeerTestPattern, sizeof(kIrPeerTestPattern));
  meterSerial.flush();
  meterSerial.end();
  restoreConfiguredMeterSerial();
  irHardwareTest = {};
  irHardwareTest.started = true;
  irHardwareTest.transmitter = true;
  irHardwareTest.sinceMs = millis();
  irHardwareTest.transmittedBytes = sizeof(kIrPeerTestPattern) * 4U;
  eventLog.add("INFO", "IR_PEER_TX",
               "Direkttest-Muster ueber TX ausgegeben");
  return true;
}

bool peerTestSameSubnet(const String &host) {
  IPAddress peer;
  IPAddress local;
  if (!peer.fromString(host) || !local.fromString(primaryNetworkIp())) return false;
  return peer[0] == local[0] && peer[1] == local[1] && peer[2] == local[2];
}

String peerJsonString(const String &json, const char *key) {
  const String marker = String("\"") + key + "\":\"";
  const int start = json.indexOf(marker);
  if (start < 0) return String();
  const int valueStart = start + marker.length();
  const int end = json.indexOf('"', valueStart);
  return end < 0 ? String() : json.substring(valueStart, end);
}

// The peer requires its admin login. The password is the one the user typed for
// this run: our own is never sent to another address, and nothing is stored.
bool peerRequest(const String &host, const char *path, bool post,
                 const String &password, const String &csrf, String &body,
                 String &error) {
  WiFiClient client;
  HTTPClient http;
  const String url = "http://" + host + path;
  if (!http.begin(client, url)) { error = "peer_connect"; return false; }
  http.setConnectTimeout(1800);
  http.setTimeout(2500);
  http.setAuthorization("admin", password.c_str());
  if (csrf.length()) http.addHeader("X-CSRF-Token", csrf);
  const int code = post ? http.POST("") : http.GET();
  body = code == HTTP_CODE_OK ? http.getString() : String();
  http.end();
  if (code == 401) { error = "peer_password"; return false; }
  if (code == 429) { error = "peer_locked"; return false; }
  if (code != HTTP_CODE_OK) { error = "peer_http_" + String(code); return false; }
  return true;
}

bool peerHttp(const String &host, const char *path, bool post,
              const String &password, String &body, String &error) {
  if (!password.length()) { error = "peer_password_required"; return false; }
  String csrf;
  if (post) {
    if (!peerRequest(host, "/api/v1/admin-session", false, password, csrf, body,
                     error))
      return false;
    csrf = peerJsonString(body, "csrf_token");
    if (!csrf.length()) { error = "peer_session"; return false; }
  }
  return peerRequest(host, path, post, password, csrf, body, error);
}

String runAutomaticPeerTest(const String &receiver, const String &sender,
                            const String &password) {
  if (!peerTestSameSubnet(receiver) || !peerTestSameSubnet(sender))
    return "{\"ok\":false,\"error\":\"same_subnet_ipv4_required\"}";
  const String local = primaryNetworkIp();
  String reply, error;
  const bool receiverLocal = receiver == local;
  const bool senderLocal = sender == local;
  bool receiverStarted = receiverLocal ? (startIrHardwareTest(), true)
                                     : peerHttp(receiver, "/api/v1/ir-peer/start-receiver", true, password, reply, error);
  if (!receiverStarted)
    return "{\"ok\":false,\"error\":\"receiver_" + jsonEscape(error) + "\"}";
  delay(250);
  bool senderStarted = senderLocal ? startIrPeerTransmitterTest()
                                   : peerHttp(sender, "/api/v1/ir-peer/send-reference", true, password, reply, error);
  if (!senderStarted)
    return "{\"ok\":false,\"error\":\"sender_" + jsonEscape(error) + "\"}";
  // Do not wait for the full 15-second test inside a WebServer handler: that
  // starves its event loop and triggers the ESP task watchdog. The browser
  // polls automaticPeerTestStatus() after the measurement window instead.
  delay(900);
  const String result = receiverLocal ? irHardwareTestJson()
                                     : (peerHttp(receiver, "/api/v1/ir-peer/status", false, password, reply, error) ? reply : String());
  if (!result.length())
    return "{\"ok\":false,\"error\":\"receiver_result_" + jsonEscape(error) + "\"}";
  const String diagnosis = peerJsonString(result, "diagnosis");
  const bool connected = diagnosis == "rx_data_without_valid_telegram" ||
                         diagnosis == "direct_link_ok";
  eventLog.add(connected ? "INFO" : "WARN", "IR_PEER_AUTO",
               connected ? "Zwei-Tracker-Direkttest bestanden"
                         : "Zwei-Tracker-Direkttest ohne RX-Signal");
  return "{\"ok\":" + String(connected ? "true" : "false") +
         ",\"receiver\":\"" + jsonEscape(receiver) +
         "\",\"sender\":\"" + jsonEscape(sender) +
         "\",\"diagnosis\":\"" + jsonEscape(diagnosis) +
         "\",\"receiver_result\":" + result + "}";
}

String automaticPeerTestStatus(const String &receiver, const String &password) {
  if (!peerTestSameSubnet(receiver))
    return "{\"ok\":false,\"error\":\"same_subnet_ipv4_required\"}";
  const String local = primaryNetworkIp();
  String reply, error;
  const String result = receiver == local
      ? irHardwareTestJson()
      : (peerHttp(receiver, "/api/v1/ir-peer/status", false, password, reply, error)
             ? reply
             : String());
  if (!result.length())
    return "{\"ok\":false,\"error\":\"receiver_result_" + jsonEscape(error) + "\"}";
  const String diagnosis = peerJsonString(result, "diagnosis");
  const bool complete = diagnosis != "measuring";
  const bool connected = diagnosis == "rx_data_without_valid_telegram" ||
                         diagnosis == "direct_link_ok";
  if (complete)
    eventLog.add(connected ? "INFO" : "WARN", "IR_PEER_AUTO",
                 connected ? "Zwei-Tracker-Direkttest bestanden"
                           : "Zwei-Tracker-Direkttest ohne RX-Signal");
  return "{\"ok\":" + String(connected ? "true" : "false") +
         ",\"complete\":" + String(complete ? "true" : "false") +
         ",\"receiver\":\"" + jsonEscape(receiver) +
         "\",\"diagnosis\":\"" + jsonEscape(diagnosis) +
         "\",\"receiver_result\":" + result + "}";
}

String irHardwareTestJson() {
  const uint32_t elapsed = irHardwareTest.started ? millis() - irHardwareTest.sinceMs : 0;
  const uint32_t bytes = irHardwareTest.started ? meter.bytes - irHardwareTest.bytesBefore : 0;
  const uint32_t telegrams = irHardwareTest.started ? meter.telegrams - irHardwareTest.telegramsBefore : 0;
  const uint32_t errors = irHardwareTest.started ? meter.parseErrors + meter.crcErrors - irHardwareTest.errorsBefore : 0;
  const bool running = irHardwareTest.started && !irHardwareTest.transmitter && elapsed < kIrHardwareTestDurationMs;
  // This deliberately observes the normal RX parser only.  It is therefore
  // safe for a direct cable test (external tracker TX -> this tracker RX) and
  // cannot alter meter settings or transmit to the connected device.
  const char *result = !irHardwareTest.started ? "idle" : irHardwareTest.transmitter ? "sent" : running ? "running" : telegrams ? "pass" : bytes ? "data_without_telegram" : "no_signal";
  const char *diagnosis = !irHardwareTest.started ? "not_started" : irHardwareTest.transmitter ? "reference_pattern_sent" : running ? "measuring" : telegrams ? "direct_link_ok" : bytes ? "rx_data_without_valid_telegram" : "no_rx_signal";
  String json = "{\"result\":\"";
  json += result;
  json += "\",\"elapsed_ms\":" + String(elapsed);
  json += ",\"duration_ms\":" + String(kIrHardwareTestDurationMs);
  json += ",\"test_mode\":\"direct_rx_observe\"";
  json += ",\"role\":\"" + String(irHardwareTest.transmitter ? "reference_tx" : "receiver_rx") + "\"";
  json += ",\"diagnosis\":\"" + String(diagnosis) + "\"";
  json += ",\"rx_gpio\":" + String(config.rxPin);
    json += ",\"rx_inverted\":" +
      String(config.meterRxInverted ? "true" : "false");
  json += ",\"tx_gpio\":" + String(config.txPin);
  json += ",\"baud\":" + String(config.baud);
  json += ",\"transmitted_bytes\":" + String(irHardwareTest.transmittedBytes);
  json += ",\"rx_bytes\":" + String(bytes);
  json += ",\"valid_telegrams\":" + String(telegrams);
  json += ",\"parser_errors\":" + String(errors);
  json += ",\"protocol\":\"" + String(meterProtocolName(meter.detectedProtocol)) + "\"";
  json += ",\"power_w\":";
  json += std::isfinite(meter.powerW) ? String(meter.powerW, 1) : "null";
  json += "}";
  return json;
}
