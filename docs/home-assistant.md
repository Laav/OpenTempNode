# Uitlezen met Home Assistant

Vanaf `OTN-2.0.0` geeft het bordje zijn laatste meting op `GET /api/reading`. Daarmee kan Home Assistant, of een eigen script, de waarden lokaal ophalen. Verzenden naar een server blijft gewoon werken.

> **Standaard uit.** Zet het eerst aan onder **Sensor & API → Extra's** (vanaf `OTN-2.0.0-beta.2`). Er verschijnt nooit iets vanzelf in Home Assistant: zonder het vinkje, het beheerwachtwoord en de instellingen hieronder gebeurt er niets.

## Antwoord

```json
{
  "device_id": "12345678",
  "device_name": "Woonkamer",
  "sensor_type": "dht22",
  "valid": true,
  "temperature_c": 20.37,
  "humidity_pct": 48.2,
  "age_sec": 42,
  "measured_at": 1798455600
}
```

| Veld | Betekenis |
| :--- | :--- |
| `valid` | `false` als er geen meting is of als de laatste te oud is. Gebruik de waarden dan niet. |
| `temperature_c` | Temperatuur in °C, inclusief ingestelde correctie |
| `humidity_pct` | Alleen met een DHT22/AM2302 |
| `pressure_hpa` | Alleen met een BMP280 |
| `age_sec` | Leeftijd van de meting in seconden |
| `measured_at` | Tijdstip (Unix-tijd, UTC); ontbreekt zolang de klok niet gelijk loopt |

## Instellen

1. Geef het bordje in je router een vast IP-adres. Een ESP32 kun je ook op naam benaderen (`http://<apparaatnaam>.local`), als jouw installatie van Home Assistant zulke namen kan opzoeken.
2. Zet het beheerwachtwoord in `secrets.yaml`:

   ```yaml
   opentempnode_wachtwoord: "jouw beheerwachtwoord"
   ```

3. Voeg dit toe aan `configuration.yaml` en herstart Home Assistant:

   ```yaml
   rest:
     - resource: http://192.168.1.42/api/reading
       authentication: digest
       username: admin
       password: !secret opentempnode_wachtwoord
       scan_interval: 300
       sensor:
         - name: "Woonkamer temperatuur"
           unique_id: opentempnode_woonkamer_temperatuur
           value_template: "{{ value_json.temperature_c }}"
           availability: "{{ value_json.valid }}"
           device_class: temperature
           state_class: measurement
           unit_of_measurement: "°C"
   ```

   Met een DHT22 kun je een tweede sensor toevoegen:

   ```yaml
         - name: "Woonkamer luchtvochtigheid"
           unique_id: opentempnode_woonkamer_luchtvochtigheid
           value_template: "{{ value_json.humidity_pct }}"
           availability: "{{ value_json.valid }}"
           device_class: humidity
           state_class: measurement
           unit_of_measurement: "%"
   ```

   Voor een BMP280: `pressure_hpa`, `device_class: atmospheric_pressure` en `unit_of_measurement: "hPa"`.

## Goed om te weten

- **`authentication: digest` is belangrijk.** Zonder die regel stuurt Home Assistant het wachtwoord leesbaar over je netwerk.
- Vaker ophalen dan het meetinterval levert geen nieuwe waarden op.
- Een ESP8266 doet één ding tegelijk. Tijdens het verzenden van een meting kan een antwoord enkele seconden duren; de volgende keer lukt het weer.
- Controleren vanaf een computer: `curl --digest -u admin http://192.168.1.42/api/reading` (curl vraagt dan om het wachtwoord).
