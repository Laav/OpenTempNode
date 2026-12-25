# OpenTempNode

> **Status: werk in uitvoering.**  
> De documentatie wordt verder aangevuld na praktijktests op fysieke hardware.

**OpenTempNode** is een compacte, modulaire C++/PlatformIO-firmware voor **ESP8266** (NodeMCU v2/v3, LOLIN D1 mini, Wemos D1), met Hardware Abstraction Layer (HAL) voorbereiding voor **ESP32** en **ESP32-S3**.

## Belangrijkste eigenschappen

- **Eén gedeelde codebase** voor `esp8266_nodemcu` (4 MB, primair), `esp8266_1m`, `esp32dev` en `esp32s3`
- **DS18B20, DHT22/AM2302 & BMP280 ondersteuning:**
  - `DS18B20` via `OneWireNg` + `DSTherm` (12-bit, `X-PIN: 13`, filtering `-127°C` & `85°C`)
  - `DHT22` via `DHTesp` (`X-PIN: 7`, temperatuur + luchtvochtigheid)
  - `BMP280` via compacte eigen I2C-driver (`X-PIN: 3`, auto-detect `0x76`/`0x77`, temperatuur + luchtdruk)
- **Configureerbare REST-API (HTTP & HTTPS):** géén hardcoded domeinnamen, serveradressen of API-sleutels
- **Strikte TLS-validatie:** BearSSL (ESP8266) / mbedTLS (ESP32) met Let's Encrypt Generation X & Y (`ISRG Root X1`, `X2`, `YR`, `YE`) én GitHub Pages / Sectigo / DigiCert roots, zonder fallback naar `setInsecure()`
- **Authenticatie:** `Authorization: Bearer <api_key>` én `X-API-Key: <api_key>`, plus optionele HMAC-SHA256 handtekening (`X-Signature`)
- **Sensor.Community v1 JSON-compatibiliteit** (`esp8266id`, `software_version`, `sensordatavalues`) + `X-Sensor`, `X-MAC-ID`, `X-PIN`
- **Veilige updatecontrole (`Stable` / `Beta`):**
  - Zoekt standaard iedere **21 dagen** (instelbaar `1–93 dagen`, of uit via vinkje) naar updates via SemVer-vergelijking
  - **Alleen melden, nooit automatisch installeren**
  - Eén-klik **Installeer update** direct in de web-GUI (HTTPS + SHA-256 verificatie)
  - Optionele header `X-Update-Available` naar de eigen API (standaard **uit**)
- **Offline-first webinterface** met 6 tabbladen (inclusief **Hulp** met offline SVG-aansluitschema's voor DS18B20, DHT22 en BMP280), optioneel admin-wachtwoord, secret-masking, WiFi-scan, captive portal en handmatige `.bin` OTA-upload
- **Online browser-flasher:** **[https://laav.github.io/OpenTempNode/](https://laav.github.io/OpenTempNode/)** (GitHub Pages + ESP Web Tools, getest op Microsoft Edge)
- **Automatische builds, releases & unit tests** via GitHub Actions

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
