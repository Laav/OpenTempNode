# Flashen met Microsoft Edge & inloggen op de webinterface

Deze handleiding legt stap voor stap uit hoe je een **ESP8266** (NodeMCU v2/v3, LOLIN D1 mini, Wemos D1), **ESP32** of **ESP32-S3** voorziet van **OpenTempNode (`OTN-1.2.0`)** en daarna instelt via de ingebouwde webinterface.

---

## Benodigdheden

- Een ondersteund bordje (**aanbevolen voor nieuwe aankoop: ESP32-S3**, zie [README](../README.md#aanbevolen-hardware-20262027)) met **DS18B20**, **DHT22/AM2302** of **BMP280** sensor.
  - Standaardpinnen op **ESP8266**: `D7`/`GPIO13` (DS18B20/DHT22); `D2`/`GPIO4` (SDA) en `D1`/`GPIO5` (SCL) voor BMP280.
  - Standaardpinnen op **ESP32**: `GPIO32` (1-Wire/DHT22); `GPIO21` (SDA) en `GPIO22` (SCL) voor BMP280.
  - Standaardpinnen op **ESP32-S3**: `GPIO4` (1-Wire/DHT22); `GPIO8` (SDA) en `GPIO9` (SCL) voor BMP280.
- Een **USB-datakabel** (goedkope oplaadkabels missen datadraden en werken niet).
- Een pc met **Microsoft Edge**. *Getest op Microsoft Edge.*
- Eventueel de USB-naar-serieel driver voor oudere bordjes:
  - **CP2102** (meestal NodeMCU v2 / sommige ESP32-borden)
  - **CH340 / CH341** (meestal NodeMCU v3 / Wemos / LOLIN D1 mini)

---

## Stap 1 – Firmware flashen met Microsoft Edge

Open direct de online flasher (gehost via GitHub Pages):

**[https://laav.github.io/OpenTempNode/](https://laav.github.io/OpenTempNode/)**

Je hoeft **zelf niets te downloaden**: de website herkent het type bordje automatisch en kiest vanzelf de juiste firmware. *Getest op Microsoft Edge.*

![ESP Web Tools Flasher](screenshots/06-flasher.png)

1. Sluit het bordje met de USB-datakabel aan op de computer.
2. Open de flasher-pagina in **Microsoft Edge**.
3. Klik op de blauwe knop **Verbind sensor & installeer firmware**.
4. Selecteer in de popup van Microsoft Edge de juiste COM-/seriële poort en klik op **Verbinden**.
5. *Zie je geen poort?*
   - Controleer of je een echte datakabel gebruikt (probeer eventueel een andere kabel of USB-poort).
   - Installeer de CH340- of CP2102-driver en herlaad de pagina in Microsoft Edge.
   - Sluit andere programma's die de COM-poort bezet houden.
6. Kies **Install OpenTempNode Firmware** (en vink zo nodig **Erase device** aan bij een eerste overstap vanaf andere firmware).
7. Wacht tot het schrijven klaar is (ca. 30–60 seconden). **Koppel de USB-kabel niet los** tijdens het flashen.

> **Alternatief voor ontwikkelaars (PlatformIO CLI):**
> ```bash
> python certs/update_certs.py
> pio run -e esp8266_nodemcu -t upload
> pio device monitor -b 115200
> ```

---

## Stap 2 – Het unieke WiFi-wachtwoord ophalen & lokaal netwerk instellen

1. Sluit het installatievenster in **Microsoft Edge** zodra de installatie klaar is.
   - De flasherpagina vraagt daarna **automatisch via USB** de netwerknaam (`OpenTempNode-<chip-id>`) en het unieke willekeurige WPA2-wachtwoord op (tot 30 seconden wachten bij eerste start).
   - Zie je de gegevens niet direct (bijvoorbeeld bij een `ESP32-S3` die na herstart op een andere COM-poort verschijnt, of bij een eerder geflasht bordje)? Klik dan op de knop **Toon WiFi-wachtwoord** en kies de juiste USB-poort.
   - Je kunt het wachtwoord direct kopiëren of als **afdrukbaar label** bewaren. Het wordt alleen lokaal via USB gelezen en nergens opgeslagen of verzonden.
2. Verbind op je telefoon of laptop met **`OpenTempNode-<chip-id>`** met dat wachtwoord en open **Microsoft Edge** op `http://192.168.4.1/`.
3. Ga naar **Netwerk**, kies jouw lokale WiFi-netwerk, vul het wachtwoord in en klik op **WiFi opslaan**.
   - Zodra de sensor verbindt met jouw WiFi-netwerk verdwijnt het tijdelijke netwerk automatisch.
   - Bij een firmware-update *zonder* wissen blijven je instellingen én het AP-wachtwoord behouden. Na fabrieksinstellingen of volledig wissen wordt automatisch een nieuw wachtwoord gemaakt.
   - Wil je naar een **open WiFi-netwerk**? Wijzig de SSID met een leeg wachtwoordveld of gebruik de knop **WiFi-wachtwoord wissen**.
   - Zoek het nieuwe IP-adres op met een **IP-scanner** (of in het overzicht van je router).

---

## Stap 3 – Overzicht van de 6 tabbladen

Open het nieuwe IP-adres van het bordje in **Microsoft Edge**.

### 1. Status
Actuele temperatuur, min/max, luchtvochtigheid (DHT22), luchtdruk (BMP280), aantal geldige metingen, foutstatus, WiFi-signaalsterkte (RSSI), updatestatus en het resultaat van de laatste API-verzending.

![Tabblad Status](screenshots/01-status.png)

### 2. Netwerk
WiFi-netwerken scannen, SSID en wachtwoord instellen (write-only; wordt nooit teruggegeven) en verbindingsstatus bekijken.

![Tabblad Netwerk](screenshots/02-netwerk.png)

### 3. API & Auth
1. **Apparaatnaam:** Vrije naam (bijv. `Locatie A`).
2. **Unieke Identifier (`device_id`):** Wordt **automatisch** ingevuld op basis van het chip-id; alleen aanpassen als je een bestaand ID wilt overnemen.
3. **Sensortype & pinnen:** Kies `DS18B20` (`X-PIN: 13`), `DHT22 / AM2302` (`X-PIN: 7`) of `BMP280` (`X-PIN: 3`, I2C).
4. **Meetinterval (seconden):** Bijv. `900` (elke 15 minuten).
5. Vink **API-verzending inschakelen** aan.
6. **Protocol & Poort:** Bij voorkeur `HTTPS` met poort `443` (of tijdelijk `HTTP` met poort `80`).
7. **Serveradres:** Alleen domeinnaam of IP zonder `https://` (bijv. `domein.nl`).
8. **API-pad:** Pad naar je ingest-endpoint (bijv. `/api/ingest.php`).
9. **API-key / Authenticatiemodus (optioneel):** Alleen invullen als jouw server een token vereist. Kies `Bearer / X-API-Key` (standaard) of `Alleen HMAC-SHA256` met een apart `HMAC-secret` (dan wordt geen sleutel in klare tekst meegestuurd). Na opslaan worden sleutels **nooit** meer in leesbare tekst getoond.
10. Klik op **Instellingen opslaan** en test daarna op **Status → Test API-verzending**.

![Tabblad API & Auth](screenshots/03-api-auth.png)

### 4. Systeem
Toont firmwareversie, hardwaretype, chip-ID, MAC-adres, actieve partitie/rollback-status, uptime, vrij heapgeheugen, heap-fragmentatie, reset-reden, NTP-status, de laatste 20 fout-/statusmeldingen en **Over OpenTempNode**.

![Tabblad Systeem](screenshots/04-systeem.png)

### 5. Onderhoud
1. **Updatecontrole (nooit automatisch installeren):**
   - Vinkje *Automatisch zoeken naar nieuwe firmware (alleen melden)*; als dit uit staat is het dagenveld vergrendeld.
   - Interval strikt **1–93 dagen** (standaard `21`), keuze uit **Stable** of **Beta**.
   - Manifest basis-URL: bijv. `https://laav.github.io/OpenTempNode/ota` (kiest automatisch `/stable.json` of `/beta.json`).
   - Optionele checkbox voor header `X-Update-Available` (standaard **uit**).
   - Bij een gevonden update verschijnt een melding met **OK – installeer** direct in de web-GUI (HTTPS + SHA-256 verificatie).
2. **Handmatige firmware-upload (.bin)** voor directe lokale updates *(niet beschikbaar op `esp8266_1m`; een admin-wachtwoord is altijd vereist voor pull-OTA, handmatige upload én het wijzigen van de manifest-URL)*.
3. **Webinterface beveiliging:** stel een admin-wachtwoord in op gedeelde WiFi-locaties (en verplicht voor OTA-updates/upload/manifest-URL). Je kunt dit later ook weer verwijderen via **Admin-wachtwoord wissen**.
4. **Apparaatbeheer:** herstart of fabrieksinstellingen herstellen.

![Tabblad Onderhoud](screenshots/05-onderhoud.png)

### 6. Hulp (sensoren herkennen & aansluiten)
Offline herkenningsgids met SVG-aansluitschema's voor **DS18B20**, **DHT22/AM2302** en **BMP280**.

![Tabblad Hulp](screenshots/07-hulp.png)

---

## Veelvoorkomende controlepunten

| Probleem | Oplossing |
| :--- | :--- |
| Edge toont geen COM-poort | Gebruik een echte USB-datakabel en installeer CH340/CP2102-driver. |
| Sensorstatus: `Sensor niet gevonden` | DS18B20/DHT22: check bedrading, 4,7 kΩ pull-up (DS18B20) en `GPIO13` (`D7`). BMP280: check `SDA=4 (D2)`, `SCL=5 (D1)` en voeding `3V3` (adres `0x76`/`0x77`). |
| HTTPS faalt met TLS/certificaatfout | De firmware bundelt 7 Root CA's (Let's Encrypt X1/X2/YR/YE, DigiCert G2, Sectigo USERTrust/R46). Gebruikt jouw server een andere CA (bijv. Google Trust Services)? Voeg die toe via `certs/update_certs.py` of een LittleFS `CertStore` (zie [architectuur.md](architectuur.md)). |
| HTTPS faalt met NTP-melding | Controleer internettoegang op UDP-poort `123` voor NTP-tijdsynchronisatie. |
| `HTTP 401` of `HTTP 403` | Controleer de optionele `API-key` en of jouw server een token vereist. |
| Wachtwoord vergeten | Herflash via USB met *Erase device* aan om terug te keren naar fabrieksinstellingen. |
