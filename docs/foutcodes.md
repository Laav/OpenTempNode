# Overzicht foutcodes – OpenTempNode (`OTN-2.0.0-beta.4`)

Centrale naslaggids voor alle API-, transport-, sensor- en OTA-foutcodes die in `/api/status`, de webinterface (*Overzicht* en *Onderhoud*) en de seriële console voorkomen.

## 1. HTTP-statuscodes (van API-server)

| Code | Type | Permanent? | Retry-gedrag | Betekenis / actie |
| :--- | :--- | :---: | :--- | :--- |
| `200` / `201` / `204` | `none` | – | Normaal interval | Meting geaccepteerd en opgeslagen |
| `400` | `endpoint` | Ja | Regulier interval (min. 300 s) | Aanvraag of JSON-payload geweigerd |
| `401` | `auth` | Ja | Regulier interval (min. 300 s) | Authenticatie mislukt (controleer `API-key` / `hmac_secret`) |
| `403` | `auth` | Ja | Regulier interval (min. 300 s) | Toegang geweigerd door server |
| `404` | `endpoint` | Ja | Regulier interval (min. 300 s) | API-pad niet gevonden (controleer `api_path`) |
| `408` | `timeout` | Nee | `5→15→30→60→300 s` (+ jitter) | Server time-out |
| `422` | `endpoint` | Ja | Regulier interval (min. 300 s) | Meting niet verwerkt door server (controleer sensorregistratie/data) |
| `429` | `rate_limit` | Nee | `60→120→300 s` (+ jitter) | Te veel verzoeken (rate limit) |
| `429` / `503` met `Retry-After` | – | Nee | De gevraagde wachttijd, maximaal 1 uur | Alleen een aantal seconden wordt herkend, geen datum |
| `500` / `502` / `503` | `server` | Nee | `5→15→30→60→300 s` (+ jitter) | Tijdelijke server-/gatewayfout |
| `504` | `timeout` | Nee | `5→15→30→60→300 s` (+ jitter) | Gateway time-out |

## 2. Lokale pre-flight codes (geen netwerkverzoek uitgevoerd)

| Code | Type | Permanent? | Betekenis / actie |
| :--- | :--- | :---: | :--- |
| `-200` | `config` | Ja | API-verzending uitgeschakeld of `api_host` leeg |
| `-201` | `payload` | Ja | JSON-payload kon niet worden opgebouwd |
| `-202` | `config` | Ja | `hmac_only`-modus actief zonder apart `hmac_secret` |
| `-203` | `time_not_synced` | **Nee** | NTP-tijd ontbreekt (vereist voor HMAC). Retry `30→60→120→300 s`, géén reboot-loop |
| `-204` | `config` | Ja | `api_hmac` actief in `bearer`-modus zonder `api_key` of `hmac_secret` (fail-closed) |

## 3. Transport- & TLS-foutcodes

| Code | Type | Betekenis / actie |
| :--- | :--- | :--- |
| `-1` .. `-10` | `dns` / `connect` | Verbindings-, socket- of DNS-fout (zie fouttekst) |
| `-11` | `timeout` | HTTP/TCP read time-out |
| `-100` | `tls` | TLS/certificaatfout of NTP nog niet gesynchroniseerd (strikte validatie; geen `setInsecure()` fallback) |
| `-102` | `connect` | `httpGet()`-antwoord te groot (`> 4096 B`, ook bij chunked encoding) of onvolledig ontvangen (vanaf `OTN-1.5.4` pas na één nieuwe poging) |

**`OTA download onvolledig (… van … B, HTTP …, TLS …)`** (ESP8266, vanaf `OTN-1.5.5`): de firmware kwam na vijf pogingen op hetzelfde punt niet verder. De huidige versie blijft actief. `HTTP` is de laatste code van de server (negatief is een verbindingsfout uit de tabel hierboven). `TLS` is de foutcode van BearSSL: `0` is geen TLS-fout, `6` betekent dat de server een te groot versleuteld blok stuurde.

## 4. Lokale webinterface HTTP-codes

| Code | Betekenis |
| :--- | :--- |
| `400` | Ongeldige invoer, te groot JSON-bestand (`> 512 B` setup / `> 2048 B` config/import) of geen update beschikbaar voor dit bordje |
| `401` | Inloggen vereist (HTTP Digest) |
| `403` | Onjuiste `Origin`/`Referer` (CSRF-beveiliging), setup al voltooid, ontbrekend admin-wachtwoord, of tijdens de eerste installatie geopend via een vreemde hostnaam (gebruik het IP-adres) |
| `409` | Er loopt al een testverzending of WiFi-test, of het apparaat verstuurt net een meting. De webinterface probeert het zelf opnieuw (`Retry-After: 3`) |
| `428` | Eerste installatie nog niet afgerond — stel eerst een beheerwachtwoord in op `/api/setup` |
| `429` | Inlogblokkade na 5 mislukte pogingen vanaf hetzelfde IP-adres (`Retry-After`: `15→30→60→300 s`). Andere beheerders kunnen blijven inloggen |
| `500` | Opslag-/OTA-fout (bijv. LittleFS schrijffout, mislukte factory reset, geweigerde `.bin`-header of handtekening) |
| `503` | WiFi-scan mislukt, of het apparaat staat op het punt te herstarten |
| `502` | Updatemanifest niet opgehaald of geweigerd, of pull-OTA-download, headervalidatie of SHA-256-verificatie mislukt |

### Meldingen over ondertekening

| Melding | Betekenis / actie |
| :--- | :--- |
| `Updatemanifest geweigerd: …` | Het manifest is niet ondertekend, beschadigd, voor een ander kanaal of ondertekend met een onbekende of ingetrokken sleutel. Controleer de manifest-URL. |
| `Firmware geweigerd: …` | Het bestand mist een geldige handtekening voor dit bordje. Gebruik een `.bin` van de officiële release vanaf `OTN-1.5.3`, of installeer via USB. |
| `Laatste update startte niet goed en is teruggedraaid naar deze versie` | Automatische rollback op ESP32. Zie [ota-ondertekening.md](ota-ondertekening.md#automatisch-terugdraaien-esp32-en-esp32-s3). |
| `Meetbuffer vol; oudste metingen vervallen` | De storing duurde langer dan de buffer kan opvangen. |

## 5. WiFi (`wifi_last_fail`, `wifi_test_fail`)

| Waarde | Betekenis / actie |
| :--- | :--- |
| `not_found` | Netwerk niet gevonden: naam, afstand of 5 GHz-netwerk (alleen 2,4 GHz wordt ondersteund) |
| `auth_failed` | Router weigert het wachtwoord |
| `no_ip` | Wel gekoppeld, geen adres van de DHCP-server van de router |
| `timeout` | Geen antwoord van de router binnen de tijd |
| `lost` | Bestaande verbinding viel weg |

| Melding | Betekenis / actie |
| :--- | :--- |
| `Hotspot starten mislukt; nieuwe poging volgt` | Het apparaat probeert het zelf opnieuw, met oplopende pauzes. Zie `ap_start_failures`. |
| `Hotspot-wachtwoord niet opgeslagen; …` | Probleem met het flashgeheugen. `OTN?AP` via USB geeft altijd het wachtwoord van de actieve hotspot. |
| `Nieuwe WiFi-instellingen werken niet; vorige worden hersteld` | De wijziging is niet opgeslagen. |
| `Geen geheugen voor de verzendtaak; …` | De ESP32 verzendt vanuit de hoofdlus; de webinterface kan tijdens een verzending even wachten. |

Uitkomsten van een update vanuit de portal (`update.error`) staan in [portal-koppeling.md](portal-koppeling.md#3-het-verslag).

## 6. Sensorstatussen

| Status | Betekenis / actie |
| :--- | :--- |
| `OK` | Laatste uitlezing geldig |
| `Sensor niet gevonden` | Geen respons op GPIO/I2C (controleer voeding `3V3`, `GND`, pull-up `4,7 kΩ` of pinconfiguratie) |
| `CRC-leesfout` | Datacorruptie op 1-Wire/DHT22/I2C |
| `Ongeldige meetwaarde` | Waarde buiten fysiek sensorenbereik (incl. DS18B20 `-127 °C`, `NaN`/`Inf`) |
| `Power-on reset waarde (85°C) genegeerd` | Onbevestigde DS18B20 opstart-/brownout-waarde (`85 °C`); wordt pas geaccepteerd als een 750 ms herlezing hem bevestigt |
