# Backend-notities (`OTN-1.1.5`)

## Verzonden JSON (v1 compatibel met Sensor.Community)

### DS18B20 (`X-PIN: 13`)

```json
{
  "esp8266id": "12345678",
  "software_version": "OTN-1.1.5",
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
  "software_version": "OTN-1.1.5",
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
  "software_version": "OTN-1.1.5",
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
| `Authorization` | `Bearer <api_key>` *(alleen verzonden als API-key is ingevuld)* |
| `X-API-Key` | `<api_key>` *(fallback als webserver `Authorization` stript)* |
| `X-Sensor` | `esp8266-12345678` *(geen dubbele prefix als `device_id` al met `esp8266-` of `esp32-` begint)* |
| `X-MAC-ID` | `AA:BB:CC:DD:EE:FF` |
| `X-PIN` | `13` (DS18B20), `7` (DHT22) of `3` (BMP280) |
| `X-FW-Version` | `OTN-1.1.5` |
| `X-HW-Type` | `esp8266-nodemcu` / `esp8266-1m` / `esp32` / `esp32-s3` |
| `X-Update-Available` | `OTN-1.2.0` *(optioneel, standaard uit in web-GUI)* |
| `X-Timestamp` / `X-Signature` | Optioneel (HMAC-SHA256) |

## Migratie gedeeld token → sleutel per sensor

De firmware werkt zowel zonder API-key als met een gedeeld ingest-token (`Authorization: Bearer` of `X-API-Key`).
Om later door te groeien naar een unieke sleutel per sensor staat een voorbeeldschema en helper in `backend_example/` (`migration.sql` en `auth_helper.php`).
