# Technisch voorstel: Cryptografisch ondertekende OTA-manifesten

**Status:** Voorstel voor een toekomstige release (`OTN-1.6.0` of `OTN-2.0.0`). Bewust nog niet geïmplementeerd in `OTN-1.5.0` omdat permanente signing-sleutels, sleutelbeheer en GitHub Actions-secrets expliciete toestemming en productie-infrastructuur vereisen.

## 1. Huidig beveiligingsmodel (`OTN-1.5.0`)

- **Transportbeveiliging:** Strikte HTTPS/TLS 1.2-validatie (BearSSL / mbedTLS) met 7 gepinde Root CA's, zonder fallback naar `setInsecure()`.
- **Integriteitscontrole:** SHA-256-verificatie over de volledige firmware-image (`performPullOta()`), met vastgehouden laatste byte op ESP8266 zodat een corrupte image nooit via `eboot` geactiveerd wordt.
- **Compatibiliteitscontrole:** `validateFirmwareImageHeader()` weigert verkeerde chips (`ESP8266` vs `ESP32` vs `ESP32-S3`), verkeerde flashvarianten (`esp8266-1m` vs `esp8266-nodemcu`), `.gz` en `-merged.bin`.
- **Beperking:** SHA-256 in een manifest bewijst *integriteit* ten opzichte van dat manifest, maar biedt geen *cryptografische authenticiteit* als de GitHub Pages-host, release-bucket of een eigen OTA-server wordt gecompromitteerd.

## 2. Algoritmekeuze: ECDSA P-256 vs. Ed25519

| Criterium | **ECDSA P-256 (SHA-256, ASN.1 DER)** | Ed25519 |
| :--- | :--- | :--- |
| ESP8266 (`BearSSL`) | **Reeds ingebouwd** (`br_ecdsa_i15_vrfy_asn1` + `br_ec_p256_m15`) | Niet ingebouwd; vereist extra library |
| ESP32 / ESP32-S3 (`mbedTLS`) | **Reeds ingebouwd** (`mbedtls_pk_verify` / `mbedtls_ecdsa_read_signature`) | Niet standaard in Arduino-ESP32 mbedTLS |
| Extra dependencies | **Geen (0)** | Ja (bijv. TweetNaCl / libsodium / micro-ecc) |
| Flash-impact (`esp8266_1m`) | Zeer gering (~2–4 KB code + ~65 B publieke sleutel per key) | Hoger (+8–20 KB) |
| Stack-/RAM-impact | Laag (verificatie binnen bestaande TLS-architectuur / heap) | Vergelijkbaar of hoger |
| CI-signing (`openssl`) | Standaard in elke runner (`openssl dgst -sha256 -sign`) | Ondersteund in OpenSSL 3 |

**Aanbeveling:** **ECDSA P-256 met SHA-256** (`secp256r1` / `prime256v1`). Geen nieuwe dependencies, bewezen bibliotheekimplementaties op zowel ESP8266 als ESP32/ESP32-S3, en verwaarloosbare flash-impact op de `esp8266_1m`-build.

## 3. Beoogd manifestformaat (signed envelope)

Onderteken het **canonische manifest** (niet alleen een losse hash) zodat `version`, `channel`, `hardware`, `url`, `sha256` en `size` allemaal door de handtekening gedekt zijn:

```json
{
  "schema": 2,
  "version": "OTN-1.6.0",
  "channel": "stable",
  "issued_at": 1798400000,
  "key_id": "otn-prod-2027-01",
  "builds": {
    "esp8266-nodemcu": {
      "url": "https://laav.github.io/OpenTempNode/stable/opentempnode-esp8266-nodemcu.bin",
      "sha256": "<64 hex>",
      "size": 612608
    },
    "esp32": { "url": "...", "sha256": "<64 hex>", "size": 1361632 },
    "esp32-s3": { "url": "...", "sha256": "<64 hex>", "size": 1350624 }
  },
  "signature_ecdsa_p256_sha256": "<base64 ASN.1 DER>"
}
```

- De handtekening wordt berekend over de canonieke JSON-representatie (vaste velden/volgorde, zonder het veld `signature_ecdsa_p256_sha256`).
- Het apparaat bewaart een kleine tabel van vertrouwde publieke sleutels (`key_id` → ongecomprimeerd P-256-punt van 65 bytes + `not_before`/`revoked`).

## 4. Sleutelbeheer, rotatie & bescherming

1. **Private signing key:**
   - **Nooit** in de Git-repository, firmware of buildlogs plaatsen.
   - Bewaar een offline master-recovery key op hardware (bijv. offline versleutelde backup / HSM).
   - Gebruik een aparte GitHub Environment secret (`OTA_SIGNING_KEY_PEM`) beschermd met *required reviewers* voor release-tags.
2. **Sleutelrotatie:**
   - Bundel gelijktijdig de actieve sleutel (`k1`) én de volgende publieke sleutel (`k2`) in een overgangsrelease.
   - Schakel in de daaropvolgende release de signing-pipeline om naar `k2` (`key_id: "otn-prod-2027-02"`).
   - Verwijder `k1` pas nadat alle veldapparaten zijn geüpdatet.
3. **Ontbrekende of ongeldige handtekening:**
   - Pull-OTA weigert de update **fail-closed** zonder enige fallback naar ongesigneerde updates.
   - Handmatige `.bin`-upload via USB (fysieke toegang) blijft beschikbaar als recovery-pad; handmatige web-upload kan expliciet beperkt worden tot admin-auth met optionele waarschuwing of eveneens signature-verificatie eisen via een `.sig`-companionbestand.

## 5. Migratie van bestaande installaties

- **Fase 1 (`OTN-1.5.0`, nu):** Verplicht `https://`, strikte `validateFirmwareImageHeader()` (incl. ESP8266 flash-grootte), strikte `isValidSha256Hex()`, en dit voorstel.
- **Fase 2 (`OTN-1.6.0`, dual-manifest):** `release.yml` blijft zowel het oude `stable.json` (voor `1.4.x`/`1.5.x`) als een gesigneerd `stable-v2.json` publiceren. Nieuwe firmware gebruikt uitsluitend `stable-v2.json` en weigert ongesigneerde manifesten.
- **Fase 3:** Anti-rollback op basis van `min_fw_version` in NVS/config zodra een securityfix downgrades onveilig maakt.

## 6. Verschil met hardwarematige Secure Boot

Applicatiegestuurde OTA-handtekeningverificatie beschermt **niet** tegen iemand met fysieke toegang tot UART/SPI-flash of tegen bugs in de bootloader. Alleen **ESP32 / ESP32-S3** ondersteunen hardwarematige **Secure Boot V2 + Flash Encryption** (eFuses); de ESP8266 heeft die hardwarefunctionaliteit niet.
