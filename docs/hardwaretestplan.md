# Hardwaretestplan – OpenTempNode `OTN-1.5.1`

**Belangrijk:** Deze tests zijn in de ontwikkelomgeving van deze update **niet** op fysieke hardware uitgevoerd (geen toegang tot ESP8266/ESP32/ESP32-S3-borden). Voer onderstaande matrix uit vóór of direct na de uitrol van `OTN-1.5.1`.

## Ondersteunde hardwarevarianten

| Target | Bord | OTA | Rollback |
| :--- | :--- | :--- | :--- |
| `esp8266_nodemcu` | NodeMCU v2/v3 / Wemos D1 mini (4 MB) | Ja (HTTPS + SHA-256) | Nee (single OTA) |
| `esp8266_1m` | ESP-01S / Sonoff Basic (1 MB) | Nee (alleen USB) | Nee |
| `esp32dev` | ESP32-WROOM-32 DevKit V1 | Ja (dual-slot) | Ja (`verifyRollbackLater`) |
| `esp32s3` | ESP32-S3-DevKitC-1 / S3 Mini | Ja (dual-slot) | Ja (`verifyRollbackLater`) |

## Testmatrix per hardwarevariant

Markeer per kolom: `[ ]` nog niet uitgevoerd, `[x]` geslaagd, `[!]` gefaald.

| # | Testscenario | Verwacht resultaat | 8266-4M | 8266-1M | ESP32 | ESP32-S3 |
| :--- | :--- | :--- | :---: | :---: | :---: | :---: |
| 1 | Eerste installatie (schone flash) | AP start met uniek WPA2-wachtwoord; `OTN?AP` werkt over USB (S3: USB & UART0); `/api/setup` vereist wachtwoord ≥ 8 tekens | [ ] | [ ] | [ ] | [ ] |
| 2 | Upgrade vanaf `OTN-1.4.0` (zonder wissen) | Bestaande WiFi, API, `device_id`, calibratie, admin-wachtwoord en `wifi_tx_power` blijven intact | [ ] | [ ] | [ ] | [ ] |
| 3 | Factory reset (webinterface) | Verwijdert `/config.json`, `/config.bak`, `/config.json.tmp`; retourneert 200 alleen bij daadwerkelijk slagen; start op in setup-modus | [ ] | [ ] | [ ] | [ ] |
| 4 | Sensor loskoppelen & opnieuw aansluiten | Toont `Sensorfout` + `(verouderd)` naast oude waarde; verzendt géén oude meting; herstelt automatisch na heraansluiten | [ ] | [ ] | [ ] | [ ] |
| 5 | DS18B20 power glitch (85°C reset) | Onbevestigde 85°C-sprong wordt na 750ms-retry afgewezen (`PowerOnResetValue`); échte 85°C (bijv. heet water) wordt na bevestiging wél geaccepteerd | [ ] | [ ] | [ ] | [ ] |
| 6 | Calibratie wijzigen | `temp_min`/`temp_max` en `currentC` springen direct mee met nieuwe offset | [ ] | [ ] | [ ] | [ ] |
| 7 | WiFi langdurig uitschakelen (> 15 min) | AP-fallback start; sensoruitlezing blijft draaien; gecontroleerde backoff met jitter; automatisch herstel zonder reboot-loop | [ ] | [ ] | [ ] | [ ] |
| 8 | Router herstarten | Herverbindt automatisch; AP sluit automatisch; `wifi_disconnects` verhoogd | [ ] | [ ] | [ ] | [ ] |
| 9 | API-server tijdelijk onbereikbaar | Backoff (`5s→15s→30s→60s→300s` + jitter); badge toont `API-fout`; hervat direct na herstel | [ ] | [ ] | [ ] | [ ] |
| 10 | DNS-problemen simuleren | Fouttype `dns`; lokale UI & metingen blijven beschikbaar; geen watchdog-reset | [ ] | [ ] | [ ] | [ ] |
| 11 | NTP onbereikbaar + **bearer+HMAC** aan | **Fail-closed:** géén ongesigneerd verzoek verstuurd; fout `-203` (`time_not_synced`) zichtbaar; géén reboot-loop; hervat zodra NTP weer synct | [ ] | [ ] | [ ] | [ ] |
| 12 | NTP onbereikbaar + `hmac_only` aan | **Fail-closed:** fout `-203`; géén plaintext API-key verstuurd; hervat na NTP-sync | [ ] | [ ] | [ ] | [ ] |
| 13 | TLS-fout simuleren (verkeerde CA / verlopen cert) | Strikte weigering (geen `setInsecure()` fallback); `tls_status: error` zichtbaar | [ ] | [ ] | [ ] | [ ] |
| 14 | Verkeerde firmware uploaden (bijv. `esp32` op `s3`, of `1m` op `nodemcu`) | Geweigerd vóór flash-erase met duidelijke Nederlandse melding (`4MB` vs `1MB` / chip mismatch) | [ ] | n.v.t. | [ ] | [ ] |
| 15 | Corrupte `.bin` / `-merged.bin` / `.gz` uploaden | Geweigerd vóór flash-erase; `Update` wordt schoon afgebroken zodat volgende upload direct lukt | [ ] | n.v.t. | [ ] | [ ] |
| 16 | OTA-download halverwege onderbreken (testhardware) | ESP8266: laatste byte niet geschreven, blijft booten op huidige firmware; ESP32/S3: rollback naar vorige slot indien niet bevestigd | [ ] | n.v.t. | [ ] | [ ] |
| 17 | Herhaalde configuratiewijzigingen (20×) | Atomische `.json.tmp` / `.bak` opslag; geen corruptie; `/config.json` blijft intact | [ ] | [ ] | [ ] | [ ] |
| 18 | Brute-force login (6× fout wachtwoord) | Na 5 fouten volgt `HTTP 429` met `Retry-After` (15s → 30s → 60s → 300s); logt waarschuwing; juiste login reset teller | [ ] | [ ] | [ ] | [ ] |
| 19 | CSRF / cross-origin POST | POST met vreemde `Origin` of `Referer` krijgt `HTTP 403` | [ ] | [ ] | [ ] | [ ] |
| 20 | Langdurige belasting webinterface + TLS | 50× `/api/status` tijdens HTTPS-POST; let op `free_heap`, `min_free_heap`, `max_alloc`, `min_max_alloc`, `heap_frag` en afwezigheid van WDT-resets | [ ] | [ ] | [ ] | [ ] |
| 21 | Plaintext HTTP API-key waarschuwing | Bij `api_enabled=true`, `api_https=false` en ingestelde `api_key` toont *Sensor & API* de waarschuwing (`warn_plaintext_api_creds: true`) zonder verzending te breken | [ ] | [ ] | [ ] | [ ] |
| 22 | Chunked / grote manifest-response | `httpGet()` met > 4096 B chunked response retourneert netjes `-102` zonder OOM of WDT-reset | [ ] | [ ] | [ ] | [ ] |

## Langdurige soak test (30–60 dagen)

Voer op minimaal één exemplaar per actief bordtype (`esp8266_nodemcu`, `esp32dev`, `esp32s3`, en indien ingezet `esp8266_1m`) een onafgebroken duurtest uit van **minimaal 50 dagen** (zodat de 49,7-daagse `millis()`-overflow daadwerkelijk wordt gepasseerd!):

1. **Interval:** 60 s of 300 s naar een echte HTTPS-API (met HMAC ingeschakeld).
2. **Log elke dag:** `uptime_s`, `free_heap`, `max_alloc`, `heap_frag`, `reset_reason`, `wifi_disconnects`, `tx_ok`, `tx_fail`, `ntp_status`.
3. **Acceptatiecriteria soak test:**
   - `uptime_s` loopt continu door voorbij **4.294.967 s (49,7 dagen)** zonder terug te springen naar 0.
   - `free_heap` en `max_alloc` vertonen **geen** monotoon dalende trend (geen memory leak).
   - `reset_reason` blijft gelijk aan de oorspronkelijke boot-reden (0 onverwachte WDT-/paniek-/software-resets).
   - Meetinterval blijft stabiel zonder drift of catch-up bursts.
   - `ntp_status` blijft `synced` (of bij geblokkeerde NTP stabiel `failed` zonder na 49,7 dagen terug te klappen naar `not_synced`).
