# Architectuurnotities

Clean-room C++ implementatie (MIT) zonder code uit `opendata-stuttgart/sensors-software`.

## Structuur (bijgewerkt t/m `OTN-1.2.0`)

- `src/app/`: Niet-blokkerende `millis()`-state machine, watchdog, loopstatistieken (`samples`, `min_micro`, `max_micro`), epoch-gebaseerde updatecontrole (`1–93` dagen met chip-id jitter, 6 uur retry bij fout, nooit automatisch installeren) en ESP32 OTA health-check (bevestigt `VALID` na 60 s uptime met gezonde opslag + WiFi indien geconfigureerd; rolt niet terug op een losse sensor of API-storing).
- `src/ota/`: `semver.*` (pure C++ SemVer 2.0.0 comparator + manifest-URL resolver voor `stable.json` / `beta.json`).
- `src/sensors/`:
  - `temp_filter.*`: Pure C++ validatie & min/max-statistieken voor DS18B20, DHT22 en BMP280.
  - `bmp280_driver.*`: Compacte zero-dependency Bosch I2C-driver (auto `0x76`/`0x77`, herkent ook `BME280` `0x60`).
  - `temp_service.*`: Geïntegreerde uitlezing via `OneWireNg` / `DSTherm` (DS18B20), `DHTesp` (DHT22) en `Bmp280Driver` (BMP280).
- `src/config/`: `config_schema.*` (GPIO-pin whitelist per hardwaretype, `SDA != SCL`, validatie incl. `1–93` dagen, `sensor_type`, `ota_channel`, `ota_report_header`, `auth_mode`, `hmac_secret`, secret-masking, `wifi_ssid`-wissel wist oud wachtwoord, `schema_version`) + `config_store.*` (atomisch LittleFS via `.tmp`/`.bak`).
- `src/security/`: Pure C++ SHA-256 & HMAC-SHA256 (FIPS 180-4 / RFC 4231), `buildHmacSigningInput()` (`timestamp.device_id.body`), `deriveApPassword()` (uniek 10-teken WPA2 setup-wachtwoord per apparaat) + constant-time vergelijking.
- `src/telemetry/`: `payload_builder.*` (Sensor.Community v1 JSON voor DS18B20, DHT22 en BMP280 + `formatCompatSensorHeader`) + `telemetry_client.*` (`bearer` en `hmac_only`-modus, apart `hmac_secret`, optionele `X-Update-Available` header, exponentiële backoff; testverzendingen tellen niet mee voor de herstartteller).
- `src/network/`: WiFi STA/reconnect (reset state bij connect/disconnect, herverbindt alleen bij gewijzigde SSID/wachtwoord/hostname, herlaadt NTP direct bij wijziging), **WPA2-beveiligd AP captive portal** (`DNSServer`) met uniek wachtwoord op seriële console.
- `src/web/`: Synchrone `ESP8266WebServer` / `WebServer` (RAM-veiliger op ESP8266 naast BearSSL), `PROGMEM` HTML/CSS/JS (6 tabbladen incl. *Hulp* met offline SVG-aansluitschema's en *Over OpenTempNode*), optionele Basic Auth (verplicht vóór handmatige `.bin` upload buiten AP-modus), gescheiden auth-/Origin-checks, uitgestelde config-apply ná HTTP 200, stille auth-check in upload-chunk-handler, één-klik pull-OTA (`/api/ota/install`) en wachtwoord-wisknoppen.
- `src/hal/`:
  - `esp8266/`: BearSSL (`probeMaxFragmentLength` op `2048 B` met `4096 B` fallback indien heap het toelaat, volledige cipher suites incl. ECDSA/GCM), MFLN-status, optionele LittleFS `CertStore`, multi-root `X509List`, GET-limiet `4096 B` met foutmelding (geen stille afkapping), pull-OTA met verplichte HTTPS + SHA-256 waarbij de laatste byte wordt vastgehouden tot de hash klopt. `esp8266_1m` heeft OTA uitgeschakeld (`OTN_DISABLE_OTA=1`) omdat twee images niet op 1 MB flash passen.
  - `esp32/`: mbedTLS (pinned op `espressif32@9.0.0`), `ScopedWdtPause` rond blokkerende netwerkaanroepen, `WiFiClient`/`WiFiClientSecure` gedeclareerd vóór `HTTPClient` (veilige destructor-volgorde), unieke chip-ID uit `ESP.getEfuseMac() >> 16` (bestaand opgeslagen `device_id` blijft behouden), dual-slot OTA (`ota_0`/`ota_1`), uitgestelde rollback-bevestiging via `verifyRollbackLater()` + `esp_ota_mark_app_valid_cancel_rollback()`.

## Beveiligings- & CA-notities

- Geen hardcoded domeinen, API-paden of API-keys in firmwarecode.
- **Root CA-bundel (7 anchors):** TLS faalt gesloten zonder NTP-tijd of geladen Root CA's. `certs/update_certs.py` haalt **7 Root CA's** op: Let's Encrypt Generation X & Y (`ISRG Root X1`, `X2`, `YR`, `YE`), `DigiCert Global Root G2`, en Sectigo's `USERTrust RSA` + `R46` (deze laatste twee met gepinde SHA-256 fingerprint-verificatie).
- **Andere CA gebruiken (bijv. Google Trust Services of eigen interne CA):** Eigen API's achter een CA buiten deze 7 bundels worden geweigerd om TLS-validatie strikt te houden. Voeg de ontbrekende Root CA toe aan `certs/update_certs.py` en bouw opnieuw, **of** plaats op ESP8266 een LittleFS BearSSL `CertStore` (`/certs.idx` + `/certs.ar`) — de firmware laadt die automatisch bij voorrang boven de ingebouwde bundel.
- **ESP32 chip-ID migratie (`OTN-1.2.0`):** Oudere versies lazen alleen de onderste 32 bits van `ESP.getEfuseMac()` (3 OUI-bytes + 1 toestelbyte). Vanaf `OTN-1.2.0` wordt `mac >> 16` gebruikt zodat alle 3 unieke NIC-bytes meedoen. Een al in `config.json` opgeslagen `device_id` blijft bij updaten ongewijzigd.
- **1 MB flash (`esp8266_1m`):** De firmware (~583 KB) past niet tweemaal binnen `eagle.flash.1m256.ld`; daarom is OTA (pull én upload) uitgeschakeld. Updaten gaat via USB.
- Pull-OTA downloadt op ESP32/ESP32-S3 het losse app-image (`opentempnode-esp32dev.bin` / `opentempnode-esp32s3.bin`), niet `-merged.bin`.
- ESP8266 heeft geen hardware flash-encryptie en geen dual-slot OTA-rollback.
- Latere optie (buiten `OTN-1.2.0`): admin-wachtwoord op afstand roteren via geverifieerde HTTPS-API response.
