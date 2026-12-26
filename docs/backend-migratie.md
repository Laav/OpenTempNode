# Backend-notities (`OTN-1.2.3`)

## Verzonden JSON (v1 compatibel met Sensor.Community)

### DS18B20 (`X-PIN: 13`)

```json
{
  "esp8266id": "12345678",
  "software_version": "OTN-1.2.3",
  "sensordatavalues": [
    { "value_type": "DS18B20_temperature", "value": "11.44" },
    { "value_type": "samples", "value": "33407351" },
    { "value_type": "min_micro", "value": "26" },
    { "value_type": "max_micro", "value": "1765" },
    { "value_type": "interval", "value": "900000" },
    { "value_type": "signal", "value": "-87" }
  ]
}
```

### DHT22 (`X-PIN: 7`)

```json
{
  "esp8266id": "12345678",
  "software_version": "OTN-1.2.3",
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

Stuurt zowel `BMP280_temperature`, `BMP280_pressure` (in Pa) als `temperature` mee voor directe compatibiliteit met bestaande PHP-validaties:

```json
{
  "esp8266id": "12345678",
  "software_version": "OTN-1.2.3",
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

## HTTP-headers

| Header | Voorbeeld |
| :--- | :--- |
| `Authorization` | `Bearer <api_key>` *(alleen in modus `bearer` als API-key is ingevuld)* |
| `X-API-Key` | `<api_key>` *(fallback in modus `bearer` als webserver `Authorization` stript)* |
| `X-Sensor` | `esp8266-12345678` *(geen dubbele prefix als `device_id` al met `esp8266-` of `esp32-` begint)* |
| `X-MAC-ID` | `AA:BB:CC:DD:EE:FF` |
| `X-PIN` | `13` (DS18B20), `7` (DHT22) of `3` (BMP280) |
| `X-FW-Version` | `OTN-1.2.3` |
| `X-HW-Type` | `esp8266-nodemcu` / `esp8266-1m` / `esp32` / `esp32-s3` |
| `X-Update-Available` | `OTN-1.2.3` *(optioneel, standaard uit in web-GUI)* |
| `X-Timestamp` / `X-Signature` | HMAC-SHA256: `bearer` tekent `<timestamp>.<body>` (compatibel); `hmac_only` tekent `<timestamp>.<device_id>.<body>` |

## Authenticatiemodi (`OTN-1.2.3`)

- **`bearer` (standaard, backwards compatible):** stuurt `Authorization: Bearer` en `X-API-Key` mee; eventueel met extra HMAC-handtekening over **`<timestamp>.<body>`** (gebruikt `hmac_secret` indien ingesteld, anders `api_key`).
- **`hmac_only`:** stuurt **géén** `Authorization` of `X-API-Key` in klare tekst mee; alleen `X-Timestamp`, `X-Signature` en `X-Sensor`. Tekent **`<timestamp>.<device_id>.<body>`**, waarbij `<device_id>` de kale `device_id` / JSON `esp8266id` is (dus **zonder** het `esp8266-`- of `esp32-`-voorvoegsel van `X-Sensor`). Vereist gesynchroniseerde NTP-tijd én een apart `hmac_secret` aan beide kanten.

## Migratie gedeeld token → sleutel per sensor

De firmware werkt zowel zonder API-key als met een gedeeld ingest-token (`Authorization: Bearer` of `X-API-Key`).
Om door te groeien naar een unieke sleutel per sensor of `hmac_only`-authenticatie staat een voorbeeldschema en helper in `backend_example/` (`migration.sql` inclusief `ALTER TABLE` voor bestaande installaties en `auth_helper.php`).
