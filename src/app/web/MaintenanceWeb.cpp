// This module is included by main.cpp inside its private namespace.
// It is excluded from standalone PlatformIO compilation to preserve the exact
// firmware behavior and memory layout while keeping responsibilities separate.
#ifndef IR_TRACKER_AMALGAMATED_BUILD
#error "Compile this module through main.cpp"
#endif

void handleSafeShutdown() {
  if (!requireAdmin()) return;
  if (server.arg("confirm") != "SHUTDOWN") {
    server.send(400, "application/json",
                "{\"error\":\"shutdown_confirmation_required\"}");
    return;
  }
  if (!history.flushPending(HistoryStore::Tier::Minute)) {
    eventLog.add("ERROR", "SHUTDOWN_ABORT",
                 "Herunterfahren wegen Speicherfehler abgebrochen");
    server.send(500, "application/json",
                "{\"error\":\"history_flush_failed\"}");
    return;
  }
  irPulse.active = false;
  apatorUnlock.active = false;
  eventLog.add("INFO", "SAFE_SHUTDOWN",
               "Minutenpuffer gespeichert, Tiefschlaf wird gestartet");
  server.send(200, "application/json",
              "{\"ok\":true,\"state\":\"deep_sleep\","
              "\"wake\":\"power_cycle_or_reset\"}");
  delay(600);
  if (mqtt.connected()) mqtt.disconnect();
  dns.stop();
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
  meterSerial.end();
  if (config.txPin >= 0) {
    pinMode(config.txPin, OUTPUT);
    digitalWrite(config.txPin, config.pinInverted);
  }
  if (config.ledPin >= 0)
    digitalWrite(config.ledPin, config.ledInverted ? HIGH : LOW);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  esp_deep_sleep_start();
}

void handleRestart() {
  if (!requireAdmin()) return;
  if (server.arg("confirm") != "RESTART") {
    server.send(400, "application/json",
                "{\"error\":\"restart_confirmation_required\"}");
    return;
  }
  if (!history.flushPending(HistoryStore::Tier::Minute)) {
    server.send(500, "application/json",
                "{\"error\":\"restart_history_flush_failed\"}");
    return;
  }
  eventLog.add("INFO", "RESTART", "Kontrollierter Neustart angefordert");
  server.send(200, "application/json", "{\"ok\":true}");
  delay(500);
  ESP.restart();
}

void handleMaintenancePage() {
  if (!requireAdmin()) return;
  String body = maintenanceTabs(false);
  body += F(
      "<div class='card'><h2>Netzwerk und automatische Umschaltung</h2>"
      "<p id='networkSummary' class='muted'>Netzwerkstatus wird geladen …</p>"
      "<div class='grid'><div><span class='muted'>Aktiver Zugang</span><br><strong id='networkActive'>–</strong></div>"
      "<div><span class='muted'>LAN</span><br><strong id='networkLan'>–</strong></div>"
      "<div><span class='muted'>WLAN</span><br><strong id='networkWifi'>–</strong></div></div>"
      "<p class='muted'>Bei verbundenem LAN ist LAN immer vorrangig. Fällt das Kabel oder der Link aus, übernimmt WLAN automatisch; bestehende MQTT-Verbindungen werden dabei neu aufgebaut.</p></div>"
      "<div class='card'><h2>Vollständiges Firmware-Update</h2>"
      "<p>Installiert die kryptografisch geprüfte Firmware und die passende Weboberfläche gemeinsam. "
      "Die Weboberfläche ist im Update enthalten. History und Einstellungen bleiben erhalten.</p>"
      "<form id='combinedUpdate'><label>Signiertes Gesamtupdate (.irup)</label><input id='combinedBundle' type='file' accept='.irup' required>"
      "<button type='submit'>Vollständiges Firmware-Update installieren</button></form>"
      "<div id='combinedProgress' hidden><strong id='combinedStage'>Bereit</strong>"
      "<progress id='combinedProgressBar' max='100' value='0'></progress>"
      "<small id='combinedProgressDetail' class='muted'>Die Übertragung startet nach der Bestätigung.</small></div></div>"
      "<div class='card' id='firmware-update'><h2>GitHub-Update</h2>"
      "<p>Prüft das offizielle Projekt auf eine neuere Version. Installiert werden "
      "ausschließlich vollständige, passend signierte IRUP-Pakete mit Firmware und Weboberfläche; ein Downgrade ist gesperrt.</p>"
      "<div class='grid'><div><span class='muted'>Installierte Version</span><br><strong id='updateCurrent'>–</strong></div>"
      "<div><span class='muted'>Verfügbare Version</span><br><strong id='updateAvailable'>–</strong></div>"
      "<div><span class='muted'>Letzte erfolgreiche Prüfung</span><br><strong id='updateLast'>Noch nicht geprüft</strong></div></div>"
      "<p id='updateState' class='muted'>Status wird geladen …</p>"
      "<details id='updateError' hidden><summary>Technischer Fehlercode</summary><code id='updateErrorCode'></code></details>"
      "<div class='actions'><form method='post' action='/api/v1/update/check'><button type='submit'>Jetzt prüfen</button></form>"
      "<form id='updateInstall' method='post' action='/api/v1/update/install' hidden "
      "onsubmit=\"return confirm('Signiertes GitHub-Update installieren und neu starten?')\">"
      "<button class='secondary' type='submit'>Gefundenes Update installieren</button></form></div></div>"
      "<div class='grid'><div class='card'><h2>Systemsteuerung</h2>"
      "<p>Speichert den offenen Minutenblock und versetzt den ESP32 danach in Tiefschlaf. "
      "Zum Wiedereinschalten Strom kurz aus- und einschalten oder Reset betätigen.</p>"
      "<button id='restartTracker' type='button'>Tracker neu starten</button>"
      "<button class='danger' id='safeShutdown' type='button'>Sicher herunterfahren</button>"
      "<p class='muted'>Vor Neustart oder Tiefschlaf wird der offene Minutenpuffer gesichert.</p></div>"
      "<div class='card'><h2>Ereignisprotokoll</h2>"
      "<button id='eventsReload'>Protokoll laden</button><button class='danger' id='eventsClear'>Protokoll löschen</button>"
      "<pre id='events' style='white-space:pre-wrap;max-height:420px;overflow:auto'></pre></div></div>"
      "<p class='muted'>Backups und die Wiederherstellung befinden sich am Ende der Einstellungen.</p>"
      "<p id='maintenanceStatus' class='muted'></p>");
  server.send(200, "text/html; charset=utf-8",
              page("Backup und Wartung", body, "",
                   String("/assets/maintenance.js?v=") + kFirmwareVersion));
}

void handleSetup() {
  if (!requireAdmin()) return;
  String setupConfig;
  setupConfig.reserve(1800);
  setupConfig = F("window.IR_TRACKER_SETUP={\"ssids\":[");
  for (uint8_t index = 0; index < kWifiSlots; ++index) {
    if (index) setupConfig += ',';
    setupConfig += "\"" + jsonEscape(config.ssid[index]) + "\"";
  }
  setupConfig += F("],\"gpios\":[");
  bool firstPin = true;
  for (int pin = 0; pin <= 10; ++pin) {
    if (!trackerGpioAvailable(pin)) continue;
    if (!firstPin) setupConfig += ',';
    setupConfig += String(pin);
    firstPin = false;
  }
  setupConfig += F("],\"hostname\":\"");
  setupConfig += jsonEscape(config.hostname);
  setupConfig += F("\",\"timezone\":\"");
  setupConfig += jsonEscape(config.timezone);
  setupConfig += F("\",\"ap_minutes\":");
  setupConfig += String(config.setupApMinutes);
  setupConfig += F(",\"rx_pin\":");
  setupConfig += String(config.rxPin);
  setupConfig += F(",\"scan_gpio9\":");
  setupConfig += config.autoScanGpio9 ? "true" : "false";
  setupConfig += F(",\"tx_pin\":");
  setupConfig += String(config.txPin);
  setupConfig += F(",\"led_pin\":");
  setupConfig += String(config.ledPin);
  setupConfig += F(",\"led_inv\":");
  setupConfig += config.ledInverted ? "true" : "false";
  setupConfig += F(",\"meter_protocol\":");
  setupConfig += String(static_cast<uint8_t>(config.meterProtocol));
  setupConfig += F(",\"baud\":");
  setupConfig += String(config.baud);
  setupConfig += F(",\"api_access\":");
  setupConfig += String(config.apiAccess);
  setupConfig += F(",\"storage_compat\":");
  setupConfig += config.storageCompatibilityMode ? "true" : "false";
  setupConfig += F(",\"modbus_tcp\":");
  setupConfig += config.modbusTcp ? "true" : "false";
  setupConfig += F(",\"event_flash\":");
  setupConfig += config.persistEventLog ? "true" : "false";
  setupConfig += F(",\"mqtt_host\":\"");
  setupConfig += jsonEscape(config.mqttHost);
  setupConfig += F("\",\"mqtt_port\":");
  setupConfig += String(config.mqttPort);
  setupConfig += F(",\"mqtt_user\":\"");
  setupConfig += jsonEscape(config.mqttUser);
  setupConfig += F("\",\"mqtt_password_saved\":");
  setupConfig += config.mqttPassword.length() ? "true" : "false";
  setupConfig += F(",\"ha_disc\":");
  setupConfig += config.homeAssistantDiscovery ? "true" : "false";
  setupConfig += F(",\"eco_mode\":");
  setupConfig += config.ecoMode ? "true" : "false";
  setupConfig += F(",\"eco_led_off\":");
  setupConfig += config.ecoLedOff ? "true" : "false";
  setupConfig += F(",\"wifi_power_auto\":");
  setupConfig += config.adaptiveWifiPower ? "true" : "false";
  setupConfig += F(",\"wifi_ps\":");
  setupConfig += config.wifiPowerSave ? "true" : "false";
  setupConfig += F(",\"wifi_lan_both\":");
  setupConfig += config.wifiParallelLan ? "true" : "false";
  setupConfig += F(",\"wifi_schedule_off\":");
  setupConfig += config.wifiScheduleOff ? "true" : "false";
  setupConfig += F(",\"wifi_off_start\":");
  setupConfig += String(config.wifiScheduleStartMinutes);
  setupConfig += F(",\"wifi_off_end\":");
  setupConfig += String(config.wifiScheduleEndMinutes);
  setupConfig += F(",\"gh_check\":");
  setupConfig += config.githubUpdateCheck ? "true" : "false";
  setupConfig += F(",\"gh_auto\":");
  setupConfig += config.githubAutoInstall ? "true" : "false";
#if IR_TRACKER_ENABLE_DEVELOPER_IO
  setupConfig += F(",\"developer_io\":true,\"sniffer\":");
  setupConfig += config.snifferEnabled ? "true" : "false";
  setupConfig += F(",\"bridge\":");
  setupConfig += config.bridgeEnabled ? "true" : "false";
#else
  setupConfig += F(",\"developer_io\":false");
#endif
  setupConfig += F("};");
  // Render the effective password directly from the firmware, independent of
  // the external web assets. This guarantees that even an older cached/asset
  // setup.js cannot hide the actual password. The setup page is admin-protected.
  String body;
  body.reserve(900);
  body = F("<div class='card'><h2>Admin-Zugang</h2>"
           "<label>Aktuelles Admin-Passwort (LAN/WLAN)</label>"
           "<input id='currentAdminPassword' type='text' readonly "
           "autocomplete='off' value='");
  body += htmlEscape(localAdminPassword());
  body += F("'><p class='muted'>Dieses Passwort wird 1:1 angezeigt und gilt "
            "für die geschützte Web-Anmeldung über LAN und WLAN.</p></div>"
            "<div id='setupRoot' class='card'><p class='muted'>"
            "Einstellungen werden geladen …</p></div>"
            "<section class='card' id='backup'><h2>Backup und Wiederherstellung</h2>"
            "<p>Backups enthalten WLAN-, MQTT-, PIN- und Geräteprofil-Daten. Sie können Geheimnisse enthalten und müssen sicher aufbewahrt werden.</p>"
            "<button id='fullBackup' type='button'>Vollständiges Backup erstellen</button>"
            "<p class='muted'>Ein vollständiges Backup lädt Einstellungen und Historie als zwei Dateien herunter.</p>"
            "<div class='grid'><div><h3>Einstellungen</h3><button id='settingsExport' type='button'>Einstellungen herunterladen</button>"
            "<label>Backup wiederherstellen</label><input id='settingsFile' type='file' accept='.json,application/json'>"
            "<button id='settingsImport' class='secondary' type='button'>Einstellungen wiederherstellen</button></div>"
            "<div><h3>Messhistorie</h3><button id='historyExport' type='button'>Historie herunterladen</button>"
            "<label>Historienbackup wiederherstellen</label><input id='historyFile' type='file' accept='.json,application/json'>"
            "<button id='historyImport' class='secondary' type='button'>Historie wiederherstellen</button>"
            "<button id='historyClear' class='danger' type='button'>Gesamte Historie löschen</button></div></div>"
            "<p id='backupStatus' class='muted' aria-live='polite'>Noch kein Backup-Vorgang gestartet.</p></section>");
  server.send(200, "text/html; charset=utf-8",
              page("Einstellungen", body, setupConfig,
                   String("/assets/setup.js?v=") + kFirmwareVersion));
}

int parseClockMinutes(const String &value) {
  if (value.length() != 5 || value[2] != ':' || value[0] < '0' ||
      value[0] > '9' || value[1] < '0' || value[1] > '9' ||
      value[3] < '0' || value[3] > '9' || value[4] < '0' ||
      value[4] > '9')
    return -1;
  const uint8_t hour = static_cast<uint8_t>((value[0] - '0') * 10 +
                                             (value[1] - '0'));
  const uint8_t minute = static_cast<uint8_t>((value[3] - '0') * 10 +
                                               (value[4] - '0'));
  return hour < 24 && minute < 60 ? hour * 60 + minute : -1;
}

void handleSetupSave() {
  if (!requireAdmin()) return;

  // Validate the effective WLAN credentials. Existing passwords are not sent
  // back to the browser; an empty password field therefore means "keep the
  // stored password" while the SSID is unchanged.
  for (uint8_t i = 0; i < kWifiSlots; ++i) {
    String requestedSsid = server.arg("ssid" + String(i));
    const String requestedPassword = server.arg("pass" + String(i));
    requestedSsid.trim();

    if (!safeSingleLine(requestedSsid, 32) ||
        !safeSingleLine(requestedPassword, 64)) {
      server.send(400, "application/json",
                  "{\"error\":\"invalid_wifi_credentials\",\"slot\":" +
                      String(i + 1) + "}");
      return;
    }

    // Empty SSID = unused slot.
    if (!requestedSsid.length()) continue;

    String effectivePassword = requestedPassword;
    if (!requestedPassword.length() && requestedSsid == config.ssid[i])
      effectivePassword = config.password[i];

    if (!validWifiPassword(effectivePassword)) {
      server.send(400, "application/json",
                  "{\"error\":\"invalid_wifi_credentials\",\"slot\":" +
                      String(i + 1) + "}");
      return;
    }
  }

  String requestedHostname = server.arg("hostname");
  requestedHostname.trim();
  if (!validHostname(requestedHostname) ||
      !safeSingleLine(server.arg("timezone"), 80) ||
      !safeSingleLine(server.arg("mqtt_host"), 253) ||
      !safeSingleLine(server.arg("mqtt_user"), 128) ||
      !safeSingleLine(server.arg("mqtt_pass"), 256)) {
    server.send(400, "application/json",
                "{\"error\":\"invalid_settings_text\"}");
    return;
  }
  const String requestedAdminPassword = server.arg("admin_pass");
  const String requestedAdminPasswordConfirm =
      server.arg("admin_pass_confirm");
  const int wifiScheduleStart = parseClockMinutes(server.arg("wifi_off_start"));
  const int wifiScheduleEnd = parseClockMinutes(server.arg("wifi_off_end"));
  if (wifiScheduleStart < 0 || wifiScheduleEnd < 0) {
    server.send(400, "application/json", "{\"error\":\"invalid_wifi_schedule\"}");
    return;
  }
  if (requestedAdminPassword.length() > 64) {
    server.send(400, "application/json",
                "{\"error\":\"admin_password_too_long\"}");
    return;
  }
  if (requestedAdminPassword != requestedAdminPasswordConfirm) {
    server.send(400, "application/json",
                "{\"error\":\"admin_password_confirmation_mismatch\"}");
    return;
  }
  if (requestedAdminPassword.length() && requestedAdminPassword.length() < 6) {
    server.send(400, "application/json",
                "{\"error\":\"admin_password_too_short\"}");
    return;
  }

  for (uint8_t i = 0; i < kWifiSlots; ++i) {
    String newSsid = server.arg("ssid" + String(i));
    String newPassword = server.arg("pass" + String(i));
    newSsid.trim();

    if (!newSsid.length()) {
      // Deleting a WLAN entry also removes its stored password.
      config.password[i] = "";
    } else if (newPassword.length() || newSsid != config.ssid[i]) {
      // New password supplied, or SSID changed: use the submitted value.
      config.password[i] = newPassword;
    }
    // Same SSID + empty password field: keep the stored password.
    config.ssid[i] = newSsid;
  }

  config.hostname = requestedHostname;
  String timezone = server.arg("timezone");
  timezone.trim();
  if (timezone.length() && timezone.length() <= 80)
    config.timezone = timezone;
  config.setupApMinutes =
      constrain(server.arg("ap_minutes").toInt(), 5, 60);
  const String newAdminPassword = requestedAdminPassword;
  if (newAdminPassword.length() >= 6 && newAdminPassword.length() <= 64)
    config.adminPassword = newAdminPassword;
  config.rxPin = constrain(server.arg("rx_pin").toInt(), 0, 10);
  config.autoScanGpio9 = server.hasArg("scan_gpio9");
  config.txPin = constrain(server.arg("tx_pin").toInt(), -1, 10);
#if IR_TRACKER_ENABLE_DEVELOPER_IO
  config.snifferEnabled = server.hasArg("sniffer");
  config.bridgeEnabled = server.hasArg("bridge");
#endif
  config.ecoMode = server.hasArg("eco_mode");
  config.ecoLedOff = server.hasArg("eco_led_off");
  config.adaptiveWifiPower = server.hasArg("wifi_power_auto");
  config.wifiPowerSave = server.hasArg("wifi_ps");
  config.wifiParallelLan = server.hasArg("wifi_lan_both");
  config.wifiScheduleOff = server.hasArg("wifi_schedule_off");
  config.wifiScheduleStartMinutes = static_cast<uint16_t>(wifiScheduleStart);
  config.wifiScheduleEndMinutes = static_cast<uint16_t>(wifiScheduleEnd);
  config.githubUpdateCheck = server.hasArg("gh_check");
  config.githubAutoInstall = server.hasArg("gh_auto");
  if (config.githubAutoInstall) config.githubUpdateCheck = true;
  config.ledPin = constrain(server.arg("led_pin").toInt(), -1, 10);
  normalizeHardwarePins();
  config.ledInverted = server.hasArg("led_inv");
  config.meterProtocol = static_cast<MeterProtocol>(
      constrain(server.arg("meter_protocol").toInt(), 0, 3));
  config.baud = server.arg("baud").toInt();
  saveConfig();
  eventLog.add("INFO", "SETTINGS_SAVE", "Einstellungen gespeichert");
  server.send(200, "text/html; charset=utf-8",
              page("Gespeichert", "<p>Der Tracker startet jetzt neu.</p>"));
  delay(750);
  ESP.restart();
}

void handleLogout() {
  if (!requireAdmin()) return;
  server.sendHeader(
      "Set-Cookie",
      "ir_session=deleted; Max-Age=0; Path=/; HttpOnly; SameSite=Strict",
      false);
  server.sendHeader("Clear-Site-Data", "\"cookies\"");
  server.send(
      200, "text/html; charset=utf-8",
      page("Abgemeldet",
           "<div class='card'><p>Die 60-Tage-Sitzung dieses Browsers wurde "
           "gelöscht.</p><p>Falls der Browser die HTTP-Basisanmeldung selbst "
           "gespeichert hat, kann sie zusätzlich in dessen Passwortverwaltung "
           "entfernt werden.</p><a href='/'>Erneut anmelden</a></div>"));
}

String diagnosticOverviewHtml() {
  // Render the existing checks on the device as well as refreshing in JS.
  // A missing/outdated browser asset must not make the whole overview blank.
  DynamicJsonDocument document(8192);
  if (deserializeJson(document, selfTestJson()))
    return F("<p class='error'>Übersicht konnte nicht erstellt werden. <a href='/api/v1/selftest'>Statusdaten direkt öffnen</a>.</p>");
  String html;
  html.reserve(4800);
  for (JsonObjectConst check : document["tests"].as<JsonArrayConst>()) {
    const String state = check["state"] | "warn";
    const char* safeState = state == "ok" ? "ok" : state == "error" ? "error" : state == "off" ? "off" : "warn";
    const char* label = state == "ok" ? "OK" : state == "error" ? "FEHLER" : state == "off" ? "AUS / OPTIONAL" : "HINWEIS";
    html += String("<div class='stat diagnostic-check' data-state='") + safeState + "'><span class='check-state'>" + label + "</span><strong>";
    html += htmlEscape(check["label"] | "Status");
    html += "</strong><small>";
    html += htmlEscape(check["detail"] | "Keine Details");
    html += "</small></div>";
  }
  return html;
}

void handleDiagnostics() {
  if (!requireAdmin()) return;
  String body = maintenanceTabs(true);
  body += F("<div class='card'><h2>Funktions- und Statusübersicht</h2>"
            "<p>WLAN, LAN, aktiver Parser, IR-Empfang und alle Systemprüfungen. Die aktuellen Zustände sind bereits beim Öffnen sichtbar.</p>"
            "<div class='actions'><button id='runSelftest' type='button'>Übersicht aktualisieren</button>"
            "<button id='startMeterSearch' class='secondary' type='button'>Zählersuche jetzt starten</button></div>"
            "<p id='meterSearchStatus' class='muted'>Bei fehlendem Signal wird in den ersten 10 Minuten jede Minute, danach alle 5 Minuten erneut gesucht.</p>"
            "<p id='selftestStatus' class='muted' role='status' aria-live='polite'>Status beim Öffnen der Seite.</p>"
            "<div id='selftest' class='stats diagnostic-overview'>");
  body += diagnosticOverviewHtml();
  body += F("</div></div>"
            "<div class='grid'><div class='card'><h2>IR-Hardwaretest</h2>"
            "<p>Lesekopf am sendenden Stromzähler ausrichten oder zum Direkttest den "
            "TX-Ausgang eines anderen Trackers an RX anschließen (GND an GND, nur 3,3-V-Pegel). "
            "Der Empfang läuft dabei normal weiter; GPIO, Baudrate und IR-Sender werden nicht verändert.</p>"
            "<p><strong>1.</strong> Am Prüfling zuerst <em>Empfänger starten</em> drücken. "
            "<strong>2.</strong> Danach am funktionierenden Referenztracker <em>Testmuster senden</em> drücken.</p>"
            "<div class='actions'><button type='button' id='irHardwareStart'>Empfänger starten (Prüfling)</button>"
            "<button type='button' class='secondary' id='irHardwareSend'>Testmuster senden (Referenz)</button></div>"
            "<p id='irHardwareResult' class='muted' aria-live='polite'>Noch nicht gestartet.</p>"
            "<button type='button' class='secondary' id='rxSignalSample'>RX-Pegel 10 ms messen</button>"
            "<p id='rxSignalResult' class='muted' aria-live='polite'>Misst nur den vorhandenen RX-Pegel; keine Konfiguration wird geändert.</p>"
            "<button type='button' class='secondary' id='rawCaptureStart'>Rohtelegramme maximal 9 Sekunden erfassen</button>"
            "<p id='rawCaptureStatus' class='muted' aria-live='polite'>Nur flüchtig im RAM; der Capture-Puffer wird spätestens nach 10 Sekunden gelöscht.</p>"
            "<textarea id='rawCaptureData' rows='8' readonly spellcheck='false' aria-label='Aufgezeichnete Zähler-Rohbytes'></textarea></div>"
            "<div class='card'><h2>Zwei-Tracker-Autotest</h2>"
            "<p>Beide IP-Adressen eintragen. Der Empfänger wird zuerst gestartet, danach sendet der Referenztracker automatisch.</p>"
            "<label>IP des Prüflings (Empfänger)<input id='peerReceiverIp' inputmode='decimal' placeholder='192.168.178.93'></label>"
            "<label>IP des funktionierenden Referenztrackers (Sender)<input id='peerSenderIp' inputmode='decimal' placeholder='192.168.178.66'></label>"
            "<label>Passwort des anderen Trackers (wird nicht gespeichert)<input id='peerPassword' type='password' autocomplete='off'></label>"
            "<button type='button' id='peerAutoStart'>Autotest starten</button>"
            "<p id='peerAutoResult' class='muted' aria-live='polite'>Noch nicht gestartet.</p></div></div>"
            "<div class='card'><h2>Diagnose</h2>"
                  "<p><span id='diagnosisState' class='status-pill'>Wird geprüft …</span></p>"
                  "<p id='diagnosisSummary'>Zählerdaten werden ausgewertet.</p>"
                  "<ul id='diagnosisHints'></ul>"
                  "<div class='actions'><button id='copySupport' class='secondary' type='button'>Diagnose für Support kopieren</button>"
                  "<button id='copyTechnical' class='secondary' type='button'>Technische Diagnose kopieren</button></div>"
                  "<p id='copyStatus' class='muted'></p>"
                  "<div class='grid'>"
                  "<div class='stat'><strong>IR-Verbindung</strong><small id='diagnosisIr'>–</small></div>"
                  "<div class='stat'><strong>Protokoll</strong><small id='diagnosisProtocol'>–</small></div>"
                  "<div class='stat'><strong>Messwerte</strong><small id='diagnosisValues'>–</small></div>"
                  "<div class='stat'><strong>System</strong><small id='diagnosisSystem'>–</small></div>"
                  "</div></div>"
                  "<div class='grid'><div class='card'><h2>Zählerbericht</h2>"
                  "<p><a href='/api/v1/meter-report'>Detailliert anzeigen: empfangene und fehlende OBIS-Werte</a></p>"
                  "<p class='muted'>Spannung und Strom werden nur live im RAM gehalten, niemals in der Flash-Historie.</p>"
                  "<details class='compact-details'><summary>Technische Details</summary>"
                  "<p><a href='/api/v1/memory-info'>Speicherinformationen</a></p>"
                  "<p><a href='/api/v1/obis'>Alle erkannten OBIS-Werte</a></p>"
                  "<p><a href='/api/v1/raw'>Letztes Zählertelegramm (Hex)</a></p>"
                  "<p>IR-Sniffer WebSocket: <code>ws://GERAET:81/</code></p>"
                  "<p>IR-Bridge WebSocket: <code>ws://GERAET:82/</code></p>"
                  "<p class='muted'>Die Bridge ist nur aktiv, wenn ein TX-GPIO eingestellt wurde.</p>"
                  "</details></div></div>"
                  "<div class='card diagnostic-log-card'><h2>Diagnose- und Ereignisprotokoll</h2>"
                  "<p class='muted'>Vollständige technische Diagnose und die gespeicherten Ereignisse direkt ansehen. Es wird nichts automatisch kopiert.</p>"
                  "<div class='actions'><button id='reloadLogs' type='button'>Protokoll aktualisieren</button></div>"
                  "<p id='logStatus' class='muted' role='status' aria-live='polite'>Technische Diagnose beim Öffnen der Seite. Ereignisse werden zusätzlich geladen.</p>"
                  "<textarea id='diagnosticLog' class='diagnostic-log' style='display:block;width:100%;min-height:360px;padding:14px;background:var(--bg,#07100c);color:var(--text,#eefbf2);font:13px/1.55 monospace;border:1px solid #456553;border-radius:10px;resize:vertical' data-loaded='true' rows='22' wrap='off' readonly spellcheck='false' aria-label='Diagnose- und Ereignisprotokoll' aria-describedby='logStatus'>");
  body += htmlEscape(supportReportText(true));
  body += F("</textarea>"
                  "<noscript><p class='error'>JavaScript ist deaktiviert. <a href='/api/v1/support-report?technical=1'>Technische Diagnose direkt öffnen</a> oder <a href='/api/v1/events'>Ereignisse direkt öffnen</a>.</p></noscript>"
                  "</div>"
                  "<div id='ir-test' class='card'><h2>Einschalt-Test</h2>"
                  "<p>Schaltet die IR-Sendediode für die eingestellte Zeit dauerhaft ein. "
                  "Zum Prüfen mit der Handy-Kamera direkt auf die IR-LED schauen.</p>"
                  "<form method='post' action='/ir/visual-test'>"
                  "<label>Einschaltdauer (Sekunden)</label>"
                  "<input name='seconds' type='number' min='1' max='60' value='5' required>"
                  "<button type='submit'>Einschalt-Test starten</button></form>"
                  "<p class='muted'>Nach Ablauf schaltet die IR-LED automatisch wieder aus und der normale Zählerbetrieb wird fortgesetzt.</p></div>");
  server.send(200, "text/html; charset=utf-8",
              page("Wartung – Diagnose", body, "",
                   String("/assets/diagnostics.js?v=") + kFirmwareVersion));
}

#if IR_TRACKER_ENABLE_FACTORY_TEST
void handleFactoryTestPage() {
  if (!requireAdmin()) return;
  String body = maintenanceTabs(true, true);
  body += F(
      "<div class='card'><span class='status-pill'>Nur Werksprüfungs-Build</span>"
      "<h2>Werksprüfung</h2>"
      "<p>Der Test prüft ESP32-C3, 4-MiB-Flash, RAM, Historienpartition, WLAN, "
      "W5500/LAN sowie IR-Sender und IR-Empfänger. Für den IR-Test muss ein "
      "optischer Prüfreflektor beide Bauteile koppeln.</p>"
      "<div class='actions'><button id='fctStart'>Prüfung starten</button>"
      "<button class='secondary' id='fctLed'>Leuchtende Status-LED bestätigen</button>"
      "<button class='secondary' id='fctPoe'>Betrieb nur über PoE bestätigen</button></div>"
      "<p><strong id='fctOverall'>Bereit</strong> <span id='fctProgress' class='muted'></span></p>"
      "<div id='fctTests' class='stats'></div></div>");
  const String script = F(
      "const o=document.getElementById('fctOverall'),p=document.getElementById('fctProgress'),x=document.getElementById('fctTests');"
      "const labels={chip:'ESP32-C3',flash:'Flash',ram:'RAM',storage:'Historie',wifi:'WLAN',w5500:'W5500',ethernet:'LAN',ir_loopback:'IR TX/RX',led:'Status-LED',poe:'PoE',ble:'Bluetooth'};"
      "async function load(){const r=await fetch('/api/v1/factory-test',{cache:'no-store'}),j=await r.json();"
      "o.textContent=j.state==='pass'?'PASS':j.state==='running'?'PRÜFUNG LÄUFT':j.state==='waiting'?'BESTÄTIGUNG AUSSTEHEND':j.state==='fail'?'FAIL':'BEREIT';o.className=j.state==='pass'?'ok':j.state==='fail'?'error':'status-pill';p.textContent=j.state==='running'?j.progress+' %':'';"
      "x.innerHTML=j.tests.map(t=>`<div class='stat'><strong>${labels[t.id]||t.id}: ${t.state.toUpperCase()}</strong><small>${t.detail}</small></div>`).join('');if(j.state==='running')setTimeout(load,250)}"
      "document.getElementById('fctStart').onclick=async()=>{await fetch('/api/v1/factory-test/start',{method:'POST'});load()};"
      "document.getElementById('fctLed').onclick=async()=>{await fetch('/api/v1/factory-test/led-confirm',{method:'POST'});load()};"
      "document.getElementById('fctPoe').onclick=async()=>{await fetch('/api/v1/factory-test/poe-confirm',{method:'POST'});load()};load();");
  server.send(200, "text/html; charset=utf-8",
              page("Werksprüfung", body, script));
}
#endif
