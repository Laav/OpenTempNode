# Flashen met Microsoft Edge & inloggen op de webinterface

Deze handleiding legt stap voor stap uit hoe je een ESP8266 (bijv. NodeMCU v2/v3, LOLIN D1 mini of Wemos D1), ESP32 of ESP32-S3 voorziet van **OpenTempNode** en daarna configureert via de ingebouwde webinterface.

---

## Benodigdheden

- Een **ESP8266** (4 MB aanbevolen), **ESP32** of **ESP32-S3** bordje met **DS18B20**, **DHT22/AM2302** of **BMP280** sensor (standaard op ESP8266: `D7`/`GPIO13` voor DS18B20/DHT22; `D2`/`GPIO4` SDA & `D1`/`GPIO5` SCL voor BMP280).
- Een **USB-datakabel** (let op: goedkope oplaadkabels missen datadraden en werken niet).
- Een pc met **Microsoft Edge** (versie 89 of nieuwer; ondersteunt Web Serial API).
- Eventueel de USB-naar-serieel driver voor jouw bordje:
  - **CP2102** (meestal NodeMCU v2 / sommige ESP32-borden)
  - **CH340 / CH341** (meestal NodeMCU v3 / Wemos / LOLIN D1 mini)

> **Tip voor bestaande sensoren:** Noteer vóór het flashen het huidige `chip-id` / `device_id` als je die exact wilt behouden op je server (bijv. `12345678`).

---

## Stap 1 – Firmware flashen met Microsoft Edge (ESP Web Tools)

Open direct de online flasher (gehost via GitHub Pages):

**[https://laav.github.io/OpenTempNode/](https://laav.github.io/OpenTempNode/)**

Je hoeft zelf niets te downloaden: de website herkent het type bordje automatisch en kiest vanzelf de juiste firmware. *Getest op Microsoft Edge.*

![ESP Web Tools Flasher](screenshots/06-flasher.png)

1. Sluit het ESP-bordje met de USB-datakabel aan op de computer.
2. Open de flasher-pagina in **Microsoft Edge**.
3. Klik op de blauwe knop **Verbind sensor & installeer firmware**.
4. Er opent een popup van Microsoft Edge met de beschikbare seriële poorten (bijv. `USB-SERIAL CH340 (COM4)` of `Silicon Labs CP210x (COM5)`).
   - Selecteer de juiste COM-poort.
   - Klik op **Verbinden** (*Connect*).
5. *Zie je geen poort?*
   - Controleer of je een echte datakabel gebruikt (probeer eventueel een andere kabel of USB-poort).
   - Installeer de CH340- of CP2102-driver en herlaad de pagina in Edge.
   - Controleer of geen andere programma's (zoals Arduino IDE of PlatformIO Monitor) de COM-poort open hebben.
6. Kies in de dialoog **Install OpenTempNode Firmware** en bevestig desgewenst **Erase device** bij een eerste overstap vanaf andere firmware.
7. Wacht tot het schrijven is voltooid (ca. 30–60 seconden). **Koppel de USB-kabel niet los** tijdens het flashen.
8. Zodra Edge meldt dat de installatie klaar is, klik je op **Next** / **Close**. Het bordje herstart automatisch.

> **Alternatief via PlatformIO CLI:**  
> ```bash
> python certs/update_certs.py
> pio run -e esp8266_nodemcu -t upload
> pio device monitor -b 115200
> ```

---

## Stap 2 – Verbinden met het tijdelijke WiFi-netwerk & lokaal netwerk instellen

1. Open de WiFi-instellingen op je laptop, tablet of telefoon en verbind met **`OpenTempNode-<chip-id>`**.
2. Open **Microsoft Edge** en ga naar `http://192.168.4.1/` (nog zonder wachtwoord).
3. Kies onder **Netwerk** jouw lokale WiFi-netwerk, vul het wachtwoord in en klik op **WiFi opslaan**.
   - Zodra het bordje verbonden is met jouw WiFi-netwerk verdwijnt het tijdelijke netwerk automatisch.
   - Zoek het nieuwe IP-adres op met een **IP-scanner** (of in het overzicht van je router).

## Stap 3 – API instellen & sensoren herkennen

Open het nieuwe IP-adres in Microsoft Edge:
- Ga naar **API & Auth** en vul het serveradres (bijv. `domein.nl`), het API-pad en *eventueel* een optionele `API-key` in. Het `device_id` wordt automatisch uit het bordje opgehaald.
- Twijfel je welke sensor of pin je hebt? Bekijk het tabblad **Hulp** met duidelijke tekeningen voor `DS18B20`, `DHT22` en `BMP280`.

![Tabblad Hulp](screenshots/07-hulp.png)

De webinterface bestaat uit **6 overzichtelijke tabbladen**.

### 1. Status
Hier zie je direct de actuele DS18B20-temperatuur, min/max, aantal geldige metingen, foutstatus, WiFi-signaalsterkte (RSSI) en het resultaat van de laatste API-verzending.

![Tabblad Status](screenshots/01-status.png)

### 2. Netwerk
1. Klik op **Netwerken scannen** en kies je lokale WiFi-netwerk (of typ de SSID handmatig).
2. Vul het **WiFi-wachtwoord** in.
3. Klik op **WiFi opslaan**.
   - Zodra de sensor verbinding maakt met jouw WiFi-netwerk, schakelt het tijdelijke `OpenTempNode-<chip-id>`-netwerk automatisch uit.
   - Je vindt het nieuwe IP-adres in je router (of in de seriële monitor op `115200` baud).

![Tabblad Netwerk](screenshots/02-netwerk.png)

### 3. API & Auth
Open het IP-adres van de sensor in Microsoft Edge en ga naar **API & Auth**:

1. **Apparaatnaam:** Vrije naam (bijv. `Locatie A`).
2. **Unieke Identifier (`device_id`):** Bij voorkeur alleen het numerieke ID (bijv. `12345678`) zodat `esp8266id` en `X-Sensor` (`esp8266-12345678`) overeenkomen met bestaande systemen.
3. **Sensortype & pinnen:** Kies `DS18B20` (`X-PIN: 13`), `DHT22 / AM2302` (`X-PIN: 7`) of `BMP280` (`X-PIN: 3`, I2C). Standaard op ESP8266 is `GPIO13` (`D7`) voor DS18B20/DHT22 en `SDA=4 (D2) / SCL=5 (D1)` voor BMP280. *Controleer op hele oude Wemos D1 R1-borden het echte GPIO-label.*
4. **Meetinterval (seconden):** Bijv. `900` (elke 15 minuten).
5. Vink **API-verzending inschakelen** aan.
6. **Protocol & Poort:** Kies bij voorkeur `HTTPS` met poort `443` (of tijdelijk `HTTP` met poort `80`).
7. **Serveradres:** Alleen domeinnaam of IP zonder `https://` (bijv. `domein.nl`).
8. **API-pad:** Pad naar je ingest-endpoint (bijv. `/api/ingest.php`).
9. **API-key / Device-token:** Vul hier het token of de unieke sleutel van de sensor in. Na opslaan wordt de key **nooit** meer in leesbare tekst getoond.
10. Klik op **Instellingen opslaan**.
11. Ga terug naar **Status** en klik op **Test API-verzending** om direct te zien of je server met `HTTP 200` antwoordt.

![Tabblad API & Auth](screenshots/03-api-auth.png)

### 4. Systeem
Toont firmwareversie, hardwaretype, chip-ID, MAC-adres, uptime, vrij heapgeheugen, heap-fragmentatie, reset-reden, NTP-status en de laatste 20 fout-/statusmeldingen.

![Tabblad Systeem](screenshots/04-systeem.png)

### 5. Onderhoud, updates & wachtwoord instellen
1. **Updatecontrole (nooit automatisch installeren):**
   - Schakel het vinkje *Automatisch zoeken naar nieuwe firmware* in/uit (bij uitschakelen wordt het dagen-veld vergrendeld).
   - Kies **1–93 dagen** (standaard `21`), updatekanaal (**Stable** of **Beta**) en vul optioneel de manifest basis-URL in (bijv. `https://laav.github.io/OpenTempNode/ota`).
   - Optioneel kun je de header `X-Update-Available` aanzetten (standaard **uit**).
   - Als er een nieuwere versie beschikbaar is, verschijnt een melding met knop **OK – installeer** direct in de web-GUI. De ESP downloadt het `.bin`-bestand zelf via HTTPS, controleert de SHA-256 checksum en herstart automatisch.
2. Vul onder **Webinterface beveiliging** een gebruikersnaam (standaard `admin`) en een sterk **admin-wachtwoord** in → klik op **Beveiliging opslaan**.
3. Onder **Handmatige firmware-upload (.bin)** kun je desgewenst lokaal een eigen `.bin`-bestand uploaden.

![Tabblad Onderhoud](screenshots/05-onderhoud.png)

---

## Veelvoorkomende controlepunten

| Probleem | Oplossing |
| :--- | :--- |
| Edge toont geen COM-poort | Gebruik een echte USB-datakabel en installeer CH340/CP2102-driver. |
| Sensorstatus: `Sensor niet gevonden` | Controleer bedrading, 4,7 kΩ pull-up weerstand en juiste GPIO-pin (`13` = `D7` op ESP8266). |
| HTTPS faalt met NTP-melding | Controleer of de sensor internettoegang heeft op UDP-poort `123` voor NTP-tijdsynchronisatie. |
| `HTTP 401` of `HTTP 403` | Controleer de ingevulde `API-key` en `device_id`. |
| Wachtwoord vergeten | Houd/herflash via USB met *Erase device* aan om terug te keren naar fabrieksinstellingen. |
