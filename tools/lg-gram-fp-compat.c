/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "sensor.h"
#include "hw.h"
#include "tpm-credential.h"
#include <sys/prctl.h>
#include <sys/resource.h>
#include <unistd.h>
#include <string.h>
int main (int argc, char **argv)
{
  g_autoptr(GError) err = NULL;
  g_autofree char *node = gv_find_spidev (), *fw = NULL;
  g_autoptr(GvSensor) s = NULL;
  guint8 cfg[GV_CFG_SIZE] = {0};
  gboolean match = FALSE;
  GvOffer offer = {0};
  struct rlimit none = {0,0};
  if (argc != 2 || (strcmp (argv[1], "check") && strcmp (argv[1], "session")))
    { g_printerr ("Usage: lg-gram-fp-compat check | session\n"); return 2; }
  if (geteuid () || setrlimit (RLIMIT_CORE, &none) || prctl (PR_SET_DUMPABLE, 0))
    { g_printerr ("Protected root process required\n"); return 2; }
  const char *dir = g_getenv ("CREDENTIALS_DIRECTORY");
  if (g_strcmp0 (dir, GV_DIAG_CRED_DIR) &&
      !(g_str_equal (argv[1], "session") && !g_strcmp0 (dir, GV_AUTOPAIR_CRED_DIR)))
    {
      /* The system service manager unseals the key, never the caller's shell. */
      if (g_getenv ("LG_GRAM_FP_DIAG_CHILD"))
        { g_printerr ("Missing systemd credential directory\n"); return 2; }
      execl ("/usr/bin/systemd-run", "systemd-run", "--system", "--no-ask-password",
             "--quiet", "--collect", "--wait", "--pipe", "--unit=" GV_DIAG_UNIT,
             "--setenv=LG_GRAM_FP_DIAG_CHILD=1",
             "--property=LimitCORE=0", "--property=MemorySwapMax=0",
             "--property=NoNewPrivileges=yes", "--property=ProtectHome=yes",
             "--property=LoadCredentialEncrypted=" GV_CREDENTIAL_ID ":" GV_CREDENTIAL_PATH,
             "/usr/bin/lg-gram-fp-compat", argv[1], (char *) NULL);
      g_printerr ("Could not start the TPM diagnostic service\n");
      return 2;
    }
  gboolean session = !strcmp (argv[1], "session");
  if (session && !gv_config_load (GV_CONFIG_PATH, cfg, &err)) goto fail;
  s = gv_sensor_new (node, GV_GPIOCHIP, GV_RESET_LINE, cfg, &err);
  if (!s || !gv_sensor_status (s, TRUE, &fw, &match, NULL, &err)) goto fail;
  if (g_strcmp0 (fw, GV_EXPECTED_APP)) { g_printerr ("Unsupported firmware\n"); return 1; }
  g_print ("firmware=%s\nmatching_tpm_key=%s\npublic_key_detected=%s\n",
           fw, match ? "yes" : "no", gv_sensor_public_key (s) ? "yes" : "no");
  if (session)
    {
      if (!match) { g_printerr ("No matching TPM credential. No session started.\n"); return 3; }
      if (!gv_sensor_start (s, NULL, &err)) goto fail;
      g_print ("session=authenticated\n");
      return 0;
    }
  if (!gv_sensor_offer (s, &offer, &err)) goto fail;
  g_print ("client_version=0x%04x\nsuites=", offer.version);
  for (gsize i=0; i<offer.count; i++) g_print ("%s0x%04x", i ? "," : "", offer.codes[i]);
  g_print ("\n");
  g_clear_pointer (&fw, g_free);
  if (!gv_sensor_status (s, FALSE, &fw, &match, NULL, &err)) goto fail;
  if (g_strcmp0 (fw, GV_EXPECTED_APP)) return 1;
  g_print ("final_status=ok\n");
  return 0;
fail:
  g_printerr ("%s\n", err ? err->message : "Device error");
  return 1;
}
