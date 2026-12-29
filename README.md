# OpenTempNode

**OpenTempNode** is een compacte, modulaire C++/PlatformIO-firmware voor **DS18B20**-, **DHT22/AM2302**- en **BMP280**-sensoren op **ESP8266**, **ESP32** en **ESP32-S3**.

Stabiele versie: **`OTN-1.5.5`**. Testversie: **`OTN-2.0.0-beta.4`**, met een nieuwe webinterface en het temperatuurverloop op het bordje zelf. De schermafbeeldingen tonen de testversie.

Direct installeren via de browser (stabiele versie): **[OpenTempNode Firmware Flasher](https://laav.github.io/OpenTempNode/)** *(getest op Microsoft Edge)*.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/09-overzicht-donker.png">
  <img alt="Overzicht in de webinterface" src="docs/screenshots/01-overzicht.png">
</picture>

De webinterface en de eerste installatie staan met schermafbeeldingen in de **[handleiding](docs/flashen-en-ingebruikname.md)**. De webinterface werkt ook op een [telefoon](docs/screenshots/10-mobiel.png).

## Wat zit erin

- **Multi-target:** één codebase voor `esp8266_nodemcu` (4 MB), `esp8266_1m` *(zonder OTA)*, `esp32dev` en `esp32s3`.
- **Sensoren:** ondersteuning voor DS18B20, DHT22/AM2302 en BMP280 met optionele calibratie en GPIO-pinbeveiliging.
- **Temperatuurverloop** *(testversie)*: grafiek van de laatste 24 uur (ESP8266) of 7 dagen (ESP32), trend en CSV-download, zonder server of cloud.
- **Optionele extra's** *(testversie, standaard uit)*: een reserve-WiFi, direct melden aan de server bij te koud of te warm, de gezondheid van het bordje meesturen, een statuslampje, een tweede DS18B20, instellingen en updates [vanuit je portal](docs/portal-koppeling.md) en uitlezen met [Home Assistant](docs/home-assistant.md).
- **Veilige API-koppeling:** HTTP en HTTPS met strikte TLS-certificaatvalidatie, configureerbare server/API-instellingen, fail-closed HMAC-ondertekening, retry-backoff, een optionele buffer voor metingen tijdens storingen en Sensor Portal / v1 JSON-compatibiliteit.
- **Beveiliging & beheer:** WPA2-setuphotspot met uniek USB-wachtwoord, verplicht beheerwachtwoord met brute-forcebeperking (HTTP Digest: het wachtwoord gaat niet leesbaar over het netwerk), webinterface zonder externe bestanden (licht en donker) en veilige config export/import zonder geheimen.
- **OTA-updates:** controleert op nieuwe `stable`- of `beta`-releases (alleen melden; installeren gebeurt pas als jij dat vraagt), met controle van een digitale handtekening (ECDSA P-256) vóór installatie en automatisch terugdraaien op ESP32. De ESP8266 haalt de firmware in kleine stukken op en gaat na een onderbreking verder.
- **Herstel na storingen:** herverbindt zelf na WiFi-uitval, opent bij langere uitval een beveiligde nood-hotspot en sluit die weer als de WiFi stabiel is. Nieuwe WiFi-gegevens worden eerst getest.
- **Externe DNS (optioneel):** gebruikt op verzoek alleen eigen DNS-servers, standaard Quad9.
- **Vast meetschema:** een traag netwerk of een storing verschuift het meetinterval niet.
- **CI & tests:** geautomatiseerde unit-, fuzz- en simulatietests, reproduceerbare builds en flash-/RAM-budgetcontrole via GitHub Actions.

## Aanbevolen hardware (2026/2027)

| Bord | Rol | Richtprijs (NL/EU) |
| :--- | :--- | :--- |
| **ESP32-S3-DevKitC-1** *(N8R2 / N16R8, USB-C)* | **Voorkeur** (`esp32s3`) | €9 – €12 |
| **LOLIN / Wemos S3 Mini** *(USB-C)* | Compact alternatief (`esp32s3`) | €6,50 – €8,50 |
| **ESP32-WROOM-32 DevKit** *(USB-C)* | Budget alternatief (`esp32dev`) | €4 – €8 |
| **ESP8266 NodeMCU / D1 mini** *(4 MB)* | Alleen bestaand (`esp8266_nodemcu`) | €2 – €5 |

## Documentatie

- **[Flashen met Microsoft Edge & inloggen](docs/flashen-en-ingebruikname.md)**
- **[Changelog / release-notes](CHANGELOG.md)**
- **[Beveiligingsbeleid & restrisico's](SECURITY.md)**
- [Gezondheid en updates via de portal](docs/portal-koppeling.md)
- [Uitlezen met Home Assistant](docs/home-assistant.md)
- [Foutcodes](docs/foutcodes.md)
- [Architectuur](docs/architectuur.md)
- [Backend-aansluiting & migratie](docs/backend-migratie.md)
- [Hardwaretestplan](docs/hardwaretestplan.md)
- [OTA-ondertekening, sleutelbeheer, rollback & herstel](docs/ota-ondertekening.md)

## Zelf bouwen & testen

```bash
python certs/update_certs.py
sudo apt install libmbedtls-dev   # alleen voor de tests
pio test -e native
node test/web_ui/web_ui_test.js   # webinterface in Chrome (vereist Playwright)
pio run -e esp8266_nodemcu
node tools/web_screenshots.js      # schermafbeeldingen in docs/ vernieuwen
```

## Dankwoord & licentie

Met dank aan [Sensor.Community](https://sensor.community/) / [sensors-software](https://github.com/opendata-stuttgart/sensors-software), [ESP Web Tools](https://esphome.github.io/esp-web-tools/), [OneWireNg](https://github.com/pstolarz/OneWireNg), [DHTesp](https://github.com/beegee-tokyo/DHTesp), [ArduinoJson](https://arduinojson.org/), [Let's Encrypt](https://letsencrypt.org/) en [PlatformIO](https://platformio.org/).

Uitgebracht onder de [MIT-licentie](LICENSE).
