// This module is included by main.cpp inside its private namespace.
// It is excluded from standalone PlatformIO compilation to preserve the exact
// firmware behavior and memory layout while keeping responsibilities separate.
#ifndef IR_TRACKER_AMALGAMATED_BUILD
#error "Compile this module through main.cpp"
#endif

void servePartitionAsset(const char *path, const char *contentType) {
  if (tryServeDebugAsset(path, contentType)) return;
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.send(503, "application/json",
              "{\"error\":\"asset_recovery_required\"}");
}

void setupRoutes() {
  const char *securityHeaders[] = {
      "Origin", "Referer", "Authorization", "X-CSRF-Token", "Cookie"};
  server.collectHeaders(securityHeaders, 5);
  auto isLocalPeer = []() -> bool {
    IPAddress local;
    const IPAddress remote = server.client().remoteIP();
    return local.fromString(primaryNetworkIp()) && remote[0] == local[0] &&
           remote[1] == local[1] && remote[2] == local[2];
  };
  server.on("/assets/common.css", HTTP_GET, [] {
    servePartitionAsset("/assets/common.css", "text/css; charset=utf-8");
  });
  server.on("/assets/common.js", HTTP_GET, [] {
    servePartitionAsset("/assets/common.js",
                        "application/javascript; charset=utf-8");
  });
  server.on("/assets/i18n.js", HTTP_GET, [] {
    servePartitionAsset("/assets/i18n.js",
                        "application/javascript; charset=utf-8");
  });
  server.on("/assets/dashboard.js", HTTP_GET, [] {
    servePartitionAsset("/assets/dashboard.js",
                        "application/javascript; charset=utf-8");
  });
  server.on("/assets/maintenance.js", HTTP_GET, [] {
    servePartitionAsset("/assets/maintenance.js",
                        "application/javascript; charset=utf-8");
  });
  server.on("/assets/diagnostics.js", HTTP_GET, [] {
    servePartitionAsset("/assets/diagnostics.js",
                        "application/javascript; charset=utf-8");
  });
  server.on("/assets/setup.html", HTTP_GET, [] {
    servePartitionAsset("/assets/setup.html", "text/html; charset=utf-8");
  });
  server.on("/assets/setup.js", HTTP_GET, [] {
    servePartitionAsset("/assets/setup.js",
                        "application/javascript; charset=utf-8");
  });
  // Captive-portal discovery must only affect clients of the tracker setup AP.
  // In station/LAN mode, return 404 and do not hijack connectivity tests.
  auto isSetupApClient = []() -> bool {
    if (!accessPointMode) return false;
    const IPAddress apIp = WiFi.softAPIP();
    const IPAddress remote = server.client().remoteIP();
    return remote[0] == apIp[0] && remote[1] == apIp[1] &&
           remote[2] == apIp[2] && remote[3] != apIp[3];
  };
  auto captiveLanding = [isSetupApClient]() {
    if (!isSetupApClient()) {
      server.send(404, "text/plain", "not_found");
      return;
    }
    server.sendHeader("Cache-Control", "no-store");
    // Do not challenge Basic Auth in the captive mini-browser: many OS portal
    // views suppress its password dialog. Offer a normal-browser URL.
    server.send(200, "text/html; charset=utf-8",
      "<!doctype html><html lang='de'><head><meta charset='utf-8'>"
      "<meta name='viewport' content='width=device-width,initial-scale=1'>"
      "<title>IR-Tracker Einrichtung</title></head><body>"
      "<h2>IR-Tracker Einrichtung</h2><p>Mit dem Tracker verbunden.</p>"
      "<p>Bitte <a href='http://192.168.4.1/setup'>Einstellungen öffnen</a>. "
      "Wenn kein Anmeldedialog erscheint, diese Adresse in Chrome/Safari öffnen.</p>"
      "<p>Benutzername: admin. Das anfängliche Gerätepasswort lautet "
      "Passwort. "
      "Nach einer Passwortänderung gilt das eingestellte Admin-Passwort.</p>"
      "</body></html>");
  };
  server.on("/generate_204", HTTP_GET, captiveLanding);
  server.on("/gen_204", HTTP_GET, captiveLanding);
  server.on("/hotspot-detect.html", HTTP_GET, captiveLanding);
  server.on("/library/test/success.html", HTTP_GET, captiveLanding);
  server.on("/connecttest.txt", HTTP_GET, captiveLanding);
  server.on("/ncsi.txt", HTTP_GET, captiveLanding);
  server.on("/redirect", HTTP_GET, captiveLanding);
  server.on("/fwlink", HTTP_GET, captiveLanding);
  server.on("/", HTTP_GET, handleRoot);
  server.on("/interfaces", HTTP_GET, handleInterfacesPage);
  server.on("/interfaces/save", HTTP_POST, handleInterfacesSave);
  server.on("/maintenance", HTTP_GET, handleMaintenancePage);
  server.on("/maintenance/diagnostics", HTTP_GET, handleDiagnostics);
#if IR_TRACKER_ENABLE_FACTORY_TEST
  server.on("/maintenance/factory-test", HTTP_GET, handleFactoryTestPage);
  server.on("/api/v1/factory-test", HTTP_GET, [] {
    if (requireAdmin())
      server.send(200, "application/json", factoryTestJson());
  });
  server.on("/api/v1/factory-test/start", HTTP_POST, [] {
    if (!requireAdmin()) return;
    if (!startFactoryTest()) {
      server.send(409, "application/json", factoryTestJson());
      return;
    }
    server.send(202, "application/json", factoryTestJson());
  });
  server.on("/api/v1/factory-test/led-confirm", HTTP_POST, [] {
    if (!requireAdmin()) return;
    factoryTest.ledConfirmed = true;
    if (config.ledPin >= 0)
      digitalWrite(config.ledPin, config.ledInverted);
    server.send(200, "application/json", factoryTestJson());
  });
  server.on("/api/v1/factory-test/poe-confirm", HTTP_POST, [] {
    if (!requireAdmin()) return;
    if (!ethernet.connected()) {
      server.send(409, "application/json", factoryTestJson());
      return;
    }
    factoryTest.poeConfirmed = true;
    server.send(200, "application/json", factoryTestJson());
  });
#endif
  server.on("/setup", HTTP_GET, handleSetup);
  server.on("/setup/save", HTTP_POST, handleSetupSave);
  server.on("/auth/logout", HTTP_POST, handleLogout);
  server.on("/diagnostics", HTTP_GET, [] {
    server.sendHeader("Location", "/maintenance/diagnostics", true);
    server.send(301, "text/plain", "");
  });
  server.on("/api/v1/status", HTTP_GET, [] {
    if (requireApiAccess())
      sendIntegrationJson(statusJson());
  });
  server.on("/api/v1/meter", HTTP_GET, [] {
    if (requireApiAccess()) sendIntegrationJson(neutralMeterJson());
  });
  server.on("/api/v1/admin-session", HTTP_GET, [] {
    if (!requireAdmin()) return;
    server.send(200, "application/json",
                "{\"csrf_token\":\"" + csrfToken + "\"}");
  });
  server.on("/api/v1/update/status", HTTP_GET, [] {
    if (!requireAdmin()) return;
    server.send(200, "application/json", githubUpdateJson());
  });
  server.on("/api/v1/update/check", HTTP_POST, [] {
    if (!requireAdmin()) return;
    checkGithubFirmwareUpdate();
    server.sendHeader("Location", "/maintenance#firmware-update", true);
    server.send(303, "text/plain", "");
  });
  server.on("/api/v1/update/install", HTTP_POST, [] {
    if (!requireAdmin()) return;
    if (!githubUpdate.available && !checkGithubFirmwareUpdate()) {
      server.sendHeader("Location", "/maintenance#firmware-update", true);
      server.send(303, "text/plain", "");
      return;
    }
    if (!installGithubFirmwareUpdate()) {
      server.sendHeader("Location", "/maintenance#firmware-update", true);
      server.send(303, "text/plain", "");
      return;
    }
    server.send(200, "text/html; charset=utf-8",
                page("Update erfolgreich",
                     "<div class='card'><h2>Signiertes GitHub-Update installiert</h2>"
                     "<p>Der Tracker startet jetzt neu.</p></div>"));
    delay(700);
    ESP.restart();
  });
  server.on("/api/v1/gpio-scan", HTTP_GET, [] {
    if (!requireAdmin()) return;
    server.send(200, "application/json", gpioScanJson());
  });
  server.on("/api/v1/gpio-scan/start", HTTP_POST, [] {
    if (!requireAdmin()) return;
    if (meterCommissioningOwnsSerial() || gpioScan.active) {
      server.send(409, "application/json", gpioScanJson());
      return;
    }
    startGpioScan();
    server.send(202, "application/json", gpioScanJson());
  });
  server.on("/api/v1/gpio-scan/cancel", HTTP_POST, [] {
    if (!requireAdmin()) return;
    if (gpioScan.active) finishGpioScan(false, "cancelled");
    server.send(200, "application/json", gpioScanJson());
  });
  server.on("/api/v1/gpio-output-test", HTTP_POST,
            handleGpioOutputTest);
  server.on("/api/v1/gpio-scan-tx", HTTP_POST, handleGpioTxScan);
  server.on("/api/v1/ir-hardware-test/start", HTTP_POST, [] {
    if (!requireAdmin()) return;
    if (otaMeasurementMode) {
      server.send(409, "application/json", "{\"error\":\"ota_active\"}");
      return;
    }
    startIrHardwareTest();
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", irHardwareTestJson());
  });
  server.on("/api/v1/ir-hardware-test/send", HTTP_POST, [] {
    if (!requireAdmin()) return;
    if (otaMeasurementMode) {
      server.send(409, "application/json", "{\"error\":\"ota_active\"}");
      return;
    }
    if (!startIrPeerTransmitterTest()) {
      server.send(409, "application/json", "{\"error\":\"ir_test_busy_or_tx_missing\"}");
      return;
    }
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", irHardwareTestJson());
  });
  server.on("/api/v1/ir-hardware-test", HTTP_GET, [] {
    if (!requireAdmin()) return;
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", irHardwareTestJson());
  });
  server.on("/api/v1/rx-signal-test", HTTP_GET, [] {
    if (!requireAdmin()) return;
    if (otaMeasurementMode || meterCommissioningOwnsSerial() ||
        gpioScan.active || irPulse.active || apatorUnlock.active ||
        activeD0.active) {
      server.send(409, "application/json", "{\"error\":\"rx_test_busy\"}");
      return;
    }
    if (!trackerGpioAvailable(config.rxPin)) {
      server.send(409, "application/json", "{\"error\":\"rx_gpio_unavailable\"}");
      return;
    }

    const uint32_t bytesBefore = meter.bytes;
    const uint32_t telegramsBefore = meter.telegrams;
    const uint32_t parseErrorsBefore = meter.parseErrors;
    const uint32_t crcErrorsBefore = meter.crcErrors;
    const uint32_t startedUs = micros();
    const DigitalSample sample = sampleDigitalPin(config.rxPin, 10000UL);
    const uint32_t elapsedUs = micros() - startedUs;
    serviceMeterInput();

    const uint32_t receivedBytes = meter.bytes - bytesBefore;
    const uint32_t validTelegrams = meter.telegrams - telegramsBefore;
    const uint32_t parseErrors = meter.parseErrors - parseErrorsBefore;
    const uint32_t crcErrors = meter.crcErrors - crcErrorsBefore;
    const char *diagnosis = !sample.transitions
                                ? "rx_static_during_sample"
                                : !receivedBytes
                                      ? "pin_toggles_without_uart_bytes"
                                      : !validTelegrams
                                            ? "uart_bytes_without_telegram"
                                            : "telegram_received";
        String json = "{\"sample_window_us\":10000,";
        json += "\"sample_count\":" + String(sample.sampleCount) + ",";
        json += "\"sample_interval_us\":" +
          String(sample.sampleCount ? elapsedUs / sample.sampleCount : 0) + ",";
    json += "\"elapsed_us\":" + String(elapsedUs) + ",";
    json += "\"rx_gpio\":" + String(config.rxPin) + ",";
    json += "\"rx_inverted\":" +
            String(config.meterRxInverted ? "true" : "false") + ",";
    json += "\"baud\":" + String(meterBaud()) + ",";
    json += "\"protocol\":\"" +
            String(meterProtocolName(config.meterProtocol)) + "\",";
    json += "\"high_permille\":" + String(sample.highPermille) + ",";
    json += "\"transitions\":" + String(sample.transitions) + ",";
    json += "\"rx_bytes\":" + String(receivedBytes) + ",";
    json += "\"valid_telegrams\":" + String(validTelegrams) + ",";
    json += "\"parse_errors\":" + String(parseErrors) + ",";
    json += "\"crc_errors\":" + String(crcErrors) + ",";
    json += "\"diagnosis\":\"" + String(diagnosis) + "\"}";
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", json);
  });
  server.on("/api/v1/ir-peer-test", HTTP_POST, [] {
    if (!requireAdmin()) return;
    const String receiver = server.arg("receiver_ip");
    const String sender = server.arg("sender_ip");
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", runAutomaticPeerTest(receiver, sender,
                                                             server.arg("peer_password")));
  });
  // POST keeps the peer password out of the URL.
  server.on("/api/v1/ir-peer-test/status", HTTP_POST, [] {
    if (!requireAdmin()) return;
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json",
                automaticPeerTestStatus(server.arg("receiver_ip"),
                                        server.arg("peer_password")));
  });
  // Called by the other tracker during the two-tracker test. Admin login is
  // required, peers must be on the same /24, and these only start observation
  // or emit the fixed non-meter test pattern.
  server.on("/api/v1/ir-peer/start-receiver", HTTP_POST, [isLocalPeer] {
    if (!isLocalPeer()) { server.send(403, "application/json", "{\"error\":\"local_peer_only\"}"); return; }
    if (!requireAdmin()) return;
    startIrHardwareTest();
    server.send(200, "application/json", irHardwareTestJson());
  });
  server.on("/api/v1/ir-peer/send-reference", HTTP_POST, [isLocalPeer] {
    if (!isLocalPeer()) { server.send(403, "application/json", "{\"error\":\"local_peer_only\"}"); return; }
    if (!requireAdmin()) return;
    if (!startIrPeerTransmitterTest()) { server.send(409, "application/json", "{\"error\":\"ir_test_busy_or_tx_missing\"}"); return; }
    server.send(200, "application/json", irHardwareTestJson());
  });
  server.on("/api/v1/ir-peer/status", HTTP_GET, [isLocalPeer] {
    if (!isLocalPeer()) { server.send(403, "application/json", "{\"error\":\"local_peer_only\"}"); return; }
    if (!requireAdmin()) return;
    server.send(200, "application/json", irHardwareTestJson());
  });
  server.on("/api/v1/selftest", HTTP_GET, [] {
    if (requireAdmin())
      server.send(200, "application/json", selfTestJson());
  });
  server.on("/api/v1/meter-search/start", HTTP_POST, [] {
    if (!requireAdmin()) return;
    if (!restartMeterCommissioning()) {
      server.send(409, "application/json",
                  "{\"error\":\"meter_search_busy_or_not_auto\"}");
      return;
    }
    server.send(202, "application/json", meterCommissioningJson());
  });
  server.on("/api/v1/meter-report", HTTP_GET, [] {
    if (requireAdmin())
      server.send(200, "application/json", meterReportJson());
  });
  server.on("/api/v1/support-report", HTTP_GET, [] {
    if (!requireAdmin()) return;
    sendIntegrationResponse(
        "text/plain; charset=utf-8",
        supportReportText(server.arg("technical") == "1"));
  });
  // DE: Shelly-kompatible, nur lesende Zählerfassade für Speicher. | EN: Shelly-compatible read-only meter facade for storage systems.
  // DE: EcoTracker-kompatible, nur lesende lokale Zaehler-API.
  // EN: EcoTracker-compatible read-only local meter API.
  server.on("/v1/json", HTTP_GET, [] {
    if (requireStorageCompatibilityAccess())
      sendIntegrationJson(ecoTrackerJson());
  });
  server.on("/shelly", HTTP_GET, [] {
    if (requireStorageCompatibilityAccess()) sendIntegrationJson(shellyDeviceInfo());
  });
  server.on("/status", HTTP_GET, [] {
    if (requireStorageCompatibilityAccess())
      sendIntegrationJson(shellyGen1Status());
  });
  server.on("/emeter/0", HTTP_GET, [] {
    if (requireStorageCompatibilityAccess())
      sendIntegrationJson(shellyGen1Emeter());
  });
  server.on("/rpc/EM.GetStatus", HTTP_GET, [] {
    if (requireStorageCompatibilityAccess())
      sendIntegrationJson(shellyEmStatus());
  });
  server.on("/rpc/EMData.GetStatus", HTTP_GET, [] {
    if (requireStorageCompatibilityAccess())
      sendIntegrationJson(shellyEmDataStatus());
  });
  server.on("/rpc/Shelly.GetDeviceInfo", HTTP_GET, [] {
    if (requireStorageCompatibilityAccess())
      sendIntegrationJson(shellyDeviceInfo());
  });
  server.on("/rpc/Shelly.ListMethods", HTTP_GET, [] {
    if (requireStorageCompatibilityAccess())
      sendIntegrationJson(shellyMethodList());
  });
  server.on("/rpc/Shelly.GetStatus", HTTP_GET, [] {
    if (requireStorageCompatibilityAccess())
      sendIntegrationJson(shellyRpcStatus());
  });
  server.on("/rpc", HTTP_POST, handleShellyRpc);
  server.on("/api/v1/memory-info", HTTP_GET, [] {
    if (requireAdmin())
      server.send(200, "application/json", memoryJson());
  });
  server.on("/api/v1/obis", HTTP_GET, [] {
    if (requireApiAccess())
      sendIntegrationJson(obisJson());
  });
  server.on("/api/v1/raw", HTTP_GET, [] {
    if (!requireAdmin()) return;
    sendIntegrationJson(
        "{\"encoding\":\"hex\",\"length\":" + String(lastTelegram.size()) +
        ",\"data\":\"" + bytesToHex(lastTelegram) + "\"}");
  });
  server.on("/api/v1/raw-capture/start", HTTP_POST, [] {
    if (!requireAdmin()) return;
    serviceRawMeterCapture();
    if (otaMeasurementMode || meterCommissioning.active || gpioScan.active ||
        activeD0.active || irPulse.active || apatorUnlock.active ||
        meterRawCapture.available) {
      server.send(409, "application/json",
                  "{\"error\":\"raw_capture_busy\"}");
      return;
    }
    if (!trackerGpioAvailable(config.rxPin)) {
      server.send(409, "application/json",
                  "{\"error\":\"raw_capture_rx_unavailable\"}");
      return;
    }
    if (!beginRawMeterCapture()) {
      server.send(409, "application/json",
                  "{\"error\":\"raw_capture_busy\"}");
      return;
    }
    server.sendHeader("Cache-Control", "no-store");
    server.send(202, "application/json",
                "{\"capture_id\":" + String(meterRawCapture.id) +
                    ",\"window_ms\":" + String(kRawMeterCaptureWindowMs) +
                    ",\"max_lifetime_ms\":" +
                    String(kRawMeterCaptureLifetimeMs) +
                    ",\"capacity_bytes\":" +
                    String(kRawMeterCaptureCapacity) +
                    ",\"rx_gpio\":" + String(meterRawCapture.rxPin) +
                    ",\"rx_inverted\":" +
                    String(meterRawCapture.rxInverted ? "true" : "false") +
                    ",\"baud\":" + String(meterRawCapture.baud) +
                    ",\"protocol\":\"" +
                    String(meterProtocolName(meterRawCapture.protocol)) +
                    "\"}");
  });
  server.on("/api/v1/raw-capture", HTTP_GET, [] {
    if (!requireAdmin()) return;
    serviceRawMeterCapture();
    const uint32_t requestedId = server.arg("capture_id").toInt();
    if (!meterRawCapture.available || requestedId != meterRawCapture.id) {
      if (requestedId && requestedId == meterRawCapture.expiredId) {
        server.send(410, "application/json",
                    "{\"error\":\"raw_capture_expired\"}");
      } else {
        server.send(404, "application/json",
                    "{\"error\":\"raw_capture_not_found\"}");
      }
      return;
    }
    const long requestedOffset = server.arg("offset").toInt();
    if (requestedOffset < 0 ||
        static_cast<size_t>(requestedOffset) > meterRawCapture.retainedBytes) {
      server.send(416, "application/json",
                  "{\"error\":\"raw_capture_offset_invalid\"}");
      return;
    }
    const size_t offset = static_cast<size_t>(requestedOffset);
    const size_t chunkBytes = std::min(
        kRawMeterCaptureChunkBytes, meterRawCapture.retainedBytes - offset);
    const uint32_t elapsedMs = millis() - meterRawCapture.startedMs;
    String json;
    json.reserve(chunkBytes * 2 + 256);
    json = "{\"capture_id\":" + String(meterRawCapture.id) +
           ",\"active\":" +
           String(meterRawCapture.active ? "true" : "false") +
           ",\"elapsed_ms\":" + String(elapsedMs) +
           ",\"rx_gpio\":" + String(meterRawCapture.rxPin) +
           ",\"rx_inverted\":" +
           String(meterRawCapture.rxInverted ? "true" : "false") +
           ",\"baud\":" + String(meterRawCapture.baud) +
           ",\"protocol\":\"" +
           String(meterProtocolName(meterRawCapture.protocol)) +
           "\",\"observed_bytes\":" + String(meterRawCapture.observedBytes) +
           ",\"retained_bytes\":" + String(meterRawCapture.retainedBytes) +
           ",\"dropped_bytes\":" + String(meterRawCapture.droppedBytes) +
           ",\"offset\":" + String(offset) +
           ",\"next_offset\":" + String(offset + chunkBytes) +
           ",\"data_hex\":\"" +
           hexBytes(meterRawCapture.bytes + offset, chunkBytes) + "\"}";
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", json);
  });
  server.on("/metrics", HTTP_GET, [] {
    if (requireApiAccess())
      sendIntegrationResponse("text/plain; version=0.0.4", metricsText());
  });
  server.on("/openmetrics", HTTP_GET, [] {
    if (requireApiAccess())
      sendIntegrationResponse(
          "application/openmetrics-text; version=1.0.0; charset=utf-8",
          metricsText() + "# EOF\n");
  });
  server.on("/api/v1/influx", HTTP_GET, [] {
    if (requireApiAccess())
      sendIntegrationResponse("text/plain; charset=utf-8",
                              influxLineProtocol());
  });
  server.on("/api/v1/values.csv", HTTP_GET, [] {
    if (!requireApiAccess()) return;
    server.sendHeader("Content-Disposition", "inline; filename=irtracker-values.csv");
    sendIntegrationResponse("text/csv; charset=utf-8", csvValues());
  });
  server.on("/api/v1/history", HTTP_GET, handleHistoryJson);
  server.on("/api/v1/dashboard-summary", HTTP_GET, handleDashboardSummary);
  server.on("/api/v1/history.csv", HTTP_GET, handleHistoryCsv);
  server.on("/api/v1/backup/settings", HTTP_GET, handleSettingsBackup);
  server.on("/api/v1/backup/settings/restore", HTTP_POST,
            handleSettingsRestore);
  server.on("/api/v1/history/import/start", HTTP_POST,
            handleHistoryImportStart);
  server.on("/api/v1/history/import/batch", HTTP_POST,
            handleHistoryImportBatch);
  server.on("/api/v1/history/clear", HTTP_POST, handleHistoryClearAll);
  server.on("/api/v1/events", HTTP_GET, handleEventsJson);
  server.on("/api/v1/events/clear", HTTP_POST, handleEventsClear);
  server.on("/api/v1/time", HTTP_POST, handleSetTime);
  server.on("/ir/visual-test", HTTP_POST, handleIrVisibleTest);
  server.on("/api/v1/update/bundle", HTTP_POST,
            handleCombinedBundleFinished, handleCombinedBundleUpload);
  server.on("/system/restart", HTTP_POST, handleRestart);
  server.on("/api/v1/asset-partition", HTTP_GET, [] {
    if (requireAdmin())
      server.send(200, "application/json", assetPartitionLayoutJson());
  });
  server.on("/api/v1/asset-partition/backup", HTTP_GET,
            handleAssetPartitionBackup);
  server.on("/system/shutdown", HTTP_POST, handleSafeShutdown);
  server.onNotFound([isSetupApClient] {
    if (isSetupApClient()) {
      server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/setup", true);
      server.send(302, "text/plain", "");
    } else {
      server.send(404, "application/json", "{\"error\":\"not_found\"}");
    }
  });
  server.begin();
}

#if IR_TRACKER_ENABLE_DEVELOPER_IO
void setupWebSockets() {
  if (config.snifferEnabled) snifferSocket.begin();
  if (config.bridgeEnabled) {
    bridgeSocket.begin();
    const String password = localAdminPassword();
    bridgeSocket.setAuthorization("admin", password.c_str());
    bridgeSocket.onEvent(
        [](uint8_t, WStype_t type, uint8_t *payload, size_t length) {
          if ((type == WStype_BIN || type == WStype_TEXT) &&
              config.bridgeEnabled && config.txPin >= 0 && length &&
              length <= 512) {
            meterSerial.write(payload, length);
          }
        });
  }
}
#endif
