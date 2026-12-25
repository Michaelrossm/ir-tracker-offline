// This module is included by main.cpp inside its private namespace.
// It is excluded from standalone PlatformIO compilation to preserve the exact
// firmware behavior and memory layout while keeping responsibilities separate.
#ifndef IR_TRACKER_AMALGAMATED_BUILD
#error "Compile this module through main.cpp"
#endif

void startAccessPoint() {
  if (accessPointMode || !accessPointAllowed) return;
  forceFullWifiPower();
  WiFi.persistent(false);
  if (!WiFi.mode(WIFI_AP_STA)) {
    ++wifiModeErrors;
    return;
  }
  disableWifiPowerSaveForConnection();
  const uint64_t chip = ESP.getEfuseMac();
  char suffix[5];
  snprintf(suffix, sizeof(suffix), "%04X", static_cast<unsigned>(chip & 0xffff));
  String apName = "IR-Tracker-Setup-" + String(suffix);
  // WPA2 requires >= 8 characters. The fresh-install default "Passwort"
  // meets that requirement; a shorter custom admin password must not break
  // the setup hotspot.
  String apPassword = localAdminPassword();
  if (apPassword.length() < 8) {
    apPassword = "IRTracker-" + String(suffix);
  }
  if (!WiFi.softAP(apName.c_str(), apPassword.c_str())) {
    ++wifiModeErrors;
    return;
  }
  accessPointMode = true;
  accessPointStartedMs = millis();
  Serial.printf("Setup AP started: %s\n", apName.c_str());
  // Local USB only; not exposed on unauthenticated HTTP/LAN.
  if (config.adminPassword.isEmpty())
    Serial.printf("Initial admin for LAN/WLAN: admin / %s\n", apPassword.c_str());
  else if (config.adminPassword.length() < 8)
    Serial.printf("Setup hotspot uses original WPA2 password: %s\n", apPassword.c_str());
  dns.start(53, "*", WiFi.softAPIP());
}

void stopAccessPoint() {
  if (!accessPointMode) return;
  dns.stop();
  if (!WiFi.softAPdisconnect(true)) ++wifiModeErrors;
  if (!WiFi.mode(WIFI_STA)) ++wifiModeErrors;
  accessPointMode = false;
  accessPointStartedMs = 0;
  applyWifiPowerSave();
}

bool beginNextKnownWifi();

bool wifiOffScheduleActive() {
  if (!config.ecoMode || !config.wifiScheduleOff ||
      config.wifiScheduleStartMinutes == config.wifiScheduleEndMinutes ||
      time(nullptr) < 1700000000) {
    return false;
  }
  tm localNow = {};
  const time_t now = time(nullptr);
  if (!localtime_r(&now, &localNow)) return false;
  const uint16_t minuteOfDay =
      static_cast<uint16_t>(localNow.tm_hour * 60 + localNow.tm_min);
  const uint16_t start = config.wifiScheduleStartMinutes;
  const uint16_t end = config.wifiScheduleEndMinutes;
  return start < end ? minuteOfDay >= start && minuteOfDay < end
                     : minuteOfDay >= start || minuteOfDay < end;
}

void stopWifiForEcoSchedule() {
  if (!ethernet.connected()) {
    if (mqtt.connected()) mqtt.disconnect();
    mqttNetwork.stop();
  }
  if (accessPointMode) {
    dns.stop();
    WiFi.softAPdisconnect(true);
    accessPointMode = false;
    accessPointStartedMs = 0;
  }
  WiFi.disconnect(false, false);
  if (!WiFi.mode(WIFI_OFF)) ++wifiModeErrors;
  wifiConnectedSinceMs = 0;
  lastWifiPowerEvaluateMs = 0;
  wifiScheduledOff = true;
  eventLog.add("INFO", "WIFI_ECO_OFF",
               "WLAN nach Energiespar-Zeitplan abgeschaltet");
}

void resumeWifiAfterEcoSchedule() {
  if (!WiFi.mode(WIFI_STA)) ++wifiModeErrors;
  wifiScheduledOff = false;
  wifiTried = 0;
  wifiCandidate = 0;
  wifiCandidateStartedMs = 0;
  lastWifiAttemptMs = 0;
  eventLog.add("INFO", "WIFI_ECO_ON",
               "WLAN nach Energiespar-Zeitplan wieder aktiviert");
  beginNextKnownWifi();
}

bool beginNextKnownWifi() {
  while (wifiTried < kWifiSlots) {
    const uint8_t slot = wifiCandidate;
    wifiCandidate = (wifiCandidate + 1) % kWifiSlots;
    ++wifiTried;
    if (!config.ssid[slot].length()) continue;
    // Association, DHCP and TLS setup are deliberately performed at the
    // performance clock. Eco mode resumes two minutes after the last attempt.
    requestCpuBoost("wifi_connect");
    disableWifiPowerSaveForConnection();
    WiFi.begin(config.ssid[slot].c_str(), config.password[slot].c_str());
    wifiCandidateStartedMs = millis();
    Serial.printf("Trying Wi-Fi slot %u: %s\n", slot + 1, config.ssid[slot].c_str());
    return true;
  }
  wifiCandidateStartedMs = 0;
  lastWifiAttemptMs = millis();
  return false;
}

#if IR_TRACKER_ENABLE_MDNS
void stopMdnsDiscovery() {
  if (!mdnsRunning) return;
  MinimalMdns::end();
  mdnsRunning = false;
  mdnsAdvertisedIp = "";
  mdnsAdvertisedTransport = "";
  mdnsAdvertisedModbus = false;
}

bool startMdnsDiscovery() {
  if (!networkConnected()) return false;
  const String activeIp = primaryNetworkIp();
  const IPAddress ip = ethernet.connected() ? ethernet.localIP() : WiFi.localIP();
  if (!MinimalMdns::begin(
          config.hostname.c_str(), deviceIdentity.instance,
          deviceIdentity.serial, DeviceIdentity::kModel,
          DeviceIdentity::kShellyApiModel, deviceIdentity.hostname,
          deviceIdentity.suffix, ip, config.modbusTcp)) {
    eventLog.add("WARN", "MDNS_FAILED", "mDNS konnte nicht gestartet werden");
    return false;
  }

  mdnsRunning = true;
  mdnsAdvertisedIp = activeIp;
  mdnsAdvertisedTransport = primaryTransportName();
  mdnsAdvertisedModbus = config.modbusTcp;
  eventLog.add("INFO", "MDNS_STARTED",
               String(MinimalMdns::effectiveHostname()) + ".local auf " +
                   mdnsAdvertisedTransport + " (" + activeIp + ")");
  return true;
}

void syncMdnsDiscovery() {
  static uint32_t lastCheckMs = 0;
  static uint32_t lastStartAttemptMs = 0;
  if (millis() - lastCheckMs < 1000U) return;
  lastCheckMs = millis();
  if (!networkConnected()) {
    stopMdnsDiscovery();
    return;
  }
  if (mdnsRunning) MinimalMdns::loop();
  const String activeIp = primaryNetworkIp();
  const String activeTransport = primaryTransportName();
  if (mdnsRunning && activeIp == mdnsAdvertisedIp &&
      activeTransport == mdnsAdvertisedTransport &&
      config.modbusTcp == mdnsAdvertisedModbus)
    return;
  const bool replacingActiveDiscovery = mdnsRunning;
  stopMdnsDiscovery();
  if (replacingActiveDiscovery || !lastStartAttemptMs ||
      millis() - lastStartAttemptMs >= 30000U) {
    lastStartAttemptMs = millis();
    if (startMdnsDiscovery()) lastStartAttemptMs = 0;
  }
}
#endif

void manageWifi() {
  static bool wasConnected = false;
  static bool wasEthernetConnected = false;
  static bool previousPrimaryEthernet = false;
  static bool wifiSuppressedForEthernet = false;
  const bool connected = WiFi.status() == WL_CONNECTED;
  const bool ethernetConnected = ethernet.connected();
  const bool anyNetworkConnected = connected || ethernetConnected;

  // Route changes and time synchronization also apply in LAN-only mode and
  // during scheduled WLAN shutdown. Do this before either early return.
  if (ethernetConnected != wasEthernetConnected) {
    if (ethernetConnected) {
      eventLog.add("INFO", "ETHERNET_CONNECTED",
                   "LAN verbunden: " + ethernet.localIP().toString());
      stopAccessPoint();
    } else {
      requestCpuBoost("lan_fallback");
      eventLog.add("WARN", "ETHERNET_LOST", "LAN-Verbindung verloren");
    }
    wasEthernetConnected = ethernetConnected;
  }
  if (ethernetConnected != previousPrimaryEthernet) {
    if (mqtt.connected()) mqtt.disconnect();
    mqttNetwork.stop();
    lastMqttAttemptMs = 0;
    previousPrimaryEthernet = ethernetConnected;
  }
  if (anyNetworkConnected && !ntpConfigured) {
    configTzTime(config.timezone.c_str(), "fritz.box", "pool.ntp.org",
                 "time.cloudflare.com");
    ntpConfigured = true;
  }

  // LAN remains the preferred data path. The user can explicitly keep WLAN
  // online in parallel; otherwise turn it off while LAN is healthy to avoid
  // unnecessary radio traffic and a second DHCP/client connection.
  if (ethernetConnected && !config.wifiParallelLan) {
    if (!wifiSuppressedForEthernet) {
      if (accessPointMode) stopAccessPoint();
      WiFi.disconnect(false, false);
      if (!WiFi.mode(WIFI_OFF)) ++wifiModeErrors;
      wifiConnectedSinceMs = 0;
      wifiCandidateStartedMs = 0;
      lastWifiPowerEvaluateMs = 0;
      wifiSuppressedForEthernet = true;
      eventLog.add("INFO", "WIFI_LAN_EXCLUSIVE",
                   "WLAN bei aktivem LAN nach Einstellung abgeschaltet");
    }
#if IR_TRACKER_ENABLE_MDNS
    syncMdnsDiscovery();
#endif
    wasConnected = false;
    return;
  }
  if (wifiSuppressedForEthernet) {
    if (!WiFi.mode(WIFI_STA)) ++wifiModeErrors;
    wifiScheduledOff = false;
    wifiTried = 0;
    wifiCandidate = 0;
    wifiCandidateStartedMs = 0;
    lastWifiAttemptMs = 0;
    wifiSuppressedForEthernet = false;
    eventLog.add("INFO", "WIFI_PARALLEL_ENABLED",
                 "WLAN-Verbindung wird zusätzlich zu LAN aufgebaut");
    beginNextKnownWifi();
  }

  const bool scheduleOff = wifiOffScheduleActive();
  if (scheduleOff) {
    if (!wifiScheduledOff) stopWifiForEcoSchedule();
#if IR_TRACKER_ENABLE_MDNS
    syncMdnsDiscovery();
#endif
    return;
  }
  if (wifiScheduledOff) {
    resumeWifiAfterEcoSchedule();
#if IR_TRACKER_ENABLE_MDNS
    syncMdnsDiscovery();
#endif
    return;
  }

  if (connected) {
    if (!wasConnected) {
      stopAccessPoint();
      wifiConnectedSinceMs = millis();
      lastWifiPowerEvaluateMs = millis();
      forceFullWifiPower();
      applyWifiPowerSave();
      accessPointAllowed = true;
      Serial.printf("Wi-Fi connected: %s, %s\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
      eventLog.add("INFO", "WIFI_CONNECTED",
                   WiFi.SSID() + " " + WiFi.localIP().toString());
    }
    wifiCandidateStartedMs = 0;
  } else {
    if (wasConnected) {
      forceFullWifiPower();
      disableWifiPowerSaveForConnection();
      wifiConnectedSinceMs = 0;
      lastWifiPowerEvaluateMs = 0;
      eventLog.add("WARN", "WIFI_LOST", "WLAN-Verbindung verloren");
      wifiTried = 0;
      wifiCandidate = 0;
      wifiCandidateStartedMs = 0;
    }
    if (!ethernetConnected) startAccessPoint();
    else stopAccessPoint();
    if (accessPointMode && accessPointStartedMs &&
        millis() - accessPointStartedMs >=
            static_cast<uint32_t>(config.setupApMinutes) * 60000UL) {
      eventLog.add("INFO", "SETUP_AP_TIMEOUT",
                   "Setup-Hotspot nach Zeitlimit abgeschaltet");
      accessPointAllowed = false;
      stopAccessPoint();
    }
    if (wifiCandidateStartedMs && millis() - wifiCandidateStartedMs >= kWifiPerNetworkMs) {
      beginNextKnownWifi();
    } else if (!wifiCandidateStartedMs &&
               (!lastWifiAttemptMs || millis() - lastWifiAttemptMs >= kWifiRetryMs)) {
      wifiTried = 0;
      beginNextKnownWifi();
    }
  }
  wasConnected = connected;
  wasEthernetConnected = ethernetConnected;
#if IR_TRACKER_ENABLE_MDNS
  syncMdnsDiscovery();
#endif
}
