# Architectuurnotities

Clean-room C++ implementatie (MIT) zonder code uit `opendata-stuttgart/sensors-software`.

## Structuur (bijgewerkt t/m `OTN-1.1.5`)

- `src/app/`: Niet-blokkerende `millis()`-state machine, watchdog, loopstatistieken (`samples`, `min_micro`, `max_micro`), epoch-gebaseerde updatecontrole (`1–93` dagen met chip-id jitter, nooit automatisch installeren) en ESP32 OTA health-check.
- `src/ota/`: `semver.*` (pure C++ SemVer 2.0.0 comparator + manifest-URL resolver voor `stable.json` / `beta.json`).
- `src/sensors/`:
  - `temp_filter.*`: Pure C++ validatie & min/max-statistieken voor DS18B20, DHT22 en BMP280.
  - `bmp280_driver.*`: Compacte zero-dependency Bosch I2C-driver (auto `0x76`/`0x77`, herkent ook `BME280` `0x60`).
  - `temp_service.*`: Geïntegreerde uitlezing via `OneWireNg` / `DSTherm` (DS18B20), `DHTesp` (DHT22) en `Bmp280Driver` (BMP280).
- `src/config/`: `config_schema.*` (validatie incl. `1–93` dagen, `sensor_type`, `ota_channel`, `ota_report_header`, secret-masking, `schema_version`) + `config_store.*` (atomisch LittleFS via `.tmp`/`.bak`).
- `src/security/`: Pure C++ SHA-256 & HMAC-SHA256 (FIPS 180-4 / RFC 4231) + constant-time vergelijking.
- `src/telemetry/`: `payload_builder.*` (Sensor.Community v1 JSON voor DS18B20, DHT22 en BMP280 + `formatCompatSensorHeader`) + `telemetry_client.*` (`Authorization: Bearer`, `X-API-Key`, optioneel HMAC en optionele `X-Update-Available` header, exponentiële backoff).
- `src/network/`: WiFi STA/reconnect, AP captive portal (`DNSServer`), NTP-sync.
- `src/web/`: Synchrone `ESP8266WebServer` / `WebServer` (RAM-veiliger op ESP8266 naast BearSSL), `PROGMEM` HTML/CSS/JS (6 tabbladen incl. *Hulp* met offline SVG-aansluitschema's en *Over OpenTempNode*), optionele Basic Auth, `Origin`-check, één-klik pull-OTA (`/api/ota/install`) en handmatige `.bin` upload.
- `src/hal/`:
  - `esp8266/`: BearSSL (`2048/512` buffers, volledige cipher suites incl. ECDSA/GCM), MFLN-status, optionele LittleFS `CertStore`, multi-root `X509List`, pull-OTA met verplichte HTTPS + SHA-256.
  - `esp32/`: mbedTLS, dual-slot OTA (`ota_0`/`ota_1`), uitgestelde rollback-bevestiging via `verifyRollbackLater()` + `esp_ota_mark_app_valid_cancel_rollback()`.

## Beveiligingsnotities

- Geen hardcoded domeinen, API-paden of API-keys in firmwarecode.
- TLS faalt gesloten zonder NTP-tijd of geladen Root CA's. `certs/update_certs.py` haalt **7 Root CA's** op: Let's Encrypt Generation X & Y (`ISRG Root X1`, `X2`, `YR`, `YE`), `DigiCert Global Root G2`, en Sectigo's `USERTrust RSA` + `R46` (deze laatste twee met gepinde SHA-256 fingerprint-verificatie).
- Pull-OTA downloadt op ESP32/ESP32-S3 het losse app-image (`opentempnode-esp32dev.bin` / `opentempnode-esp32s3.bin`), niet `-merged.bin`.
- ESP8266 heeft geen hardware flash-encryptie en geen dual-slot OTA-rollback.
- Latere optie (buiten `OTN-1.1.5`): admin-wachtwoord op afstand roteren via geverifieerde HTTPS-API response.
