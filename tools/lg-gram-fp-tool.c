/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Model-specific maintenance. No raw fingerprint collection or PAM changes. */
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
#include "error.h"
#include "hw.h"
#include "local-key.h"
#include "provision.h"
#include "sensor.h"

static gboolean
on_ac (void)
{
  g_autofree char *ac = NULL, *bat = NULL;
  return g_file_get_contents ("/sys/class/power_supply/ADP1/online", &ac, NULL, NULL) &&
    g_str_equal (g_strstrip (ac), "1") &&
    g_file_get_contents ("/sys/class/power_supply/CMB0/capacity", &bat, NULL, NULL) &&
    g_ascii_strtoull (bat, NULL, 10) >= 30;
}

static void
progress (const char *step, double fraction, gpointer unused)
{
  g_print ("%s (%d%%)\n", step, (int) (100 * fraction));
}

static gboolean
execute (gboolean pair, gboolean session, GError **error)
{
  g_autofree char *spi = gv_find_spidev (), *fw = NULL, *image = NULL;
  g_autoptr(GvSensor) sensor = NULL;
  guint8 cfg[GV_CFG_SIZE] = {0};
  gsize len = 0;
  gboolean paired = FALSE;
  if (geteuid () || !gv_board_valid (spi))
    return gv_error_false (error, GV_ERROR_IO, "Root and a verified 17ZD990 with spidev0.0 required");
  if ((pair || session) && !gv_config_load (GV_CONFIG_PATH, cfg, error))
    return FALSE;
  sensor = gv_sensor_new (spi, GV_GPIOCHIP, GV_RESET_LINE, cfg, error);
  if (!sensor || !gv_sensor_status (sensor, TRUE, &fw, &paired, NULL, error))
    return FALSE;
  g_print ("firmware=%s\nprivate_key_matches=%s\npublic_key_detected=%s\n",
           fw, paired ? "yes" : "no", gv_sensor_public_key (sensor) ? "yes" : "no");
  if (session) return gv_sensor_start (sensor, error);
  if (!pair || (paired && g_str_equal (fw, GV_EXPECTED_APP))) return TRUE;
  if (!g_str_equal (fw, GV_EXPECTED_APP) && !g_str_equal (fw, GV_EXPECTED_IAP))
    return gv_error_false (error, GV_ERROR_PROTO, "Unexpected firmware version");
  if (!on_ac ())
    return gv_error_false (error, GV_ERROR_IO, "AC and at least 30 percent battery required");
  if (!g_file_get_contents (GV_FIRMWARE_PATH, &image, &len, error)) return FALSE;
  g_auto(GvKey) key = {0};
  if (!gv_key_prepare (GV_PRIVATE_DIR, &key, error)) return FALSE;
  g_clear_pointer (&sensor, gv_sensor_free);
  sensor = gv_sensor_new (spi, GV_GPIOCHIP, GV_RESET_LINE, cfg, error);
  if (!sensor) return FALSE;
  sigset_t block;
  sigemptyset (&block);
  sigaddset (&block, SIGINT);
  sigaddset (&block, SIGTERM);
  sigaddset (&block, SIGHUP);
  sigaddset (&block, SIGPIPE);
  if (sigprocmask (SIG_BLOCK, &block, NULL))
    return gv_error_false (error, GV_ERROR_IO, "Signal protection failed");
  return gv_provision (sensor, (guint8 *) image, len, progress, NULL, error);
}

int
main (int argc, char **argv)
{
  g_autoptr(GError) e = NULL;
  struct rlimit limit = {0, 0};
  if (setrlimit (RLIMIT_CORE, &limit) || prctl (PR_SET_DUMPABLE, 0))
    return 1;
  umask (0077);
  if (argc == 4 && !strcmp (argv[1], "extract") && geteuid () != 0)
    {
      if (gv_extract (argv[2], argv[3], &e)) return 0;
    }
  else if (argc == 2 && (!strcmp (argv[1], "status") || !strcmp (argv[1], "session") ||
                          !strcmp (argv[1], "replace-pairing-and-reflash-17ZD990")))
    {
      if (execute (!strcmp (argv[1], "replace-pairing-and-reflash-17ZD990"),
                   !strcmp (argv[1], "session"), &e)) return 0;
    }
  else
    {
      g_printerr ("Usage: lg-gram-fp-tool status | session | extract DLL DIRECTORY\n"
                  "No automatic setup. See the 17ZD990 instructions before pairing.\n");
      return 2;
    }
  g_printerr ("error: %s\n", e ? e->message : "unspecified");
  return 1;
}
