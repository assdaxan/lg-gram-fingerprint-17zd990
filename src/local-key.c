/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "local-key.h"
#include "error.h"
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <openssl/evp.h>

gboolean
gv_key_read (const char *dir, GvKey *key, GError **error)
{
  struct stat st;
  int d = open (dir, O_RDONLY | O_CLOEXEC | O_DIRECTORY | O_NOFOLLOW);
  int fd = -1;
  gboolean ok = FALSE;
  gv_key_clear (key);
  if (d >= 0 && fstat (d, &st) == 0 && st.st_uid == geteuid () && (st.st_mode & 07777) == 0700)
    fd = openat (d, GV_KEY_NAME, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
  if (fd >= 0 && fstat (fd, &st) == 0 && S_ISREG (st.st_mode) &&
      (st.st_mode & 07777) == 0600 && st.st_uid == geteuid () && st.st_nlink == 1 &&
      st.st_size == sizeof *key && read (fd, key->data, sizeof *key) == sizeof *key)
    ok = CRYPTO_memcmp (key->data, (guint8[32]) {0}, 32) != 0;
  if (fd >= 0) close (fd);
  if (d >= 0) close (d);
  if (ok) return TRUE;
  gv_key_clear (key);
  return gv_error_false (error, GV_ERROR_NOT_PROVISIONED,
                         "Local sensor key missing, invalid or unsafe permissions");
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
