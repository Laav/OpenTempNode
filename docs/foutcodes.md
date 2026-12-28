# Overzicht foutcodes – OpenTempNode (`OTN-1.5.1`)

Centrale naslaggids voor alle API-, transport-, sensor- en OTA-foutcodes die in `/api/status`, de tabbladen *Status* / *Systeem* en de seriële console voorkomen.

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
| `-102` | `connect` | `httpGet()`-response overschreed de maximale limiet (`4096 B`, ook bij chunked encoding) |

## 4. Lokale webinterface HTTP-codes

| Code | Betekenis |
| :--- | :--- |
| `400` | Ongeldige invoer, te groot JSON-bestand (`> 512 B` setup / `> 2048 B` config/import) of ontbrekend/ongeldig OTA-manifest |
| `401` | Inloggen vereist (HTTP Basic Auth) |
| `403` | Onjuiste `Origin`/`Referer` (CSRF-beveiliging), setup al voltooid, of ontbrekend admin-wachtwoord |
| `409` | Er loopt al een asynchrone testverzending |
| `428` | Eerste installatie nog niet afgerond — stel eerst een beheerwachtwoord in op `/api/setup` |
| `429` | Brute-forceblokkade na 5 mislukte loginpogingen (`Retry-After`: `15→30→60→300 s`) |
| `500` | Opslag-/OTA-fout (bijv. LittleFS schrijffout, mislukte factory reset of geweigerde `.bin`-header) |
| `502` | Pull-OTA download, headervalidatie of SHA-256-verificatie mislukt |

## 5. Sensorstatussen

| Status | Betekenis / actie |
| :--- | :--- |
| `OK` | Laatste uitlezing geldig |
| `Sensor niet gevonden` | Geen respons op GPIO/I2C (controleer voeding `3V3`, `GND`, pull-up `4,7 kΩ` of pinconfiguratie) |
| `CRC-leesfout` | Datacorruptie op 1-Wire/DHT22/I2C |
| `Ongeldige meetwaarde` | Waarde buiten fysiek sensorenbereik (incl. DS18B20 `-127 °C`, `NaN`/`Inf`) |
| `Power-on reset waarde (85°C) genegeerd` | Onbevestigde DS18B20 opstart-/brownout-waarde (`85 °C`); wordt pas geaccepteerd als een 750 ms herlezing hem bevestigt |
