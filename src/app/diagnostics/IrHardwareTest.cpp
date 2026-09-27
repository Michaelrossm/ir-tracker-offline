// Passive IR reception test for the assembled board. Included by main.cpp.
#ifndef IR_TRACKER_AMALGAMATED_BUILD
#error "Compile through main.cpp"
#endif

struct IrHardwareTestState {
  bool started = false;
  uint32_t sinceMs = 0;
  uint32_t bytesBefore = 0;
  uint32_t telegramsBefore = 0;
  uint32_t errorsBefore = 0;
};
IrHardwareTestState irHardwareTest;
constexpr uint32_t kIrHardwareTestDurationMs = 15000;

void startIrHardwareTest() {
  irHardwareTest.started = true;
  irHardwareTest.sinceMs = millis();
  irHardwareTest.bytesBefore = meter.bytes;
  irHardwareTest.telegramsBefore = meter.telegrams;
  irHardwareTest.errorsBefore = meter.parseErrors + meter.crcErrors;
}

String irHardwareTestJson() {
  const uint32_t elapsed = irHardwareTest.started ? millis() - irHardwareTest.sinceMs : 0;
  const uint32_t bytes = irHardwareTest.started ? meter.bytes - irHardwareTest.bytesBefore : 0;
  const uint32_t telegrams = irHardwareTest.started ? meter.telegrams - irHardwareTest.telegramsBefore : 0;
  const uint32_t errors = irHardwareTest.started ? meter.parseErrors + meter.crcErrors - irHardwareTest.errorsBefore : 0;
  const bool running = irHardwareTest.started && elapsed < kIrHardwareTestDurationMs;
  const char *result = !irHardwareTest.started ? "idle" : running ? "running" : telegrams ? "pass" : bytes ? "unverified" : "no_signal";
  String json = "{\"result\":\"";
  json += result;
  json += "\",\"elapsed_ms\":" + String(elapsed);
  json += ",\"duration_ms\":" + String(kIrHardwareTestDurationMs);
  json += ",\"rx_gpio\":" + String(config.rxPin);
  json += ",\"rx_bytes\":" + String(bytes);
  json += ",\"valid_telegrams\":" + String(telegrams);
  json += ",\"parser_errors\":" + String(errors);
  json += ",\"protocol\":\"" + String(meterProtocolName(meter.detectedProtocol)) + "\"";
  json += ",\"power_w\":";
  json += std::isfinite(meter.powerW) ? String(meter.powerW, 1) : "null";
  json += "}";
  return json;
}
