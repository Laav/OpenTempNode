# OpenTempNode

**OpenTempNode** (huidige stabiele release: **`OTN-1.2.4`**) is een compacte, modulaire C++/PlatformIO-firmware voor **DS18B20**, **DHT22/AM2302** en **BMP280** sensoren op **ESP8266**, **ESP32** en **ESP32-S3**.

## Belangrijkste eigenschappen

- **Eén gedeelde codebase** voor `esp8266_nodemcu` (4 MB, bestaande borden), `esp8266_1m` *(zonder OTA vanwege 1 MB flash)*, `esp32dev` en `esp32s3` (pinned op `espressif8266@4.2.1` en `espressif32@9.0.0`)
- **DS18B20, DHT22/AM2302 & BMP280 ondersteuning:**
  - `DS18B20` via `OneWireNg` + `DSTherm` (12-bit, `X-PIN: 13`, filtering `-127°C` & `85°C`)
  - `DHT22` via `DHTesp` (`X-PIN: 7`, temperatuur + luchtvochtigheid)
  - `BMP280` via compacte zero-dependency I2C-driver (`X-PIN: 3`, auto-detect `0x76`/`0x77`, temperatuur + luchtdruk)
  - **GPIO-pin whitelist** per hardwaretype (blokkeert flash-/UART-/USB-/input-only pinnen en `SDA == SCL`)
- **Configureerbare REST-API (HTTP & HTTPS):** géén hardcoded domeinnamen, serveradressen of API-sleutels
- **Strikte TLS-validatie:** BearSSL (ESP8266 op **160 MHz**, met LittleFS `CertStore` vanuit `PROGMEM`, MFLN-cache/probe, heap-besparende `cont`-stack architectuur en 4096 B fallback) / mbedTLS (ESP32) met **7 ingebouwde Root CA's**: Let's Encrypt Generation X & Y (`ISRG Root X1`, `X2`, `YR`, `YE`), `DigiCert Global Root G2` en Sectigo `USERTrust RSA` + `R46` (met gepinde SHA-256 verificatie), zonder fallback naar `setInsecure()`. *Gebruikt jouw API een andere CA (bijv. Google Trust Services)? Voeg die dan toe via `certs/update_certs.py` of een eigen LittleFS `CertStore` (`/certs.idx` + `/certs.ar`).*
- **Authenticatie & beveiliging:**
  - **WPA2-beveiligd setup-AP** met willekeurig wachtwoord via hardware-RNG (alleen via USB uit te lezen; op ESP32-S3 via zowel native USB als UART)
  - **Verplicht beheerwachtwoord** via een eenvoudig startscherm bij eerste installatie (en eenmalig bij bestaande toestellen zonder wachtwoord); afgedwongen in de API zelf
  - Optionele `API-key` (`Authorization: Bearer` én `X-API-Key`, HMAC over `ts.body`), apart **`hmac_secret`** en **`hmac_only`-modus** (geen sleutel in klare tekst in headers; vereist apart `hmac_secret`, handtekening over `ts.device_id.body`)
- **Sensor.Community v1 JSON-compatibiliteit** (`esp8266id`, `software_version`, `sensordatavalues`) + `X-Sensor`, `X-MAC-ID`, `X-PIN`
- **Veilige updatecontrole (`Stable` / `Beta`):**
  - Zoekt standaard iedere **21 dagen** (instelbaar `1–93 dagen`, of uit via vinkje; korte retry na **6 uur** bij fout) via SemVer-vergelijking
  - **Alleen melden, nooit automatisch installeren**
  - Eén-klik **OK – installeer** direct in de web-GUI (HTTPS + SHA-256 verificatie vóór activering)
  - Optionele header `X-Update-Available` naar de eigen API (standaard **uit**)
  - Nieuwere stable releases worden automatisch ook op het beta-kanaal aangeboden
- **Offline-first webinterface** met 6 tabbladen (inclusief **Hulp** met offline SVG-aansluitschema's voor DS18B20, DHT22 en BMP280, en **Over OpenTempNode**), verplicht admin-wachtwoord, secret-masking, wachtwoord-wisknoppen (open WiFi / admin), asynchrone **Test API-verzending**, zwevende toast-meldingen na opslaan, WiFi-scan, captive portal en handmatige `.bin` OTA-upload (met exacte bestandsnaam en directe release-links)
- **Online browser-flasher:** **[https://laav.github.io/OpenTempNode/](https://laav.github.io/OpenTempNode/)** (GitHub Pages + `esp-web-tools@10.5.2`, haalt na flashen automatisch het unieke WiFi-wachtwoord via USB op met losse knop **Toon WiFi-wachtwoord**, getest op Microsoft Edge)
- **Automatische builds, releases & unit tests** via GitHub Actions (inclusief tag/versie-controle)

## Aanbevolen hardware (2026/2027)

Voor **nieuwe sensoren** raden we aan om niet meer voor ESP8266 te kiezen (aangemerkt als *NRND – Not Recommended for New Designs* door Espressif; geen hardware OTA-rollback of flash-encryptie), maar voor de **ESP32-S3**-reeks:

| Bord | Rol | Richtprijs (NL/EU) | Pluspunten voor OpenTempNode |
| :--- | :--- | :--- | :--- |
| **ESP32-S3-DevKitC-1** *(N8R2 / N16R8, USB-C)* | **Voorkeur / aankooptip** | €9 – €12 | Zeer goed verkrijgbaar, langdurige ondersteuning, native USB-C, hardware OTA-rollback (`ota_0`/`ota_1`), mbedTLS, flash-encryptie/Secure Boot, ruim geheugen. Werkt direct met target `esp32s3`. |
| **LOLIN / Wemos S3 Mini** *(USB-C, 4 MB / 2 MB PSRAM)* | **Compact alternatief** | €6,50 – €8,50 | Klein D1-mini-formaat voor krappe behuizingen met dezelfde ESP32-S3-voordelen. Controleer wel even de gekozen GPIO-pinnen in **API & Auth**. |
| **ESP32-WROOM-32 DevKit** *(USB-C)* | **Budget alternatief** | €4 – €8 | Actief geproduceerd, dual-slot OTA-rollback, direct via target `esp32dev`. |
| **ESP8266 NodeMCU v2/v3 / D1 mini** *(4 MB)* | **Alleen bestaand** | €2 – €5 | Blijft volledig ondersteund voor bestaande sensoren (`esp8266_nodemcu`), maar liever niet meer nieuw aanschaffen. |

## Snel overzicht van de webinterface

![Status dashboard](docs/screenshots/01-status.png)

## Handleidingen

- **[Flashen met Microsoft Edge & inloggen op de webinterface](docs/flashen-en-ingebruikname.md)**
- [Architectuurnotities](docs/architectuur.md)
- [Backend-aansluiting & migratie](docs/backend-migratie.md)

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
