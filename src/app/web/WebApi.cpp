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
      "IRTracker-XXXX (XXXX sind die letzten vier Zeichen der Tracker-Kennung). "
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
  server.on("/api/v1/ir-hardware-test", HTTP_GET, [] {
    if (!requireAdmin()) return;
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", irHardwareTestJson());
  });
  server.on("/api/v1/selftest", HTTP_GET, [] {
    if (requireAdmin())
      server.send(200, "application/json", selfTestJson());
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
