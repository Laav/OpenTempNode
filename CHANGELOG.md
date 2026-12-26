# Changelog

Alle relevante wijzigingen aan **OpenTempNode** worden hier gedocumenteerd.

## `OTN-1.2.2` (stable)

Gebaseerd op de hardwaretestreeks `OTN-1.2.2-beta.1` t/m `OTN-1.2.2-beta.7`. Alle uitgebreide debuglogging (`OTN_DEBUG_LOG=1`) is in deze stabiele release **uitgeschakeld**; alle stabiliteits- en geheugenverbeteringen blijven volledig actief.

### Opgelost & verbeterd (ESP8266 / HTTPS / OTA)
- **LittleFS BearSSL `CertStore` vanuit `PROGMEM`:** voorkomt dat alle Root CA's tegelijk in RAM staan, wat het vrije en aaneengesloten geheugen (`max_alloc`) tijdens HTTPS-POST en pull-OTA sterk verbetert.
- **ESP8266 op 160 MHz (`board_build.f_cpu = 160000000L`):** snellere TLS 1.2 / ECDSA-verificatie zonder verlies van strikte certificaatvalidatie.
- **RTC crash-breadcrumb verplaatst naar offset `64`:** voorkomt dat het wegschrijven van statusdata bij herstart het wachtende `eboot_command` in RTC-geheugen (`0..31`) overschrijft (lost het stil mislukken van OTA-updates op).
- **Grote vermindering van `cont`-stackgebruik (4 KB op ESP8266):** heap-allocatie voor HTTP/TLS-objecten en payload-buffers (`CompatMeasurement`, `HttpRequest`, `HttpResponse`, `HmacScratch`, `WiFiClientSecure`, `HTTPClient`, `JsonDocument` in webhandlers), roterend `w[16]`-schema in `Sha256::transform`, en asynchrone uitvoering van **Test API-verzending** vanuit `loop()`. Lost de `Stack smashing detected`- en `Panic __yield`-crashes op die in `beta.6` optraden.
- **Bounded `TlsWdtGuard` rond BearSSL-handshakes:** voorkomt onterechte software-watchdogs tijdens langdurige TLS-operaties.
- **OTA-jitter & DS18B20-diagnostiek:** betrouwbaardere timing voor updatecontrole en DS18B20-uitlezing met automatische pin-herkenning en standaard OTA manifest-URL (`https://laav.github.io/OpenTempNode/ota`).

### Webinterface
- **Asynchrone Test API-verzending** (`POST /api/test-send` -> `202` + `GET /api/test-send/status`).
- **Zwevende toast-melding** bij opslaan van instellingen en automatische herlading met behoud van het actieve tabblad.
- **Onderhoud:** toont exact de benodigde `.bin`-bestandsnaam voor het bordje met directe links naar GitHub Releases en de laatste stable/beta `.bin`.
- **Debug-UI alleen op beta:** in `OTN-1.2.2` stable worden `• DEBUG`, de uitgebreide beta-logmelding, `OTN:RESETINFO`, `TX rc=...` en `/diag_prev.log` snapshots uitgeschakeld.

### Teststatus & openstaande aandachtspunten
- Alle unit tests (`pio test -e native`) en alle 4 PlatformIO-targets (`esp8266_nodemcu`, `esp8266_1m`, `esp32dev`, `esp32s3`) worden gebouwd via GitHub Actions CI (`ubuntu-latest`).
- **Praktijktest:** op `OTN-1.2.2-beta.7` (ESP8266 NodeMCU, DS18B20 GPIO13, HTTPS ECDSA P-384, 60 s interval) zijn **13 opeenvolgende HTTPS-verzendingen (ca. 13 min) + 1 OTA-check** zonder reset of crash afgerond (`HTTP 200`, vlakke heap rond `29,5 KB`). Deze stable release wordt nu ingezet voor een **meerurige duurtest** (inclusief de resterende doelstelling van 100 opeenvolgende verzendingen).
- **Bekend gedrag:** `nextSendMs_` wordt pas ná sensoruitlezing + synchrone TX opnieuw gezet, waardoor een interval van 60 s over HTTPS op ESP8266 in de praktijk elke ~67–71 s vuurt.

## `OTN-1.2.1` (stable)
- Strenge scheiding tussen webinvoer-validatie en veilige flash-sanering van GPIO-pinnen (incl. ESP8266 `GPIO16` en ESP32 `GPIO2`).
- Willekeurig WPA2-wachtwoord voor het setup-AP via hardware-TRNG, op te halen over USB (`OTN?AP` → `OTN:AP {...}`).
- Verplicht beheerwachtwoord afgedwongen in de API (`HTTP 428` op beheerroutes totdat ingesteld via `POST /api/setup`).
- Consistente `bearer` vs. `hmac_only` HMAC-modus en MySQL 8-compatibele `ALTER TABLE` in `backend_example/migration.sql`.

## `OTN-1.2.0` (stable)
- SHA-256-verificatie met vastgehouden laatste byte op ESP8266 pull-OTA.
- Unieke ESP32 chip-ID (`ESP.getEfuseMac() >> 16`) en `ScopedWdtPause`.
- GPIO-pin whitelist per hardwaretype, `esp8266_1m` zonder OTA, release-workflow met tag/versie-controle.
