# Architectuurnotities

Clean-room C++ implementatie (MIT) zonder code uit `opendata-stuttgart/sensors-software`.

## Structuur (bijgewerkt t/m `OTN-2.0.1`)

- `src/app/`: Niet-blokkerende `millis()`-state machine, overflow-safe monotone `UptimeClock` (`uptime_clock.h`), lichtgewicht heap-watermark diagnostiek (`min_free_heap` / `min_max_alloc`), vast meetschema (`interval_scheduler.h`), asynchrone `Test API-verzending` (uitgevoerd vanuit `loop()`), watchdog, `serial_cmd.*` (`OTN?AP` → `OTN:AP {...}` alleen over USB-serieel; op `esp32s3` op zowel `Serial` als `Serial0`), loopstatistieken (`samples`, `min_micro`, `max_micro`), epoch-gebaseerde updatecontrole (`1–93` dagen met chip-id jitter, 6 uur retry bij fout, nooit automatisch installeren) en ESP32 OTA health-check.
  - Zie [Meten en verzenden](#meten-en-verzenden-otn-153) voor het meetschema en de meetbuffer.
- `src/ota/`: `semver.*` (overflow-safe pure C++ SemVer 2.0.0 comparator + manifest-URL resolver), `fw_image_check.*` (36-byte header- & flashgroottevalidatie + SHA-256 hex check) , `ota_signature.*` (ECDSA P-256-controle van v2-manifesten en van het ondertekende blok in elke `.bin`) `portal_update.*` (updateverzoek van de server, zie [hieronder](#verzoeken-en-verslagen-van-de-portal-otn-200)) en `ota_health.h` (beslissing bevestigen/terugdraaien na een update). Zie [ota-ondertekening.md](ota-ondertekening.md).
- `src/sensors/`:
  - `temp_filter.*`: Pure C++ validatie & min/max-statistieken voor DS18B20, DHT22 en BMP280.
  - `reading_history.*`: het verloop als gemiddelden per kwartier. Zie [Verloop](#verloop-otn-200).
  - `bmp280_driver.*`: Compacte zero-dependency Bosch I2C-driver (auto `0x76`/`0x77`, leest bij een `BME280` (`0x60`) ook de luchtvochtigheid).
  - `temp_service.*`: Geïntegreerde uitlezing via `OneWireNg` / `DSTherm` (DS18B20), `DHTesp` (DHT22) en `Bmp280Driver` (BMP280).
- `src/telemetry/`: `api_response.*` (pure C++ classificatie van HTTP `200/201/204/400/401/403/404/408/429/500/502/503` + DNS/connect/TLS/time-out, bereikbaarheid en retry-backoff `5→15→30→60→300s` met jitter), `payload_builder.*` (Sensor.Community v1 JSON voor DS18B20, DHT22 en BMP280 + `formatCompatSensorHeader`) + `telemetry_client.*` (`bearer` en `hmac_only`-modus; `hmac_only` vereist apart `hmac_secret`).
- `src/telemetry/` (vanaf `OTN-1.5.3`): `telemetry_buffer.*` (optionele RAM-ringbuffer) en `http_worker.*` (één verzoek tegelijk; op ESP32 in een eigen FreeRTOS-taak).
- `src/security/`: `ecdsa_p256.*` (BearSSL of PSA Crypto), `base64.*`, `http_auth.*` (HTTP Digest met bescherming tegen herhaling), `login_guard.*` (inlogblokkade per IP-adres) en pure C++ SHA-256 (roterend `w[16]`-schema voor lagere stackdruk) & HMAC-SHA256 (FIPS 180-4 / RFC 4231), `buildHmacSigningInputForMode()` (`bearer`: `ts.body`; `hmac_only`: `ts.device_id.body`), `formatRandomApPassword()` (10-teken wachtwoord uit hardware-TRNG) + constant-time vergelijking.
- `src/config/`: `config_schema.*` (explicit `config_version: 1`, veilige export zonder geheimen, strenge importvalidatie die geheimen en huidige config bij fouten behoudt, optionele externe DNS-servers, sensorcalibratie-offsets `temp_offset_c` / `hum_offset_pct` / `pres_offset_hpa`, GPIO-pin whitelist per hardwaretype, `SDA != SCL`, `ap_password` flash-only) + `config_store.*` (zie [Instellingen opslaan](#instellingen-opslaan-otn-154)).
- `src/network/`: `wifi_machine.*` (alle beslissingen over verbinden, hotspot en scannen; pure C++, getest met een nagebootste radio), `arduino_wifi_radio.*` (enige bestand dat de WiFi-bibliotheek aanroept), `network_manager.*` (koppelt beide aan de rest) en `wifi_util.*` (validatie, scanresultaten). Zie [WiFi en hotspot](#wifi-en-hotspot-otn-154).
- `src/app/`: naast de hoofdlus `portal_config.*` (instellingen en herstart op verzoek van de server, elk verzoek één keer, ook na een herstart), `status_led.h` (welk knippersignaal wanneer; pure C++) en de verzoeken om een update staan in `src/ota/portal_update.*`.
- `src/web/`: Synchrone `ESP8266WebServer` / `WebServer`, `PROGMEM` HTML/CSS/JS (*Overzicht*, *Instellingen*, *Onderhoud*, *Installatiecontrole* en het startscherm; elk invoerveld heeft de naam van de instelling als id, zodat laden en opslaan voor alle instellingen dezelfde code gebruikt), verplicht beheerwachtwoord afgedwongen in de API (`HTTP 428` op alle beheerroutes zolang `admin_password` leeg is; eenmalig in te stellen via `POST /api/setup` en niet meer te wissen via `POST /api/config`).
- `src/hal/`:
  - `esp8266/`: BearSSL op **160 MHz** (`board_build.f_cpu = 160000000L`), `CertStore` in LittleFS vanuit `PROGMEM` (automatische fallback/bundel met 7 Root CA's), heap-gealloceerde `WiFiClientSecure`/`HTTPClient` en scratch-buffers om de 4 KB `cont`-stack te sparen, `TlsWdtGuard`, MFLN-resultaat per host 24u gecached + `4096 B` fallback indien `maxBlock >= 24000`, `os_get_random()` hardware-RNG, volledige cipher suites incl. ECDSA/GCM, RTC crash-breadcrumb op offset `64` (buiten `eboot_command` in `0..31`), GET-limiet `4096 B`, pull-OTA met verplichte HTTPS + SHA-256 waarbij de laatste byte wordt vastgehouden (zie `piece_download.h`). `esp8266_1m` heeft OTA uitgeschakeld (`OTN_DISABLE_OTA=1`).
  - `esp32/`: mbedTLS (pinned op `espressif32@9.0.0`), `esp_fill_random()` hardware-TRNG na RF-activatie, `esp_read_mac()` fallback in `getMacString()`, `ScopedWdtPause`, `WiFiClient`/`WiFiClientSecure` vóór `HTTPClient`, unieke chip-ID uit `ESP.getEfuseMac() >> 16`, dual-slot OTA (`ota_0`/`ota_1`), uitgestelde rollback-bevestiging.

## WiFi en hotspot (`OTN-1.5.4`)

`WifiMachine` is de enige die verbindt; de automatische herverbinding van de WiFi-SDK staat uit. Alleen WiFi-koppeling en een geldig IP-adres tellen. Uitval van internet, NTP of de API opent dus nooit de hotspot.

| `wifi_phase` | Betekenis |
| :--- | :--- |
| `not_configured` / `setup_ap` | Geen WiFi ingesteld; de setup-hotspot staat aan |
| `connecting` / `waiting_ip` | Zoeken en aanmelden (20 s) / wachten op DHCP (samen 30 s) |
| `connected` / `lost` | Verbonden / net verbroken, nieuwe poging binnen 1 s |
| `fallback_ap` | 25 s zonder verbinding: nood-hotspot aan, pogingen met oplopende pauze (15 s tot 5 min, met spreiding) |
| `reconnecting` | WiFi-poging terwijl de hotspot aan blijft |
| `ap_session` | Iemand beheert het apparaat via de hotspot; pogingen wachten |
| `testing` / `restoring` | Gewijzigde WiFi-gegevens proberen / terug naar de vorige |

- **Beheersessie:** een echte actie via de hotspot stelt WiFi-pogingen uit tot 3 minuten na de laatste actie, en hooguit 30 minuten in totaal. Een telefoon die alleen verbonden is, telt na 1 minuut niet meer mee.
- **Hotspot sluiten:** pas na 30 s stabiele verbinding. Is er nog iemand op de hotspot, dan blijft hij 2 minuten na de laatste actie open (maximaal 15 minuten), zodat het nieuwe adres te lezen is.
- **Hotspot start niet:** nieuwe pogingen met pauzes van 5 s tot 5 min. Na drie mislukte starts wordt de radio eerst uitgezet. Het verbinden met WiFi gaat ondertussen door.
- **WiFi wijzigen:** nieuwe gegevens worden pas opgeslagen als ze werken. Anders komt het vorige netwerk terug. Een gewone storing wist nooit instellingen.
- **Scannen** gebeurt op de achtergrond, nooit tijdens een HTTP-verzoek, en stopt uiterlijk na 15 s.
- **Eén radio:** de hotspot volgt altijd het kanaal van de WiFi-verbinding. Bij een WiFi-poging of scan kan een telefoon de hotspot daarom even kwijtraken.

**Externe DNS-servers** (`dns_external`, standaard uit). Met het vinkje aan gebruikt het apparaat alleen `dns_server_1` en `dns_server_2` (ingevuld: Quad9, `9.9.9.9` en `149.112.112.112`). Er is geen stille terugval op de router. DHCP kan de instelling bij verlenging overschrijven; de firmware controleert dat elke seconde en vlak vóór elk verzoek. Gewone DNS is niet versleuteld: het vinkje bepaalt wie de vragen beantwoordt, maar verbergt ze niet voor het netwerk.

## Instellingen opslaan (`OTN-1.5.4`)

1. De nieuwe instellingen gaan naar `/config.json.tmp` en worden teruggelezen en vergeleken.
2. Een geldige `/config.json` wordt de back-up `/config.bak`; daarna krijgt het tijdelijke bestand de naam `/config.json`.
3. Pas als dat gelukt is, gaat het apparaat de instellingen gebruiken. Mislukt het, dan blijven de oude actief en meldt de webinterface dat.

Bij het starten wordt de eerste geldige van `/config.json` en `/config.bak` gebruikt. Ongewijzigde instellingen worden niet opnieuw geschreven. De tests onderbreken de stroom na elke afzonderlijke bestandsbewerking. Een configuratie van `OTN-1.5.3` werkt ongewijzigd; teruggaan kan ook, dan vervalt alleen de DNS-keuze.

## Meten en verzenden (`OTN-1.5.3`)

**Meetschema.** `IntervalScheduler` houdt een vast raster aan: eerste meting + n × interval, gerekend met de monotone `millis()` (veilig bij de overloop na 49,7 dagen). Een late meting verschuift de volgende niet. Gemiste momenten worden overgeslagen en geteld (`missed_measurements`), nooit in een reeks ingehaald. Na een sensorfout volgt elke 30 seconden een extra poging, zonder het raster te verschuiven. Opslaan van instellingen start het schema opnieuw.

**Verzenden.** Er loopt hoogstens één verzoek tegelijk.

| | ESP32 / ESP32-S3 | ESP8266 |
| :--- | :--- | :--- |
| Verzoek naar de API | Eigen taak; meten en webinterface lopen door | Blokkeert de hoofdlus, hooguit zo lang als DNS, verbinding en time-out duren |
| Meting tijdens een verzoek | Op tijd | Direct daarna; het raster blijft gelijk |

Een updatecontrole, installatie of WiFi-scan wacht op een lopend verzoek (`409`), zodat er nooit twee TLS-verbindingen tegelijk open zijn. Lukt het starten van de ESP32-taak niet, dan verzendt het apparaat vanuit de hoofdlus en toont `tx_background: false`. Een antwoord op een verzoek met inmiddels gewijzigde API-instellingen telt niet meer mee. `Retry-After` van de server (in seconden) wordt gevolgd tot maximaal 1 uur.

De ESP8266 heeft één kern en te weinig RAM voor een tweede TLS-stack. Zet daar een korte HTTP time-out als de webinterface tijdens storingen vlot moet blijven. Een updatecontrole en een OTA-download blokkeren op alle borden de hoofdlus.

**Meetbuffer** (`buffer_enabled`, standaard uit). Mislukt een verzending, dan blijft de meting met haar oorspronkelijke tijd in het werkgeheugen.

| Bord | Metingen | Bij 15 minuten | RAM (alleen als de buffer aan staat) |
| :--- | ---: | ---: | ---: |
| ESP32 / ESP32-S3 | 288 | 72 uur | 5,8 KB |
| ESP8266 4 MB | 96 | 24 uur | 1,9 KB |
| ESP8266 1 MB | 24 | 6 uur | 0,5 KB |

- De nieuwste meting gaat altijd voor. Oude metingen volgen één voor één met een pauze van 2 s (ESP32) of 5 s (ESP8266), en alleen zolang nieuwe metingen aankomen.
- Is de buffer vol, dan vervalt de oudste meting (`buffer_dropped`).
- Elk verzoek, ook een herhaling, krijgt een verse HMAC en tijdstempel.
- Metingen van vóór de eerste tijdsynchronisatie krijgen achteraf de juiste tijd via de uptime. Herstart het apparaat vóór die synchronisatie, dan is de meettijd niet meer te bepalen: ze vervallen, zichtbaar in `buffer_dropped` en het logboek. Er worden geen tijden verzonnen.
- Weigert de server een oude meting met `400`, `413` of `422`, dan vervalt alleen die meting.
- Flash wordt alleen beschreven bij een **geplande** herstart (één bestand, eenmalig teruggelezen). Dat bestand is gebonden aan het `device_id` en heeft een controlesom.
- **Geen leveringsgarantie.** Stroomuitval of een crash wist de buffer. Raakt het antwoord van de server zoek, dan wordt dezelfde meting opnieuw gestuurd; de server kan dat herkennen aan `chip_id` + `measured_at`.
- Zonder buffer is het gedrag zoals voorheen: na een storing wordt één verse meting gestuurd.

**Herstart bij storingen.** Na 24 mislukte *verbindingen* op rij herstart het apparaat één keer, als het de server sinds de start al eens had bereikt. Een HTTP-antwoord zoals `500` telt niet mee: dan werkt het netwerk en lost een herstart niets op. Een verzoek dat na 7 minuten nog niet terug is, leidt ook tot een herstart.

## Verloop (`OTN-2.0.0`)

`ReadingHistory` (`src/sensors/reading_history.*`) bewaart per kwartier het gemiddelde van de temperatuur en van de tweede waarde (vochtigheid of druk) in een vaste ringbuffer van 4 bytes per kwartier.

| | Kwartieren | Periode | RAM |
| :--- | :---: | :---: | :---: |
| ESP32 / ESP32-S3 | 672 | 7 dagen | 2,7 KB |
| ESP8266 | 96 | 24 uur | 0,4 KB |

- **Tijd:** de buffer rekent met de uptime en werkt dus ook zonder kloktijd. De webpagina rekent terug vanaf het moment van ophalen.
- **Herstart:** vóór een geplande herstart of update gaat het verloop één keer naar `/history.dat` (met SHA-256). Na de start wordt het teruggezet zodra de klok gelijk loopt, op een kwartier nauwkeurig, en daarna gewist. In normaal bedrijf wordt er niets naar flash geschreven; bij stroomuitval is het verloop weg.
- **Ander sensortype:** het verloop begint opnieuw. **Fabrieksinstellingen** wissen ook `/history.dat`.

| Route (inloggen verplicht) | Antwoord |
| :--- | :--- |
| `GET /api/history` | `temp_centi` (0,01 °C) en `second_deci` (0,1 % of 0,1 hPa), van oud naar nieuw; `null` is een kwartier zonder meting. Het laatste element is het lopende kwartier, `current_slot_age_sec` geleden begonnen. |

## Reserve-WiFi (`OTN-2.0.0`)

Met `wifi2_enabled` wisselt `wifi_machine.*` van netwerk na elke mislukte poging, en ook als een verbinding binnen 30 s weer wegvalt. De nood-hotspot opent dan na 45 s in plaats van 25 s, zodat beide netwerken aan de beurt komen. Op het reservenetwerk probeert het apparaat het gewone netwerk na 10 minuten, en daarna steeds met een dubbele pauze tot hooguit 6 uur; nooit tijdens een verzending, een scan of met een open hotspot. Een test van nieuwe WiFi-instellingen gebruikt alleen het netwerk dat wordt getest.

## Verzoeken en verslagen van de portal (`OTN-2.0.0`)

Velden en regels staan in [portal-koppeling.md](portal-koppeling.md).

- **Eerst weten of de server het kent:** `PortalConfig` onthoudt in `/portal.json` welke velden de server in `accepts` heeft genoemd. Zonder die melding is de payload gelijk aan die van `OTN-1.5`, ook met de vinkjes aan. Andere servergegevens wissen dit weer.
- **Omvang** op de ESP8266: `health` voegt ongeveer 230 bytes toe aan een bericht van ruim 430 bytes, `config` ongeveer 45. Het geheugen daarvoor is alleen tijdens het opstellen en verzenden in gebruik.
- **Gezondheid** (`health_enabled`): gaat mee met actuele metingen. Bij een sensorfout gaat er hooguit één bericht zonder meting per meetinterval uit. Dat telt niet mee voor de foutentellers of de geplande herstart.
- **Updates** (`portal_updates_enabled`, alleen ESP32 en ESP32-S3; `OTN_PORTAL_UPDATES` laat de functie op de ESP8266 weg): `PortalUpdate` leest het verzoek uit het antwoord en bewaart de toestand in `/update.json`, vóór elke poging en vóór de herstart. Zo leidt firmware die vastloopt niet tot een eindeloze reeks pogingen. De installatie zelf gebruikt dezelfde controle van manifest, handtekening, SHA-256 en grootte als de knop *Installeer update*. Schrijven naar flash gebeurt alleen rond een verzoek. **Fabrieksinstellingen** wissen ook `/update.json`.

**mDNS** draait alleen op ESP32 en ESP32-S3. Op ESP8266 zou de responder geheugen kosten dat TLS nodig heeft.

## Beveiligings- & CA-notities

- Geen hardcoded domeinen, API-paden of API-keys in firmwarecode.
- Zie [`SECURITY.md`](../SECURITY.md) voor het volledige beveiligingsmodel (incl. restrisico's van de lokale webinterface en plaintext HTTP API-credentials) en [`docs/foutcodes.md`](foutcodes.md) voor de centrale foutcodetabel.
- `hal_esp8266.cpp` en `hal_esp32.cpp` lezen HTTP-responses stream-begrensd via `BoundedStringStream` + `http.writeToStream()` (voorkomt OOM bij grote chunked responses).
- `ConfigStore` vervangt `/config.bak` alleen door een `/config.json` die geldig is, zodat een beschadigd bestand nooit de goede back-up overschrijft.
- **Root CA-bundel (7 anchors):** TLS faalt gesloten zonder NTP-tijd of geladen Root CA's. `certs/update_certs.py` haalt **7 Root CA's** op: Let's Encrypt Generation X & Y (`ISRG Root X1`, `X2`, `YR`, `YE`), `DigiCert Global Root G2`, en Sectigo's `USERTrust RSA` + `R46` (deze laatste twee met gepinde SHA-256 fingerprint-verificatie).
- **Standaard OTA manifest-URL:** `https://laav.github.io/OpenTempNode/ota` staat standaard ingevuld voor zowel `stable` als `beta` (ook bij upgrades vanaf oudere configs met een leeg veld). Gebruikers kunnen die URL desgewenst aanpassen of de updatecontrole uitschakelen via het vinkje.
- **Vaste regel voor beta-releases (`OTN_DEBUG_LOG`):** Iedere prerelease (`-alpha`/`-beta`/`-rc`) **moet** `-D OTN_DEBUG_LOG=1` inschakelen in `platformio.ini` (uitgebreide sensor-/HTTP-/OTA-/heap-/stack-logging op de pagina *Systeem*, RTC/flash pre-TX snapshot en `OTN:RESETINFO`, zonder ooit wachtwoorden of sleutels te loggen). Stable releases (zoals `OTN-1.2.2`) houden `OTN_DEBUG_LOG` uit. `.github/workflows/release.yml` dwingt dit automatisch af.
- **Andere CA gebruiken (bijv. Google Trust Services of eigen interne CA):** Eigen API's achter een CA buiten deze 7 bundels worden geweigerd om TLS-validatie strikt te houden. Voeg de ontbrekende Root CA toe aan `certs/update_certs.py` en bouw opnieuw, **of** plaats op ESP8266 een LittleFS BearSSL `CertStore` (`/certs.idx` + `/certs.ar`) — de firmware laadt die automatisch bij voorrang boven de ingebouwde bundel.
- **ESP32 chip-ID migratie (`OTN-1.2.0`):** Oudere versies lazen alleen de onderste 32 bits van `ESP.getEfuseMac()` (3 OUI-bytes + 1 toestelbyte). Vanaf `OTN-1.2.0` wordt `mac >> 16` gebruikt zodat alle 3 unieke NIC-bytes meedoen. Een al in `config.json` opgeslagen `device_id` blijft bij updaten ongewijzigd.
- **1 MB flash (`esp8266_1m`):** De firmware (~583 KB) past niet tweemaal binnen `eagle.flash.1m256.ld`; daarom is OTA (pull én upload) uitgeschakeld. Updaten gaat via USB.
- Pull-OTA downloadt op ESP32/ESP32-S3 het losse app-image (`opentempnode-esp32dev.bin` / `opentempnode-esp32s3.bin`), niet `-merged.bin`.
- Pull-OTA op ESP8266 (vanaf `OTN-1.5.5`, `src/hal/piece_download.h`) vraagt de firmware met HTTP `Range` in stukken op. Een versleuteld blok (TLS-record) kan 16 KB groot zijn en moet in zijn geheel in de ontvangstbuffer van 2 tot 4 KB passen; een klein antwoord past altijd. Zonder MFLN is een stuk 1 tot 3 KB, met MFLN 8 KB. Na een onderbreking gaat de download verder bij de laatst ontvangen byte, met hooguit vijf mislukte pogingen achter elkaar. SHA-256 en grootte worden over het hele bestand gecontroleerd. Een server zonder `Range` stuurt het hele bestand, zoals vóór `OTN-1.5.5`.
- ESP8266 heeft geen hardware flash-encryptie en geen dual-slot OTA-rollback.
- Latere optie (buiten `OTN-1.2.0`): admin-wachtwoord op afstand roteren via geverifieerde HTTPS-API response.
