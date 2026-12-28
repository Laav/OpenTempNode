#include "security/ecdsa_p256.h"

#if defined(OTN_TARGET_ESP8266) || defined(OTN_CRYPTO_BEARSSL)

#include <bearssl/bearssl.h>

#if defined(OTN_TARGET_ESP8266)
#include <Arduino.h>
#include <StackThunk.h>

// The P-256 verifier needs more stack than the 4 KB Arduino cont-stack can spare, so it runs on
// BearSSL's heap-allocated second stack, like the core does for TLS and Updater signatures.
extern "C" {
uint32_t otn_ecdsa_p256_verify(const br_ec_public_key* key, const uint8_t* digest,
                               const uint8_t* signature) {
  return br_ecdsa_i15_vrfy_raw(&br_ec_p256_m15, digest, 32, key, signature, 64);
}
make_stack_thunk(otn_ecdsa_p256_verify);
uint32_t thunk_otn_ecdsa_p256_verify(const br_ec_public_key* key, const uint8_t* digest,
                                     const uint8_t* signature);
}
#endif

namespace otn {
namespace security {

EcdsaResult verifyEcdsaP256(const uint8_t point[kP256PointBytes], const uint8_t digest[32],
                            const uint8_t signature[kP256SignatureBytes]) {
  if (!point || !digest || !signature || point[0] != 0x04) {
    return EcdsaResult::Invalid;
  }
  br_ec_public_key key;
  key.curve = BR_EC_secp256r1;
  key.q = const_cast<unsigned char*>(point);
  key.qlen = kP256PointBytes;
#if defined(OTN_TARGET_ESP8266)
  // stack_thunk_add_ref() aborts when its ~6 KB allocation fails, so check headroom first.
  if (stack_thunk_get_refcnt() == 0 && ESP.getMaxFreeBlockSize() < 8192) {
    return EcdsaResult::Unavailable;
  }
  stack_thunk_add_ref();
  ESP.wdtFeed();
  const uint32_t ok = thunk_otn_ecdsa_p256_verify(&key, digest, signature);
  ESP.wdtFeed();
  stack_thunk_del_ref();
#else
  const uint32_t ok =
      br_ecdsa_i15_vrfy_raw(&br_ec_p256_m15, digest, 32, &key, signature, kP256SignatureBytes);
#endif
  return ok == 1 ? EcdsaResult::Valid : EcdsaResult::Invalid;
}

}  // namespace security
}  // namespace otn

#else  // PSA Crypto (ESP32, ESP32-S3, native tests)

#include <psa/crypto.h>

namespace otn {
namespace security {

EcdsaResult verifyEcdsaP256(const uint8_t point[kP256PointBytes], const uint8_t digest[32],
                            const uint8_t signature[kP256SignatureBytes]) {
  if (!point || !digest || !signature || point[0] != 0x04) {
    return EcdsaResult::Invalid;
  }
  if (psa_crypto_init() != PSA_SUCCESS) return EcdsaResult::Unavailable;

  psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
  psa_set_key_type(&attr, PSA_KEY_TYPE_ECC_PUBLIC_KEY(PSA_ECC_FAMILY_SECP_R1));
  psa_set_key_bits(&attr, 256);
  psa_set_key_usage_flags(&attr, PSA_KEY_USAGE_VERIFY_HASH);
  psa_set_key_algorithm(&attr, PSA_ALG_ECDSA(PSA_ALG_SHA_256));

  psa_key_id_t key = 0;
  // psa_import_key() rejects points that are not on the curve.
  const psa_status_t imported = psa_import_key(&attr, point, kP256PointBytes, &key);
  psa_reset_key_attributes(&attr);
  if (imported != PSA_SUCCESS) {
    return imported == PSA_ERROR_INVALID_ARGUMENT ? EcdsaResult::Invalid : EcdsaResult::Unavailable;
  }

  const psa_status_t verified = psa_verify_hash(key, PSA_ALG_ECDSA(PSA_ALG_SHA_256), digest, 32,
                                                signature, kP256SignatureBytes);
  psa_destroy_key(key);
  if (verified == PSA_SUCCESS) return EcdsaResult::Valid;
  return verified == PSA_ERROR_INSUFFICIENT_MEMORY ? EcdsaResult::Unavailable : EcdsaResult::Invalid;
}

}  // namespace security
}  // namespace otn

#endif
