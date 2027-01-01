# Changelog

Alle relevante wijzigingen aan **OpenTempNode** worden hier gedocumenteerd. De release-workflow gebruikt deze secties automatisch als release-notes op GitHub.

## `OTN-2.0.2`

**Oplossing voor een ESP32 of ESP32-S3 die bij de eerste installatie blijft herstarten.** Aanbevolen voor elke nieuwe ESP32 en ESP32-S3.

### Opgelost
- **Herstartlus zonder ingestelde WiFi (ESP32 en ESP32-S3):** na de eerste installatie crashte het bordje bij elke volgende start, zolang er nog geen WiFi was ingesteld. Er kwam dan geen hotspot. Dit zat in alle versies vanaf `OTN-1.5.4`. Bordjes met ingestelde WiFi en de ESP8266 hadden er geen last van.
- **WiFi-wachtwoord via de ingebouwde USB van de ESP32-S3:** het bordje kon stoppen met luisteren als de computer tijdens het opstarten al iets stuurde.

### Nieuw
- **Luchtvochtigheid van een BME280.** Je ziet hem op het overzicht en hij gaat als `humidity` mee naar de server, net als bij een DHT22. De grafiek toont bij deze sensor de luchtdruk. Voor de DS18B20, DHT22 en BMP280 verandert er niets.

### Flasherpagina
- Nieuwe stijl, gelijk aan de webpagina van het bordje, ook in donker.
- **Testversie (bèta) installeren** met een vinkje. Het staat er alleen als er een testversie is die nieuwer is dan de stabiele versie.
- Haalt het WiFi-wachtwoord van een ESP32-S3 betrouwbaarder op, en zegt het als een bordje nog in de downloadstand staat.

### Getest
- De testversie `OTN-2.0.2-beta.1` is op een echte ESP32-S3 geïnstalleerd en gaf een etmaal lang geen problemen.
- **Niet getest op een echt bordje:** de luchtvochtigheid van de BME280. De berekening is wel vergeleken met de formule van Bosch. Zie test 102 in [`docs/hardwaretestplan.md`](docs/hardwaretestplan.md).

## `OTN-2.0.2-beta.1` (testversie)

**Oplossing voor een ESP32 of ESP32-S3 die bij de eerste installatie blijft herstarten.**

> **Dit is een testversie.** `OTN-2.0.1` blijft de stabiele versie. Deze versie is nog niet op echte bordjes getest.

### Opgelost
- **Herstartlus zonder ingestelde WiFi (ESP32 en ESP32-S3):** na de eerste installatie crashte het bordje bij elke volgende start, zolang er nog geen WiFi was ingesteld. Er kwam dan geen hotspot. Dit zat in alle versies vanaf `OTN-1.5.4`. Bordjes met ingestelde WiFi en de ESP8266 hadden er geen last van.
- **WiFi-wachtwoord via de ingebouwde USB van de ESP32-S3:** het bordje kon stoppen met luisteren als de computer tijdens het opstarten al iets stuurde.

### Flasherpagina
- **Testversie (bèta) installeren** met een vinkje, standaard uit.
- Zelfde stijl als de webpagina van het bordje, ook in donker.
- Wacht bij een ESP32-S3 tot het bordje is opgestart en leest het WiFi-wachtwoord ook uit het logboek van het bordje.
- Herkent een bordje dat nog in de downloadstand staat en zegt wat je moet doen.

### Getest
- De flasherpagina is getest in een echte browser met een nagebootst bordje. **De oplossingen in de firmware zijn nog niet op een echt bordje getest.** Zie test 99 tot en met 101 in [`docs/hardwaretestplan.md`](docs/hardwaretestplan.md).

## `OTN-2.0.1`

**Kleine update: updates vanuit de portal alleen nog waar dat veilig kan, en een duidelijkere webpagina.**

> **Gebruik je een eigen portal?** Werk eerst de portal bij en daarna de bordjes. Zonder nieuwe portal komen alle metingen gewoon binnen, maar kun je voor een ESP32 geen updates klaarzetten.

### Updates vanuit de portal
- **ESP32 en ESP32-S3:** staat nu standaard aan. Er gebeurt pas iets als je in de portal een update klaarzet. Start de nieuwe versie niet goed, dan gaat het bordje vanzelf terug.
- **ESP8266:** de functie is weg, ook als het vinkje aan stond. Dit bordje kan niet vanzelf terug naar de vorige versie. Bijwerken doe je op het bordje zelf, bij *Onderhoud*.
- Een server moet eerst melden dat hij dit kent (`"accepts": ["health", "config", "update"]`). Elke andere server krijgt het bericht zoals voorheen. Zie [`docs/portal-koppeling.md`](docs/portal-koppeling.md).

### Webpagina
- **Eén keer zoeken naar WiFi-netwerken:** kies een netwerk en daarna of het de gewone WiFi of de reserve is.
- **Wachtwoord tonen** met een vinkje, bij beide WiFi-netwerken.
- **Volgende meting** staat op het overzicht.
- **WiFi-signaal in gewone taal:** goed, redelijk of zwak, met een tip bij zwak. Houd de muis erop voor dBm en procent; ze staan ook bij de technische gegevens.
- Een korte uitleg bovenaan *Sensor*, *WiFi* en *Server*.
- *Zoek dit bordje* en het adres van de updates staan nu onder *Geavanceerd*.

### Goed om te weten
- **Komt het bordje van `OTN-2.0.0` of een testversie?** Dan blijft staan wat er was opgeslagen. Stond *Updates uitvoeren die de server klaarzet* uit, dan zet je het op een ESP32 zelf aan onder *Instellingen → Server*. Een bordje dat rechtstreeks van `OTN-1.5` komt, heeft het meteen aan.
- Je overige instellingen blijven bewaard.

### Getest
- Alle automatische tests zijn geslaagd, ook in een nagebootst bordje en in een echte browser. **Niet getest op een echt bordje.** Zie [`docs/hardwaretestplan.md`](docs/hardwaretestplan.md).
- Werk eerst één ESP32 en één ESP8266 bij, met een USB-kabel bij de hand.

## `OTN-2.0.0`

**Een nieuwe webpagina, en bordjes op afstand beheren vanuit je portal.** Deze versie bundelt de keuzes uit de vier testversies, en vervangt `OTN-1.5.5`.

> **Gebruik je een eigen portal?** Werk eerst de portal bij en daarna de bordjes. Zonder nieuwe portal blijven alle metingen gewoon aankomen, maar werken gezondheid, meetinterval en herstart op afstand niet. Bouw je zelf een server, zie dan [`docs/portal-koppeling.md`](docs/portal-koppeling.md).

### Nieuw ten opzichte van `OTN-1.5.5`
- **Nieuwe webpagina** met *Overzicht*, *Instellingen* en *Onderhoud*. Bij een probleem zie je of het aan de sensor, de WiFi of de server ligt, met een link naar de juiste instelling.
- **Grafiek van de temperatuur** met trend: 24 uur op de ESP8266, 7 dagen op de ESP32 en ESP32-S3.
- **Eerste installatie** met naam van het bordje en een controle van sensor, WiFi en server. Die controle is altijd opnieuw te starten.
- **Bereikbaar op naam** (ESP32 en ESP32-S3): `http://<naam>.local`, uit te zetten onder *Instellingen → Bordje*. Een nieuwe naam is zonder herstart zichtbaar in de router.
- **Gezondheid naar de portal**, standaard aan: geheugen, reden van de laatste herstart en storingen. Ook een bericht als de sensor stuk is.
- **Meetinterval en herstart vanuit de portal**, standaard aan. Alleen via HTTPS; WiFi, serveradres, wachtwoorden en sleutels kan de portal niet wijzigen of opvragen.
- **Updates klaarzetten vanuit de portal**, standaard uit. Bij het vinkje staat nu wat er gebeurt als je het aanzet. Het bordje accepteert alleen een nieuwere, ondertekende versie uit zijn eigen kanaal.
- **Reserve-WiFi**, standaard uit: het bordje gaat naar een tweede netwerk als het gewone wegvalt, en later weer terug.
- **Statuslampje**, standaard uit: toont of alles werkt en brandt één seconde bij elke meting. *Zoek dit bordje* laat het een minuut snel knipperen.
- **Tweede DS18B20** op dezelfde draden, standaard uit. Bij de keuze staat ook het adres van sensor 1, zodat je niet twee keer dezelfde kiest.

### Goed om te weten
- Gezondheid en instellingen gaan pas mee als je server meldt dat hij ze verwerkt. Elke andere server krijgt hetzelfde bericht als van `OTN-1.5.5`.
- Kom je van een **testversie**? Je eigen keuzes blijven staan. Stonden *Gezondheid meesturen* en *Instellingen en herstart vanuit de server toestaan* uit, dan zet je ze zelf aan onder *Instellingen → Server*.
- **Vervallen uit de testversies:** de CSV-download, uitlezen door Home Assistant (`/api/reading`) en direct melden bij te koud of te warm. In `OTN-1.5.5` zaten die niet.
- Je instellingen blijven bij de update bewaard.

### Getest
- Alle automatische tests zijn geslaagd, ook in een nagebootst bordje en in een echte browser.
- **Op echte bordjes:** testversie 4 draait op één ESP32, met meten en verzenden via HTTPS. **Niet getest op een echt bordje:** de ESP8266 en ESP32-S3 met deze versie, de reserve-WiFi, updates en instellingen vanuit de portal, het lampje en de tweede sensor. Zie [`docs/hardwaretestplan.md`](docs/hardwaretestplan.md).
- Een **ESP8266** kan na een update niet vanzelf terug naar de vorige versie. Werk er eerst één bij, met een USB-kabel bij de hand. Bordjes met 1 MB werk je alleen via USB bij.

## `OTN-2.0.0-beta.4` (testversie)

**Een nieuwe webpagina, en zien of het werkt zonder computer.** De pagina is vanaf nul opnieuw opgebouwd. Een lampje, een tweede sensor en instellingen vanuit je portal zijn erbij gekomen en staan standaard uit.

> **Dit is een testversie.** `OTN-1.5.5` blijft de stabiele versie. Deze versie is nog niet op echte bordjes getest.

### Nieuw
- **Nieuwe webpagina** met drie onderdelen. *Overzicht* toont de temperatuur en of sensor, WiFi en server werken, met een link naar de plek waar je een probleem oplost. *Instellingen* is verdeeld in Bordje, Sensor, WiFi, Server en Toegang, elk met één knop om op te slaan. *Onderhoud* heeft de updates, meldingen, reservekopie en herstart. Alle bestaande functies zijn er nog; de [handleiding](docs/flashen-en-ingebruikname.md) laat zien waar.
- **Installatiecontrole:** meet, bekijkt de WiFi en stuurt een testmeting, en zegt per onderdeel of het werkt. Opent na de eerste installatie en is daarna altijd te starten.
- **Naam van het bordje** direct in te vullen bij de eerste installatie. Daar zie je ook al of de sensor meet.
- **Statuslampje** (*Instellingen → Bordje*): toont of alles werkt, of dat de WiFi, de server of de sensor een probleem heeft. Bij elke meting brandt het één seconde.
- **Zoek dit bordje:** laat het lampje een minuut snel knipperen.
- **Tweede DS18B20** (*Instellingen → Sensor*) op dezelfde draden. De temperatuur staat op het overzicht, in de grafiek en CSV, en gaat als `temperature_2` mee naar de server.
- **Instellingen vanuit de portal** (*Instellingen → Server*): meetinterval, temperatuurgrenzen en een herstart. Alleen via HTTPS; WiFi, serveradres, wachtwoorden en sleutels kan de portal niet wijzigen. Zie [`docs/portal-koppeling.md`](docs/portal-koppeling.md).

### Goed om te weten
- Met de vinkjes uit is het bericht aan de server gelijk aan dat van eerdere versies.
- Niet elk bordje heeft een lampje. Op een ESP32-S3 zit het op pin 48 of 38.
- Zit de sensor op dezelfde pin als het lampje, dan blijft het lampje uit.
- Kies je een andere tweede sensor, dan begint de grafiek opnieuw.

### CI & tests
- Nieuw: tests voor de verzoeken van de portal, het lampje en de tweede sensor. De tests van de webpagina zijn herschreven voor de nieuwe indeling, ook op een scherm van 320 pixels breed.
- **Niet uitgevoerd:** tests op fysieke hardware. Zie [`docs/hardwaretestplan.md`](docs/hardwaretestplan.md).

## `OTN-2.0.0-beta.3` (testversie)

**Voor bordjes op afstand.** Een reservenetwerk, inzicht in hoe het met het bordje gaat, en updates die je vanuit je eigen portal klaarzet. Alles zit achter een vinkje en staat standaard uit.

> **Dit is een testversie.** `OTN-1.5.5` blijft de stabiele versie. Deze versie is nog niet op echte bordjes getest.

### Nieuw
- **Reserve-WiFi** (onder *Netwerk*): valt het gewone netwerk weg of werkt het niet goed, dan gaat het bordje naar het tweede netwerk. Later kijkt het zelf of het gewone netwerk terug is. Pas als beide wegblijven, opent de nood-hotspot. Het tweede wachtwoord wordt nooit getoond of geëxporteerd.
- **Gezondheid meesturen** (onder *Sensor & API → Extra's*): vrij geheugen, reden van de laatste herstart en aantallen storingen gaan mee met elke meting. Bij een kapotte sensor komt er een bericht zonder meting, zodat je portal het verschil ziet met een bordje dat uit staat. Zet dit pas aan als je portal deze berichten verwerkt.
- **Updates klaarzetten vanuit de portal** (onder *Onderhoud*): de portal vraagt in zijn antwoord op een meting om een versie, en het bordje meldt terug hoe het afliep. De portal levert zelf geen firmware: het bordje installeert alleen een nieuwere versie uit zijn eigen updatekanaal, met een geldige handtekening. Na drie mislukte pogingen, of als de nieuwe versie niet start, stopt het.
- **[Beschrijving voor portals](docs/portal-koppeling.md)** met alle velden, statussen en voorbeelden.

### Goed om te weten
- Met de vinkjes uit is het bericht aan de server gelijk aan dat van eerdere versies.
- Een **ESP8266** kan na een update niet vanzelf terug naar de vorige versie. Probeer daar eerst één keer *Installeer update*, voordat je updates vanuit de portal toestaat. Bordjes met 1 MB kunnen geen updates via het netwerk krijgen.

### CI & tests
- Nieuw: tests voor het wisselen tussen de netwerken, de extra velden, en updateverzoeken met een verkeerde versie, een ongeldige handtekening, een afgebroken download of firmware die niet start.
- **Niet uitgevoerd:** tests op fysieke hardware. Zie [`docs/hardwaretestplan.md`](docs/hardwaretestplan.md).

## `OTN-2.0.0-beta.2` (testversie)

**Extra's zijn een keuze.** Nieuwe functies voor bordjes op afstand zitten achter een vinkje en staan standaard uit.

> **Dit is een testversie.** `OTN-1.5.5` blijft de stabiele versie. Deze versie is nog niet op echte bordjes getest.

> **Gebruik je `/api/reading` al met `OTN-2.0.0-beta.1`?** Na deze update staat dat uit. Zet het vinkje aan onder **Sensor & API → Extra's**.

### Nieuw
- **Direct melden bij te koud of te warm** (standaard uit): het bordje meet elke minuut en stuurt bij het passeren van een ingestelde grens meteen een gewone meting naar de server, en nog een als de temperatuur weer normaal is. Hooguit één extra melding per 5 minuten. Het bericht aan de server heeft dezelfde vorm als altijd; de waarschuwing zelf verstuurt je server.

### Gewijzigd
- **Uitlezen door Home Assistant** (`GET /api/reading`) zit achter een vinkje en staat standaard uit.
- Grafiek, CSV en de naam op het netwerk (mDNS, alleen ESP32) blijven zoals ze waren.

### Fixed
- **Nieuwe apparaatnaam op ESP32:** de router hoort een gewijzigde naam nu meteen in plaats van pas na een herstart. Netwerkscanners die de naam van de router gebruiken, tonen zo de juiste naam bij het IP-adres.

### CI & tests
- Nieuw: tests voor de temperatuurgrenzen, ook bij een temperatuur die rond de grens schommelt, en voor de nieuwe instellingen.
- **Niet uitgevoerd:** tests op fysieke hardware. Zie [`docs/hardwaretestplan.md`](docs/hardwaretestplan.md).

## `OTN-2.0.0-beta.1` (testversie)

**Het verloop van de temperatuur, op het bordje zelf.** De statuspagina laat zien hoe warm het was, niet alleen hoe warm het is. Daar is geen server of cloud voor nodig.

> **Dit is een testversie.** `OTN-1.5.5` blijft de stabiele versie. Bordjes op het kanaal *Stable* krijgen deze versie niet te zien. Testen kan via **Onderhoud → Updatekanaal: Beta**. Terug naar `OTN-1.5.5` kan altijd met **Handmatig bijwerken**; je instellingen blijven bewaard. Deze versie is nog niet op echte bordjes getest.

### Nieuw
- **Grafiek op de statuspagina:** gemiddelden per kwartier over de laatste 24 uur (ESP8266) of 7 dagen (ESP32 en ESP32-S3), met laagste, gemiddelde en hoogste waarde. Met een DHT22 of BMP280 is er ook een grafiek van de luchtvochtigheid of luchtdruk. Een storing van de sensor blijft zichtbaar als gat.
- **Trend** naast de actuele temperatuur, bijvoorbeeld *↗ 0,4 °C per uur*.
- **Downloaden als CSV**, direct te openen in een Nederlandstalig rekenprogramma.
- **`GET /api/reading`:** de laatste meting als kleine JSON, bijvoorbeeld voor Home Assistant.
- **Bereikbaar op naam** (alleen ESP32 en ESP32-S3): `http://<apparaatnaam>.local`. Uit te zetten onder *Netwerk*.

### Gewijzigd
- De statuspagina toont getallen met een komma, en *Min / Max* vermeldt dat het om de tijd sinds de laatste start gaat.

### Goed om te weten
- Het verloop staat in het werkgeheugen, zodat het flashgeheugen niet slijt. Het blijft bewaard bij een update of geplande herstart, maar niet bij stroomuitval.
- Een testversie houdt een uitgebreider logboek bij en gebruikt daardoor iets meer geheugen.

### Ongewijzigd
- Bestaande instellingen, de API-payload, headers en HMAC naar de server, de partitie-indeling, de inlogbeveiliging en de verplichte handtekening op updates.

### CI & tests
- Nieuw: tests voor de meetgeschiedenis (ook na herstarts en met een late kloktijd) en voor de grafiek in een echte browser.
- **Niet uitgevoerd:** tests op fysieke hardware. Zie [`docs/hardwaretestplan.md`](docs/hardwaretestplan.md).

## `OTN-1.5.5` (stable)

**Betrouwbaar bijwerken op ESP8266 en een rustigere webinterface.** Instellingen, de API-payload en de partitie-indeling blijven gelijk.

> **ESP8266 (NodeMCU / D1 mini) met `OTN-1.5.1` tot en met `OTN-1.5.4`:** installeer deze versie één keer met de hand. Download `opentempnode-esp8266-nodemcu.bin` en kies **Onderhoud → Handmatig bijwerken**. De oplossing hieronder werkt pas als deze versie op het bordje staat.

### Fixed
- **"OTA download onvolledig" op ESP8266:** het bordje haalt de firmware nu in kleine stukken op die in het geheugen passen. Na een onderbreking gaat de download verder waar hij was. Lukt het toch niet, dan toont de melding hoeveel er binnen is en waarom het stopte.
- **Mislukte updatecontrole** staat bij *Onderhoud* niet meer in het groen maar in het oranje. Voor de eerste controle staat er *Nog niet gecontroleerd* in plaats van *Up-to-date*.

### Gewijzigd
- **Header:** status en licht/donker vormen één knopgroep. Op een telefoon passen naam en status op één hoogte.
- **Verzorging:** tabbladen in hetzelfde lettertype als de rest, uitlijning van tabellen en tegels, en keuzelijsten, vinkjes en de bestandsknop die bij de donkere modus passen.
- **README en handleiding:** nieuwe schermafbeeldingen. `tools/web_screenshots.js` maakt ze voortaan automatisch.

### Beveiliging
- Ongewijzigd: de handtekening van het manifest, SHA-256 en grootte van het hele bestand en de TLS-controle zijn verplicht. De firmware wordt pas actief als alles klopt.

### CI & tests
- Nieuw: tests voor downloaden in stukken (te grote TLS-blokken, onderbrekingen, verkeerde antwoorden) en voor de header en updatestatus in een echte browser.
- GitHub Actions bijgewerkt naar versies die op Node.js 24 draaien.
- **Niet uitgevoerd:** tests op fysieke hardware. Zie [`docs/hardwaretestplan.md`](docs/hardwaretestplan.md).

## `OTN-1.5.4` (stable)

**Connectivity, Stability & Recovery Update.** Het apparaat blijft werken en bereikbaar bij lange WiFi- of serverstoringen en herstelt zelf. Bestaande instellingen, de API-payload en de partitie-indeling blijven gelijk.

### Nieuw
- **Nieuwe WiFi-gegevens worden eerst getest.** Werken ze niet, dan komt het vorige netwerk terug. *Toch opslaan* kan voor een netwerk dat nu niet in de buurt is.
- **Alleen externe DNS-servers gebruiken** (vinkje onder *Netwerk*, standaard uit, Quad9 ingevuld). Namen die alleen de router kent, werken dan niet meer. DNS-vragen blijven onversleuteld.
- **Netwerkdiagnose** onder *Systeem*, met een downloadbaar diagnosebestand zonder wachtwoorden, netwerknamen of adressen.

### Gewijzigd gedrag
- **Webinterface:** elke actie eindigt met een duidelijk resultaat. Bij een wegvallende verbinding blijven tabblad en invoer staan en gaat de pagina vanzelf verder.
- **`/api/ota/check` en `/api/ota/install`** antwoorden met `409` en `Retry-After: 3` terwijl het apparaat een meting verstuurt. De webinterface probeert het zelf opnieuw; eigen scripts moeten dat ook doen.
- **`/api/wifi/scan`** geeft `202` met een lege lijst zolang het zoeken loopt. Met `?v=2` staat de toestand in het antwoord.
- **`POST /api/config`** met nieuwe WiFi-gegevens slaat die pas op als ze werken. Met `?wifi_force=1` worden ze direct opgeslagen.
- **Strengere controle bij wijzigen:** WiFi-naam maximaal 32 bytes, WiFi-wachtwoord 8 tot 63 tekens (of leeg), beheerwachtwoord 8 tot 64 tekens. Bestaande waarden blijven werken.

### Fixed
- **WiFi en nood-hotspot:** één nieuwe, volledig geteste besturing vervangt de losse regels. Een telefoon die alleen verbonden is, houdt het herstel niet meer minutenlang op. Een instabiel netwerk schakelt de hotspot niet meer steeds aan en uit. Een mislukte hotspotstart wordt opgemerkt en herhaald.
- **Instellingen:** worden pas actief als ze echt zijn opgeslagen. Bij stroomuitval blijft altijd een volledige oude of nieuwe versie over.
- **USB (`OTN?AP`)** toont altijd het wachtwoord van de actieve hotspot, ook bij problemen met het flashgeheugen.
- **Inlogvenster van telefoons en Windows:** geen omleidingen of inlogvragen meer op vreemde hostnamen; de pagina legt uit hoe je de gewone browser gebruikt.
- **WiFi-scan** blokkeert het apparaat niet meer en maakt onderscheid tussen bezig, mislukt en niets gevonden.
- **"Antwoord onvolledig ontvangen (0 B, code -10)" op ESP8266:** als het antwoord en het afsluiten van de verbinding tegelijk binnenkwamen, gaf de ESP8266-core het antwoord niet door. Een onderbroken updatecontrole wordt één keer herhaald.
- **Tijdserver:** de namen van de tijdservers konden na een wijziging naar vrijgegeven geheugen wijzen.
- **Verzenden:** `Retry-After` wordt gevolgd (maximaal 1 uur), een antwoord op oude API-instellingen telt niet meer mee en een testverzending verandert de gewone tellers niet.
- **Meetbuffer:** metingen die door een herstart zonder kloktijd vervallen, worden geteld en gemeld.
- **BMP280/BME280:** na een leesfout wordt de sensor opnieuw herkend, zodat een vervangende sensor zijn eigen kalibratie krijgt.
- **Flasherpagina:** toont niet langer het wachtwoord van de vorige sensor als het uitlezen van de volgende mislukt.

### Beveiliging
- **Inlogblokkade per IP-adres:** één apparaat kan niet langer alle beheerders buitensluiten.
- **Eerste installatie** werkt alleen via het eigen adres van het apparaat (bescherming tegen DNS-rebinding).
- Ondertekende updates, TLS-controle, Digest en Basic voor bestaande scripts zijn ongewijzigd.

### CI & tests
- Nieuw: tests voor WiFi-besturing, stroomuitval bij opslaan, inlogblokkade en de webinterface in een echte browser. De simulatie van 90 dagen gebruikt nu de echte WiFi-besturing.
- Beta-releases laten voortaan alle bestanden van de stabiele flasherpagina staan.
- **Niet uitgevoerd:** tests op fysieke hardware. Zie [`docs/hardwaretestplan.md`](docs/hardwaretestplan.md).

## `OTN-1.5.3` (stable)

**Advanced Reliability, Architecture & OTA Security Update.** Bestaande instellingen, de API-payload en de partitie-indeling blijven gelijk.

> **ESP8266 (NodeMCU / D1 mini) met `OTN-1.5.1` of `OTN-1.5.2`:** deze versies kunnen de update niet zelf ophalen. Download `opentempnode-esp8266-nodemcu.bin` en installeer hem één keer via **Onderhoud → Handmatig bijwerken** of USB.

### Gewijzigd gedrag
- **Alleen ondertekende firmware via de webinterface en pull-OTA.** Teruggaan naar `OTN-1.5.2` of ouder kan alleen nog via USB.
- **Eigen OTA-servers** hebben een ondertekend `stable-v2.json` / `beta-v2.json` nodig. Een ingestelde URL naar `stable.json` of `beta.json` wordt automatisch omgezet naar de v2-naam.
- **De webinterface vraagt om HTTP Digest** in plaats van Basic. Scripts die zelf Basic meesturen, blijven werken.
- **Geen herstart meer bij serverfouten.** Alleen aanhoudende verbindingsfouten leiden nog tot een gecontroleerde herstart, en alleen als de server eerder bereikbaar was.

### Fixed
- **"Ongeldige manifest JSON" op ESP8266 (sinds `OTN-1.5.1`):** het antwoord van de server bleef leeg, omdat de ontvangende stream geen vrije ruimte meldde aan de ESP8266-core. Daardoor wachtte het apparaat ook na elke API-verzending onnodig de volledige time-out. Een onvolledig antwoord geeft nu een eigen melding.
- **Meetinterval:** herhaalde verzendpogingen en trage servers verschuiven het meetschema niet meer.
- **OTA-controle op ESP32:** een update die via de hotspot is geïnstalleerd terwijl de WiFi weg is, wordt niet meer teruggedraaid zodra een beheerder heeft ingelogd. Zonder geldige vorige versie ontstaat geen herstartlus.

### Beveiliging
- **Ondertekende updates (ECDSA P-256):** manifest en firmware worden gecontroleerd vóór activering, met een actieve sleutel, een offline reservesleutel en ondersteuning voor intrekken. Zie [`docs/ota-ondertekening.md`](docs/ota-ondertekening.md).
- **Ondertekende releasebestanden:** `SHA256SUMS.txt.sig`; ondertekenen gebeurt in een aparte job zonder buildtools en de release stopt zonder geldige sleutel.
- **HTTP Digest** met bescherming tegen herhaalde verzoeken. Lokale HTTPS is onderzocht en uitgesteld; de redenen en restrisico's staan in [`SECURITY.md`](SECURITY.md).

### Betrouwbaarheid
- **Vast meetschema**, bestand tegen de `millis()`-overloop, zonder oplopende afwijking of inhaalreeksen.
- **ESP32 / ESP32-S3:** verzenden gebeurt in een aparte taak; meten en de webinterface lopen door bij een trage server.
- **Optionele meetbuffer** (`buffer_enabled`, standaard uit): bewaart 288 (ESP32), 96 (ESP8266 4 MB) of 24 (ESP8266 1 MB) metingen in RAM en zendt ze na met `measured_at`. Geen leveringsgarantie; zie [`docs/architectuur.md`](docs/architectuur.md).
- **Status en webinterface:** volgende meting, overgeslagen metingen, buffervulling en teruggedraaide updates zijn zichtbaar.

### CI & tests
- Fuzztests voor configuratie, manifesten, firmware, `Authorization`-headers, bufferbestanden en seriële invoer, ook met ASan/UBSan.
- Simulatie van de volledige meet- en verzendlogica over 90 dagen met duizenden storingen.
- Handtekeningtests met zowel PSA Crypto als de exacte BearSSL-versie van ESP8266.
- Elke firmware wordt twee keer gebouwd en vergeleken.
- **Niet uitgevoerd:** tests op fysieke hardware en duurtests. Zie [`docs/hardwaretestplan.md`](docs/hardwaretestplan.md).

## `OTN-1.5.2` (stable)

**Hotspot-fallback & webinterface stabiliteitsfix.**

### Fixed
- **Stabiele SoftAP-verbinding bij WiFi-uitval (`src/network/network_manager.h/.cpp`, `include/default_config.h`):** tijdens AP-fallback (`WIFI_AP_STA` met ingestelde maar onbereikbare SSID) wordt `WiFi.setAutoReconnect(false)` en `WiFi.disconnect(false)` aangeroepen na een STA-time-out zodat achtergrond-scans over kanalen `1–13` de SoftAP niet meer verstoren. De SoftAP wordt gefixeerd op kanaal `1`. Periodieke STA-retries worden gepauzeerd zolang er een gebruiker op de hotspot zit (`hasApClients()`, max. 5 min via `kApClientRetryPauseCapMs`), en een lopende achtergrond-scan wordt direct afgebroken zodra een gebruiker verbindt (uitgezonderd bij het bewust opslaan van nieuwe WiFi-instellingen via `forceStaConnect_`).
- **Captive-portal redirect & API-routering (`src/web/web_server_app.cpp`):** DNS-gekaapte `Host`-headers worden **vóór** Basic Auth doorgestuurd naar `http://<apIp>/` met `Cache-Control: no-store`, zodat het login-venster en de vervolgverzoeken altijd op `http://192.168.4.1/` draaien. `/index.html` is geregistreerd, `/favicon.ico` retourneert `204` en onbekende `/api/*`-paden retourneren JSON `404` in plaats van een `302`-redirect.
- **Sequentiële API-calls bij opstarten (`src/web/web_assets.h`):** `initApp()` laadt `/api/config` en `/api/status` sequentieel (`await loadCfg(); await loadStatus();`) met expliciete `credentials: 'same-origin'` en `try/catch`, om de single-threaded SoftAP-webserver niet te overbelasten.

## `OTN-1.5.1` (stable)

**Security, Code Quality & Stability Update** zonder nieuwe gebruikersfunctionaliteit, brekende configuratiewijzigingen of hardwarewijzigingen.

### Fixed & Hardened
- **Veilig back-upherstel bij stroomuitval (`src/config/config_store.cpp`):** bij een beschadigde `/config.json` en geldige `/config.bak` wordt de herstelde config voortaan met `backupPath = nullptr` teruggeschreven, zodat een corrupte hoofdconfiguratie de goede `/config.bak` **nooit** kan overschrijven.
- **Volledige cryptografische wipe (`src/security/hmac_helper.*`, `src/telemetry/telemetry_client.cpp`):** `Sha256::clear()` wist na afloop `state_`, `buffer_`, `bitLen_` en `bufferLen_`; `finalHex()` wist de lokale digest; `TelemetryClient` wist de tijdelijke `auth.hmacKey`-kopie.
- **Overflow-veilige SemVer prerelease-vergelijking (`src/ota/semver.cpp`):** `std::strtol()` vervangen door `compareNumericStrings()` zodat prerelease-nummers groter dan `LONG_MAX` correct vergeleken worden.
- **Strenge integer-validatie in config-import (`src/config/config_schema.cpp`):** `requireInt()` weigert fractionele floats voor gehele velden (`onewire_pin`, `api_port`, `interval_sec`, `timeout_sec`, `ota_check_days`, `wifi_tx_power`); `ota_check_days` controleert nu ook `null`/ongeldige types; `sanitizeConfig()` hervalideert `apiHost`.
- **Stream-begrensde HTTP-responses (`hal_esp8266.cpp`, `hal_esp32.cpp`):** `BoundedStringPrint` + `http.writeToStream()` vervangt onbegrensde `http.getString()`-aanroepen (ook voor chunked encoding!), inclusief veilige `strtol`-poortparsing + IPv6 in `extractHostAndPort()` en het uitlezen van resterende bytes na TCP-close in `performPullOta()`.
- **Pre-copy lengtecontrole & security headers (`src/web/web_server_app.cpp`):** `POST /api/config` en `/api/config/import` controleren `rawBody.length()` vóór kopie naar `std::string` (via `defaults::kMaxImportBodyBytes`); `Referrer-Policy: no-referrer` toegevoegd op HTML-, JSON- en export-responses.

### Diagnostiek & OTA-voorbereiding
- **Heap-watermarks (`AppController`, `/api/status`, *Systeem*):** registreert en toont `min_free_heap` en `min_max_alloc` sinds opstarten (slechts 8 B extra RAM).
- **Waarschuwing bij HTTP-credentials (`warn_plaintext_api_creds`):** niet-blokkerende melding onder *Sensor & API* wanneer API-key of HMAC-secret over onversleuteld HTTP wordt verzonden.
- **Voorbereiding ECDSA P-256 OTA-ondertekening (`src/ota/ota_signature.*`):** pure C++ module (canoniek v2-manifest, strikte Base64-decoder, ASN.1 DER structuurcontrole, key-lookup/revocation). In `OTN-1.5.1` bewust **nog niet geactiveerd** (`isSignatureEnforcementEnabled() == false`, nul impact op `esp8266_1m`).

### CI, Security Tooling & Tests
- **Sanitizers & coverage (`platformio.ini`, `.github/workflows/ci.yml`):** `[env:native_san]` (ASan + UBSan) en `[env:native_cov]` (`gcovr` dekkingsrapportage als artifact).
- **Statische analyse:** **Cppcheck** (verplichte gate) en **clang-tidy** op pure C++-modules.
- **CA-vervalcontrole (`tools/check_ca_expiry.py`):** faalt bij verlopen of `< 180` dagen geldige Root CA's (waarschuwing `< 365` dagen).
- **CycloneDX 1.5 SBOM (`tools/generate_sbom.py`):** automatisch als CI-artifact én release-asset (`sbom.cdx.json`).
- **Dependency-controle (`tools/check_deps.py`):** read-only melding van verouderde dependencies zonder automatische upgrades.
- **Uitgebreide regressietests:** officiële FIPS 180-4 & RFC 4231 vectoren (`test_hmac`), stroomuitval-invariant bij back-upherstel (`test_config_store`), SemVer overflow (`test_semver`), strikte importtypes (`test_config`) en nieuwe suite `test_ota_signature`.
- **Documentatie:** nieuw [`SECURITY.md`](SECURITY.md) en [`docs/foutcodes.md`](docs/foutcodes.md); `README.md`, `docs/architectuur.md` en `docs/hardwaretestplan.md` bijgewerkt naar `OTN-1.5.1`.

## `OTN-1.5.0` (stable)

Grote **Security, Reliability & Stability Update** zonder brekende configuratie- of hardwarewijzigingen (behoudens de gedocumenteerde fail-closed HMAC-wijziging in `bearer`-modus).

### Security
- **Fail-closed HMAC in `bearer`-modus (`telemetry_client.cpp`):** wanneer `api_hmac` is ingeschakeld, maar nog geen geldige NTP-tijd (`-203`) of geen sleutel (`-204`) beschikbaar is, wordt géén ongesigneerd verzoek meer verstuurd. Zodra NTP synct wordt telemetrie automatisch hervat.
- **Brute-forcebescherming op lokale login (`web_server_app.cpp`):** na 5 mislukte HTTP Basic Auth-pogingen volgt een tijdelijke blokkade (`HTTP 429` + `Retry-After`: `15s → 30s → 60s → 300s`).
- **CSRF-hardening (`checkSameOrigin()`):** controleert voortaan zowel `Origin` als `Referer` (strikt authority-match, fail-closed bij lege `Host`).
- **Lichaamsgroottelimieten & headers:** limieten op `POST /api/setup` (`512 B`) en `POST /api/config` (`2048 B`), plus `X-Frame-Options: DENY` op `/api/config/export`.
- **ESP8266 flash-groottecontrole & pull-OTA headervalidatie (`fw_image_check.cpp`, `hal_esp8266.cpp`, `hal_esp32.cpp`):** weigert kruisinstallaties tussen `esp8266-1m` en `esp8266-nodemcu` (4 MB+); ook pull-OTA controleert nu de 36-byte imageheader, bestandsgrootte, `https://`, `isValidSha256Hex()` en schakelt redirects uit (`HTTPC_DISABLE_FOLLOW_REDIRECTS`).
- **Geheugenhygiëne:** volatile wipe van `HmacScratch` buffers in `hmacSha256Hex()` en sanering van bestandsnamen in `DiagLog`.

### Fixed
- **Configuratieherstel & factory reset (`config_store.cpp`, `web_server_app.cpp`):** controleert nu de retourwaarde van `save()` na back-upherstel en meldt eventuele schrijffouten in `lastLoadWarning()`; `factoryReset()` verifieert mount-status en verwijdering van `/config.json`, `/config.bak` en `/config.json.tmp` en retourneert `HTTP 500` zonder reboot bij falen.
- **Atomische opslag & corrupte bestandsgroottes (`hal_esp32.cpp`, `hal_esp8266.cpp`):** `storageWriteFileAtomic()` gebruikt `<path>.tmp`, controleert `getWriteError()`, `remove(backup)` en `rename(path, backup)`; `storageReadFile()` begrensd met `maxBytes` tegen OOM.
- **Atomische configvalidatie (`config_schema.cpp`):** valideert op een kopie zodat een deels ongeldige JSON nooit `cfg` muteert; strikte range-checks op `api_port` (1–65535), `interval_sec` (30–86400) en `timeout_sec` (3–60).
- **OTA-upload cleanup & underflowbescherming (`web_server_app.cpp`):** voorkomt `uint32_t`-underflow bij `ESP.getFreeSketchSpace() <= 0x1000` en breekt `Update` direct af bij schrijffouten of eerdere foutstatus.
- **DHT22 snelle heraanroep (`temp_service.cpp`):** voorkomt dat een eerdere leesfout binnen 2,2 s onterecht `true` retourneert.
- **Alle pre-flight fouten geregistreerd (`telemetry_client.cpp`):** `-200..-204` werken nu `TelemetryStatus` bij (en voorkomen dubbele fouttekst).

### Reliability
- **Overflow-safe monotonic uptime (`app/uptime_clock.h`):** vervangt alle losse `millis() / 1000UL`-aanroepen in `DiagLog`, `NetworkManager`, `TempService`, `TelemetryClient` en `WebServerApp` (geen 49,7-daagse wraparound).
- **NTP-status & MFLN-cache rollover-safe:** `ntpFailedLatched_` in `NetworkManager` en `uptime::nowSeconds32()` in de ESP8266 MFLN-cache.
- **Context-aware DS18B20 85°C-filter (`temp_filter.cpp`, `temp_service.cpp`):** wijst onbevestigde 85°C-sprongen (bijv. brownout-reset) ook na de eerste geldige meting af via een 750 ms retry, zonder echte 85°C-metingen blind te blokkeren.
- **Stale reading detectie & calibratie-recalculatie:** `rawMin`/`rawMax` herberekent `min`/`max` direct bij gewijzigde calibratie; `reading_stale` markeert verouderde waarden in de UI.
- **WiFi reconnect jitter & NTP-backoff:** jitter (0–25%, max +15s) op WiFi reconnect; `-203` (`TimeNotSynced`) geclassificeerd als tijdelijk (`30s → 60s → 120s → 300s`) zonder reboot-loop.
- **ESP8266 `httpGet()` stackveiligheid:** `WiFiClientSecure` en `HTTPClient` op de heap i.p.v. de 4 KB `cont`-stack.

### Improved & Testing
- **Lossless reproduceerbare webassets (`tools/gen_web_assets.py`):** onveilige regel-minifier vervangen door lossless gzip niveau 9 (`mtime=0`), plus verificatiescript `tools/test_web_assets.py`.
- **Reproduceerbare builds:** exact gepinde `lib_deps` (`OneWireNg@0.14.2`, `DHTesp@1.19.0`, `ArduinoJson@7.4.3`) en `platformio==6.2.0` in CI/Release; `tools/check_fw_budget.py` bewaakt flash- en RAM-budgetten per hardwarevariant.
- **Nieuwe regressietests:** `test_config_store`, `test_uptime`, `test_telemetry_auth`, plus uitbreidingen in `test_api_response`, `test_sensor_filter`, `test_fw_image_check` en `test_config`.
- **Documentatie:** nieuw `docs/hardwaretestplan.md` en `docs/ota-ondertekening-voorstel.md` (ECDSA P-256).

## `OTN-1.4.0` (stable)

Nieuwe instelbare WiFi TX-power limiet voor ESP32/ESP32-S3 en een rustigere, uniformere webinterface met dynamische paginatitel, status-favicons, compact logboek met bordtijd en vaste footer.

### Wijzigingen
- **ESP32/ESP32-S3 WiFi TX-power limiet (verborgen op ESP8266):** instelbaar onder *Netwerk* → *WiFi-instellingen* (`Standaard / 19.5 dBm`, `17`, `15`, `13`, `11` of `8.5 dBm`), opgeslagen in `wifi_tx_power` (inclusief export/import en backwards-compatible standaardwaarde `0`). Compile-time afgeschermd met `#if defined(OTN_TARGET_ESP32)` en op ESP8266 volledig verborgen in de webinterface.
- **Update-knoppen verbergen zonder OTA-ondersteuning:** op borden zonder OTA (`ota_supported == false`, zoals `esp8266-1m`) worden nu de update-banner, `Installeer update`-knop, uploadkaart en directe `.bin`-links allemaal verborgen — alleen controleren op updates en de USB-uitleg blijven zichtbaar.
- **Dynamische paginatitel:** browsertabblad toont voortaan `<Apparaatnaam> - OpenTempNode`.
- **Status-favicons (offline SVG data-URI):** vierkant favicon in groen (`OK`), oranje (`Geen WiFi` / `API-fout` / `Instellen`) of rood (`Sensorfout`), gesynchroniseerd met de headerbadge zonder extra flashbestanden.
- **Compacte logweergave (max. 10 regels met bordtijd):** `kDiagLogCapacity` op stable teruggebracht naar `10` (beta debug houdt `24`). Zodra NTP actief is toont elke regel het echte tijdstip (`[14:02:15 INF]`), met automatische terugval op uptime (`[60s INF]`) vóór tijdsynchronisatie.
- **Subtiele footer:** toont het tijdstip van het bord op het moment van laden van de pagina (blijft vast tijdens automatisch verversen), de firmwareversie en links naar GitHub, Releases en MIT-licentie.
- **Uniformere & rustigere webinterface:** tabblad *API & Auth* hernoemd naar **Sensor & API** en opgesplitst in twee heldere kaarten (*Apparaat & sensor* met inklapbare optionele kalibratie en *Server & beveiliging*); consistentere Nederlandse koppen en labels over alle tabbladen.

## `OTN-1.3.2` (stable)

Gerichte verbeteringen voor mobiele weergave, foutzichtbaarheid, flashruimte op ESP8266 (1 MB / 4 MB), timingnauwkeurigheid, veiligere handmatige firmware-uploads en 1-Wire-robuustheid.

### Wijzigingen
- **Mobiele hero-KPI gefixt:** op smalle schermen (`≤ 480 px`) stapelt de kaart *Actuele temperatuur* voortaan verticaal, zodat de kalibratieregel netjes onder de temperatuurwaarde staat.
- **Header-statusbadge toont API-fouten:** naast *OK*, *Geen WiFi* en *Sensorfout* toont de badge nu ook oranje **API-fout** (met foutomschrijving als tooltip) zodra een verzending is mislukt.
- **Webinterface minified & gzipped in `PROGMEM`:** nieuw pre-buildscript `tools/gen_web_assets.py` comprimeert `src/web/web_assets.h` tijdens de build naar `include/generated/web_assets_gz.h` (reproduceerbaar gzip niveau 9, geserveerd met `Content-Encoding: gzip`). Bespaart tienduizenden bytes flash op met name `esp8266_1m` en versnelt het laden van de webinterface.
- **Drift-gecompenseerd meetinterval:** `advanceScheduleTargetMs()` ankert de volgende meting op het vorige tijdstip (`+ intervalMs`) in plaats van na afloop van de TLS-verzending, met inhaalbeveiliging en `millis()`-wraparoundbescherming.
- **Server-side chip-controle bij `.bin`-upload:** `ota::validateFirmwareImageHeader()` controleert de eerste 36 bytes (`0xE9`, `entry_addr`, `chip_id`, `esp_app_desc_t`-magic `0xABCD5432`) vóórdat flash wordt aangeraakt. Verkeerde bordbestanden, `.gz`-bestanden en `-merged.bin`/bootloaders worden geweigerd met een duidelijke Nederlandse melding.
- **Korte 1-Wire retry bij `NO_DEVS`:** `TempService::readDs18b20()` wacht bij `EC_NO_DEVS` eenmalig 25 ms en scant opnieuw voordat de internal pull-up fallback of een sensorfout wordt gelogd (`retry=1` in de diagnoselog).

## `OTN-1.3.1` (stable)

Patch-release voor volledige, generieke aansluiting op het **Sensor Portal** (ESP8266, ESP32 en ESP32-S3) met extra runtime-telemetrie bij elke API-upload.

### Wijzigingen
- **Neutrale sensor-header & `chip_id`:** `formatCompatSensorHeader()` verstuurt voortaan **`X-Sensor: sensor-<ID>`** (max. 64 tekens, `[a-zA-Z0-9_-]`), waarbij bekende hardwareprefixen (`esp8266-`, `esp32-`, `esp32-s3-`, `esp32-wroom-32-`, `otn-`, `sensor-`) automatisch worden genormaliseerd overeenkomstig `app_normalize_hostname()`.
- **`chip_id` op top-level JSON:** exact gelijk aan `<ID>` in de header (legacy `esp8266id`-alias blijft behouden voor oudere v1-endpoints; `vloot_raw_info()` geeft prioriteit aan `chip_id`). `hmac_only`-handtekeningen tekenen hetzelfde genormaliseerde `chip_id`.
- **Nieuwe runtime-velden bij elke upload:**
  - `local_ip` (`string`): actueel lokaal IPv4-adres (`""` als niet verbonden).
  - `wifi_ssid` (`string`): verbonden WiFi-SSID (JSON-escaped).
  - `uptime_s` (`integer`): overflow-safe 64-bit uptime in seconden (`millis()`-wraparound afgevangen).
- **Expliciete HTTP `422`-afhandeling:** toegevoegd in `classifyApiResponse()` als permanente endpoint-/verwerkingsfout (`"HTTP 422: meting niet verwerkt door server (controleer sensorregistratie/data)"`).
- **Documentatie & placeholders:** `api_path`-placeholder in de web-GUI bijgewerkt naar `/includes/public/meting.inc.php`; `README.md`, `docs/backend-migratie.md` en `backend_example/auth_helper.php` bijgewerkt met **Sensor Portal**-terminologie en compleet JSON-voorbeeld.

## `OTN-1.3.0` (stable)

Vier nieuwe functionaliteiten bovenop de stabiele `OTN-1.2.5`-basis, met volledige backwards compatibility (bestaande configuraties en API-koppelingen blijven zonder herconfiguratie werken) en zonder zware nieuwe libraries.

### 1. API-response verwerken & slimme retry-backoff (`src/telemetry/api_response.*`)
- Expliciete classificatie van HTTP-statuscodes: `200`, `201`, `204` (succes), `400`, `401`, `403`, `404` (permanent), `408` (time-out), `429` (rate limit), `500`, `502`, `503` (tijdelijk) plus DNS-, connect-, TLS- en lokale configuratiefouten.
- Gecontroleerde backoff zonder blokkerende delays: tijdelijke fouten `5s → 15s → 30s → 60s → 300s` met begrensde jitter (`0–25%`, max `+15s`); `429` start op `60s`.
- Permanente fouten (`400`/`401`/`403`/`404`) hammeren de server niet elke paar seconden en veroorzaken geen onnodige herstartloop.
- Registreert laatste mislukte verzending naast laatste succesvolle verzending, fouttype en bereikbaarheidsstatus; responsebody blijft begrensd (`512 B`).

### 2. Configuratie exporteren & importeren (`GET /api/config/export`, `POST /api/config/import`)
- Nieuw blok **Configuratie back-up** onder *Onderhoud* met expliciet `config_version: 1`.
- Export bevat **nooit** wachtwoorden, API-keys, HMAC-secrets of AP-wachtwoord.
- Import controleert JSON-structuur, `config_version` (weigert toekomstige incompatibele versies), datatypes en waardebereiken; negeert onbekende én geheime velden zodat bestaande beveiligingsgegevens altijd behouden blijven.
- Bij een fout blijft de huidige configuratie volledig intact; geldige imports worden atomisch opgeslagen (`.tmp` + `.bak`).

### 3. Slimmere verbindingsbewaking (`NetworkManager`, `TelemetryStatus`)
- Nieuw overzicht **Verbindingsbewaking** op *Status* met kleur-pills voor **WiFi**, **IP-configuratie**, **NTP-tijd**, **API-server** (bereikbaar / authenticatiefout / endpointfout / niet bereikbaar / onbekend) en **TLS-communicatie** — volledig afgeleid van reguliere verzoeken, **zonder extra HTTP-polling**.
- Tabblad *Netwerk* toont nu ook het aantal WiFi-verbindingsverliezen, laatste verbinding, laatste verbindingsverlies en NTP-status.
- NTP onderscheidt `not_synced`, `synced` en `failed` (na 120 s zonder sync) zonder de sensoruitlezing ooit te blokkeren.

### 4. Sensorcalibratie (`temp_filter.*`, `temp_service.*`, `config_schema.*`)
- Instelbare correcties in stappen van `0,1` onder *API & Auth*:
  - **Temperatuurcorrectie (`temp_offset_c`):** `-10,0..+10,0 °C` (DS18B20, DHT22, BMP280).
  - **Luchtvochtigheidscorrectie (`hum_offset_pct`):** `-20,0..+20,0 %` (alleen DHT22).
  - **Luchtdrukcorrectie (`pres_offset_hpa`):** `-50,0..+50,0 hPa` (alleen BMP280).
- Ruwe en gecorrigeerde waarden blijven intern gescheiden; ongeldige waarden (`NaN`, `-127 °C`, `85 °C` POR, CRC-fout) worden **nooit** gecorrigeerd.
- De webinterface toont bij actieve correctie zowel gemeten, correctie als gecorrigeerde waarde; de API ontvangt de gecorrigeerde waarde in het bestaande Sensor.Community v1 JSON-formaat.

## `OTN-1.2.5` (stable)

Verfijning van de webinterface (`src/web/web_assets.h`) naar aanleiding van praktijktests op `esp8266-nodemcu`, `esp32dev` en `esp32s3`. De onderliggende firmwarelogica blijft volledig ongewijzigd.

### Verbeterd (GUI only)
- **Tabblad *Hulp* met bordkeuze:** nieuwe dropdown om te wisselen tussen **ESP8266 (NodeMCU / D1 mini)**, **ESP32 (WROOM-32 / DevKit)** en **ESP32-S3 (DevKitC-1 / S3 Mini)**. Selecteert automatisch het aangesloten bord en werkt het pin-overzicht, alle 3 SVG-aansluitschema's (`DS18B20`, `DHT22`, `BMP280`), de vermijd-pinnen en de juiste `.bin`-naam direct bij. Uitgebreid met praktische tips voor veelvoorkomende situaties.
- **Tabblad *Status*:** dubbele scheidingslijn onder *Firmware-update* verwijderd wanneer de foutmeldingrij verborgen is.
- **Tabblad *Netwerk*:** Engelse term *AP fallback* vervangen door **Noodnetwerk (hotspot)** en de overtollige verticale ruimte onder de laatste tabelrij weggewerkt.
- **Tabblad *Onderhoud*:** **Firmware-update** opgeruimd met een compacte samenvatting (*Geïnstalleerde versie*, *Status*, *Kanaal*), geavanceerde opties (*manifest-URL* en `X-Update-Available`) netjes ingeklapt onder `<details>`, compactere **Handmatig bijwerken (.bin)**-rij met directe uploadknop naast het bestand, én een waarschuwing als per ongeluk een `.bin` voor een ander bord of `-merged.bin` gekozen wordt.

## `OTN-1.2.4` (stable)

Uitsluitend een visuele modernisering van de offline-first webinterface (`src/web/web_assets.h`). De firmwarelogica, sensoren, API, HTTPS/TLS, authenticatie, configuratie en OTA-werking zijn **volledig ongewijzigd** gebleven.

### Visuele vernieuwing (GUI only)
- **Moderne, rustige IoT-vormgeving:** blauwe header met subtiel thermometer-icoon, lichte/donkere modus (`prefers-color-scheme` + handmatige schakelaar in de header), vaste sticky navigatiebalk, subtiele schaduwen en consistente marges.
- **Tabblad *Status*:** vernieuwde KPI-kaarten met gelijke hoogte; *Actuele temperatuur* is visueel uitgelicht als hoofdgegeven (`tabular-nums`). Statusinformatie (sensorstatus, HTTP-status, beschikbare update) wordt getoond met subtiele gekleurde badges/pills (groen/oranje/rood/grijs).
- **Tabbladen *Netwerk*, *API & Auth*, *Systeem*, *Onderhoud* en *Hulp*:** heldere visuele groepering per onderwerp, uniforme invoervelden en knoppenbalken, terminal-stijl voor de logweergave, duidelijk kader rond updatecontrole/resultaat en versiespecifieke `.bin`-links, plus een licht kader achter de SVG-aansluitschema's zodat ze ook in donkere modus goed leesbaar zijn.
- **Volledig responsive:** schaalt strak van desktop naar tablet en smartphone (`390px`) met voldoende aanraakruimte (`40–42px`), zonder horizontaal scrollen of externe afhankelijkheden (geen frameworks, CDN's, grafieken of extra polling).
- **Volledige compatibiliteit:** alle 109 bestaande DOM-ID's, alle 30 JS-functies en alle 13 API-calls zijn 100% behouden (`PROGMEM` HTML/CSS/JS van `44.653 B` → `54.330 B`, zonder extra RAM-gebruik voor historische data).

## `OTN-1.2.3` (stable)

Kleine update met gerichte verbeteringen in de webinterface, Nederlandse NTP-server en automatische release-notes op GitHub. De onderliggende sensor-, HTTPS- en OTA-architectuur uit `OTN-1.2.2` is bewust ongewijzigd gelaten.

### Webinterface & UX
- **Donkere & lichte modus:** volgt standaard de browser-/systeeminstelling (`prefers-color-scheme`) en is direct in de header handmatig te wisselen (`Donker` / `Licht`), opgeslagen in `localStorage`.
- **Tabblad *Status*:** toont bij *Sensor & Verzendstatus* alleen nog de meetwaarden van het aangesloten sensortype (geen lege DHT22- of BMP280-rijen bij een DS18B20) en verbergt *Laatste foutmelding* zodra er geen fout te melden is.
- **Tabblad *Netwerk*:** toont de WiFi-signaalsterkte (RSSI) voortaan zowel in dBm als in procenten (bijv. `-71 dBm (58%)`).
- **Tabblad *API & Auth*:** de essentiële schakelaar **API-verzending inschakelen** is nu duidelijk gemarkeerd onder een eigen kopje *Dataverzending naar server*.
- **Tabblad *Systeem*:** in stable releases zijn `Reset-info (epc1)`, `Vorige stop (RTC)` en `Opgeslagen log vóór laatste TX/herstart` verwijderd; de logging keert terug naar het standaard overzicht zonder extra snapshots op flash (op beta-releases blijft debug-info wel beschikbaar).
- **Tabblad *Onderhoud*:** op bordjes zonder OTA-ondersteuning (`esp8266_1m`) worden de installatieknop, update-banner en het handmatige uploadformulier volledig verborgen; controleren op nieuwe versies blijft beschikbaar met een duidelijke melding om via USB te updaten.

### Overig
- **Standaard NTP-server:** gewijzigd van `pool.ntp.org` naar **`ntppool.time.nl`** (bestaande toestellen met de oude standaard `pool.ntp.org` worden bij opstarten automatisch bijgewerkt; handmatig ingestelde NTP-servers blijven behouden).
- **Opruiming op stable:** eventueel achtergebleven `/diag_prev.log` van eerdere beta-installaties wordt eenmalig verwijderd bij opstarten.
- **Release-workflow:** `.github/workflows/release.yml` leest vanaf nu automatisch de bijbehorende sectie uit `CHANGELOG.md` als release-notes bij elke GitHub Release.

## `OTN-1.2.2` (stable)

Gebaseerd op de hardwaretestreeks `OTN-1.2.2-beta.1` t/m `OTN-1.2.2-beta.7`. Alle uitgebreide debuglogging (`OTN_DEBUG_LOG=1`) is in deze stabiele release **uitgeschakeld**; alle stabiliteits- en geheugenverbeteringen blijven volledig actief.

### Opgelost & verbeterd (ESP8266 / HTTPS / OTA)
- **LittleFS BearSSL `CertStore` vanuit `PROGMEM`:** voorkomt dat alle Root CA's tegelijk in RAM staan, wat het vrije en aaneengesloten geheugen (`max_alloc`) tijdens HTTPS-POST en pull-OTA sterk verbetert.
- **ESP8266 op 160 MHz (`board_build.f_cpu = 160000000L`):** snellere TLS 1.2 / ECDSA-verificatie zonder verlies van strikte certificaatvalidatie.
- **RTC crash-breadcrumb verplaatst naar offset `64`:** voorkomt dat het wegschrijven van statusdata bij herstart het wachtende `eboot_command` in RTC-geheugen (`0..31`) overschrijft.
- **Grote vermindering van `cont`-stackgebruik (4 KB op ESP8266):** heap-allocatie voor HTTP/TLS-objecten en payload-buffers (`CompatMeasurement`, `HttpRequest`, `HttpResponse`, `HmacScratch`, `WiFiClientSecure`, `HTTPClient`, `JsonDocument` in webhandlers), roterend `w[16]`-schema in `Sha256::transform`, en asynchrone uitvoering van **Test API-verzending** vanuit `loop()`. Lost de `Stack smashing detected`- en `Panic __yield`-crashes uit `beta.6` op.
- **Bounded `TlsWdtGuard` rond BearSSL-handshakes:** voorkomt onterechte software-watchdogs tijdens langdurige TLS-operaties.
- **OTA-jitter & DS18B20-diagnostiek:** betrouwbaardere timing voor updatecontrole en DS18B20-uitlezing met automatische pin-herkenning en standaard OTA manifest-URL (`https://laav.github.io/OpenTempNode/ota`).

### Webinterface
- **Asynchrone Test API-verzending** (`POST /api/test-send` → `202` + `GET /api/test-send/status`).
- **Zwevende toast-melding** bij opslaan van instellingen en automatische herlading met behoud van het actieve tabblad.
- **Onderhoud:** toont exact de benodigde `.bin`-bestandsnaam voor het bordje met directe links naar GitHub Releases en de laatste stable/beta `.bin`.

## `OTN-1.2.1` (stable)

- Strenge scheiding tussen webinvoer-validatie en veilige flash-sanering van GPIO-pinnen (incl. ESP8266 `GPIO16` en ESP32 `GPIO2`), zodat upgrades vanaf `1.1.5` geen configuratie kunnen wissen.
- Willekeurig WPA2-wachtwoord voor het setup-AP via hardware-TRNG, alleen op te halen over USB (`OTN?AP` → `OTN:AP {...}`, op ESP32-S3 zowel via native USB als UART).
- Verplicht beheerwachtwoord afgedwongen in de API (`HTTP 428` op beheerroutes totdat ingesteld via `POST /api/setup`), met een eenvoudig startscherm bij eerste installatie.
- Consistente `bearer` (`ts.body`) vs. `hmac_only` (`ts.device_id.body`) HMAC-modus en MySQL 8-compatibele `ALTER TABLE` in `backend_example/migration.sql`.
- Flasherpagina vernieuwd met automatische ophaling van het tijdelijke WiFi-wachtwoord na installatie, kopieerknop, afdrukbaar label en uitgebreide Nederlandstalige stappen.

## `OTN-1.2.0` (stable)

- SHA-256-verificatie met vastgehouden laatste byte op ESP8266 pull-OTA zodat een afgekeurde image nooit geactiveerd wordt.
- Unieke ESP32 chip-ID (`ESP.getEfuseMac() >> 16`) en `ScopedWdtPause` rond trage netwerkaanroepen.
- GPIO-pin whitelist per hardwaretype (blokkeert flash-/UART-/USB-pinnen en `SDA == SCL`).
- `esp8266_1m` zonder OTA vanwege 1 MB flashruimte.
- Release-workflow uitgebreid met tag/versie-controle, 6 uur retry bij mislukte updatecheck en automatische promotie van nieuwere stable releases naar het beta-kanaal.
- Wachtwoord-wisknoppen (open WiFi / admin), fixes voor dubbele auth-responses, AP-reconnect bij WiFi-hapering en `DiagLog::lastError()`.

## `OTN-1.1.5` (stable)

- Vernieuwde handleiding en online flasherpagina voor niet-technische gebruikers (duidelijk 5-stappenplan, Microsoft Edge, losse footer).
- Tabblad **Hulp** toegevoegd in de webinterface met offline SVG-aansluitschema's voor DS18B20, DHT22 en BMP280.
- `device_id` automatisch afgeleid uit het chip-id; `API-key` duidelijk als optioneel gemarkeerd.

## `OTN-1.1.0` (stable)

- Automatische updatecontrole voor zowel `stable` als `beta` kanalen (instelbaar `1–93` dagen, standaard 21 dagen, uit te schakelen via vinkje — altijd alleen melden, nooit automatisch installeren).
- Eén-klik **OK – installeer** direct in de webinterface met HTTPS en SHA-256-controle.
- Optionele header `X-Update-Available` naar de eigen API (standaard uit).
- Ondersteuning voor **BMP280** (I2C, temperatuur + luchtdruk) naast DS18B20 en DHT22.

## `OTN-1.0.0` (stable)

- Eerste stabiele release van **OpenTempNode** voor ESP8266 (NodeMCU/D1 mini, 1 MB), ESP32 en ESP32-S3.
- Ondersteuning voor DS18B20 en DHT22/AM2302 met Sensor.Community v1 JSON-compatibiliteit.
- Configureerbare HTTP/HTTPS-API met strikte TLS-certificaatvalidatie, optionele API-key en HMAC-SHA256.
- Offline-first webinterface, captive portal, LittleFS opslag, GitHub Actions CI en online browser-flasher via GitHub Pages.
