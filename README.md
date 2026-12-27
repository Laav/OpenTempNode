# OpenTempNode

**OpenTempNode** (huidige stabiele release: **`OTN-1.5.0`**) is een compacte, modulaire C++/PlatformIO-firmware voor **DS18B20**, **DHT22/AM2302** en **BMP280** sensoren op **ESP8266**, **ESP32** en **ESP32-S3**.

## Belangrijkste eigenschappen

- **Eén gedeelde codebase** voor `esp8266_nodemcu` (4 MB), `esp8266_1m` *(zonder OTA vanwege 1 MB flash)*, `esp32dev` en `esp32s3` (pinned op `espressif8266@4.2.1` en `espressif32@9.0.0`).
- **DS18B20, DHT22/AM2302 & BMP280 ondersteuning:**
  - `DS18B20` via `OneWireNg` + `DSTherm` (12-bit, `X-PIN: 13`, filtering `-127°C` & `85°C`).
  - `DHT22` via `DHTesp` (`X-PIN: 7`, temperatuur + luchtvochtigheid).
  - `BMP280` via compacte zero-dependency I2C-driver (`X-PIN: 3`, auto-detect `0x76`/`0x77`, temperatuur + luchtdruk).
  - **Sensorcalibratie:** instelbare correcties in stappen van `0,1` (`temp_offset_c`, `hum_offset_pct`, `pres_offset_hpa`), alleen toegepast op geldige metingen vóór verzending.
  - **GPIO-pin whitelist** per hardwaretype (blokkeert flash-/UART-/USB-/input-only pinnen en `SDA == SCL`).
- **Configureerbare REST-API (HTTP & HTTPS) & slimme foutafhandeling:**
  - Géén hardcoded domeinnamen, serveradressen of API-sleutels.
  - **Sensor Portal & v1 JSON-compatibiliteit:** neutrale header **`X-Sensor: sensor-<ID>`** (max. 64 tekens, `[a-zA-Z0-9_-]`), **`chip_id`** op top-level (legacy `esp8266id`-alias behouden), **`software_version`** (`OTN-x.y.z`), **`local_ip`**, **`wifi_ssid`**, overflow-safe **`uptime_s`**, plus `X-MAC-ID` en `X-PIN`.
  - Classificeert `200`/`201`/`204`, `400`/`401`/`403`/`404`/`422`, `408`, `429`, `500`/`502`/`503` plus DNS-, connect- en TLS-fouten.
  - Gecontroleerde backoff (`5 s → 15 s → 30 s → 60 s → 300 s` + jitter) voor tijdelijke fouten; geen retry-hammering op permanente fouten (`400`/`401`/`403`/`404`).
- **Strikte TLS-validatie:** BearSSL (ESP8266 op **160 MHz**, met LittleFS `CertStore` vanuit `PROGMEM`, MFLN-cache/probe, heap-besparende `cont`-stack architectuur en 4096 B fallback) / mbedTLS (ESP32) met **7 ingebouwde Root CA's**: Let's Encrypt Generation X & Y (`ISRG Root X1`, `X2`, `YR`, `YE`), `DigiCert Global Root G2` en Sectigo `USERTrust RSA` + `R46` (gepinde SHA-256 verificatie), zonder fallback naar `setInsecure()`. *Standaard NTP-server: `ntppool.time.nl`.*
- **Slimmere verbindingsbewaking (zonder extra polling):** bewaakt WiFi (inclusief teller voor verbindingsverliezen en laatste connect/disconnect-tijden), IP-configuratie, NTP-status (`not_synced` / `synced` / `failed`), API-bereikbaarheid en TLS-status op basis van reguliere verzoeken.
- **Authenticatie & beveiliging:**
  - **WPA2-beveiligd noodnetwerk (hotspot)** met willekeurig wachtwoord via hardware-RNG (alleen via USB uit te lezen; op ESP32-S3 via zowel native USB als UART).
  - **Verplicht beheerwachtwoord** via een eenvoudig startscherm bij eerste installatie (afgedwongen in de API zelf).
  - Optionele `API-key` (`Authorization: Bearer` én `X-API-Key`, HMAC over `ts.body`), apart **`hmac_secret`** en **`hmac_only`-modus** (handtekening over `ts.device_id.body`).
- **Configuratie back-up (export & import):** JSON-export (`config_version: 1`) **zonder** wachtwoorden, API-keys of secrets; streng gevalideerde import die toekomstige incompatibele versies weigert en bestaande beveiligingsgegevens altijd behoudt (atomisch via `.tmp`/`.bak`).
- **Moderne, offline-first webinterface** met 6 responsive tabbladen (licht/donker op basis van browserinstelling + schakelaar in de header):
  - **Status** (hero-temperatuur, optionele calibratie-subregel, stale-indicator, compacte status-pills en *Verbindingsbewaking*), **Netwerk** (RSSI in dBm + `%`, verbindingshistorie, WiFi-scan, ESP32 TX-power), **Sensor & API** (calibratie met live preview), **Systeem**, **Onderhoud** (overzichtelijke updatekaart, export/import, `.bin`-waarschuwing bij verkeerd bord) en **Hulp** (bordkeuze-dropdown voor ESP8266/ESP32/ESP32-S3 met dynamische SVG-schema's).
- **Veilige updatecontrole (`Stable` / `Beta`):**
  - Zoekt standaard iedere **21 dagen** (instelbaar `1–93` dagen, of uit via vinkje; retry na **6 uur** bij fout) via SemVer-vergelijking.
  - **Alleen melden, nooit automatisch installeren**; één-klik **OK – installeer** (HTTPS + SHA-256 verificatie vóór activering).
  - Optionele header `X-Update-Available` naar de eigen API (standaard **uit**).
- **Online browser-flasher:** **[https://laav.github.io/OpenTempNode/](https://laav.github.io/OpenTempNode/)** (GitHub Pages + `esp-web-tools@10.5.2`, haalt na flashen automatisch het unieke WiFi-wachtwoord via USB op met losse knop **Toon WiFi-wachtwoord**, getest op Microsoft Edge).
- **Automatische builds, releases, release-notes & unit tests** via GitHub Actions (tag/versie-controle + `CHANGELOG.md`-extractie).

## Aanbevolen hardware (2026/2027)

Voor **nieuwe sensoren** raden we de **ESP32-S3**-reeks aan (ESP8266 is door Espressif aangemerkt als *NRND* en heeft geen hardware OTA-rollback of flash-encryptie):

| Bord | Rol | Richtprijs (NL/EU) | Pluspunten voor OpenTempNode |
| :--- | :--- | :--- | :--- |
| **ESP32-S3-DevKitC-1** *(N8R2 / N16R8, USB-C)* | **Voorkeur / aankooptip** | €9 – €12 | Zeer goed verkrijgbaar, langdurige ondersteuning, native USB-C, hardware OTA-rollback (`ota_0`/`ota_1`), mbedTLS, flash-encryptie/Secure Boot, ruim geheugen. Target: `esp32s3`. |
| **LOLIN / Wemos S3 Mini** *(USB-C, 4 MB / 2 MB PSRAM)* | **Compact alternatief** | €6,50 – €8,50 | Klein D1-mini-formaat met dezelfde ESP32-S3-voordelen. Controleer wel de gekozen GPIO-pinnen in **Sensor & API**. |
| **ESP32-WROOM-32 DevKit** *(USB-C)* | **Budget alternatief** | €4 – €8 | Actief geproduceerd, dual-slot OTA-rollback. Target: `esp32dev`. |
| **ESP8266 NodeMCU v2/v3 / D1 mini** *(4 MB)* | **Alleen bestaand** | €2 – €5 | Blijft volledig ondersteund (`esp8266_nodemcu`), maar liever niet meer nieuw aanschaffen. |

## Snel overzicht van de webinterface

| Status (licht) | Status (donker) |
| :---: | :---: |
| ![Status dashboard (licht)](docs/screenshots/01-status.png) | ![Status dashboard (donker)](docs/screenshots/09-status-donker.png) |

| Netwerk | Sensor & API (calibratie) |
| :---: | :---: |
| ![Netwerk](docs/screenshots/02-netwerk.png) | ![Sensor & API](docs/screenshots/03-api-auth.png) |

| Onderhoud (updates & back-up) | Hulp (bordkeuze & SVG-schema's) |
| :---: | :---: |
| ![Onderhoud](docs/screenshots/05-onderhoud.png) | ![Hulp](docs/screenshots/07-hulp.png) |

<details>
<summary>Meer screenshots bekijken (Systeem, Eerste installatie & Smartphone)</summary>

![Systeem](docs/screenshots/04-systeem.png)
![Eerste keer instellen](docs/screenshots/08-eerste-setup.png)
![Smartphone 390×844](docs/screenshots/10-mobiel.png)

</details>

## Documentatie

- **[Flashen met Microsoft Edge & inloggen op de webinterface](docs/flashen-en-ingebruikname.md)**
- **[Changelog / release-notes](CHANGELOG.md)**
- [Architectuurnotities](docs/architectuur.md)
- [Backend-aansluiting & migratie](docs/backend-migratie.md)
- [Hardwaretestplan (`OTN-1.5.0`)](docs/hardwaretestplan.md)
- [Voorstel cryptografische OTA-ondertekening](docs/ota-ondertekening-voorstel.md)

## Zelf compileren & testen

```bash
python certs/update_certs.py
pio test -e native
pio run -e esp8266_nodemcu
```

## Dankwoord & verwijzingen

- **[Sensor.Community](https://sensor.community/)** en **[opendata-stuttgart/sensors-software](https://github.com/opendata-stuttgart/sensors-software)** (open data & het oorspronkelijke JSON-gegevensformaat waarmee backwards compatibility behouden blijft).
- **[ESP Web Tools](https://esphome.github.io/esp-web-tools/)** (browsergebaseerd flashen via Web Serial).
- **[OneWireNg](https://github.com/pstolarz/OneWireNg)** (1-Wire & DS18B20 driver).
- **[DHTesp](https://github.com/beegee-tokyo/DHTesp)** (DHT22/AM2302 driver).
- **[ArduinoJson](https://arduinojson.org/)** (JSON-parsing en -serialisatie).
- **[Let's Encrypt](https://letsencrypt.org/)** (root-certificaten).
- **[PlatformIO](https://platformio.org/)** (reproduceerbare builds en unit tests).

## Licentie

Uitgebracht onder de [MIT-licentie](LICENSE).
