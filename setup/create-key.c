/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Linked only by the separate pairing tool and tests. Never replace a key. */
#include "maintenance.h"
#include "error.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <openssl/rand.h>

gboolean
gv_key_prepare (const char *dir, GvKey *key, GError **error)
{
  struct stat st;
  g_auto(GvKey) fresh = {0};
  g_autofree char *parent = g_path_get_dirname (dir);
  if (g_str_equal (dir, GV_PRIVATE_DIR) && gv_tpm_configured ())
    return gv_error_false (error, GV_ERROR_IO, "TPM mode active. First-use pairing is disabled.");
  if (gv_key_read (dir, key, NULL)) return TRUE;
  if (mkdir (dir, 0700) && errno != EEXIST)
    return gv_error_false (error, GV_ERROR_IO, "Cannot create private directory");
  int p = open (parent, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
  int d = open (dir, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
  int fd = -1;
  gboolean ok = FALSE;
  if (p >= 0 && fsync (p) == 0 && d >= 0 && fstat (d, &st) == 0 &&
      st.st_uid == geteuid () && (st.st_mode & 07777) == 0700 &&
      RAND_priv_bytes (fresh.data, sizeof fresh.data) == 1)
    fd = openat (d, GV_KEY_NAME, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
  if (fd >= 0)
    {
      ok = write (fd, fresh.data, sizeof fresh.data) == sizeof fresh.data && fsync (fd) == 0;
      if (close (fd) || fsync (d)) ok = FALSE;
    }
  if (d >= 0) close (d);
  if (p >= 0) close (p);
  if (ok && gv_key_read (dir, key, NULL) && !CRYPTO_memcmp (key, &fresh, sizeof fresh))
    return TRUE;
  gv_key_clear (key);
  return gv_error_false (error, GV_ERROR_IO, "Cannot safely persist or reuse local key, no change to sensor");
}
