## 2.1.2-beta.29

### Vor dem Update lesen
- **Passwort:** Wurde nie ein eigenes Admin-Passwort gespeichert, gilt nach dem Update `Passwort` (bisher `IRTracker-XXXX`). Bitte danach ein eigenes Passwort setzen. Ein gespeichertes Passwort bleibt unverändert.
- **Zugriff:** Das Update stellt die API einmalig auf "Anmeldung erforderlich" und schaltet Speicher-Kompatibilitätsmodus und Modbus TCP ab. Integrationen, die ohne Anmeldung lesen, müssen angepasst oder die Einstellung bewusst zurückgesetzt werden.

### Historie
- Eine beschädigte Verlaufsdatei schaltet nicht mehr die gesamte Aufzeichnung ab. Sie wird als `<name>.bad` beiseitegelegt (nichts wird gelöscht) und eine neue Datei begonnen.
- Der Status nennt die Ursache im Feld `history_error`.
- Die Konvertierung in das kompakte Format startet nur noch, wenn genug freier Platz für alle Stufen vorhanden ist.

### Zähler und Diagnose
- Automatische Zählersuche mit zusätzlichen Baudraten und invertiertem Empfang, optional GPIO9, mit erneuten Versuchen.
- Zeitlich begrenzte Rohdatenaufzeichnung, RX-Pegelmessung und TX-Testmuster.
- Überarbeitete Diagnoseseite mit Statusübersicht und Protokoll.

### Netzwerk und Oberfläche
- LAN hat Vorrang; WLAN lässt sich parallel aktiv halten.
- Backup und Wiederherstellung sind in die Einstellungen umgezogen.
- Schnellerer Firmware-Upload über LAN.

### Test-Stand
- Auf einem ESP32-C3-Tracker per WLAN-Update installiert: Historie wieder aktiv, neue Werte werden gespeichert.
- 11 der 88 automatischen Tests schlagen noch fehl (überwiegend veraltete Erwartungen an den Quelltext sowie zwei Laufzeittests). Deshalb Vorabversion.

Für WLAN-Updates ausschließlich die Datei `.irup` verwenden. Die `.bin`-Dateien sind für den USB-Installer.
