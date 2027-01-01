# Backend-notities (`OTN-1.5.3` — Sensor Portal)

OpenTempNode sluit generiek aan op het **Sensor Portal** (en overige Sensor.Community v1-compatibele endpoints) voor **ESP8266**, **ESP32** en **ESP32-S3**. Het serveradres, poort (`443` voor HTTPS), pad (bijv. `/includes/public/meting.inc.php`) en optionele token (`X-Api-Key` / `Authorization: Bearer <token>`) zijn volledig configureerbaar via de webinterface.

## Top-level JSON-velden (elke API-upload)

| Veld | Type | Omschrijving |
| :--- | :--- | :--- |
| `chip_id` | `string` | Genormaliseerd chip-ID zonder hardwareprefix (exact gelijk aan `<ID>` in `X-Sensor: sensor-<ID>`). |
| `esp8266id` | `string` | Legacy-alias met exact dezelfde waarde als `chip_id` voor oudere v1-endpoints (`vloot_raw_info()` geeft prioriteit aan `chip_id`). |
| `software_version` | `string` | Firmwareversie in formaat `OTN-x.y.z` (pre-releases: `OTN-x.y.z-beta.n` / `-rc.n` / `-alpha.n`), passend bij `vloot_versie_rang()` en `vloot_versie_familie()`. |
| `local_ip` | `string` | Actueel lokaal IPv4-adres (bijv. `"192.168.1.42"`, leeg `""` als niet verbonden). |
| `wifi_ssid` | `string` | Verbonden WiFi-SSID (netjes JSON-escaped). |
| `uptime_s` | `integer` | Overflow-safe uptime in seconden (64-bit millisecondenteller, `millis()`-wraparound afgevangen). |
| `measured_at` | `integer` | Meettijd als Unix-tijd (UTC). **Alleen** als de meetbuffer aan staat. |
| `buffered` | `boolean` | `true` bij een nagezonden meting. **Alleen** als de meetbuffer aan staat. |
| `sensordatavalues` | `array` | Array met `{ "value_type": "...", "value": "..." }` meetwaarden (decimale punt). |

## Volledig JSON-voorbeeld (DS18B20, `X-PIN: 13`)

```json
{
  "chip_id": "12345678",
  "esp8266id": "12345678",
  "software_version": "OTN-1.3.1",
  "local_ip": "192.168.1.42",
  "wifi_ssid": "VoorbeeldWiFi",
  "uptime_s": 86412,
  "sensordatavalues": [
    { "value_type": "DS18B20_temperature", "value": "19.25" },
    { "value_type": "samples", "value": "33407351" },
    { "value_type": "min_micro", "value": "26" },
    { "value_type": "max_micro", "value": "1765" },
    { "value_type": "interval", "value": "900000" },
    { "value_type": "signal", "value": "-68" }
  ]
}
```

### DHT22 (`X-PIN: 7`)

```json
{
  "chip_id": "12345678",
  "esp8266id": "12345678",
  "software_version": "OTN-1.3.1",
  "local_ip": "192.168.1.42",
  "wifi_ssid": "VoorbeeldWiFi",
  "uptime_s": 3600,
  "sensordatavalues": [
    { "value_type": "temperature", "value": "21.50" },
    { "value_type": "humidity", "value": "48.2" },
    { "value_type": "samples", "value": "1000" },
    { "value_type": "min_micro", "value": "20" },
    { "value_type": "max_micro", "value": "500" },
    { "value_type": "interval", "value": "900000" },
    { "value_type": "signal", "value": "-70" }
  ]
}
```

### BMP280 (`X-PIN: 3`)

Stuurt zowel `BMP280_temperature`, `temperature` als `BMP280_pressure` (in Pa) mee. Een BME280 gebruikt dezelfde namen en stuurt vanaf `OTN-2.0.2` ook `humidity` (in %), net als een DHT22:

```json
{
  "chip_id": "12345678",
  "esp8266id": "12345678",
  "software_version": "OTN-1.3.1",
  "local_ip": "192.168.1.42",
  "wifi_ssid": "VoorbeeldWiFi",
  "uptime_s": 3600,
  "sensordatavalues": [
    { "value_type": "BMP280_temperature", "value": "19.25" },
    { "value_type": "temperature", "value": "19.25" },
    { "value_type": "BMP280_pressure", "value": "101325" },
    { "value_type": "samples", "value": "1000" },
    { "value_type": "min_micro", "value": "20" },
    { "value_type": "max_micro", "value": "500" },
    { "value_type": "interval", "value": "900000" },
    { "value_type": "signal", "value": "-68" }
  ]
}
```

## Nagezonden metingen (meetbuffer, `OTN-1.5.3`)

Met de meetbuffer uit (standaard) is de payload gelijk aan die van `OTN-1.5.2`. Zet de buffer pas aan als de server dit verwerkt:

1. Gebruik `measured_at` als meettijd in plaats van de ontvangsttijd. Weiger tijden in de toekomst en veel te oude tijden met `422`.
2. Sla een meting met dezelfde `chip_id` + `measured_at` maar één keer op en antwoord ook op de herhaling met `200`. Voorbeeld: `sensor_readings` in `backend_example/migration.sql` en `backend_example/store_reading.php`.
3. Bij `buffered: true` ontbreken `samples`, `min_micro`, `max_micro` en `signal`. `local_ip`, `wifi_ssid` en `uptime_s` horen bij het moment van verzenden. Werk de actuele status van een sensor dus niet bij met een nagezonden meting.
4. Metingen komen niet altijd op volgorde aan: de nieuwste gaat eerst.

## Gezondheid en updateverzoeken (`OTN-2.0.0`)

Meldt de server in zijn antwoord dat hij ze kent, dan komen de velden `health`, `config` en (alleen ESP32) `update` erbij. Zonder die melding verandert er niets. Zie [portal-koppeling.md](portal-koppeling.md).

## HTTP-headers

| Header | Voorbeeld |
| :--- | :--- |
| `Authorization` | `Bearer <api_key>` *(alleen in modus `bearer` als API-key is ingevuld)* |
| `X-API-Key` | `<api_key>` *(fallback in modus `bearer` als webserver `Authorization` stript)* |
| `X-Sensor` | `sensor-12345678` *(max. 64 tekens, `[a-zA-Z0-9_-]`; hardwareprefixen zoals `esp8266-`, `esp32-`, `esp32-s3-`, `otn-` worden automatisch omgezet naar `sensor-`, gelijk aan `app_normalize_hostname()`)* |
| `X-MAC-ID` | `AA:BB:CC:DD:EE:FF` |
| `X-PIN` | `13` (DS18B20), `7` (DHT22) of `3` (BMP280) |
| `X-FW-Version` | `OTN-1.3.1` |
| `X-HW-Type` | `esp8266-nodemcu` / `esp8266-1m` / `esp32` / `esp32-s3` |
| `X-Update-Available` | `OTN-1.3.1` *(optioneel, standaard uit in web-GUI)* |
| `X-Timestamp` / `X-Signature` | HMAC-SHA256: `bearer` tekent `<timestamp>.<body>`; `hmac_only` tekent `<timestamp>.<chip_id>.<body>` |

## HTTP-responsecodes (`Sensor Portal` / `meting.inc.php`)

- **`200` / `201` / `204`**: verzending succesvol opgeslagen.
- **`403`**: authenticatie geweigerd (permanent; geen snelle retry-loop).
- **`422`**: meting niet verwerkt door server (bijv. sensor niet geregistreerd of databasefout; permanent).
- **`429`**: rate limiting (tijdelijk; backoff vanaf `60 s`). Vanaf `OTN-1.5.4` volgt de sensor `Retry-After` in seconden, ook bij `503`, tot maximaal 1 uur.
- **`500` / `502` / `503`**: tijdelijke serverfout (backoff `5 → 15 → 30 → 60 → 300 s` + jitter).

## Authenticatiemodi (`OTN-1.5.0`)

- **`bearer` (standaard, backwards compatible):** stuurt `Authorization: Bearer` en `X-API-Key` mee; eventueel met extra HMAC-handtekening over **`<timestamp>.<body>`**. **Belangrijke gedragswijziging (OTN-1.5.0):** wanneer HMAC in `bearer`-modus is ingeschakeld, werkt de firmware voortaan **fail-closed** en verstuurt zij géén ongesigneerd verzoek meer als geldige NTP-tijd of sleutel ontbreekt (`-203` / `-204`).
- **`hmac_only`:** stuurt **géén** `Authorization` of `X-API-Key` in klare tekst mee; alleen `X-Timestamp`, `X-Signature` en `X-Sensor`. Tekent **`<timestamp>.<chip_id>.<body>`**, waarbij `<chip_id>` zonder het `sensor-`-voorvoegsel is.
- **Replaybescherming:** de sensor stuurt geen nonce mee; de ontvangende API valideert het tijdvenster (bijv. ±300 s in `auth_helper.php`) en is verantwoordelijk voor het eventueel dedupliceren van `(device_id, timestamp, signature)` binnen dat venster.

## Migratie gedeeld token → sleutel per sensor

Zie `backend_example/` (`migration.sql` inclusief MySQL 8-compatibele `ALTER TABLE` en `auth_helper.php`).
