# OTA-ondertekening, rollback en herstel

Sinds `OTN-1.5.3` installeert de firmware alleen updates die ondertekend zijn met een sleutel die in de firmware zelf staat. Dit geldt voor het ophalen van updates (pull-OTA) én voor het uploaden van een `.bin` in de webinterface. Zonder geldige handtekening wordt niets geactiveerd en er is geen terugval naar ongetekende updates.

## Wat wordt gecontroleerd

| Route | Controle |
| :--- | :--- |
| Pull-OTA | Handtekening van `<kanaal>-v2.json` (versie, kanaal, URL, SHA-256 en grootte per bordje), daarna SHA-256 en grootte van de download. De versie moet nieuwer zijn. Een apparaat op `stable` weigert een `beta`-manifest. |
| Upload in de webinterface | Imageheader, daarna het ondertekende blok van 160 bytes aan het eind van de `.bin` (bordje, versie, grootte en SHA-256 van de firmware). |
| USB | Geen handtekeningcontrole. Dit is de herstelroute voor wie het bordje in handen heeft. |

- **Algoritme:** ECDSA P-256 met SHA-256, uitgevoerd door BearSSL (ESP8266) of PSA Crypto/mbedTLS (ESP32 en ESP32-S3). Er zijn geen extra bibliotheken nodig.
- Een oudere, *ondertekende* versie uploaden blijft mogelijk. Er is dus geen bescherming tegen een bewuste downgrade door een beheerder.
- `esp8266_1m` heeft geen OTA. Dat bordje controleert wel de handtekening van het manifest voordat het een nieuwe versie meldt.
- Dit is geen Secure Boot: wie fysiek bij het bordje kan, kan via USB andere firmware plaatsen.

### Manifest v2

De handtekening (Base64, ASN.1 DER) staat in `signature_ecdsa_p256_sha256` en dekt de compacte JSON met precies deze velden en volgorde: `schema`, `version`, `channel`, `issued_at`, `key_id`, `builds` (gesorteerd op bordje, elk met `url`, `sha256`, `size`). Andere velden worden genegeerd.

### Blok aan het eind van een `.bin`

| Offset | Bytes | Inhoud |
| ---: | ---: | :--- |
| 0 | 8 | `OTNSIG1\0` |
| 8 | 24 | sleutel-id |
| 32 | 24 | bordje |
| 56 | 32 | versie |
| 88 | 4 | grootte van de firmware (little endian) |
| 92 | 4 | nul |
| 96 | 64 | handtekening `r‖s` over de eerste 96 bytes plus de SHA-256 van de firmware |

## Sleutels

| Sleutel | Plaats |
| :--- | :--- |
| Publieke sleutels | `include/ota_trusted_keys.h` |
| Actieve private sleutel | Alleen als GitHub-secret `OTA_SIGNING_KEY_PEM`, plus een eigen offline kopie |
| Private reservesleutel | Alleen offline, nooit in GitHub |

Private sleutels horen nooit in de repository, een chat, een buildlog of een issue. Het releaseproces ondertekent in een aparte job waarin geen buildtools of gedownloade pakketten draaien. Ontbreekt de sleutel, of hoort hij niet bij een vertrouwde publieke sleutel, dan stopt de release voordat er iets wordt gepubliceerd.

**Sleutels maken:** open `tools/ota-sleutelgenerator.html` lokaal in een browser. De pagina werkt offline en verstuurt niets.

### Een versie uitbrengen

1. Werk `fw_version`, `flasher/manifest.json` en `CHANGELOG.md` bij en merge die wijzigingen. Er wordt dan nog niets gepubliceerd.
2. Open een release-PR die alleen de versie in het bestand `RELEASE` wijzigt. Merge die als om deze versie is gevraagd en alle automatische controles zijn geslaagd. De releasetekst komt uit `CHANGELOG.md`; zonder tekst stopt de release.
3. De workflow *Release* controleert versie en sleutel, bouwt, test, ondertekent, maakt de tag en publiceert de release en de flasherpagina. Een versie die al bestaat, wordt nooit opnieuw gepubliceerd.

Een release publiceren via de GitHub-pagina (met een nieuwe tag) werkt ook nog. Wie op `main` kan mergen, kan ondertekende firmware uitbrengen: houd die toegang beperkt.

**Extra bescherming (aanbevolen):** zet het secret in een GitHub Environment met verplichte goedkeuring en noem die environment in de jobs `check-signing-key` en `release` van `release.yml`.

### Geplande rotatie

1. Maak een nieuw reservepaar en zet de publieke sleutel als extra regel in `include/ota_trusted_keys.h`.
2. Breng een release uit, nog ondertekend met de huidige sleutel.
3. Wacht tot alle apparaten deze release hebben. Vervang daarna het secret door de private reservesleutel; het releaseproces kiest zelf de bijbehorende sleutel-id.
4. Zet de oude sleutel in een latere release op `revoked = true`.

### Sleutel gelekt of kwijt

1. Zet de reservesleutel in het secret `OTA_SIGNING_KEY_PEM`.
2. Zet de gelekte sleutel op `revoked = true`, voeg een nieuwe reservesleutel toe en breng een release uit.
3. Apparaten zonder die update blijven de gelekte sleutel vertrouwen: een apparaat kan een intrekking alleen via een update leren. Werk ze zo snel mogelijk bij.

Zijn beide private sleutels kwijt, dan is bijwerken alleen nog via USB mogelijk.

### Eigen builds en eigen OTA-server

Een eigen build accepteert alleen updates van de sleutels in jouw kopie van `include/ota_trusted_keys.h`. Vervang de publieke sleutels door je eigen sleutels en gebruik `tools/ota_sign.py` (`firmware` en `manifest`). Een eigen server die de officiële firmware aanbiedt, moet het officiële ondertekende `stable-v2.json` ongewijzigd aanbieden. Laat een eigen server HTTP `Range` ondersteunen; anders kan een ESP8266 de firmware vaak niet ophalen.

## Overstappen vanaf een oudere versie

| Vanaf | Route |
| :--- | :--- |
| ESP32 / ESP32-S3, `OTN-1.5.2` of ouder | Pull-OTA of upload. Oude firmware leest nog het ongetekende `stable.json`. |
| `esp8266-nodemcu`, `OTN-1.5.0` of ouder | Pull-OTA of upload. |
| `esp8266-nodemcu`, `OTN-1.5.1` en `OTN-1.5.2` | **Alleen upload of USB.** Deze versies melden *Ongeldige manifest JSON* door een fout die in `OTN-1.5.3` is opgelost. |
| `esp8266-nodemcu`, `OTN-1.5.3` en `OTN-1.5.4` | **Upload of USB.** Pull-OTA stopt vaak met *OTA download onvolledig*; opgelost in `OTN-1.5.5`. |
| `esp8266-1m` | USB |

De eerste overstap wordt nog gecontroleerd door de oude firmware, dus zonder handtekening. Wie dat risico niet wil, controleert het bestand zelf (zie hieronder) en gebruikt upload of USB. Instellingen blijven bewaard en de partitie-indeling verandert niet.

**Terug naar `OTN-1.5.2` of ouder** kan alleen via USB, omdat die versies niet ondertekend zijn.

## Controleren of een download echt is

```bash
python3 tools/ota_sign.py verify-file SHA256SUMS.txt      # SHA256SUMS.txt.sig ernaast
sha256sum -c SHA256SUMS.txt --ignore-missing
python3 tools/ota_sign.py verify-firmware --hw esp32 opentempnode-esp32dev.bin
```

De build is reproduceerbaar: CI bouwt elk bordje twee keer en vergelijkt het resultaat. Een zelfgebouwde `firmware.bin` van dezelfde tag is gelijk aan de release-`.bin` zonder de laatste 160 bytes, mits je dezelfde toolversies, dezelfde `SOURCE_DATE_EPOCH` (zie `tools/collect_firmware.sh`), dezelfde Root CA-bundel en hetzelfde projectpad gebruikt.

## Automatisch terugdraaien (ESP32 en ESP32-S3)

Na een update start de nieuwe firmware op proef. Zij wordt pas definitief als zij 60 seconden draait en:

- het bestandssysteem werkt;
- er genoeg aaneengesloten geheugen is voor een TLS-verbinding;
- het apparaat bereikbaar is: verbonden met WiFi, geen WiFi ingesteld, of een beheerder heeft ingelogd.

Lukt dat niet binnen 5 minuten, of start het apparaat vóór de bevestiging opnieuw door een crash, watchdog of stroomuitval, dan start de vorige versie weer. Een defecte sensor of onbereikbare API leidt nooit tot terugdraaien. Is er geen geldige vorige versie, dan blijft de nieuwe actief en ontstaat er geen herstartlus. *Systeem* en het logboek tonen dat een update is teruggedraaid.

Let op: valt de WiFi of stroom vlak na een update uit, dan kan ook een goede update worden teruggedraaid. Installeer hem dan opnieuw.

## Beperkingen van ESP8266

- Er is geen tweede startbare versie en dus geen automatische rollback. Alleen een volledig gecontroleerde update wordt geactiveerd.
- Na de herstart kopieert de bootloader de update naar zijn plaats. Valt de stroom uit tijdens die paar seconden, dan kan herstel via USB nodig zijn.

## Herstel

| Situatie | Oplossing |
| :--- | :--- |
| Update geweigerd | Download de `.bin` voor jouw bordje opnieuw van de officiële release. |
| *Updatemanifest geweigerd* | Controleer de manifest-URL: die moet naar een ondertekend v2-manifest wijzen. |
| Vorige versie draait weer na een update | Bekijk het logboek onder *Onderhoud*, controleer WiFi en probeer opnieuw. |
| Bordje start niet meer | Installeer opnieuw via USB met de flasherpagina, zonder *Erase device* om de instellingen te behouden. |
