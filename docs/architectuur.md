# Architectuurnotities (intern / WIP)

Clean-room C++ implementatie (MIT) zonder code uit `opendata-stuttgart/sensors-software`.

## Structuur

- `src/app/`: Niet-blokkerende `millis()`-state machine, watchdog, loopstatistieken (`samples`, `min_micro`, `max_micro`), ESP32 OTA health-check.
- `src/sensors/`: `temp_filter.*` (pure C++ validatie/statistieken) + `temp_service.*` (`OneWireNg` / `DSTherm`).
- `src/config/`: `config_schema.*` (validatie, secret-masking, `schema_version`) + `config_store.*` (atomisch LittleFS via `.tmp`/`.bak`).
- `src/security/`: Pure C++ SHA-256 & HMAC-SHA256 (FIPS 180-4 / RFC 4231).
- `src/telemetry/`: `payload_builder.*` (v1 JSON + `formatCompatSensorHeader`) + `telemetry_client.*` (Bearer + `X-API-Key`, optioneel HMAC, backoff).
- `src/network/`: WiFi STA/reconnect, AP captive portal (`DNSServer`), NTP-sync.
- `src/web/`: Synchrone `ESP8266WebServer` / `WebServer` (RAM-veiliger op ESP8266 naast BearSSL), `PROGMEM` HTML/CSS/JS, optionele Basic Auth, `Origin`-check, OTA-upload.
- `src/hal/`:
  - `esp8266/`: BearSSL (`2048/512` buffers, volledige cipher suites incl. ECDSA/GCM), MFLN-status, optionele LittleFS `CertStore`, multi-root `X509List`, pull-OTA met SHA-256.
  - `esp32/`: mbedTLS, dual-slot OTA (`ota_0`/`ota_1`), uitgestelde rollback-bevestiging via `verifyRollbackLater()`.

## Beveiligingsnotities

- Geen hardcoded domeinen, paden of API-keys in firmwarecode.
- TLS faalt gesloten zonder NTP-tijd of geladen Root CA's (`certs/update_certs.py` haalt Let's Encrypt `ISRG Root X1`, `X2`, `YR`, `YE` op).
- ESP8266 heeft geen hardware flash-encryptie en geen dual-slot OTA-rollback.
- Latere optie (buiten MVP): admin-wachtwoord op afstand roteren via geverifieerde API-response op een HTTPS-endpoint.
