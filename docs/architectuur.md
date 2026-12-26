# Architectuurnotities

Clean-room C++ implementatie (MIT) zonder code uit `opendata-stuttgart/sensors-software`.

## Structuur (bijgewerkt t/m `OTN-1.2.1`)

- `src/app/`: Niet-blokkerende `millis()`-state machine, watchdog, `serial_cmd.*` (`OTN?AP` → `OTN:AP {...}` alleen over USB-serieel; op `esp32s3` op zowel `Serial` (native USB) als `Serial0` (UART) met eigen regelbuffers), loopstatistieken (`samples`, `min_micro`, `max_micro`), epoch-gebaseerde updatecontrole (`1–93` dagen met chip-id jitter, 6 uur retry bij fout, nooit automatisch installeren) en ESP32 OTA health-check.
- `src/ota/`: `semver.*` (pure C++ SemVer 2.0.0 comparator + manifest-URL resolver voor `stable.json` / `beta.json`).
- `src/sensors/`:
  - `temp_filter.*`: Pure C++ validatie & min/max-statistieken voor DS18B20, DHT22 en BMP280.
  - `bmp280_driver.*`: Compacte zero-dependency Bosch I2C-driver (auto `0x76`/`0x77`, herkent ook `BME280` `0x60`).
  - `temp_service.*`: Geïntegreerde uitlezing via `OneWireNg` / `DSTherm` (DS18B20), `DHTesp` (DHT22) en `Bmp280Driver` (BMP280).
- `src/config/`: `config_schema.*` (GPIO-pin whitelist per hardwaretype incl. ESP8266 `GPIO16` & ESP32 `GPIO2` alleen voor 1-Wire/DHT, `SDA != SCL`, strenge validatie alleen voor webinvoer en veilige sanering bij flash-load, `ap_password` flash-only) + `config_store.*` (atomisch LittleFS via `.tmp`/`.bak`).
- `src/security/`: Pure C++ SHA-256 & HMAC-SHA256 (FIPS 180-4 / RFC 4231), `buildHmacSigningInputForMode()` (`bearer`: `ts.body`; `hmac_only`: `ts.device_id.body`), `formatRandomApPassword()` (10-teken wachtwoord uit hardware-TRNG) + constant-time vergelijking.
- `src/telemetry/`: `payload_builder.*` (Sensor.Community v1 JSON voor DS18B20, DHT22 en BMP280 + `formatCompatSensorHeader`) + `telemetry_client.*` (`bearer` en `hmac_only`-modus; `hmac_only` vereist apart `hmac_secret`).
- `src/network/`: WiFi STA/reconnect (reset state bij connect/disconnect, herverbindt alleen bij gewijzigde SSID/wachtwoord/hostname, herlaadt NTP direct bij wijziging), **WPA2-beveiligd AP captive portal** (`DNSServer`) met willekeurig flash-only wachtwoord uit hardware-TRNG.
- `src/web/`: Synchrone `ESP8266WebServer` / `WebServer`, `PROGMEM` HTML/CSS/JS (6 tabbladen incl. *Hulp* + startscherm *Eerste keer instellen*), verplicht beheerwachtwoord afgedwongen in de API (`HTTP 428` op alle beheerroutes zolang `admin_password` leeg is; eenmalig in te stellen via `POST /api/setup` en niet meer te wissen via `POST /api/config`).
- `src/hal/`:
  - `esp8266/`: BearSSL (MFLN-resultaat per host 24u gecached + `4096 B` fallback indien heap ≥ 18 KB, ook in `performPullOta`), `os_get_random()` hardware-RNG, volledige cipher suites incl. ECDSA/GCM, optionele LittleFS `CertStore`, multi-root `X509List`, GET-limiet `4096 B`, pull-OTA met verplichte HTTPS + SHA-256 waarbij de laatste byte wordt vastgehouden. `esp8266_1m` heeft OTA uitgeschakeld (`OTN_DISABLE_OTA=1`).
  - `esp32/`: mbedTLS (pinned op `espressif32@9.0.0`), `esp_fill_random()` hardware-TRNG na RF-activatie, `esp_read_mac()` fallback in `getMacString()`, `ScopedWdtPause`, `WiFiClient`/`WiFiClientSecure` vóór `HTTPClient`, unieke chip-ID uit `ESP.getEfuseMac() >> 16`, dual-slot OTA (`ota_0`/`ota_1`), uitgestelde rollback-bevestiging.

## Beveiligings- & CA-notities

- Geen hardcoded domeinen, API-paden of API-keys in firmwarecode.
- **Root CA-bundel (7 anchors):** TLS faalt gesloten zonder NTP-tijd of geladen Root CA's. `certs/update_certs.py` haalt **7 Root CA's** op: Let's Encrypt Generation X & Y (`ISRG Root X1`, `X2`, `YR`, `YE`), `DigiCert Global Root G2`, en Sectigo's `USERTrust RSA` + `R46` (deze laatste twee met gepinde SHA-256 fingerprint-verificatie).
- **Standaard OTA manifest-URL:** `https://laav.github.io/OpenTempNode/ota` staat voortaan standaard ingevuld voor zowel `stable` als `beta` (ook bij upgrades vanaf oudere configs met een leeg veld). Gebruikers kunnen die URL desgewenst aanpassen of de updatecontrole uitschakelen via het vinkje.
- **Vaste regel voor beta-releases (`OTN_DEBUG_LOG`):** Iedere prerelease (`-alpha`/`-beta`/`-rc`) **moet** `-D OTN_DEBUG_LOG=1` inschakelen in `platformio.ini` (40×120 logbuffer en uitgebreide sensor-/HTTP-/OTA-/heap-logging op de pagina *Systeem*, zonder ooit wachtwoorden of sleutels te loggen). Stable releases houden `OTN_DEBUG_LOG` uit. `.github/workflows/release.yml` dwingt dit automatisch af.
- **Andere CA gebruiken (bijv. Google Trust Services of eigen interne CA):** Eigen API's achter een CA buiten deze 7 bundels worden geweigerd om TLS-validatie strikt te houden. Voeg de ontbrekende Root CA toe aan `certs/update_certs.py` en bouw opnieuw, **of** plaats op ESP8266 een LittleFS BearSSL `CertStore` (`/certs.idx` + `/certs.ar`) — de firmware laadt die automatisch bij voorrang boven de ingebouwde bundel.
- **ESP32 chip-ID migratie (`OTN-1.2.0`):** Oudere versies lazen alleen de onderste 32 bits van `ESP.getEfuseMac()` (3 OUI-bytes + 1 toestelbyte). Vanaf `OTN-1.2.0` wordt `mac >> 16` gebruikt zodat alle 3 unieke NIC-bytes meedoen. Een al in `config.json` opgeslagen `device_id` blijft bij updaten ongewijzigd.
- **1 MB flash (`esp8266_1m`):** De firmware (~583 KB) past niet tweemaal binnen `eagle.flash.1m256.ld`; daarom is OTA (pull én upload) uitgeschakeld. Updaten gaat via USB.
- Pull-OTA downloadt op ESP32/ESP32-S3 het losse app-image (`opentempnode-esp32dev.bin` / `opentempnode-esp32s3.bin`), niet `-merged.bin`.
- ESP8266 heeft geen hardware flash-encryptie en geen dual-slot OTA-rollback.
- Latere optie (buiten `OTN-1.2.0`): admin-wachtwoord op afstand roteren via geverifieerde HTTPS-API response.
