Release-Kandidat für 2.1.2. / Release candidate for 2.1.2.

## Deutsch

### Vor dem Update lesen
- **Passwort:** Wurde nie ein eigenes Admin-Passwort gespeichert, gilt nach dem Update `Passwort` (bisher `IRTracker-XXXX`). Bitte danach ein eigenes setzen. Ein gespeichertes Passwort bleibt unverändert.
- **Zugriff:** Das Update stellt die API einmalig auf "Anmeldung erforderlich" und schaltet Speicher-Kompatibilitätsmodus und Modbus TCP ab.
- **2.1.2-beta.29 nicht verwenden:** Dort konnte eine neu angelegte Verlaufsdatei nach dem nächsten Start wieder als beschädigt gelten.

### Änderungen
- Eine beschädigte Verlaufsdatei schaltet nicht mehr die gesamte Aufzeichnung ab; sie wird als `<name>.bad` aufbewahrt. Der Status nennt die Ursache in `history_error`.
- Neu angelegte Verlaufsdateien (auch nach "Historie löschen") bleiben nach einem Neustart lesbar.
- Automatische Zählersuche mit mehr Baudraten und invertiertem Empfang, optional GPIO9.
- Rohdatenaufzeichnung, RX-Pegelmessung, TX-Testmuster und überarbeitete Diagnoseseite.
- Zwei-Tracker-Test fragt nach dem Passwort des anderen Trackers.
- LAN hat Vorrang, WLAN optional parallel. Backup jetzt in den Einstellungen.
- Die Update-Prüfung ordnet Versionen als Beta < Release-Kandidat < Final.

### Test-Stand
- Auf einem ESP32-C3-Tracker per WLAN-Update installiert: Historie wird aufgezeichnet.
- 79 von 90 automatischen Tests laufen durch. 11 schlagen fehl, überwiegend wegen veralteter Erwartungen an Quelltext und Testattrappen. Bekannt: Enthält eine Stufe widersprüchliche Zeitstempel, wird die Kompakt-Konvertierung aller Stufen zurückgestellt (Daten bleiben unverändert).
- Zwei-Tracker-Test nicht mit zwei Geräten geprüft.

## English

### Read before updating
- **Password:** If no custom admin password was ever saved, it is `Passwort` after the update (previously `IRTracker-XXXX`). Please set your own. A saved password is unchanged.
- **Access:** The update switches the API to "login required" once and disables storage compatibility mode and Modbus TCP.
- **Do not use 2.1.2-beta.29:** a recreated history file could be rejected as damaged at the next start.

### Changes
- One damaged history file no longer stops all recording; it is kept as `<name>.bad`. The status reports the cause in `history_error`.
- Recreated history files (also after "clear history") stay readable after a restart.
- Automatic meter search with more baud rates and inverted input, optional GPIO9.
- Raw capture, RX level measurement, TX test pattern and a reworked diagnostics page.
- The two-tracker test asks for the other tracker's password.
- LAN has priority, WLAN optionally in parallel. Backup moved to the settings page.
- The update check orders versions as beta < release candidate < final.

### Test status
- Installed over WLAN on one ESP32-C3 tracker: history is being recorded.
- 79 of 90 automated tests pass. 11 fail, mostly outdated expectations about the source and test fakes. Known: conflicting timestamps in one tier postpone the compact conversion of all tiers (data stays unchanged).
- The two-tracker test was not verified with two devices.

**Updates:** Für WLAN nur die `.irup`-Datei verwenden, die `.bin`-Dateien sind für den USB-Installer. / Use only the `.irup` file over WLAN; the `.bin` files are for the USB installer.

**Full Changelog**: https://github.com/Michaelrossm/ir-tracker-offline/compare/v2.1.1...v2.1.2-rc.1
