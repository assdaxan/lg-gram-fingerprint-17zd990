/* Modified 2026-12-18 for the 17ZD990 port. See NOTICE. */
/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Wrapping vectors from Iverik/goodix-521d-linux, 29e3a8c. */
#include <stdio.h>
#include <glib/gstdio.h>
#include <unistd.h>
#include <openssl/evp.h>
#include "maintenance.h"

static void
hex (const char *s, guint8 *out, gsize n)
{
  for (gsize i = 0; i < n; i++)
    sscanf (s + 2 * i, "%2hhx", &out[i]);
}

static void
test_wrap (void)
{
  guint8 psk[32], blob[96], want[96];

  /* upstream's replayed zero-key blob */
  memset (psk, 0, 32);
  hex ("ec35ae3abb45ed3f12c4751f1e5c2cc05b3c5452e9104d9f2a3118644f37a04b"
       "6fd66b1d97cf80f1345f76c84f03ff30bb51bf308f2a9875c41e6592cd2a2f9e"
       "60809b17b5316037b69bb2fa5d4c8ac31edb3394046ec06bbdacc57da6a756c5", want, 96);
  g_assert_true (gv_wrap_key (psk, blob));
  g_assert_cmpmem (blob, 96, want, 96);

  for (int i = 0; i < 32; i++)
    psk[i] = i;
  hex ("ec35ae3abb45ed3f12c4751f1e5c2cc019147cbb4d1b672389b25e83c8929855"
       "1a3b4e501275261e16977e5c7f516dbb416b4d71c942e9abe525635e351b65e4"
       "b4abb2eb90f69bc19bae6e08d58d52405eadb22a95e9e1839bebb37bf8aaace2", want, 96);
  g_assert_true (gv_wrap_key (psk, blob));
  g_assert_cmpmem (blob, 96, want, 96);
}

static void
test_key_match (void)
{
  g_auto(GvKey) key = {0};
  guint8 digest[32];
  unsigned int n = 0;
  key.data[0] = 42;
  g_assert_true (EVP_Digest (&key, sizeof key, digest, &n, EVP_sha256 (), NULL));
  g_assert_true (gv_key_matches (&key, digest));
  digest[0] ^= 1;
  g_assert_false (gv_key_matches (&key, digest));
  gboolean matches = TRUE;
  g_assert_true (gv_key_compare (&key, digest, &matches));
  g_assert_false (matches);
  gv_key_clear (&key);
  g_assert_false (gv_key_compare (&key, digest, &matches));
  g_assert_false (matches);
  g_assert_cmpmem (&key, sizeof key, ((guint8[32]) {0}), sizeof key);
}

int main (int argc, char **argv)
{
  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/pairing/wrap-vectors", test_wrap);
  g_test_add_func ("/pairing/key-match", test_key_match);
  return g_test_run ();
}
