# Handleiding: firmware installeren & sensor instellen

Deze handleiding helpt je stap voor stap op weg met **OpenTempNode** op een **ESP8266** (NodeMCU, D1 mini), **ESP32** of **ESP32-S3**. Je hebt geen programmeerkennis nodig.

---

## Wat heb je nodig?

- Een ondersteund bordje met een **DS18B20**, **DHT22** of **BMP280** sensor *(tip voor een nieuwe aankoop: zie [Aanbevolen hardware in de README](../README.md#aanbevolen-hardware-20262027))*.
- Een **USB-datakabel** (een goedkope oplaadkabel werkt niet).
- Een computer met **Microsoft Edge**. *Getest op Microsoft Edge.*

---

## Stap 1 – Firmware installeren via Microsoft Edge

Open de online flasherpagina:

**[https://laav.github.io/OpenTempNode/](https://laav.github.io/OpenTempNode/)**

Je hoeft **zelf niets te downloaden**: de website herkent automatisch jouw bordje en kiest de juiste firmware.

![OpenTempNode Firmware Flasher](screenshots/06-flasher.png)

1. Sluit het bordje met de USB-datakabel aan op de computer.
2. Klik op **Verbind sensor & installeer firmware** en kies in Microsoft Edge de juiste poort.
3. *Zie je geen poort?* Probeer een andere kabel/USB-poort, sluit andere programma's die de poort gebruiken of installeer de USB-driver (CH340 of CP2102).
4. Klik op **Install OpenTempNode Firmware**. Vink bij een allereerste overstap vanaf andere firmware eventueel **Erase device** aan.
5. Wacht tot het klaar is (ca. 30–60 seconden) en laat de kabel zitten.

> **Voor ontwikkelaars (PlatformIO):**
> ```bash
> python certs/update_certs.py
> pio run -e esp8266_nodemcu -t upload
> ```

---

## Stap 2 – Het unieke WiFi-wachtwoord ophalen

1. Laat **dit Microsoft Edge-tabblad open** en laat de **USB-kabel aangesloten**. Je hoeft het bordje **niet** zelf opnieuw op te starten.
2. Zodra je in het kleine pop-upvenster *"Installation complete!"* ziet, klik je **alleen dat pop-upvenster dicht** (op *Close* / *Next* of het kruisje **×** — sluit *niet* de hele browser!).
   - *Waarom moet het pop-upvenster eerst dicht?* Zolang dat venster open staat, houdt het de USB-verbinding bezet.
3. Zodra het pop-upvenster dicht is, vraagt de flasherpagina **automatisch via USB** de tijdelijke netwerknaam (`OpenTempNode-<nummer>`) en het unieke wachtwoord op (dit kan bij een eerste opstart tot 30 seconden duren).
4. Zie je na 30 seconden nog niets? Klik dan op **Toon WiFi-wachtwoord**. Heeft jouw bordje twee USB-poorten (zoals een ESP32-S3)? Probeer dan zo nodig ook de **andere USB-poort**.
5. Je kunt het wachtwoord met één klik kopiëren of als **afdrukbaar label** opslaan. Het wordt nergens online verzonden of bewaard.

---

## Stap 3 – Beheerwachtwoord & eigen WiFi instellen

1. Verbind op je telefoon of laptop met het tijdelijke WiFi-netwerk `OpenTempNode-<nummer>` met het wachtwoord uit stap 2.
2. Open **Microsoft Edge** en ga naar `http://192.168.4.1/`. Opent je telefoon zelf een klein inlogvenster? Volg dan de aanwijzing daarin en gebruik je gewone browser: zo'n venster kan niet inloggen en sluit soms vanzelf.
3. Je ziet het eenvoudige scherm **Eerste keer instellen**:
   - Geef het bordje een **naam**, bijvoorbeeld de plek waar het hangt.
   - Kies jouw eigen **WiFi-netwerk** en vul het wachtwoord in.
   - Kies een **beheerwachtwoord** van minimaal 8 tekens.
4. Klik op **Opslaan** en daarna op **Inloggen en controleren**. Het apparaat probeert je WiFi meteen. De hotspot blijft nog even open, zodat je na het inloggen het nieuwe adres kunt lezen. Klopt het WiFi-wachtwoord niet, dan blijft de hotspot beschikbaar.

![Eerste keer instellen](screenshots/08-eerste-setup.png)

> **Bestaande sensor updaten?**
> - Bij een update *zonder* wissen blijven je WiFi- en API-instellingen én het tijdelijke WiFi-wachtwoord bewaard.
> - **ESP8266 (NodeMCU / D1 mini) met `OTN-1.5.1` tot en met `OTN-1.5.4`?** Die versies kunnen de update vaak niet zelf ophalen (*Ongeldige manifest JSON* of *OTA download onvolledig*). Download `opentempnode-esp8266-nodemcu.bin` en installeer hem één keer via **Onderhoud → Handmatig bijwerken**.
> - Metingen blijven gewoon doorlopen. Had jouw sensor nog geen beheerwachtwoord? Dan vraagt de webpagina er bij je volgende bezoek eenmalig om (je bestaande WiFi blijft dan gewoon staan).

---

## Stap 4 – Inloggen & server instellen

Zodra de sensor stabiel met jouw eigen WiFi verbonden is, verdwijnt het tijdelijke netwerk (binnen enkele minuten). Zoek het nieuwe IP-adres op in je router of met een **IP-scanner** en open dat adres in Microsoft Edge.

Log in met gebruikersnaam **`admin`** en het wachtwoord dat je in stap 3 hebt gekozen.

De **installatiecontrole** meet één keer, bekijkt de WiFi en stuurt een testmeting naar je server. Bij elk onderdeel staat of het werkt, of wat je kunt doen. Je kunt de controle altijd opnieuw starten vanaf het overzicht.

![Installatiecontrole](screenshots/07-controle.png)

### Waar vind je wat

De indeling hieronder geldt vanaf `OTN-2.0.0`.

- **Overzicht:** de temperatuur, of sensor, WiFi en server werken, en het verloop over de laatste 24 uur (ESP8266) of 7 dagen (ESP32). Je ziet ook wanneer de volgende meting komt.
  ![Overzicht](screenshots/01-overzicht.png)
- **Instellingen → Bordje:** naam, bereikbaar op naam (ESP32) en het statuslampje.
  ![Instellingen van het bordje](screenshots/02-instellingen.png)
- **Instellingen → Sensor:** soort, meetinterval, aansluitschema, tweede sensor en bijstellen.
  ![Instellingen van de sensor](screenshots/03-sensor.png)
- **Instellingen → WiFi:** netwerk, reservenetwerk ([schermafbeelding](screenshots/11-wifi.png)): zoek één keer en kies per netwerk waarvoor je het gebruikt. Ook eigen DNS-servers en zendvermogen. Een ander netwerk wordt eerst geprobeerd; werkt het niet, dan komt het vorige terug.
- **Instellingen → Server:** adres, sleutel en wat je [portal](portal-koppeling.md) mag. Je kunt het volledige webadres in één keer plakken.
  ![Instellingen van de server](screenshots/04-server.png)
- **Instellingen → Toegang:** gebruikersnaam en beheerwachtwoord.
- **Onderhoud:** updates, meldingen, technische gegevens, diagnosebestand, reservekopie, herstarten en wissen.
  ![Onderhoud](screenshots/05-onderhoud.png)

### Het lampje

Zet je het lampje aan, dan zie je zonder computer hoe het gaat.

| Lampje | Betekenis |
| :--- | :--- |
| Heel kort, elke 5 seconden | Alles werkt |
| Eén seconde aan | Er wordt gemeten |
| 2 keer knipperen | Geen WiFi |
| 3 keer knipperen | De server is niet bereikt |
| 4 keer knipperen | De sensor geeft geen meting |
| Rustig aan en uit | De WiFi is nog niet ingesteld |
| Een minuut snel knipperen | Iemand zoekt dit bordje |

---

## Veelvoorkomende vragen

| Situatie | Oplossing |
| :--- | :--- |
| Edge ziet geen USB-poort | Gebruik een echte datakabel en installeer eventueel de CH340/CP2102-driver. |
| Windows + NodeMCU v3 (CH340): *“Failed to open serial port”* / *“A device attached to the system is not functioning”* | De nieuwste CH340-driver (`3.8`/`3.9`) botst soms met oudere bordjes. Verwijder die driver eerst en installeer versie `3.5.2019.1`: [direct downloaden (`CH341SER.zip`)](https://raw.githubusercontent.com/githubtx/CH341SER-3.5.2019.1/main/CH341SER.zip) ([bron op GitHub](https://github.com/githubtx/CH341SER-3.5.2019.1)). *Niet door ons gehost; controleer de digitale handtekening van `wch.cn`.* Herstart daarna de pc. |
| **Toon WiFi-wachtwoord** krijgt geen antwoord | Haal de kabel kort los en steek hem opnieuw in, sluit andere programma's en probeer bij een ESP32-S3 ook de andere USB-poort. |
| ESP32-S3 meldt `waiting for download`, of geeft na het installeren geen WiFi-wachtwoord | Het bordje staat nog in de downloadstand. Laat **BOOT** los en druk één keer kort op **RST**, of haal de kabel los en steek hem weer in. Klik daarna op **Toon WiFi-wachtwoord**. |
| ESP32-S3: verbinden lukt niet | Houd **BOOT** ingedrukt terwijl je de USB-kabel insteekt en laat de knop daarna los. |
| Wissen (*Erasing*) duurt lang | Bij 16 MB flash kan dit een paar minuten duren. Laat de kabel aangesloten en de pagina open. |
| Beheerwachtwoord vergeten | Sluit de sensor via USB aan, open de flasherpagina en installeer opnieuw met **Erase device** aangevinkt. |
| `.bin` wordt geweigerd | Alleen ondertekende firmware vanaf `OTN-1.5.3` wordt via de webpagina geaccepteerd. Een oudere versie terugzetten kan via USB. Zie [ota-ondertekening.md](ota-ondertekening.md). |
| *OTA download onvolledig* | De huidige versie blijft gewoon actief. Op een ESP8266 met `OTN-1.5.4` of ouder installeer je de update één keer via **Onderhoud** (*Handmatig bijwerken*). Vanaf `OTN-1.5.5` haalt het bordje de firmware in kleine stukken op. |
| Hoe probeer ik een testversie? | Op een nieuw bordje: zet op de flasherpagina het vinkje **Testversie (bèta) installeren** aan. Het vinkje staat er alleen als er een testversie is. Op een werkend bordje: zet bij **Onderhoud** het updatekanaal op **Bèta**, sla op en kies **Nu controleren**. Terug kan met de stabiele `.bin` via **Zelf een bestand installeren**; zet daarna het kanaal weer op **Stabiel**. |
| De grafiek is leeg of begint opnieuw | Het verloop staat in het werkgeheugen en is na stroomuitval weg. Na een update of geplande herstart komt het terug zodra de klok gelijk loopt. |
| `http://<naam>.local` werkt niet | Dit werkt alleen op ESP32 en ESP32-S3 en niet in elk netwerk (bijvoorbeeld een gastnetwerk of een VPN). Gebruik dan het IP-adres. |
| Geen temperatuur (`Sensor niet gevonden`) | Controleer de bedrading met het schema onder **Instellingen → Sensor**. |
| Het lampje blijft uit | Niet elk bordje heeft een lampje, en soms zit het op een andere pin. Bij een ESP32-S3 is dat 48 of 38. Je stelt het in onder **Instellingen → Bordje**. |
| De WiFi is weg | Het apparaat blijft meten en opent na ongeveer een halve minuut de nood-hotspot. Naam en wachtwoord vraag je op via USB met **Toon WiFi-wachtwoord**. Komt de WiFi terug, dan verbindt het apparaat vanzelf. |
| Het apparaat vindt mijn server niet meer na het aanzetten van externe DNS | Namen die alleen je router kent, werken dan niet. Vul een IP-adres in of zet het vinkje uit. Lukt ook de tijd niet meer, dan blokkeert je netwerk waarschijnlijk externe DNS-servers. |
| `HTTP 409` in een eigen script | Het apparaat verstuurt net een meting. Probeer het na 3 seconden opnieuw. |
| HTTPS lukt niet | Controleer of de sensor internettoegang heeft voor de tijd (NTP, UDP 123). Technische details over ondersteunde certificaten staan in [architectuur.md](architectuur.md). |
