/* NIC-Tiros — AES-128-CCM with a 4 B tag by PSA (the nRF54's CRACEN): seal.h's ccm_fn. The key
 * imported for the call and destroyed after it; the set's key itself lives in what is kept. */
#include <psa/crypto.h>
#include <string.h>
#include "glue.h"

int ccm_psa(const uint8_t key[16], const uint8_t nonce[NONCE_LEN], const uint8_t *aad, size_t aad_len,
	    const uint8_t *in, uint8_t *out, size_t len, uint8_t tag[4], int encrypt)
{
	static int ready;
	psa_key_attributes_t a = PSA_KEY_ATTRIBUTES_INIT;
	psa_key_id_t id;
	psa_algorithm_t alg = PSA_ALG_AEAD_WITH_SHORTENED_TAG(PSA_ALG_CCM, 4);
	uint8_t buf[256 + 4];
	size_t n = 0;
	psa_status_t st;

	if (!ready) {
		if (psa_crypto_init() != PSA_SUCCESS) {
			return -1;
		}
		ready = 1;
	}
	if (len > 256) {
		return -1;
	}
	psa_set_key_usage_flags(&a, PSA_KEY_USAGE_ENCRYPT | PSA_KEY_USAGE_DECRYPT);
	psa_set_key_algorithm(&a, alg);
	psa_set_key_type(&a, PSA_KEY_TYPE_AES);
	psa_set_key_bits(&a, 128);
	if (psa_import_key(&a, key, 16, &id) != PSA_SUCCESS) {
		return -1;
	}
	if (encrypt) {
		st = psa_aead_encrypt(id, alg, nonce, NONCE_LEN, aad, aad_len, in, len, buf, sizeof(buf), &n);
		if (st == PSA_SUCCESS && n == len + 4) {
			memcpy(out, buf, len);
			memcpy(tag, buf + len, 4);
		}
	} else {
		memcpy(buf, in, len);
		memcpy(buf + len, tag, 4);
		st = psa_aead_decrypt(id, alg, nonce, NONCE_LEN, aad, aad_len, buf, len + 4, out ? out : buf, len ? len : 1, &n);
	}
	psa_destroy_key(id);
	return st == PSA_SUCCESS ? 0 : -1;
}
