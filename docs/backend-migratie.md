# Backend-notities

## Verzonden JSON (v1 compatibel met Sensor.Community)

```json
{
  "esp8266id": "12345678",
  "software_version": "OTN-1.0.0",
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

## HTTP-headers

| Header | Voorbeeld |
| :--- | :--- |
| `Authorization` | `Bearer <api_key>` |
| `X-API-Key` | `<api_key>` (fallback als webserver `Authorization` stript) |
| `X-Sensor` | `esp8266-12345678` (geen dubbele prefix als `device_id` al met `esp8266-` of `esp32-` begint) |
| `X-MAC-ID` | `AA:BB:CC:DD:EE:FF` |
| `X-PIN` | `13` (DS18B20), `7` (DHT22) of `3` (BMP280) |
| `X-Update-Available` | `OTN-1.2.0` (optioneel, standaard uit in web-GUI) |
| `X-FW-Version` | `OTN-1.0.0` |
| `X-HW-Type` | `esp8266-nodemcu` |
| `X-Timestamp` / `X-Signature` | Optioneel (HMAC-SHA256) |

## Migratie gedeeld token → sleutel per sensor

De firmware werkt direct met een gedeeld ingest-token (`Authorization: Bearer` of `X-API-Key`).
Om later door te groeien naar een unieke sleutel per sensor staat een voorbeeldschema en helper in `backend_example/` (`migration.sql` en `auth_helper.php`).
