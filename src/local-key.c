/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "local-key.h"
#include "error.h"
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <openssl/evp.h>

#include <errno.h>
#include <string.h>

/* A missing or inaccessible credential must not silently select a disk key. */
static gboolean
present_or_inaccessible (const char *path)
{
  struct stat st;
  return lstat (path, &st) == 0 || errno != ENOENT;
}

gboolean
gv_tpm_configured (void)
{
  return present_or_inaccessible (GV_TPM_MARKER) || present_or_inaccessible (GV_CREDENTIAL_PATH);
}

static gboolean
read_key_file (const char *dir, const char *name, gboolean service, GvKey *key, GError **error)
{
  struct stat st;
  int d = open (dir, O_RDONLY | O_CLOEXEC | O_DIRECTORY | O_NOFOLLOW);
  int fd = -1;
  gboolean ok = FALSE;
  gv_key_clear (key);
  if (d >= 0 && fstat (d, &st) == 0 && st.st_uid == geteuid () &&
      ((st.st_mode & 07777) == 0700 || (service && (st.st_mode & 07777) == 0500)))
    fd = openat (d, name, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
  if (fd >= 0 && fstat (fd, &st) == 0 && S_ISREG (st.st_mode) &&
      (st.st_mode & 07777) == (service ? 0400 : 0600) && st.st_uid == geteuid () &&
      st.st_nlink == 1 && st.st_size == sizeof *key &&
      read (fd, key->data, sizeof *key) == sizeof *key)
    ok = CRYPTO_memcmp (key->data, (guint8[32]) {0}, 32) != 0;
  if (fd >= 0) close (fd);
  if (d >= 0) close (d);
  if (ok) return TRUE;
  gv_key_clear (key);
  return gv_error_false (error, GV_ERROR_NOT_PROVISIONED,
                         "Sensor key missing, invalid or unsafe permissions");
}

gboolean
gv_service_key_read (const char *dir, GvKey *key, GError **error)
{
  return read_key_file (dir, GV_CREDENTIAL_ID, TRUE, key, error);
}

gboolean
gv_key_read (const char *dir, GvKey *key, GError **error)
{
  if (g_str_equal (dir, GV_PRIVATE_DIR) && gv_tpm_configured ())
    {
      struct stat st;
      const char *runtime = g_getenv ("CREDENTIALS_DIRECTORY");
      gv_key_clear (key);
      if (geteuid () != 0 ||
          (g_strcmp0 (runtime, GV_DAEMON_CRED_DIR) && g_strcmp0 (runtime, GV_DIAG_CRED_DIR)) ||
          lstat (GV_CREDENTIAL_STORE, &st) || !S_ISDIR (st.st_mode) ||
          st.st_uid != 0 || (st.st_mode & 07777) != 0700 ||
          lstat (GV_CREDENTIAL_PATH, &st) || !S_ISREG (st.st_mode) ||
          st.st_uid != 0 || (st.st_mode & 07777) != 0600 || st.st_nlink != 1 ||
          st.st_size <= (off_t) sizeof *key || st.st_size > 65536)
        return gv_error_false (error, GV_ERROR_NOT_PROVISIONED,
                               "TPM mode requires a protected systemd credential");
      return gv_service_key_read (runtime, key, error);
    }
  return read_key_file (dir, GV_KEY_NAME, FALSE, key, error);
}

gboolean
gv_key_matches (const GvKey *key, const guint8 *hash)
{
  guint8 want[32];
  unsigned int n = 0;
  return CRYPTO_memcmp (key->data, (guint8[32]) {0}, 32) != 0 &&
         EVP_Digest (key->data, 32, want, &n, EVP_sha256 (), NULL) == 1 &&
         n == 32 && CRYPTO_memcmp (want, hash, 32) == 0;
}
