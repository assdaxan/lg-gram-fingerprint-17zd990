/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "maintenance.h"
#include "error.h"
#include "hw.h"
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

static gboolean
arm (gpointer data, GError **error)
{
  if (!gv_prepare_write (NULL, error) ||
      !gv_reserve_attempt (GV_AUTOPAIR_ATTEMPT, GV_AUTOPAIR_PENDING, error))
    return FALSE;
  /* Check again after the durable marker has reached the filesystem. */
  if (!gv_write_power_ok ())
    {
      if (unlink (GV_AUTOPAIR_PENDING))
        return gv_error_false (error, GV_ERROR_IO, "Check the pending marker before re-enabling");
      return gv_error_false (error, GV_ERROR_IO, "Power changed before writing. No sensor changes.");
    }
  return TRUE;
}

static gboolean
run (GError **error)
{
  g_autofree char *spi = gv_find_spidev (), *image = NULL;
  g_autoptr(GvSensor) sensor = NULL;
  guint8 cfg[GV_CFG_SIZE] = {0};
  struct stat st;
  gsize len = 0;
  if (!gv_board_valid (spi) || lstat (spi, &st) || !S_ISCHR (st.st_mode) ||
      st.st_uid || st.st_gid || (st.st_mode & 07777) != 0600)
    return gv_error_false (error, GV_ERROR_IO, "Verified board and root-only SPI node required");
  if (!gv_config_load (GV_CONFIG_PATH, cfg, error) ||
      !g_file_get_contents (GV_AUTOPAIR_IMAGE, &image, &len, error))
    return FALSE;
  sensor = gv_sensor_new (spi, GV_GPIOCHIP, GV_RESET_LINE, cfg, error);
  if (!sensor)
    return FALSE;
  return gv_autopair (sensor, (const guint8 *) image, len, arm, NULL, error);
}

int
main (int argc, char **argv)
{
  g_autoptr(GError) error = NULL;
  struct rlimit limit = {0, 0};
  if (argc != 1 || geteuid () || getegid () ||
      g_strcmp0 (g_getenv ("CREDENTIALS_DIRECTORY"), GV_AUTOPAIR_CRED_DIR) ||
      setrlimit (RLIMIT_CORE, &limit) || prctl (PR_SET_DUMPABLE, 0))
    return 2;
  umask (0077);
  if (run (&error))
    return 0;
  g_printerr ("Autopair stopped: %s\n", error ? error->message : "sensor error");
  return 1;
}
