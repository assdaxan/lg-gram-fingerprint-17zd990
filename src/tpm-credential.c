/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "tpm-credential.h"
#include "error.h"
#include <fcntl.h>
#include <openssl/evp.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* The authenticated format identifier in systemd v259, src/shared/creds-util.h.
 * Reject host-only, hybrid, null and unknown formats. systemd authenticates and
 * decrypts the complete envelope, including this identifier, before unit start. */
static gboolean
tpm2_header (int fd)
{
  static const guint8 tpm2_hmac[16] = {
    0x0c, 0x7c, 0xc0, 0x7b, 0x11, 0x76, 0x45, 0x91,
    0x9c, 0x4b, 0x0b, 0xea, 0x08, 0xbc, 0x20, 0xfe
  };
  char prefix[24];
  guint8 decoded[18];
  gint state = 0;
  guint save = 0;
  return read (fd, prefix, sizeof prefix) == sizeof prefix &&
         g_base64_decode_step (prefix, sizeof prefix, decoded, &state, &save) == sizeof decoded &&
         !memcmp (decoded, tpm2_hmac, sizeof tpm2_hmac);
}

static gboolean
trusted_unit (const char *dir)
{
  return !g_strcmp0 (dir, GV_DAEMON_CRED_DIR) ||
         !g_strcmp0 (dir, GV_DIAG_CRED_DIR) ||
         !g_strcmp0 (dir, GV_AUTOPAIR_CRED_DIR) ||
         !g_strcmp0 (dir, GV_SETUP_CRED_DIR);
}

/* The file in /etc is ciphertext. Only the per-unit read-only file can
 * supply a secret. Use directory descriptors and reject links and devices. */
static int
open_credential (const char *dir, gboolean sealed)
{
  struct stat st;
  int d = open (dir, O_RDONLY | O_CLOEXEC | O_DIRECTORY | O_NOFOLLOW);
  int fd = -1;
  if (d < 0) return -1;
  if (!fstat (d, &st) && st.st_uid == geteuid () && st.st_gid == getegid () &&
      ((st.st_mode & 07777) == 0700 || (!sealed && (st.st_mode & 07777) == 0500)))
    fd = openat (d, GV_CREDENTIAL_ID, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
  close (d);
  if (fd < 0) return -1;
  if (!fstat (fd, &st) && S_ISREG (st.st_mode) && st.st_uid == geteuid () &&
      st.st_gid == getegid () && st.st_nlink == 1 &&
      (st.st_mode & 07777) == (sealed ? 0600 : 0400) &&
      (sealed ? (st.st_size > 32 && st.st_size <= 65536) : st.st_size == sizeof (GvKey)))
    return fd;
  close (fd);
  return -1;
}

static gboolean
read_credential (const char *store, const char *runtime, GvKey *key)
{
  gv_key_clear (key);
  int fd = open_credential (store, TRUE);
  if (fd < 0) return FALSE;
  gboolean ok = tpm2_header (fd);
  close (fd);
  if (!ok) return FALSE;

  fd = open_credential (runtime, FALSE);
  if (fd < 0) return FALSE;
  ok = read (fd, key->data, sizeof key->data) == sizeof key->data &&
       CRYPTO_memcmp (key->data, (guint8[32]) {0}, sizeof key->data) != 0;
  close (fd);
  if (!ok) gv_key_clear (key);
  return ok;
}

gboolean
gv_key_read (GvKey *key, GError **error)
{
  struct stat st;
  const char *dir = g_getenv ("CREDENTIALS_DIRECTORY");
  gv_key_clear (key);
  if (geteuid () || getegid () || !trusted_unit (dir) ||
      lstat ("/dev/tpmrm0", &st) || !S_ISCHR (st.st_mode) ||
      !read_credential (GV_CREDENTIAL_STORE, dir, key))
    return gv_error_false (error, GV_ERROR_NOT_PROVISIONED,
                           "A TPM 2.0 systemd service credential is required");
  return TRUE;
}

gboolean
gv_key_compare (const GvKey *key, const guint8 *hash, gboolean *matches)
{
  guint8 want[32] = {0};
  unsigned int n = 0;
  gboolean ok = CRYPTO_memcmp (key->data, (guint8[32]) {0}, 32) != 0 &&
                EVP_Digest (key->data, 32, want, &n, EVP_sha256 (), NULL) == 1 && n == 32;
  *matches = ok && CRYPTO_memcmp (want, hash, 32) == 0;
  OPENSSL_cleanse (want, sizeof want);
  return ok;
}

gboolean
gv_key_matches (const GvKey *key, const guint8 *hash)
{
  gboolean matches = FALSE;
  return gv_key_compare (key, hash, &matches) && matches;
}
