# Gezondheid, instellingen en updates via de portal

Vanaf `OTN-2.0.0`; updates in de vorm hieronder vanaf `OTN-2.0.1`. Een server die deze velden niet kent, hoeft niets te veranderen: hij krijgt dezelfde payload als van `OTN-1.5`.

Adres, headers, authenticatie en de HMAC-handtekening zijn ongewijzigd ([backend-migratie.md](backend-migratie.md)). De nieuwe velden zitten in de JSON-body en vallen dus onder dezelfde handtekening.

| Vinkje | Plek | Instelling | Standaard |
|---|---|---|---|
| Gezondheid meesturen | Instellingen, Server | `health_enabled` | aan |
| Instellingen en herstart vanuit de server toestaan | Instellingen, Server | `portal_config_enabled` | aan |
| Updates uitvoeren die de server klaarzet | Instellingen, Server | `portal_updates_enabled` | aan (alleen ESP32 en ESP32-S3) |

## 0. Laat weten wat je server kent

Het bordje stuurt `health`, `config` en `update` pas mee als de server heeft gemeld dat hij die velden verwerkt. Zet daarvoor in elk `2xx`-antwoord op een meting:

```json
{ "ok": true, "accepts": ["health", "config", "update"] }
```

- `health`: het bordje stuurt `health` mee, en bij een kapotte sensor een bericht zonder meting. `config`: het stuurt `config` en `restart` mee.
- Het eerste bericht is dus nog zonder deze velden, het volgende met. Bij een nagezonden meting (`buffered: true`) telt de melding niet.
- Het bordje onthoudt de melding, ook na een herstart, tot iemand op het bordje de servergegevens wijzigt. Weglaten trekt de melding niet in.
- Onbekende woorden en andere velden in het antwoord worden genegeerd.
- `update` meldt welke update klaarstaat of gedaan is. Heeft de server al eens om een update gevraagd, dan stuurt het bordje dit veld ook zonder de melding mee, zodat de uitslag niet verloren gaat.
- `OTN-2.0.0` kent het woord `update` nog niet en stuurt dat veld mee zodra het vinkje aan staat.

## 1. Wat het bordje stuurt

De velden `health`, `config`, `restart` en `update` komen bij een gewone meting. Bij nagezonden metingen (`buffered: true`) ontbreken ze, omdat ze over het heden gaan.

```json
{
  "chip_id": "12345678",
  "esp8266id": "12345678",
  "software_version": "OTN-2.0.0",
  "local_ip": "192.168.1.42",
  "wifi_ssid": "VoorbeeldWiFi",
  "uptime_s": 86412,
  "health": {
    "free_heap": 26488,
    "min_free_heap": 21840,
    "max_block": 22984,
    "min_max_block": 17320,
    "reset_reason": "Power On",
    "sensor_status": "ok",
    "sensor_errors": 0,
    "wifi_disconnects": 2,
    "wifi_spare": false,
    "send_failures": 1
  },
  "update": {
    "channel": "stable",
    "status": "ready"
  },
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

### `health`

| Veld | Betekenis |
|---|---|
| `free_heap`, `min_free_heap` | Vrij werkgeheugen in bytes: nu, en het laagste sinds de herstart |
| `max_block`, `min_max_block` | Grootste vrije blok in bytes: nu, en het laagste sinds de herstart |
| `reset_reason` | Reden van de laatste herstart, als vrije tekst van de chip. ESP32: `POWERON`, `SOFTWARE`, `PANIC`, `INT_WDT`, `TASK_WDT`, `OTHER_WDT`, `DEEPSLEEP`, `BROWNOUT` of `UNKNOWN`. ESP8266: de Engelse tekst van de SDK, zoals `Power On`, `Exception` of `Software/System restart` |
| `sensor_status` | `ok`, `not_found`, `crc_error`, `invalid_value`, `power_on_value` of `not_read` |
| `sensor2_status` | Als `sensor_status`, voor de tweede sensor. Ontbreekt als er geen tweede sensor is gekozen |
| `sensor_errors` | Mislukte sensormetingen sinds de herstart |
| `wifi_disconnects` | Verbroken WiFi-verbindingen sinds de herstart |
| `wifi_spare` | `true`: het bordje zit op de Reserve-WiFi |
| `send_failures` | Mislukte verzendingen sinds de herstart |

De tellers beginnen na een herstart opnieuw. Een lagere `uptime_s` dan bij het vorige bericht betekent dat het bordje tussendoor is herstart.

### Bericht zonder meting

Geeft de sensor geen meting, dan stuurt een bordje met `health_enabled`, na `accepts`, hooguit één keer per meetinterval een bericht zonder temperatuur. Zonder dit bericht zou de portal alleen stilte zien.

- `sensordatavalues` bevat dan alleen `interval` en `signal`.
- `health.sensor_status` is niet `ok`.
- `measured_at` en `buffered` ontbreken.

Sla dit bericht op als toestand van het bordje, **niet als meting**, en antwoord met `200`. Een ander antwoord heeft geen gevolgen voor het bordje: het bericht vervalt en telt niet als mislukte verzending.

### Tweede sensor

Is op het bordje een tweede DS18B20 gekozen, dan staat er een extra waarde in `sensordatavalues`:

```json
{ "value_type": "temperature_2", "value": "4.50" }
```

De waarde ontbreekt als die sensor niet te lezen was. Zij gaat ook mee met nagezonden metingen. `DS18B20_temperature` blijft altijd de hoofdsensor: valt die uit, dan neemt de tweede zijn plaats niet in.

## 2. Een update klaarzetten

**Alleen voor de ESP32 en ESP32-S3.** Een ESP8266 kan na een mislukte update niet vanzelf terug naar de vorige versie. Daar bestaat deze functie vanaf `OTN-2.0.1` niet: het bordje stuurt geen `update` en negeert elk verzoek, ook als het vinkje in `OTN-2.0.0` aan stond. De soort staat in de header `X-HW-Type` en begint bij beide ESP32-soorten met `esp32`.

De portal zet het verzoek in het antwoord op een gewone meting of een bericht zonder meting. Het bordje vraagt zelf nergens om en luistert niet naar verbindingen van buitenaf.

```json
{ "ok": true, "update": { "version": "OTN-2.0.2", "id": "17" } }
```

| Veld | Verplicht | Regels |
|---|---|---|
| `update.version` | ja | De volledige versienaam, hooguit 32 tekens (letters, cijfers, `.`, `-`, `_`) |
| `update.id` | nee | Kenmerk van het verzoek, tekst of positief getal, hooguit 32 van dezelfde tekens. Komt ongewijzigd terug in het verslag. Een nieuw `id` maakt van dezelfde versie een nieuw verzoek |

- Antwoord met een `2xx`-status en houd de **hele body onder 512 bytes**, ook samen met `config` en `restart`. Van een langer antwoord leest het bordje alleen het begin; het verzoek wordt dan genegeerd.
- Herhaal het verzoek in elk antwoord tot het verslag `installed`, `failed` of `rolled_back` meldt. Weglaten trekt het verzoek in, zolang het bordje nog niet is begonnen.
- Het verzoek telt alleen over HTTPS met een geldig certificaat.

De portal noemt alleen een versie. Een downloadadres of hash in het antwoord wordt genegeerd. Het bordje haalt zelf het manifest van het updatekanaal op dat op het bordje is ingesteld, controleert de handtekening, en installeert alleen als dat manifest precies de gevraagde versie bevat en die nieuwer is dan de huidige. In het manifest staat steeds de nieuwste versie van een kanaal, dus alleen die is te kiezen. De portal kan het kanaal niet wijzigen.

Na een mislukte poging wacht het bordje minstens een uur en probeert het opnieuw zolang de portal het verzoek herhaalt. Na drie pogingen stopt het. Een nieuw `id` of een andere versie begint opnieuw.

## 3. Het verslag

Het bordje meldt de uitkomst in `update` bij de eerstvolgende meting, en blijft die daarna meesturen:

```json
"update": {
  "channel": "stable",
  "status": "retrying",
  "version": "OTN-2.0.2",
  "id": "17",
  "error": "download_failed",
  "detail": "OTA download onvolledig"
}
```

| `status` | Betekenis | Wat de portal doet |
|---|---|---|
| `ready` | Nog geen verzoek verwerkt | Een verzoek kan worden klaargezet |
| `retrying` | Poging mislukt, er volgt er nog een | Blijven herhalen, of intrekken |
| `installing` | Geschreven en herstart; de nieuwe versie wordt nog gecontroleerd (ESP32) | Wachten |
| `installed` | Het bordje draait de gevraagde versie | Verzoek afsluiten |
| `failed` | Gestopt, zie `error` | Verzoek afsluiten en tonen |
| `rolled_back` | Na de herstart draait weer de vorige versie | Verzoek afsluiten en tonen |

`version`, `id`, `error` en `detail` ontbreken als ze leeg zijn. Vergelijk `version` en `id` met het openstaande verzoek: een verslag van een eerder verzoek blijft staan tot er een nieuw verzoek is verwerkt. `software_version` in de payload blijft de echte, draaiende versie.

| `error` | Oorzaak |
|---|---|
| `https_required` | Het verzoek kwam niet over HTTPS |
| `not_newer` | De gevraagde versie is ouder dan de huidige, of geen geldige versienaam |
| `check_failed` | Manifest niet opgehaald of handtekening ongeldig; zie `detail` |
| `not_in_channel` | Het kanaal van het bordje biedt een andere versie aan; `detail` noemt die |
| `no_build` | Er is geen firmware voor dit type bordje |
| `download_failed` | Downloaden, controleren of schrijven mislukt; zie `detail` |
| `interrupted` | Het bordje herstartte onverwacht tijdens de poging |
| `not_started` | Alleen bij `rolled_back`: de nieuwe versie is niet actief gebleven |
| `storage` | De toestand kon niet worden opgeslagen; er is niets geïnstalleerd |

`detail` is Nederlandse tekst voor mensen (hooguit 80 bytes). Bouw er geen logica op en toon hem als gewone tekst, niet als HTML.

## 4. Instellingen en herstart

Met het vinkje `portal_config_enabled`, na `accepts`. Elke gewone meting en elk bericht zonder meting bevat dan de waarden die het bordje nu gebruikt:

```json
"config": {
  "interval_s": 900,
  "status": "applied",
  "id": "23"
},
"restart": { "id": "24", "status": "done" }
```

### Het verzoek

```json
{
  "ok": true,
  "config": { "id": "23", "interval_s": 600 },
  "restart": { "id": "24" }
}
```

| Veld | Regels |
|---|---|
| `config.id`, `restart.id` | Verplicht. Tekst of positief getal, hooguit 32 tekens (letters, cijfers, `.`, `-`, `_`). Zonder geldig `id` wordt het verzoek genegeerd |
| `config.interval_s` | Geheel getal van 30 tot en met 86400 |

- Stuur alleen de velden die moeten veranderen. Wat ontbreekt, blijft zoals het is.
- Het bordje voert **alles of niets** uit. Ook een onbekend veld in `config` leidt tot weigering.
- Herhaal het verzoek tot het verslag hetzelfde `id` noemt. Elk `id` wordt **één keer** verwerkt. Wijzigt iemand de instelling daarna op het bordje zelf, dan geldt die wijziging, ook als de portal het oude verzoek blijft herhalen.
- Het verzoek telt alleen over HTTPS met een geldig certificaat.

### Het verslag

| `config.status` | Betekenis |
|---|---|
| `ready` | Nog geen verzoek verwerkt |
| `applied` | Toegepast en opgeslagen. De nieuwe waarden staan in hetzelfde bericht |
| `rejected` | Niets gewijzigd, zie `error` |

| `config.error` | Oorzaak |
|---|---|
| `https_required` | Het verzoek kwam niet over HTTPS |
| `invalid_value` | Verkeerd type of buiten bereik; `detail` noemt het veld |
| `unknown_field` | Deze versie kent het veld in `detail` niet. Geldt ook voor `limits_enabled`, `limit_min` en `limit_max` uit `OTN-2.0.0-beta.4`: die zijn vervallen |
| `storage` | Opslaan mislukt |

`id`, `error` en `detail` ontbreken als ze leeg zijn. Na het toepassen meet en verzendt het bordje binnen ongeveer 5 seconden opnieuw, dus het verslag komt meteen. Een geweigerd verzoek is na een herstart vergeten; `applied` en de laatste herstart blijven bewaard.

`restart` ontbreekt tot het bordje een keer op verzoek is herstart. Daarna noemt het de laatst uitgevoerde herstart, altijd met `done`. Het bordje slaat het `id` op vóór de herstart, dus een verloren bericht leidt nooit tot een tweede herstart.

### Tempo en volgorde

- Na een toegepast verzoek wacht het bordje **5 minuten** voordat het een volgende `config.id` verwerkt. Een herstart voert het pas uit als het minstens **5 minuten** aan staat. Tot die tijd negeert het de verzoeken zonder verslag; blijf dus herhalen.
- Staan `config` en `restart` in hetzelfde antwoord, dan gaat `config` voor en volgt de herstart na de volgende meting. Een update die klaarstaat gaat voor een herstart.
- Alleen een toegepast verzoek en een herstart schrijven naar het flashgeheugen.

## 5. Aanbevolen verwerking in de portal

1. Controleer eerst de authenticatie, zoals nu, zet `accepts` in elk antwoord, en verwerk daarna pas `health`, `config` en `update`.
2. Bewaar per bordje de laatste `health` en het laatste `update`. Een bericht zonder `update` betekent dat het een ESP8266 is, dat het vinkje uit staat, dat het bordje `accepts` nog niet heeft gezien of dat de firmware ouder is. Sla nagezonden metingen hierbij over.
3. Bied "update klaarzetten" alleen aan als `update` meekomt, en toon het kanaal erbij. Bied instellingen en herstart alleen aan als `config` meekomt, en vul het formulier met de gemelde waarden.
4. Stuur het openstaande verzoek mee in elk antwoord. Sluit het af bij `installed`, `failed` of `rolled_back` met dezelfde `version` en hetzelfde `id`.
5. Werk eerst één bordje bij en daarna pas de rest.

## 6. Grenzen

- Tijdens de installatie meet en antwoordt het bordje een paar minuten niet.
- De **ESP32** en **ESP32-S3** keren terug naar de vorige versie als de nieuwe niet goed start. Een **ESP8266** werk je bij op het bordje zelf, met een USB-kabel bij de hand.
- Er worden geen wachtwoorden, sleutels of andere geheimen meegestuurd. Met Reserve-WiFi kan `wifi_ssid` de naam van het reservenetwerk zijn.
