# Beveiligingsbeleid (Security Policy)

## Ondersteunde versies

| Versie | Beveiligingsupdates |
| :--- | :--- |
| **`OTN-2.0.x`** | Actief ondersteund (huidige release: `OTN-2.0.1`) |
| `OTN-1.5.x` en ouder | Niet meer actief ondersteund: werk bij naar `OTN-2.0.1` |

## Kwetsbaarheden melden

Heb je een beveiligingsprobleem ontdekt in OpenTempNode? Meld dit **niet** in een publieke GitHub Issue met exploit-details, maar open bij voorkeur een privé *Security Advisory* via GitHub (**Security → Report a vulnerability**). Vermeld:
- Getroffen firmwareversie (`OTN-x.y.z`) en hardwaretype (`esp8266-nodemcu`, `esp8266-1m`, `esp32`, `esp32-s3`).
- Korte reproductiebeschrijving en eventuele impact.

## Beveiligingsmodel & bekende restrisico's

### 1. API-communicatie (HTTPS vs. HTTP)
- **Aanbevolen:** gebruik altijd **HTTPS (poort 443)** met strikte certificaatvalidatie (BearSSL/mbedTLS, 7 gepinde/geverifieerde Root CA's, géén `setInsecure()` fallback).
- **Restrisico HTTP:** om backwards compatibility met bestaande lokale/legacy installaties te behouden, blijft plain `HTTP` configureerbaar. In `bearer`-modus worden `Authorization: Bearer` en `X-API-Key` over HTTP **onversleuteld** verzonden. De webinterface toont hier sinds `OTN-1.5.1` een waarschuwing voor (`warn_plaintext_api_creds`). Gebruik op een onversleutelde verbinding bij voorkeur uitsluitend `hmac_only` (met apart `hmac_secret`) of schakel over op HTTPS.
- **HMAC fail-closed:** in zowel `hmac_only` als `bearer` met `api_hmac = true` worden sinds `OTN-1.5.0` geen ongesigneerde verzoeken verstuurd wanneer NTP-tijd (`-203`) of een sleutel (`-204`/`-202`) ontbreekt.

### 2. Lokale webinterface (HTTP Digest)
- **Inloggen:** sinds `OTN-1.5.3` vraagt de webinterface om HTTP Digest (RFC 7616, MD5, `qop=auth`). De browser bewijst dat hij het wachtwoord kent zonder het te versturen, en een onderschept verzoek kan niet opnieuw worden gebruikt.
- **Basic blijft geaccepteerd** als een script dat uit zichzelf meestuurt (bijvoorbeeld `curl -u`), zodat bestaande scripts blijven werken. Zo'n script verstuurt het wachtwoord wél leesbaar; gebruik liever `curl --digest`.
- **Restrisico's zonder HTTPS:**
  - De inhoud van pagina's en instellingen is leesbaar voor wie het netwerk afluistert. Een nieuw wachtwoord of een nieuwe API-key gaat bij het **opslaan** leesbaar over het netwerk.
  - Wie het inloggen afluistert, kan een zwak wachtwoord offline proberen te raden. Kies een lang, uniek wachtwoord.
  - Een actieve aanvaller op hetzelfde netwerk kan de pagina aanpassen.
- **Aanbeveling:** plaats sensoren op een gescheiden IoT-VLAN of vertrouwd netwerk, zet nooit port-forwarding naar poort 80 open en wijzig geheimen bij voorkeur via de WPA2-hotspot.
- **Waarom geen lokale HTTPS?** Onderzocht en uitgesteld:
  - ESP8266: een TLS-server heeft per verbinding circa 6–22 KB aaneengesloten RAM nodig naast de uitgaande TLS-verbinding. Dat is niet betrouwbaar beschikbaar.
  - ESP32: de gebruikte `WebServer` ondersteunt geen TLS. Een tweede webserver vergroot de firmware, terwijl het OTA-slot al voor circa 86% vol is.
  - Op alle borden geeft een zelfondertekend certificaat een browserwaarschuwing. Die leert gebruikers waarschuwingen weg te klikken en stopt een actieve aanvaller niet.
- **Overige maatregelen:** verplicht beheerwachtwoord afgedwongen in de API (`HTTP 428`), inlogblokkade per IP-adres (`HTTP 429` + `Retry-After`) met daarnaast een grens voor alle onbekende adressen samen, zodat één apparaat niet alle beheerders kan buitensluiten, strikte `Origin`/`Referer` CSRF-controle, `X-Frame-Options: DENY`, `Referrer-Policy: no-referrer`, `X-Content-Type-Options: nosniff` en `Cache-Control: no-store`. Inloggen werkt ook zonder internet en zonder juiste tijd.

- **Eerste installatie:** zolang er geen beheerwachtwoord is, werkt de webinterface alleen via het IP-adres of de eigen naam van het apparaat. Zo kan een website het apparaat niet via DNS-rebinding instellen.
- **Wachtwoordregels:** een nieuw beheerwachtwoord heeft 8 tot 64 tekens. Een bestaand korter wachtwoord blijft werken tot je het wijzigt.

### 3. Setup-hotspot & USB
- Het noodnetwerk gebruikt WPA2 met een willekeurig 10-teken wachtwoord uit de hardware-TRNG (`os_get_random` / `esp_fill_random`).
- Dit wachtwoord staat uitsluitend op flash en wordt nooit via HTTP-API of web-diagnoselog blootgesteld — alleen lokaal over USB (`OTN?AP`). USB toont altijd het wachtwoord van de hotspot die nu actief is, ook als opslaan op flash mislukt.
- De hotspot is nooit open: zonder geldig WPA2-wachtwoord start hij niet.
- Het diagnosebestand (*Onderhoud → Diagnose downloaden*) bevat alleen vooraf aangewezen velden, zonder wachtwoorden, sleutels, netwerknamen of adressen.

### Naam op het netwerk (mDNS)
- ESP32 en ESP32-S3 melden vanaf `OTN-2.0.0` hun apparaatnaam op het lokale netwerk, zodat `http://<naam>.local` werkt. Iedereen op dat netwerk kan de naam zien. Uitzetten kan onder *Instellingen → Bordje*.
- mDNS kent geen echtheidscontrole: een ander apparaat kan zich met dezelfde naam melden. Gebruik op een netwerk met onbekenden het IP-adres. Inloggen blijft altijd verplicht, ook voor `/api/history`.

### Verzoeken van de server
- De server kan alleen een ander meetinterval, een herstart en een update vragen. Updates kan de server alleen klaarzetten voor een ESP32 of ESP32-S3; op de ESP8266 ontbreekt die functie, omdat die niet vanzelf terug kan. Alles staat standaard aan; de beheerder wijzigt dat onder *Instellingen → Server*. Een verzoek wordt één keer uitgevoerd, met minstens 5 minuten ertussen. Het bordje luistert daarvoor alleen naar een antwoord over HTTPS met een geldig certificaat.
- WiFi, serveradres, wachtwoorden en sleutels zijn op deze manier niet te wijzigen of op te vragen.

### DNS
- Met **Eigen DNS-servers** (standaard uit, Quad9 ingevuld) bepaalt de router niet meer welke DNS-server antwoordt. De vragen zelf zijn **niet versleuteld** en dus leesbaar en vervalsbaar op het netwerk. De bescherming tegen een verkeerd adres blijft de TLS-certificaatcontrole; gebruik daarom HTTPS.

### 4. Firmware-updates (OTA) & digitale ondertekening
- Sinds `OTN-1.5.3` worden manifesten en geüploade firmware alleen geaccepteerd met een geldige **ECDSA P-256**-handtekening van een sleutel in `include/ota_trusted_keys.h`. Zie [docs/ota-ondertekening.md](docs/ota-ondertekening.md) voor formaat, sleutelbeheer, rotatie en herstel.
- Pull-OTA vereist daarnaast **HTTPS**, verbiedt redirects bij de download, en controleert SHA-256, grootte en de 36-byte ESP-imageheader. Op ESP8266 wordt de laatste byte pas na een geslaagde controle geschreven.
- **Restrisico's:** wie de private sleutel van een vertrouwde sleutel bezit, kan geldige updates maken; een beheerder kan een oudere ondertekende versie terugzetten; USB kent geen handtekeningcontrole; en de eerste overstap vanaf `OTN-1.5.2` of ouder wordt nog door de oude firmware gecontroleerd.
- **Updateverzoek van de server** (alleen ESP32 en ESP32-S3, standaard aan): de server mag alleen een versie noemen, en alleen over HTTPS. Adres, hash en handtekening komen uit het ondertekende manifest van het kanaal dat op het apparaat is ingesteld; een oudere versie wordt geweigerd. Wie de server overneemt, kan dus wel het moment van een echte update bepalen, maar geen eigen firmware installeren.
- **Hardwareverschil:** ESP8266 kent geen hardware Secure Boot, flash-encryptie of dual-slot rollback; voor nieuwe kritische installaties raden we ESP32-S3 aan.

### 5. Supply chain, CA-bewaking & SBOM
- Release-artefacten staan in `SHA256SUMS.txt`, ondertekend als `SHA256SUMS.txt.sig`. Ondertekenen gebeurt in een aparte job zonder buildtools.
- Alle PlatformIO-bibliotheken en platforms zijn exact gepind in `platformio.ini`.
- `tools/check_ca_expiry.py` controleert bij elke CI- en release-run de vervaldata van alle 7 Root CA's (waarschuwing `< 365` dagen, fout `< 180` dagen).
- `tools/generate_sbom.py` genereert automatisch een **CycloneDX 1.5 SBOM** (`sbom.cdx.json`) als CI-artefact en release-asset.
- `tools/check_deps.py` rapporteert (read-only) eventuele verouderde dependencies zonder automatische upgrades.
