/* Modified 2026-12-18 for the 17ZD990 port. See NOTICE. */
/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Encryption routine from Iverik/goodix-521d-linux, 29e3a8c.
 * For new, locally generated keys only. */
#include "maintenance.h"
#include <string.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>

/* Constants of the ASUS/Goodix Windows driver (Wbdi.dll SecWhiteEncrypt). */
static const guint8 WB_KEY[16] = {
  0xb7, 0xe7, 0xf2, 0x34, 0xc4, 0xe9, 0x8b, 0x9e,
  0xef, 0x95, 0xbf, 0xe6, 0x65, 0xba, 0xca, 0xd2,
};
static const guint8 WB_KEY2[16] = {
  0xb8, 0x0a, 0x0a, 0x33, 0xed, 0x2d, 0xde, 0x8a,
  0x98, 0xbe, 0x21, 0xf0, 0x29, 0x42, 0xad, 0x7f,
};
static const guint8 WB_IV[16] = {
  0xec, 0x35, 0xae, 0x3a, 0xbb, 0x45, 0xed, 0x3f,
  0x12, 0xc4, 0x75, 0x1f, 0x1e, 0x5c, 0x2c, 0xc0,
};
gboolean
gv_wrap_key (const guint8 psk[32], guint8 blob[96])
{
  EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new ();
  guint8 mac_key[32];
  guint8 *ct = blob + 16;
  int n1 = 0, n2 = 0;
  unsigned int mlen = 0;
  gboolean ok = FALSE;

  memcpy (blob, WB_IV, 16);
  memcpy (mac_key, WB_KEY, 16);
  memcpy (mac_key + 16, WB_KEY2, 16);
  /* PKCS#7: 32-byte key -> one full padding block -> 48 bytes */
  if (ctx &&
      EVP_EncryptInit_ex (ctx, EVP_aes_128_cbc (), NULL, WB_KEY, WB_IV) &&
      EVP_EncryptUpdate (ctx, ct, &n1, psk, 32) &&
      EVP_EncryptFinal_ex (ctx, ct + n1, &n2) &&
      n1 + n2 == 48 &&
      HMAC (EVP_sha256 (), mac_key, sizeof mac_key, ct, 48, blob + 64, &mlen) &&
      mlen == 32)
    ok = TRUE;
  EVP_CIPHER_CTX_free (ctx);
  OPENSSL_cleanse (mac_key, sizeof mac_key);
  return ok;
}
