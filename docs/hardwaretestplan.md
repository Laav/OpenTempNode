# Hardwaretestplan – OpenTempNode `OTN-2.0.1`

**Belangrijk:** Deze tests zijn in de ontwikkelomgeving van deze update **niet** op fysieke hardware uitgevoerd (geen toegang tot ESP8266/ESP32/ESP32-S3-borden). Voer de tests uit [Vrijgave van `OTN-1.5.5`](#vrijgave-van-otn-155) en de rest van de matrix vóór een brede uitrol.

## Ondersteunde hardwarevarianten

| Target | Bord | OTA | Rollback |
| :--- | :--- | :--- | :--- |
| `esp8266_nodemcu` | NodeMCU v2/v3 / Wemos D1 mini (4 MB) | Ja (ondertekend) | Nee (single OTA) |
| `esp8266_1m` | ESP-01S / Sonoff Basic (1 MB) | Nee (alleen USB) | Nee |
| `esp32dev` | ESP32-WROOM-32 DevKit V1 | Ja (ondertekend, dual-slot) | Ja (`verifyRollbackLater`) |
| `esp32s3` | ESP32-S3-DevKitC-1 / S3 Mini | Ja (ondertekend, dual-slot) | Ja (`verifyRollbackLater`) |

## Testmatrix per hardwarevariant

Markeer per kolom: `[ ]` nog niet uitgevoerd, `[x]` geslaagd, `[!]` gefaald.

| # | Testscenario | Verwacht resultaat | 8266-4M | 8266-1M | ESP32 | ESP32-S3 |
| :--- | :--- | :--- | :---: | :---: | :---: | :---: |
| 1 | Eerste installatie (schone flash) | AP start met uniek WPA2-wachtwoord; `OTN?AP` werkt over USB (S3: USB & UART0); `/api/setup` vereist wachtwoord ≥ 8 tekens | [ ] | [ ] | [ ] | [ ] |
| 2 | Upgrade vanaf `OTN-1.4.0` en `OTN-1.5.2` (zonder wissen) | Bestaande WiFi, API, `device_id`, calibratie, admin-wachtwoord en `wifi_tx_power` blijven intact | [ ] | [ ] | [ ] | [ ] |
| 3 | Factory reset (webinterface) | Verwijdert `/config.json`, `/config.bak`, `/config.json.tmp`; retourneert 200 alleen bij daadwerkelijk slagen; start op in setup-modus | [ ] | [ ] | [ ] | [ ] |
| 4 | Sensor loskoppelen & opnieuw aansluiten | Toont `Sensorfout` + `(verouderd)` naast oude waarde; verzendt géén oude meting; herstelt automatisch na heraansluiten | [ ] | [ ] | [ ] | [ ] |
| 5 | DS18B20 power glitch (85°C reset) | Onbevestigde 85°C-sprong wordt na 750ms-retry afgewezen (`PowerOnResetValue`); échte 85°C (bijv. heet water) wordt na bevestiging wél geaccepteerd | [ ] | [ ] | [ ] | [ ] |
| 6 | Calibratie wijzigen | `temp_min`/`temp_max` en `currentC` springen direct mee met nieuwe offset | [ ] | [ ] | [ ] | [ ] |
| 7 | WiFi langdurig uitschakelen (> 15 min) | Nood-hotspot start na circa 30 s; sensoruitlezing blijft draaien; gecontroleerde backoff met jitter; automatisch herstel zonder reboot-loop | [ ] | [ ] | [ ] | [ ] |
| 8 | Router herstarten | Herverbindt automatisch; een geopende hotspot sluit na 30 s stabiele WiFi; `wifi_disconnects` verhoogd | [ ] | [ ] | [ ] | [ ] |
| 9 | API-server tijdelijk onbereikbaar | Backoff (`5s→15s→30s→60s→300s` + jitter); badge toont `API-fout`; hervat direct na herstel | [ ] | [ ] | [ ] | [ ] |
| 10 | DNS-problemen simuleren | Fouttype `dns`; lokale UI & metingen blijven beschikbaar; geen watchdog-reset | [ ] | [ ] | [ ] | [ ] |
| 11 | NTP onbereikbaar + **bearer+HMAC** aan | **Fail-closed:** géén ongesigneerd verzoek verstuurd; fout `-203` (`time_not_synced`) zichtbaar; géén reboot-loop; hervat zodra NTP weer synct | [ ] | [ ] | [ ] | [ ] |
| 12 | NTP onbereikbaar + `hmac_only` aan | **Fail-closed:** fout `-203`; géén plaintext API-key verstuurd; hervat na NTP-sync | [ ] | [ ] | [ ] | [ ] |
| 13 | TLS-fout simuleren (verkeerde CA / verlopen cert) | Strikte weigering (geen `setInsecure()` fallback); `tls_status: error` zichtbaar | [ ] | [ ] | [ ] | [ ] |
| 14 | Verkeerde firmware uploaden (bijv. `esp32` op `s3`, of `1m` op `nodemcu`) | Geweigerd vóór flash-erase met duidelijke Nederlandse melding (`4MB` vs `1MB` / chip mismatch) | [ ] | n.v.t. | [ ] | [ ] |
| 15 | Corrupte `.bin` / `-merged.bin` / `.gz` uploaden | Geweigerd vóór flash-erase; `Update` wordt schoon afgebroken zodat volgende upload direct lukt | [ ] | n.v.t. | [ ] | [ ] |
| 16 | OTA-download halverwege onderbreken (testhardware) | ESP8266: laatste byte niet geschreven, blijft booten op huidige firmware; ESP32/S3: rollback naar vorige slot indien niet bevestigd | [ ] | n.v.t. | [ ] | [ ] |
| 17 | Herhaalde configuratiewijzigingen (20×) | Atomische `.json.tmp` / `.bak` opslag; geen corruptie; `/config.json` blijft intact | [ ] | [ ] | [ ] | [ ] |
| 18 | Brute-force login (6× fout wachtwoord) | Na 5 fouten volgt `HTTP 429` met `Retry-After` (15s → 30s → 60s → 300s) voor dat IP-adres; een tweede computer kan gewoon inloggen | [ ] | [ ] | [ ] | [ ] |
| 19 | CSRF / cross-origin POST | POST met vreemde `Origin` of `Referer` krijgt `HTTP 403` | [ ] | [ ] | [ ] | [ ] |
| 20 | Langdurige belasting webinterface + TLS | 50× `/api/status` tijdens HTTPS-POST; let op `free_heap`, `min_free_heap`, `max_alloc`, `min_max_alloc`, `heap_frag` en afwezigheid van WDT-resets | [ ] | [ ] | [ ] | [ ] |
| 21 | Plaintext HTTP API-key waarschuwing | Bij `api_enabled=true`, `api_https=false` en ingestelde `api_key` toont *Instellingen → Server* de waarschuwing (`warn_plaintext_api_creds: true`) zonder verzending te breken | [ ] | [ ] | [ ] | [ ] |
| 22 | Chunked / grote manifest-response | `httpGet()` met > 4096 B chunked response retourneert netjes `-102` zonder OOM of WDT-reset | [ ] | [ ] | [ ] | [ ] |

### Nieuw in `OTN-1.5.3`

| # | Testscenario | Verwacht resultaat | 8266-4M | 8266-1M | ESP32 | ESP32-S3 |
| :--- | :--- | :--- | :---: | :---: | :---: | :---: |
| 23 | Updatecontrole tegen de echte manifest-URL (20×) | Nooit *Ongeldige manifest JSON* of *Antwoord onvolledig ontvangen*; antwoord binnen enkele seconden | [ ] | [ ] | [ ] | [ ] |
| 24 | Upgrade `1.5.2` → `1.5.3` via upload, en op ESP32 ook via pull-OTA | Slaagt; instellingen blijven behouden | [ ] | USB | [ ] | [ ] |
| 25 | Ondertekende `.bin` uploaden | Geaccepteerd; logboek toont versie en sleutel-id | [ ] | n.v.t. | [ ] | [ ] |
| 26 | `.bin` van `1.5.2`, `.bin` met één gewijzigde byte, afgekapte `.bin` | Geweigerd; apparaat blijft op de huidige versie, ook na een stroomonderbreking | [ ] | n.v.t. | [ ] | [ ] |
| 27 | Manifest met gewijzigde versie of onbekende sleutel | `Updatemanifest geweigerd`; niets geïnstalleerd | [ ] | [ ] | [ ] | [ ] |
| 28 | Duur en stack van de handtekeningcontrole | Geen WDT-reset; noteer `max_alloc` ervoor en erna | [ ] | [ ] | [ ] | [ ] |
| 29 | Rollback: na een update de WiFi 6 minuten uitschakelen zonder in te loggen | Vorige versie start; *Technische gegevens* bij *Onderhoud* toont dat de update is teruggedraaid | n.v.t. | n.v.t. | [ ] | [ ] |
| 30 | Rollback: binnen 60 s na een update de stroom onderbreken | Vorige versie start | n.v.t. | n.v.t. | [ ] | [ ] |
| 31 | Update via de hotspot terwijl het WiFi-netwerk weg is, daarna inloggen | Update blijft actief | n.v.t. | n.v.t. | [ ] | [ ] |
| 32 | Stroomuitval tijdens het downloaden of uploaden van een update | Huidige versie start | [ ] | n.v.t. | [ ] | [ ] |
| 33 | Stroomuitval in de eerste seconden na de herstart van een update | Noteer het gedrag; ESP8266 kan herstel via USB nodig hebben | [ ] | n.v.t. | n.v.t. | n.v.t. |
| 34 | Inloggen (Digest) in Edge, Chrome, Firefox, Safari/iOS en Android, ook via de hotspot | Werkt; na 5 foute pogingen volgt een blokkade | [ ] | [ ] | [ ] | [ ] |
| 35 | `curl -u` en `curl --digest` op `/api/status` | Beide geven `200` | [ ] | [ ] | [ ] | [ ] |
| 36 | API-server die 60 s niet antwoordt, interval 30 s | ESP32: metingen en webinterface lopen door. ESP8266: vertraagd, maar het raster blijft gelijk | [ ] | [ ] | [ ] | [ ] |
| 37 | Meetbuffer aan, WiFi 2 uur uit | Nieuwste meting eerst, daarna alle oude met de juiste `measured_at` | [ ] | [ ] | [ ] | [ ] |
| 38 | Meetbuffer aan, tijdens een storing herstarten via de webinterface | Metingen blijven behouden; `/telemetry.buf` wordt eenmalig gebruikt | [ ] | [ ] | [ ] | [ ] |
| 39 | HTTPS-verzending met een volle meetbuffer | Geen TLS- of geheugenfouten | [ ] | [ ] | [ ] | [ ] |

## Vrijgave van `OTN-1.5.5` en `OTN-2.0.x`

De tests van `OTN-1.5.4` (40 tot en met 56) zijn nog niet uitgevoerd en gelden ook voor deze versies. 60 tot en met 95 zijn nieuw in `OTN-2.0.0`, 96 tot en met 98 in `OTN-2.0.1`, 99 tot en met 102 in `OTN-2.0.2`; 66, 69 en 70 zijn vervallen met de functies waar ze bij hoorden. Minimaal nodig: één `esp8266_nodemcu` en één ESP32 of ESP32-S3.

**Stand bij de vrijgave van `OTN-2.0.0`:** de testversie `OTN-2.0.0-beta.4` draait op één ESP32: starten, bevestigen na een update, meten en verzenden via HTTPS werken daar. De overige tests, en alle tests op een ESP8266 en ESP32-S3, staan open.

**Stand bij de vrijgave van `OTN-2.0.2`:** `OTN-2.0.2-beta.1` is op een ESP32-S3-N16R8 geïnstalleerd en gaf de eigenaar een etmaal lang geen problemen. Welke tests uit de tabel daarbij zijn gedaan, is niet vastgelegd. Test 102 (BME280) staat open.

**Noteer vooraf en achteraf** uit *Technische gegevens* (bij *Onderhoud*): vrij geheugen (min), max blok (min), uptime en reset-reden. Download bij elke afwijking het diagnosebestand.

### Dag 1: gerichte tests (circa 2 uur per bord)

| # | Testscenario | Verwacht resultaat | 8266-4M | 8266-1M | ESP32 | ESP32-S3 |
| :--- | :--- | :--- | :---: | :---: | :---: | :---: |
| 40 | Upgrade `1.5.3` of `1.5.4` → `1.5.5` zonder wissen (ESP8266 via upload) | Alle instellingen en het hotspotwachtwoord blijven; externe DNS staat uit | [ ] | [ ] | [ ] | [ ] |
| 41 | Router 10 minuten uit, daarna aan | Hotspot binnen circa 30 s; meten loopt door; WiFi terug zonder herstart; hotspot sluit | [ ] | [ ] | [ ] | [ ] |
| 42 | Als 41, met een telefoon werkloos op de hotspot | WiFi komt toch terug | [ ] | [ ] | [ ] | [ ] |
| 43 | Router uit, 5 minuten instellingen bekijken en opslaan via de hotspot | Verbinding met de hotspot blijft bruikbaar; invoer gaat niet verloren | [ ] | [ ] | [ ] | [ ] |
| 44 | Internet weg, WiFi aan (30 minuten) | Geen hotspot, geen herstart; webinterface bereikbaar; verzenden hervat zelf | [ ] | [ ] | [ ] | [ ] |
| 45 | Fout WiFi-wachtwoord opslaan | Duidelijke melding; vorig netwerk komt terug; ook na herstart | [ ] | [ ] | [ ] | [ ] |
| 46 | Overstappen naar een ander werkend netwerk, ook verborgen, open en met speciale tekens in de naam | Test slaagt, daarna opgeslagen; blijft na herstart | [ ] | [ ] | [ ] | [ ] |
| 47 | Stroom eraf direct na *Opslaan* (10×) | Oude of nieuwe instellingen, nooit fabrieksinstellingen | [ ] | [ ] | [ ] | [ ] |
| 48 | Hotspot openen met Windows 11, Android en iOS | Pagina verschijnt of `http://192.168.4.1/` werkt; geen inlogvenster op een andere naam; geen omleidingslus | [ ] | [ ] | [ ] | [ ] |
| 49 | WiFi-scan via WiFi en via hotspot, 5× achter elkaar | Lijst met netwerken; geen herstart; metingen lopen door | [ ] | [ ] | [ ] | [ ] |
| 50 | `OTN?AP` via USB terwijl de hotspot aan staat | Wachtwoord werkt op de zichtbare hotspot | [ ] | [ ] | [ ] | [ ] |
| 51 | Externe DNS aan; controleer in het logboek van de router of met een netwerkmonitor | Alleen vragen aan `9.9.9.9` / `149.112.112.112`, ook na het verlengen van het DHCP-adres | [ ] | [ ] | [ ] | [ ] |
| 52 | Externe DNS aan en poort 53 naar buiten blokkeren | API en NTP falen zichtbaar; webinterface werkt; na uitzetten van het vinkje herstelt alles zonder herstart | [ ] | [ ] | [ ] | [ ] |
| 53 | *Nu controleren* 20×, ook vlak na een meting | Geen `code -10`; hooguit even *Even wachten* | [ ] | n.v.t. | [ ] | [ ] |
| 54 | Uploaden van firmware en de WiFi halverwege uitzetten | Duidelijke fout; huidige versie blijft draaien | [ ] | n.v.t. | [ ] | [ ] |
| 55 | Zes keer fout inloggen op computer A | A moet wachten; computer B kan inloggen | [ ] | [ ] | [ ] | [ ] |
| 56 | BMP280 loskoppelen en door een ander exemplaar vervangen | Na hooguit één foutmelding juiste waarden | [ ] | [ ] | [ ] | [ ] |
| 57 | Pull-OTA vanaf `1.5.5` naar een nieuwere versie, 3× (kan pas als die er is) | Slaagt binnen enkele minuten; noteer de duur | [ ] | n.v.t. | [ ] | [ ] |
| 58 | Als 57, met de WiFi of internetverbinding halverwege 5 s weg | Download gaat verder, of duidelijke fout en huidige versie blijft draaien | [ ] | n.v.t. | [ ] | [ ] |
| 59 | Webinterface in Edge en op een telefoon, licht en donker | Alles is leesbaar; niets valt buiten beeld; de terugknop werkt | [ ] | [ ] | [ ] | [ ] |
| 60 | Update `1.5.5` → `OTN-2.0.0` via het stabiele kanaal, met API en HTTPS actief | Instellingen blijven; verzenden via HTTPS werkt. Noteer vrij geheugen en grootste blok, en vergelijk met `1.5.5` | [ ] | n.v.t. | [ ] | [ ] |
| 61 | Terug naar `1.5.5` via *Zelf een bestand installeren* | Slaagt; instellingen blijven | [ ] | n.v.t. | [ ] | [ ] |
| 62 | Bordje 24 uur laten meten en de grafiek vergelijken met een andere thermometer | Verloop, laagste en hoogste kloppen; geen onverklaarde gaten | [ ] | [ ] | [ ] | [ ] |
| 63 | Herstarten via *Onderhoud* | Binnen enkele minuten staat het verloop er weer, met hooguit een klein gat | [ ] | [ ] | [ ] | [ ] |
| 64 | Stekker eruit en erin | Grafiek begint opnieuw; verder werkt alles | [ ] | [ ] | [ ] | [ ] |
| 65 | Sensor een uur loskoppelen | Gat in de grafiek; daarna loopt hij door | [ ] | [ ] | [ ] | [ ] |
| 67 | `http://<naam>.local` openen, ook nadat de router uit en aan is geweest | Pagina opent; na uitzetten van het vinkje niet meer | n.v.t. | n.v.t. | [ ] | [ ] |
| 68 | Eén dag de statuspagina open laten staan | Grafiek loopt mee; metingen en verzending gaan door | [ ] | [ ] | [ ] | [ ] |
| 71 | Apparaatnaam wijzigen en daarna de apparatenlijst van de router of een netwerkscanner bekijken | De nieuwe naam staat bij het IP-adres, zonder herstart | [ ] | [ ] | [ ] | [ ] |
| 72 | *Reserve-WiFi* instellen (bijvoorbeeld de hotspot van een telefoon) en de router uitzetten | Binnen een minuut verbonden met het reservenetwerk; metingen komen aan; geen nood-hotspot | [ ] | [ ] | [ ] | [ ] |
| 73 | Router weer aan, het reservenetwerk aan laten | Binnen 10 tot 40 minuten terug op het gewone netwerk; geen herstart | [ ] | [ ] | [ ] | [ ] |
| 74 | Beide netwerken uit | Nood-hotspot na ongeveer 45 s; na inschakelen van een van beide weer verbonden | [ ] | [ ] | [ ] | [ ] |
| 75 | *Gezondheid meesturen* aan, 24 uur, HTTPS | `health` komt aan; vrij geheugen en grootste blok niet lager dan met het vinkje uit | [ ] | [ ] | [ ] | [ ] |
| 76 | Sensor losmaken met *Gezondheid meesturen* aan | Per meetinterval één bericht zonder meting, met `not_found`; na aansluiten weer gewone metingen | [ ] | [ ] | [ ] | [ ] |
| 77 | Update vanuit de portal klaarzetten (bordje op `beta.4`, portal vraagt `2.0.1`) | Installatie na de eerstvolgende meting; één herstart; verslag `installed`; instellingen blijven | n.v.t. | n.v.t. | [ ] | [ ] |
| 78 | Tijdens zo'n update de WiFi uitzetten | Oude versie blijft werken; verslag `retrying` met `download_failed`; nieuwe poging na een uur | n.v.t. | n.v.t. | [ ] | [ ] |
| 79 | Een versie vragen die niet in het kanaal staat | Geen installatie; verslag `not_in_channel` | n.v.t. | n.v.t. | [ ] | [ ] |
| 80 | Vinkje *Updates uitvoeren die de server klaarzet* uit, verzoek blijft staan | Er gebeurt niets | n.v.t. | n.v.t. | [ ] | [ ] |

| 81 | Nieuw bordje instellen: naam, WiFi, wachtwoord, daarna de installatiecontrole | Naam staat bovenaan en in de router; elk onderdeel krijgt een juist oordeel | [ ] | [ ] | [ ] | [ ] |
| 82 | Installatiecontrole met losse sensor, en met een verkeerde sleutel | Kruisje bij het juiste onderdeel, met uitleg | [ ] | [ ] | [ ] | [ ] |
| 83 | Lampje aanzetten en een meting afwachten | Kort flitsje elke 5 s; één seconde aan bij de meting. Noteer bord en pin | [ ] | [ ] | [ ] | [ ] |
| 84 | Router uit, daarna server onbereikbaar, daarna sensor los | 2, 3 en 4 keer knipperen | [ ] | [ ] | [ ] | [ ] |
| 85 | *Zoek dit bordje*, met het lampje aan en uit | Een minuut snel knipperen, daarna weer zoals ervoor | [ ] | [ ] | [ ] | [ ] |
| 86 | Bordje met sensor op pin 2 (D4) en *Zoek dit bordje* | Melding; metingen blijven goed | [ ] | [ ] | [ ] | [ ] |
| 87 | Tweede DS18B20 op dezelfde draden aansluiten en kiezen | Beide temperaturen kloppen op het bordje en in de portal | [ ] | [ ] | [ ] | [ ] |
| 88 | Tweede sensor losmaken | Hoofdmeting gaat door; melding over de tweede sensor | [ ] | [ ] | [ ] | [ ] |
| 89 | Interval wijzigen vanuit de portal | Actief na de eerstvolgende meting; portal toont de nieuwe waarden | [ ] | [ ] | [ ] | [ ] |
| 90 | Herstart vanuit de portal | Precies één herstart; portal toont dat het gelukt is | [ ] | [ ] | [ ] | [ ] |
| 91 | Vinkje *Instellingen en herstart vanuit de server toestaan* uit, verzoek blijft staan | Er gebeurt niets | [ ] | [ ] | [ ] | [ ] |
| 92 | Alles aan (lampje, tweede sensor, gezondheid, portal), HTTPS, 24 uur | Geen herstarts; grootste vrije blok vergelijkbaar met `1.5.5` | [ ] | [ ] | [ ] | [ ] |
| 93 | Update `1.5.5` → `OTN-2.0.1`, eerst met de oude en daarna met de bijgewerkte portal | Metingen blijven steeds aankomen; gezondheid verschijnt vanaf het tweede bericht na het bijwerken van de portal | [ ] | [ ] | [ ] | [ ] |
| 94 | Bij *Tweede sensor* wisselen tussen beide adressen | *Sensor 1* noemt steeds het andere adres; de temperaturen wisselen mee | [ ] | [ ] | [ ] | [ ] |
| 95 | Update `OTN-2.0.0-beta.4` → `OTN-2.0.0` | Instellingen blijven; vinkjes die uit stonden, blijven uit | [ ] | [ ] | [ ] | [ ] |
| 96 | ESP8266 met het updatevinkje aan op `OTN-2.0.0`, daarna bijwerken naar `OTN-2.0.1` | Het vinkje is weg; een verzoek van de server doet niets; metingen gaan door | [ ] | n.v.t. | n.v.t. | n.v.t. |
| 97 | Netwerken zoeken, een netwerk als reserve kiezen, wachtwoord tonen en opslaan | Naam bij het reservenetwerk ingevuld; gewone WiFi ongewijzigd; na opslaan is het wachtwoord weer verborgen | [ ] | [ ] | [ ] | [ ] |
| 98 | Update `OTN-2.0.1` op een ESP32 die van `OTN-1.5.5` komt, met de bijgewerkte portal | Portal kan vanaf het tweede bericht een update klaarzetten zonder iets op het bordje te wijzigen | n.v.t. | n.v.t. | [ ] | [ ] |
| 99 | Eerste installatie, WiFi nog niet instellen, daarna twee keer herstarten (kabel los en vast) | Geen herstartlus; de hotspot komt elke keer terug met hetzelfde wachtwoord | n.v.t. | n.v.t. | [ ] | [ ] |
| 100 | **Toon WiFi-wachtwoord** via de ingebouwde USB van een ESP32-S3, drie keer achter elkaar | Elke keer verschijnen netwerknaam en wachtwoord | n.v.t. | n.v.t. | n.v.t. | [ ] |
| 101 | ESP32-S3 met BOOT ingedrukt aansluiten en dan **Toon WiFi-wachtwoord** kiezen | De pagina meldt de downloadstand; na RST en opnieuw klikken verschijnt het wachtwoord | n.v.t. | n.v.t. | n.v.t. | [ ] |
| 102 | BME280 aansluiten en 10 metingen vergelijken met een andere vochtmeter; daarna een BMP280 | BME280: temperatuur, luchtdruk en vocht kloppen en komen op de server aan. BMP280: geen vocht | [ ] | [ ] | [ ] | [ ] |

### 72-uurstest (doorlopend)

Interval 60 s, HTTPS-API met HMAC, meetbuffer aan.

| Tijd | Verstoring |
| :--- | :--- |
| 0–24 uur | Geen. Laat de webinterface minstens 2 uur openstaan. |
| 24–36 uur | Router met een tijdschakelaar elk uur 10 minuten uit. |
| 36–48 uur | Internet uit, WiFi aan. |
| 48–60 uur | WiFi uit, met de eerste 6 uur een telefoon werkloos op de hotspot. |
| 60–72 uur | Alles aan; bij de start externe DNS aanzetten. |

**Geslaagd als:**
- er geen watchdog-, exception- of onverklaarde herstart was. Eén gecontroleerde herstart tijdens de internetstoring is toegestaan (na 24 mislukte verbindingen);
- het apparaat na elke storing binnen 6 minuten zonder hulp weer verzendt;
- de webinterface tijdens elke fase via WiFi of hotspot bereikbaar was;
- `min_free_heap` en `min_max_alloc` na 24 uur niet verder blijven dalen. Op ESP8266 moet het grootste vrije blok na afloop weer ruim boven 16 KB liggen;
- ontbrekende metingen verklaard worden door `buffer_dropped`.

## Langdurige soak test (30–90 dagen)

De automatische simulatie (`test/test_app_simulation`) doorloopt 90 dagen met duizenden storingen, maar bootst TLS, geheugen, radio en flash na. Zij vervangt deze test niet.

Voer op minimaal één exemplaar per actief bordtype (`esp8266_nodemcu`, `esp32dev`, `esp32s3`, en indien ingezet `esp8266_1m`) een onafgebroken duurtest uit van **minimaal 50 dagen** (zodat de 49,7-daagse `millis()`-overflow daadwerkelijk wordt gepasseerd!):

1. **Interval:** 60 s of 300 s naar een echte HTTPS-API (met HMAC ingeschakeld). Zet op één exemplaar per bordtype de meetbuffer aan.
   - **30 dagen:** minimum vóór brede uitrol. **50 dagen:** voorbij de `millis()`-overloop. **90 dagen:** aanbevolen voor kritische installaties.
   - **Verstoringen:** schakel het accesspoint met een tijdschakelaar minstens 10× per dag uit (1–30 minuten), blokkeer wekelijks een dag DNS, NTP en de API na elkaar, en koppel wekelijks de sensor een uur los.
2. **Log elke dag:** `uptime_s`, `free_heap`, `max_alloc`, `heap_frag`, `reset_reason`, `wifi_disconnects`, `tx_ok`, `tx_fail`, `ntp_status`, `missed_measurements`, `buffer_count`, `buffer_dropped`.
3. **Acceptatiecriteria soak test:**
   - `uptime_s` loopt continu door voorbij **4.294.967 s (49,7 dagen)** zonder terug te springen naar 0.
   - `free_heap` en `max_alloc` vertonen **geen** monotoon dalende trend (geen memory leak).
   - `reset_reason` blijft gelijk aan de oorspronkelijke boot-reden (0 onverwachte WDT-/paniek-/software-resets).
   - Meetinterval blijft stabiel zonder drift of catch-up bursts.
   - `ntp_status` blijft `synced` (of bij geblokkeerde NTP stabiel `failed` zonder na 49,7 dagen terug te klappen naar `not_synced`).
