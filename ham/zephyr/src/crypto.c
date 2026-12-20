/* NIC-Tiros — Ham's cryptography by PSA (the nRF54's CRACEN): AES-128-CCM with a 4 B tag for the
 * frames (seal.h's ccm_fn, as the units'), SHA-256 for the page's lock, the random. */
#include <psa/crypto.h>
#include <stdio.h>
#include <string.h>
#include "app.h"

static int ready(void)
{
	static int ok;
	if (!ok && psa_crypto_init() == PSA_SUCCESS) {
		ok = 1;
	}
	return ok;
}

int ccm_psa(const uint8_t key[16], const uint8_t nonce[NONCE_LEN], const uint8_t *aad, size_t aad_len,
	    const uint8_t *in, uint8_t *out, size_t len, uint8_t tag[4], int encrypt)
{
	psa_key_attributes_t a = PSA_KEY_ATTRIBUTES_INIT;
	psa_key_id_t id;
	psa_algorithm_t alg = PSA_ALG_AEAD_WITH_SHORTENED_TAG(PSA_ALG_CCM, 4);
	uint8_t buf[256 + 4];
	size_t n = 0;
	psa_status_t st;

	if (!ready() || len > 256) {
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
		st = psa_aead_decrypt(id, alg, nonce, NONCE_LEN, aad, aad_len, buf, len + 4, out ? out : buf,
				      len ? len : 1, &n);
	}
	psa_destroy_key(id);
	return st == PSA_SUCCESS ? 0 : -1;
}

void sha256_hex(const char *s, size_t n, char out[65])
{
	uint8_t d[32] = { 0 };
	size_t k = 0;

	if (ready()) {
		psa_hash_compute(PSA_ALG_SHA_256, (const uint8_t *)s, n, d, sizeof(d), &k);
	}
	for (int i = 0; i < 32; i++) {
		sprintf(out + 2 * i, "%02x", d[i]);
	}
}

void random_bytes(void *p, size_t n)
{
	if (ready()) {
		psa_generate_random(p, n);
	}
}

void random_hex(char out[33])
{
	uint8_t b[16];
	random_bytes(b, sizeof(b));
	for (int i = 0; i < 16; i++) {
		sprintf(out + 2 * i, "%02x", b[i]);
	}
}
