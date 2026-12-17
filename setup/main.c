/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Explicit first-use maintenance, based on the 17ZD990 port of lg-gram-fingerprint-linux.
 * No fingerprint capture. No user-supplied key, key export or unattended mode. */
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
#include "error.h"
#include "hw.h"
#include "maintenance.h"

static gboolean
on_ac (void)
{
  g_autofree char *ac = NULL, *bat = NULL;
  guint64 capacity = 0;
  return g_file_get_contents ("/sys/class/power_supply/ADP1/online", &ac, NULL, NULL) &&
    g_str_equal (g_strstrip (ac), "1") &&
    g_file_get_contents ("/sys/class/power_supply/CMB0/capacity", &bat, NULL, NULL) &&
    g_ascii_string_to_unsigned (g_strstrip (bat), 10, 30, 100, &capacity, NULL);
}

static void
progress (const char *step, double fraction, gpointer unused)
{
  g_print ("%s (%d%%)\n", step, (int) (100 * fraction));
}

static gboolean
confirm (gboolean resume)
{
  char answer[64];
  const char *phrase = resume ? "RESUME-17ZD990" : "PAIR-17ZD990";
  if (!isatty (STDIN_FILENO) || !isatty (STDERR_FILENO))
    return FALSE;
  g_printerr ("WARNING: This replaces the sensor pairing and rewrites the 20011 app.\n"
              "There is no automatic rollback. Windows Hello may stop working.\n"
              "Loss of power may disable the reader. Keep the lid open and AC connected.\n"
              "기존 페어링을 교체하고 20011 앱을 다시 씁니다. 자동 복구할 수 없습니다.\n"
              "Windows Hello 또는 센서가 작동하지 않을 수 있습니다.\n"
              "センサーの鍵と 20011 アプリを書き直します。元の鍵は復元できません。\n"
              "Windows Hello やセンサーが使えなくなる場合があります。\n"
              "Type %s to proceed, or press Enter to cancel: ", phrase);
  return fgets (answer, sizeof answer, stdin) && g_str_equal (g_strchomp (answer), phrase);
}

static gboolean
execute (const char *action, const char *directory, GError **error)
{
  g_autofree char *spi = gv_find_spidev (), *fw = NULL, *image = NULL, *sha = NULL;
  g_autofree char *app_file = NULL, *config_file = NULL;
  g_autoptr(GvSensor) sensor = NULL;
  g_auto(GvKey) key = {0};
  guint8 cfg[GV_CFG_SIZE] = {0};
  gsize len = 0;
  gboolean paired = FALSE, resume = g_str_equal (action, "resume");
  struct stat st;

  if (gv_tpm_configured ())
    return gv_error_false (error, GV_ERROR_IO, "TPM mode active. Use lg-gram-fp-compat check.");
  if (!gv_board_valid (spi) || lstat (spi, &st) || !S_ISCHR (st.st_mode) ||
      st.st_uid || st.st_gid || (st.st_mode & 07777) != 0600)
    return gv_error_false (error, GV_ERROR_IO, "Verified board and root-only SPI node required");
  sensor = gv_sensor_new (spi, GV_GPIOCHIP, GV_RESET_LINE, cfg, error);
  if (!sensor || !gv_sensor_status (sensor, TRUE, &fw, &paired, NULL, error))
    return FALSE;
  if (!g_str_equal (fw, GV_EXPECTED_APP) && !g_str_equal (fw, GV_EXPECTED_IAP))
    return gv_error_false (error, GV_ERROR_PROTO, "Unsupported sensor version");
  g_print ("firmware=%s\nmatching_local_key=%s\n", fw, paired ? "yes" : "no");
  if (g_str_equal (action, "status"))
    return TRUE;
  if (lstat (GV_DATA_DIR, &st) || !S_ISDIR (st.st_mode) || st.st_uid || st.st_gid ||
      (st.st_mode & 07777) != 0700)
    return gv_error_false (error, GV_ERROR_IO, "Expected a root-owned private state directory");
  if (resume != g_str_equal (fw, GV_EXPECTED_IAP))
    return gv_error_false (error, GV_ERROR_PROTO, "Sensor state does not match the requested operation");
  if (resume && !gv_key_read (GV_PRIVATE_DIR, &key, error))
    return FALSE;
  config_file = g_build_filename (directory, "sensor-config.bin", NULL);
  app_file = g_build_filename (directory, "firmware.bin", NULL);
  if (!gv_config_load (config_file, cfg, error) ||
      !g_file_get_contents (app_file, &image, &len, error))
    return FALSE;
  sha = g_compute_checksum_for_data (G_CHECKSUM_SHA256, (const guint8 *) image, len);
  if (len != GV_FIRMWARE_SIZE || !g_str_equal (sha, GV_FIRMWARE_SHA256))
    return gv_error_false (error, GV_ERROR_PROTO, "Sensor firmware hash or length mismatch");
  if (!resume && paired)
    {
      g_print ("Matching key already present. Skipping sensor writes.\n");
      return TRUE;
    }
  if (!on_ac ())
    return gv_error_false (error, GV_ERROR_IO, "AC power and at least 30 percent battery required");
  if (!confirm (resume))
    return gv_error_false (error, GV_ERROR_IO, "Cancelled before changing the sensor");
  if (!on_ac ())
    return gv_error_false (error, GV_ERROR_IO, "Power conditions changed");
  if (!resume && !gv_key_prepare (GV_PRIVATE_DIR, &key, error))
    return FALSE;
  g_clear_pointer (&sensor, gv_sensor_free);
  sensor = gv_sensor_new (spi, GV_GPIOCHIP, GV_RESET_LINE, cfg, error);
  if (!sensor)
    return FALSE;
  sigset_t block;
  sigemptyset (&block);
  sigaddset (&block, SIGINT);
  sigaddset (&block, SIGTERM);
  sigaddset (&block, SIGHUP);
  sigaddset (&block, SIGPIPE);
  if (sigprocmask (SIG_BLOCK, &block, NULL))
    return gv_error_false (error, GV_ERROR_IO, "Signal protection failed");
  return gv_provision (sensor, (guint8 *) image, len, resume, progress, NULL, error);
}

int
main (int argc, char **argv)
{
  g_autoptr(GError) error = NULL;
  struct rlimit limit = {0, 0};
  if (geteuid () != 0 || setrlimit (RLIMIT_CORE, &limit) || prctl (PR_SET_DUMPABLE, 0))
    return 2;
  umask (0077);
  if (!((argc == 2 && g_str_equal (argv[1], "status")) ||
        (argc == 3 && (g_str_equal (argv[1], "pair") || g_str_equal (argv[1], "resume")))))
    {
      g_printerr ("Use setup/first-use.sh as described in the installation guide.\n");
      return 2;
    }
  if (execute (argv[1], argv[2], &error))
    return 0;
  g_printerr ("Setup stopped: %s\n", error ? error->message : "unspecified error");
  return 1;
}
