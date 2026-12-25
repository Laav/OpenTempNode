# OpenTempNode

> **Status: werk in uitvoering.**  
> Deze repository bevat de eerste build-opzet voor een eigen, zelfstandige DS18B20 temperatuursensor-firmware. De documentatie wordt nog verder aangevuld na praktijktests op fysieke hardware.

**OpenTempNode** is een compacte, modulaire C++/PlatformIO-firmware voor **ESP8266** (NodeMCU v2/v3, LOLIN D1 mini, Wemos D1), met Hardware Abstraction Layer (HAL) voorbereiding voor **ESP32** en **ESP32-S3**.

## Belangrijkste eigenschappen

- **Eén gedeelde codebase** voor `esp8266_nodemcu` (4 MB, primair), `esp8266_1m`, `esp32dev` en `esp32s3`
- **DS18B20 & DHT22/AM2302 ondersteuning:** 12-bit DS18B20 via `OneWireNg` + `DSTherm` (standaard, `X-PIN: 13`) en DHT22 via `DHTesp` (`X-PIN: 7`, temperatuur + luchtvochtigheid), direct kiesbaar in de webinterface
- **Configureerbare REST-API (HTTP & HTTPS):** géén hardcoded domeinnamen, serveradressen of API-sleutels
- **Strikte TLS-validatie:** BearSSL (ESP8266) / mbedTLS (ESP32) met Let's Encrypt Generation X & Y roots (`ISRG Root X1`, `X2`, `YR`, `YE`), zonder fallback naar `setInsecure()`
- **Authenticatie:** `Authorization: Bearer <api_key>` én `X-API-Key: <api_key>`, plus optionele HMAC-SHA256 handtekening (`X-Signature`)
- **Sensor.Community v1 JSON-compatibiliteit** (`esp8266id`, `software_version`, `sensordatavalues`) + `X-Sensor`, `X-MAC-ID`, `X-PIN`
- **Offline-first webinterface** met 5 tabbladen, optioneel admin-wachtwoord, secret-masking, WiFi-scan, captive portal en OTA-upload
- **Online browser-flasher (geen eigen hosting nodig):** **[https://laav.github.io/OpenTempNode/](https://laav.github.io/OpenTempNode/)** (GitHub Pages + ESP Web Tools, werkt rechtstreeks in Microsoft Edge)
- **Automatische builds & unit tests** via GitHub Actions

## Snel overzicht van de webinterface

![Status dashboard](docs/screenshots/01-status.png)

Meer screenshots (Netwerk, API & Auth, Systeem, Onderhoud en Flasher) staan in de handleiding hieronder.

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

Dit project is geïnspireerd door de praktijklessen van en maakt gebruik van open-source standaarden en libraries uit de community:

- **[Sensor.Community](https://sensor.community/)** en de oorspronkelijke **[opendata-stuttgart/sensors-software](https://github.com/opendata-stuttgart/sensors-software)** firmware (dank voor jarenlange open data en het oorspronkelijke JSON-gegevensformaat waarmee backwards compatibility behouden blijft).
- **[ESP Web Tools](https://esphome.github.io/esp-web-tools/)** (browsergebaseerd flashen via Web Serial).
- **[OneWireNg](https://github.com/pstolarz/OneWireNg)** (1-Wire & DS18B20 driver).
- **[DHTesp](https://github.com/beegee-tokyo/DHTesp)** (DHT22/AM2302 driver voor ESP8266/ESP32).
- **[ArduinoJson](https://arduinojson.org/)** (JSON-parsing en -serialisatie).
- **[Let's Encrypt](https://letsencrypt.org/)** (root-certificaten `ISRG Root X1`, `X2`, `YR`, `YE`).
- **[PlatformIO](https://platformio.org/)** (reproduceerbare multi-target builds en unit tests).

## Licentie

Uitgebracht onder de [MIT-licentie](LICENSE).
