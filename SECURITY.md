# Beveiligingsbeleid (Security Policy)

## Ondersteunde versies

| Versie | Beveiligingsupdates |
| :--- | :--- |
| **`OTN-1.5.x`** | Actief ondersteund (huidige release: `OTN-1.5.1`) |
| `OTN-1.4.x` en ouder | Niet meer actief ondersteund — upgrade naar `OTN-1.5.x` |

## Kwetsbaarheden melden

Heb je een beveiligingsprobleem ontdekt in OpenTempNode? Meld dit **niet** in een publieke GitHub Issue met exploit-details, maar open bij voorkeur een privé *Security Advisory* via GitHub (**Security → Report a vulnerability**). Vermeld:
- Getroffen firmwareversie (`OTN-x.y.z`) en hardwaretype (`esp8266-nodemcu`, `esp8266-1m`, `esp32`, `esp32-s3`).
- Korte reproductiebeschrijving en eventuele impact.

## Beveiligingsmodel & bekende restrisico's

### 1. API-communicatie (HTTPS vs. HTTP)
- **Aanbevolen:** gebruik altijd **HTTPS (poort 443)** met strikte certificaatvalidatie (BearSSL/mbedTLS, 7 gepinde/geverifieerde Root CA's, géén `setInsecure()` fallback).
- **Restrisico HTTP:** om backwards compatibility met bestaande lokale/legacy installaties te behouden, blijft plain `HTTP` configureerbaar. In `bearer`-modus worden `Authorization: Bearer` en `X-API-Key` over HTTP **onversleuteld** verzonden. De webinterface toont hier sinds `OTN-1.5.1` een waarschuwing voor (`warn_plaintext_api_creds`). Gebruik op een onversleutelde verbinding bij voorkeur uitsluitend `hmac_only` (met apart `hmac_secret`) of schakel over op HTTPS.
- **HMAC fail-closed:** in zowel `hmac_only` als `bearer` met `api_hmac = true` worden sinds `OTN-1.5.0` geen ongesigneerde verzoeken verstuurd wanneer NTP-tijd (`-203`) of een sleutel (`-204`/`-202`) ontbreekt.

### 2. Lokale webinterface (HTTP Basic Auth)
- **Beperking:** de lokale webinterface op poort 80 gebruikt HTTP Basic Auth over **onversleuteld lokaal HTTP** (TLS-server op ESP8266 met 80 KB RAM is niet betrouwbaar haalbaar naast uitgaande BearSSL-sessies).
- **Aanbeveling:** plaats sensoren op een gescheiden IoT-VLAN of vertrouwd thuis-/bedrijfsnetwerk, stel nooit port-forwarding in naar poort 80 en gebruik een uniek wachtwoord (≥ 8 tekens).
- **Mitigaties:** verplicht beheerwachtwoord afgedwongen in de API (`HTTP 428`), brute-forceblokkade (`HTTP 429` + `Retry-After`), strikte `Origin`/`Referer` CSRF-controle, `X-Frame-Options: DENY`, `Referrer-Policy: no-referrer`, `X-Content-Type-Options: nosniff` en `Cache-Control: no-store`.

### 3. Setup-hotspot & USB
- Het noodnetwerk gebruikt WPA2 met een willekeurig 10-teken wachtwoord uit de hardware-TRNG (`os_get_random` / `esp_fill_random`).
- Dit wachtwoord staat uitsluitend op flash en wordt nooit via HTTP-API of web-diagnoselog blootgesteld — alleen lokaal over USB (`OTN?AP`).

### 4. Firmware-updates (OTA) & digitale ondertekening
- Pull-OTA vereist **HTTPS**, verbiedt redirects, valideert een 64-teken SHA-256 hex-digest én controleert de 36-byte ESP-imageheader (`0xE9`, `chip_id`, flashgrootte, `esp_app_desc_t`-magic `0xABCD5432`) vóórdat flash wordt gewist.
- Op ESP8266 wordt de laatste byte pas na een geslaagde SHA-256-verificatie geschreven.
- **Restrisico:** SHA-256 in het manifest garandeert integriteit t.o.v. het manifest, maar beschermt niet tegen een gecompromitteerde manifest-host. De technische voorbereiding voor **ECDSA P-256** gesigneerde manifesten (`src/ota/ota_signature.*`) is in `OTN-1.5.1` aanwezig maar bewust nog **niet geactiveerd** (gepland voor `OTN-1.6.0`, zie [docs/ota-ondertekening-voorstel.md](docs/ota-ondertekening-voorstel.md)).
- **Hardwareverschil:** ESP8266 kent geen hardware Secure Boot, flash-encryptie of dual-slot rollback; voor nieuwe kritische installaties raden we ESP32-S3 aan.

### 5. Supply chain, CA-bewaking & SBOM
- Alle PlatformIO-bibliotheken en platforms zijn exact gepind in `platformio.ini`.
- `tools/check_ca_expiry.py` controleert bij elke CI- en release-run de vervaldata van alle 7 Root CA's (waarschuwing `< 365` dagen, fout `< 180` dagen).
- `tools/generate_sbom.py` genereert automatisch een **CycloneDX 1.5 SBOM** (`sbom.cdx.json`) als CI-artefact en release-asset.
- `tools/check_deps.py` rapporteert (read-only) eventuele verouderde dependencies zonder automatische upgrades.
