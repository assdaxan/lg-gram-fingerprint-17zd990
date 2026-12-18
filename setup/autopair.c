/* SPDX-License-Identifier: LGPL-2.1-or-later
 * The boot path has no resume mode, no key registration and no capture code. */
#include "maintenance.h"
#include "error.h"
#include "hw.h"
#include <fcntl.h>
#include <unistd.h>

static void
progress (const char *step, double fraction, gpointer data)
{
  if (fraction == 0.0)
    g_print ("autopair=writing verified 20011 app and existing TPM pairing\n");
}

/* Reject a stuck data line or erased field even when it repeats. */
static gboolean
plausible (const GvPairingId *id)
{
  for (gsize i = 1; i < sizeof id->bytes; i++)
    if (id->bytes[i] != id->bytes[0])
      return TRUE;
  return FALSE;
}

gboolean
gv_autopair (GvSensor *sensor, const guint8 *image, gsize size,
             GvWriteGuard guard, gpointer data, GError **error)
{
  g_autofree char *fw = NULL;
  GvPairingId first = {0};
  gboolean matches = FALSE;

  if (!gv_maintenance_status (sensor, TRUE, &fw, &matches, &first, error))
    return FALSE;
  if (g_strcmp0 (fw, GV_EXPECTED_APP))
    return gv_error_false (error, GV_ERROR_NO_FIRMWARE,
                           "Unexpected application or bootloader. Manual inspection required.");
  if (matches)
    {
      g_print ("autopair=matched matching_tpm_key=yes writes=0\n");
      return TRUE;
    }
  if (!plausible (&first))
    return gv_error_false (error, GV_ERROR_PROTO, "Invalid pairing status. No automatic repair.");
  if (!gv_write_power_ok ())
    {
      g_print ("autopair=deferred reason=power writes=0 (AC 30%%, battery 50%%)\n");
      return TRUE;
    }
  /* A second reset and comparison inside gv_provision must confirm the same
   * non-matching identifier before the guard can create the attempt markers. */
  return gv_provision (sensor, image, size, FALSE, &first, guard, progress, data, error);
}

/* Reserve the current boot and make a failure visible across reboots BEFORE
 * erasing the app. These empty files never contain sensor or credential data. */
static gboolean
reserve (const char *path)
{
  g_autofree char *parent = g_path_get_dirname (path);
  int dir = open (parent, O_DIRECTORY | O_NOFOLLOW | O_RDONLY | O_CLOEXEC);
  if (dir < 0)
    return FALSE;
  int fd = open (path, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
  gboolean ok = fd >= 0 && fsync (fd) == 0 && fsync (dir) == 0;
  if (fd >= 0 && close (fd))
    ok = FALSE;
  close (dir);
  return ok;
}

gboolean
gv_reserve_attempt (const char *attempt, const char *pending, GError **error)
{
  if (!reserve (attempt) || !reserve (pending))
    return gv_error_false (error, GV_ERROR_IO,
                           "Previous attempt or unsafe recovery state. No automatic repair.");
  return TRUE;
}
