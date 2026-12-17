/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <glib/gstdio.h>
#include "local-key.h"
#include "compat.h"
#include "proto.h"
#include "hw.h"
#include "sensor.h"
#include "tls.h"
#include <openssl/evp.h>
#include <unistd.h>

static void
test_permissions (void)
{
  g_autofree char *d = g_dir_make_tmp ("lgfp-test-XXXXXX", NULL);
  g_autofree char *f = g_build_filename (d, GV_KEY_NAME, NULL);
  g_auto(GvKey) k = {0};
  char buf[32] = {0};
  g_assert_false (gv_key_read (d, &k, NULL));
  g_assert_true (g_file_set_contents (f, buf, sizeof buf, NULL));
  g_assert_cmpint (chmod (f, 0600), ==, 0);
  g_assert_false (gv_key_read (d, &k, NULL));
  buf[0] = 9;
  g_assert_true (g_file_set_contents (f, buf, sizeof buf, NULL));
  g_assert_cmpint (chmod (f, 0600), ==, 0);
  g_assert_true (gv_key_read (d, &k, NULL));
  g_autofree char *extra = g_build_filename (d, "extra", NULL);
  g_assert_cmpint (link (f, extra), ==, 0);
  g_assert_false (gv_key_read (d, &k, NULL));
  g_assert_cmpint (unlink (extra), ==, 0);
  g_assert_cmpint (chmod (d, 0750), ==, 0);
  g_assert_false (gv_key_read (d, &k, NULL));
  g_assert_cmpint (chmod (d, 0700), ==, 0);
  g_assert_true (gv_key_read (d, &k, NULL));
  g_assert_true (g_file_set_contents (f, buf, 31, NULL));
  g_assert_cmpint (chmod (f, 0600), ==, 0);
  g_assert_false (gv_key_read (d, &k, NULL));
  g_assert_true (g_file_set_contents (f, buf, 32, NULL));
  g_assert_cmpint (chmod (f, 0644), ==, 0);
  g_assert_false (gv_key_read (d, &k, NULL));
  g_assert_cmpint (k.data[0], ==, 0);
  g_assert_cmpint (unlink (f), ==, 0);
  g_assert_cmpint (symlink ("/dev/null", f), ==, 0);
  g_assert_false (gv_key_read (d, &k, NULL));
  g_assert_cmpint (unlink (f), ==, 0);
  g_assert_cmpint (rmdir (d), ==, 0);
}

static void
test_systemd_credential (void)
{
  g_autofree char *dir = g_dir_make_tmp ("lgfp-cred-XXXXXX", NULL);
  g_autofree char *file = g_build_filename (dir, GV_CREDENTIAL_ID, NULL);
  g_autofree char *legacy = g_build_filename (dir, GV_KEY_NAME, NULL);
  g_auto(GvKey) key = {0};
  char buf[32] = {42};
  /* A valid legacy file must not satisfy a request for a service credential. */
  g_assert_true (g_file_set_contents (legacy, buf, 32, NULL));
  g_assert_cmpint (chmod (legacy, 0600), ==, 0);
  g_assert_false (gv_service_key_read (dir, &key, NULL));
  g_assert_true (g_file_set_contents (file, buf, 32, NULL));
  g_assert_cmpint (chmod (file, 0600), ==, 0);
  g_assert_false (gv_service_key_read (dir, &key, NULL));
  g_assert_cmpint (chmod (file, 0400), ==, 0);
  g_assert_cmpint (chmod (dir, 0500), ==, 0);
  g_assert_true (gv_service_key_read (dir, &key, NULL));
  g_assert_cmpmem (&key, sizeof key, buf, sizeof buf);
  g_assert_cmpint (chmod (dir, 0755), ==, 0);
  g_assert_false (gv_service_key_read (dir, &key, NULL));
  g_assert_cmpint (key.data[0], ==, 0);
  g_assert_cmpint (chmod (dir, 0700), ==, 0);
  g_assert_true (g_file_set_contents (file, buf, 31, NULL));
  g_assert_cmpint (chmod (file, 0400), ==, 0);
  g_assert_false (gv_service_key_read (dir, &key, NULL));
  buf[0] = 0;
  g_assert_true (g_file_set_contents (file, buf, 32, NULL));
  g_assert_cmpint (chmod (file, 0400), ==, 0);
  g_assert_false (gv_service_key_read (dir, &key, NULL));
  g_assert_cmpint (unlink (file), ==, 0);
  g_assert_cmpint (chmod (legacy, 0400), ==, 0);
  g_assert_cmpint (symlink (legacy, file), ==, 0);
  g_assert_false (gv_service_key_read (dir, &key, NULL));
  g_assert_cmpint (unlink (file), ==, 0);
  g_assert_cmpint (unlink (legacy), ==, 0);
  g_assert_cmpint (rmdir (dir), ==, 0);
}

static void
test_offer (void)
{
  guint8 h[52] = {22,3,3,0,47,1,0,0,43,3,3,[44]=0,4,0,0xae,0,0xff,1,0};
  GvOffer offer;
  for (gsize n=0; n<sizeof h; n++)
    g_assert_false (gv_parse_offer (h,n,&offer));
  g_assert_true (gv_parse_offer (h,sizeof h,&offer));
  g_assert_true (offer.have_psk);
  g_assert_cmpint (offer.version, ==, 0x0303);
  g_assert_cmpint (offer.count, ==, 2);
  guint8 ext[58] = {0};
  memcpy (ext, h, sizeof h);
  ext[4] += 6;
  ext[8] += 6;
  ext[53] = 4;
  g_assert_true (gv_parse_offer (ext, sizeof ext, &offer));
  ext[57] = 1;
  g_assert_false (gv_parse_offer (ext, sizeof ext, &offer));
  h[47] = 0x3c;
  g_assert_true (gv_parse_offer (h,sizeof h,&offer));
  g_assert_false (offer.have_psk);
  h[43] = 255;
  g_assert_false (gv_parse_offer (h,sizeof h,&offer));
}

static void
test_allowlist (void)
{
  guint8 p[256] = {0};
  for (int auth=0; auth<2; auth++)
    for (int cmd=0; cmd<256; cmd++)
      for (int n=0; n<=256; n++)
        if (gv_allowed_request (cmd, p, n, auth))
          g_assert_true ((n == 2 && (cmd == GV_CMD_FW_VERSION || cmd == GV_CMD_REQUEST_TLS ||
                        cmd == GV_CMD_READ_OTP || cmd == GV_CMD_TLS_STATE)) ||
                        (n == GV_CFG_SIZE && auth && cmd == GV_CMD_UPLOAD_CFG));
  guint8 q[16] = {32,0,0,0,0,0,0,0,1,0,2,0xbb};
  g_assert_true (gv_allowed_request (GV_CMD_PSK_READ,q,16,FALSE));
  for (int i=0; i<16; i++)
    {
      q[i] ^= 1;
      g_assert_false (gv_allowed_request (GV_CMD_PSK_READ,q,16,TRUE));
      q[i] ^= 1;
    }
  p[0]=1;
  g_assert_false (gv_allowed_request (GV_CMD_GET_IMAGE,p,2,FALSE));
  g_assert_true (gv_allowed_request (GV_CMD_GET_IMAGE,p,2,TRUE));
}
static void
test_reference_digest (void)
{
  g_auto(GvKey) zero = {0};
  guint8 digest[32];
  unsigned int n = 0;
  g_assert_cmpint (EVP_Digest (zero.data, sizeof zero.data, digest, &n, EVP_sha256 (), NULL), ==, 1);
  g_assert_cmpuint (n, ==, 32);
  g_assert_cmpmem (gv_pmk_hash_psk0, 32, digest, 32);
  g_assert_false (gv_key_matches (&zero, digest));
  g_assert_null (gv_tls_new (zero.data, sizeof zero.data));
}

static void
test_config_pin (void)
{
  g_autofree char *d = g_dir_make_tmp ("lgfp-cfg-XXXXXX", NULL);
  g_autofree char *f = g_build_filename (d, "config.bin", NULL);
  guint8 cfg[GV_CFG_SIZE]={0}, out[GV_CFG_SIZE];
  gv_cfg_fix_checksum (cfg);
  g_assert_true (g_file_set_contents (f, (char *)cfg, sizeof cfg, NULL));
  g_assert_false (gv_config_load (f, out, NULL));
  g_assert_cmpint (unlink (f), ==, 0);
  g_assert_cmpint (rmdir (d), ==, 0);
  const char *path = g_getenv ("LGFP_TEST_CONFIG");
  if (path) g_assert_true (gv_config_load (path, out, NULL));
}

int main (int argc, char **argv)
{
  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/compat/permissions", test_permissions);
  g_test_add_func ("/compat/systemd-credential", test_systemd_credential);
  g_test_add_func ("/compat/tls-offer", test_offer);
  g_test_add_func ("/compat/command-filter", test_allowlist);
  g_test_add_func ("/compat/config-pin", test_config_pin);
  g_test_add_func ("/compat/zero-reference", test_reference_digest);
  return g_test_run ();
}
