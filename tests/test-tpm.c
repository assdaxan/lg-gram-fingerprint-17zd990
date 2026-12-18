/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Exercise private file checks without providing a path override in the driver.
 * All fixtures are synthetic. No running service, TPM or existing files required. */
#include <glib/gstdio.h>
#include "../src/tpm-credential.c"

static const char tpm[] = "DHzAexF2RZGcSwvqCLwg/gAAAAAAAAAAAAAAAAAAAAAAAAAA";
typedef struct {
  char *store, *runtime, *sealed, *live;
  GvKey key;
} Fixture;

static void
put (const char *file, const void *buf, gsize n, mode_t mode)
{
  g_assert_true (g_file_set_contents (file, buf, n, NULL));
  g_assert_cmpint (chmod (file, mode), ==, 0);
}

static void
before (Fixture *f, gconstpointer unused)
{
  f->store = g_dir_make_tmp ("lgfp-format-XXXXXX", NULL);
  f->runtime = g_dir_make_tmp ("lgfp-cred-XXXXXX", NULL);
  f->sealed = g_build_filename (f->store, GV_CREDENTIAL_ID, NULL);
  f->live = g_build_filename (f->runtime, GV_CREDENTIAL_ID, NULL);
  put (f->sealed, tpm, strlen (tpm), 0600);
  put (f->live, (guint8[32]) {42}, 32, 0400);
  g_assert_true (read_credential (f->store, f->runtime, &f->key));
  g_assert_cmpuint (f->key.data[0], ==, 42);
}

static void
after (Fixture *f, gconstpointer unused)
{
  gv_key_clear (&f->key);
  g_assert_cmpint (unlink (f->live), ==, 0);
  g_assert_cmpint (unlink (f->sealed), ==, 0);
  g_assert_cmpint (rmdir (f->store), ==, 0);
  g_assert_cmpint (rmdir (f->runtime), ==, 0);
  g_free (f->store);
  g_free (f->runtime);
  g_free (f->sealed);
  g_free (f->live);
}

static void
reject (Fixture *f)
{
  memset (&f->key, 1, sizeof f->key);
  g_assert_false (read_credential (f->store, f->runtime, &f->key));
  g_assert_cmpmem (&f->key, sizeof f->key, ((guint8[32]) {0}), 32);
}

static void
formats (Fixture *f, gconstpointer unused)
{
  const char *other[] = {
    "Whxqht+dQJax1aZeCGLxmgAAAAAAAAAAAAAAAAAAAAAAAAAA", /* host */
    "k6iUCUh0RJCQyvL8k8q1UwAAAAAAAAAAAAAAAAAAAAAAAAAA", /* host+tpm2 */
    "BYRp2vb1QySABUnaD46i+wAAAAAAAAAAAAAAAAAAAAAAAAAA", /* null */
    "DHzAexF2RZGcSwvqCLwg/g",                           /* truncated */
    "!!!invalid!!!not-a-valid-systemd-credential!!!!!!"
  };
  for (gsize i = 0; i < G_N_ELEMENTS (other); ++i)
    {
      put (f->sealed, other[i], strlen (other[i]), 0600);
      reject (f);
    }
  put (f->sealed, tpm, strlen (tpm), 0600);
  g_assert_cmpint (truncate (f->sealed, 65537), ==, 0);
  reject (f);
}

static void
permissions (Fixture *f, gconstpointer unused)
{
  g_assert_cmpint (chmod (f->runtime, 0500), ==, 0);
  g_assert_true (read_credential (f->store, f->runtime, &f->key));
  g_assert_cmpint (chmod (f->runtime, 0750), ==, 0);
  reject (f);
  g_assert_cmpint (chmod (f->runtime, 0700), ==, 0);
  g_assert_cmpint (chmod (f->live, 0600), ==, 0);
  reject (f);
  g_assert_cmpint (chmod (f->live, 0400), ==, 0);
  g_assert_cmpint (chmod (f->sealed, 0644), ==, 0);
  reject (f);
  g_assert_cmpint (chmod (f->sealed, 0600), ==, 0);
  g_assert_cmpint (chmod (f->store, 0755), ==, 0);
  reject (f);
  g_assert_cmpint (chmod (f->store, 0700), ==, 0);
  g_assert_true (read_credential (f->store, f->runtime, &f->key));
}

static void
no_fallback (Fixture *f, gconstpointer unused)
{
  g_autofree char *extra = g_build_filename (f->runtime, "pairing.bin", NULL);
  g_assert_cmpint (link (f->live, extra), ==, 0);
  reject (f);
  g_assert_cmpint (unlink (f->live), ==, 0);
  g_assert_cmpint (chmod (extra, 0600), ==, 0);
  reject (f);
  g_assert_cmpint (chmod (extra, 0400), ==, 0);
  g_assert_cmpint (symlink (extra, f->live), ==, 0);
  reject (f);
  g_assert_cmpint (unlink (extra), ==, 0);
  g_assert_cmpint (unlink (f->live), ==, 0);
  put (f->live, (guint8[32]) {42}, 32, 0400);
  g_assert_cmpint (unlink (f->sealed), ==, 0);
  reject (f);
  g_assert_cmpint (symlink (f->live, f->sealed), ==, 0);
  reject (f);
}

static void
invalid_values (Fixture *f, gconstpointer unused)
{
  put (f->live, (guint8[32]) {0}, 32, 0400);
  reject (f);
  put (f->live, (guint8[31]) {7}, 31, 0400);
  reject (f);
  put (f->live, (guint8[33]) {7}, 33, 0400);
  reject (f);
}

static void
units (void)
{
  g_assert_true (trusted_unit (GV_DAEMON_CRED_DIR));
  g_assert_true (trusted_unit (GV_DIAG_CRED_DIR));
  g_assert_true (trusted_unit (GV_SETUP_CRED_DIR));
  g_assert_true (trusted_unit (GV_AUTOPAIR_CRED_DIR));
  g_assert_false (trusted_unit (GV_AUTOPAIR_CRED_DIR "/.."));
  g_assert_false (trusted_unit (NULL));
  g_assert_false (trusted_unit ("/tmp"));
  g_assert_false (trusted_unit (GV_SETUP_CRED_DIR "/.."));
  g_assert_false (trusted_unit (GV_CREDENTIAL_STORE));
  g_auto(GvKey) key = {{42}};
  g_autoptr(GError) error = NULL;
  g_unsetenv ("CREDENTIALS_DIRECTORY");
  g_assert_false (gv_key_read (&key, &error));
  g_assert_error (error, GV_ERROR, GV_ERROR_NOT_PROVISIONED);
  g_assert_cmpuint (key.data[0], ==, 0);
}

int main (int argc, char **argv)
{
  g_test_init (&argc, &argv, NULL);
  g_test_add ("/tpm/formats", Fixture, NULL, before, formats, after);
  g_test_add ("/tpm/permissions", Fixture, NULL, before, permissions, after);
  g_test_add ("/tpm/no-fallback", Fixture, NULL, before, no_fallback, after);
  g_test_add ("/tpm/invalid-values", Fixture, NULL, before, invalid_values, after);
  g_test_add_func ("/tpm/units", units);
  return g_test_run ();
}
