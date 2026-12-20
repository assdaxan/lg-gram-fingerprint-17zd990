/* SPDX-License-Identifier: LGPL-2.1-or-later
 * No firmware/key creation or write functions are linked into this program. */
#include "sensor.h"
#include "hw.h"

int main (void)
{
  g_autoptr(GError) err = NULL;
  g_autofree char *path = gv_find_spidev ();
  guint8 cfg[GV_CFG_SIZE] = {0};
  gboolean paired = FALSE;
  g_autoptr(GvSensor) s = gv_sensor_new (path, GV_GPIOCHIP, GV_RESET_LINE, cfg, &err);
  for (int i = 0; i < 2; ++i)
    {
      g_autofree char *fw = NULL;
      if (!s || !gv_sensor_status (s, TRUE, &fw, &paired, NULL, &err))
        {
          g_printerr ("Device status failed: %s\n", err ? err->message : "no response");
          return 1;
        }
      g_print ("pass=%d firmware=%s private_key_matches=%s public_key_detected=%s\n",
               i + 1, fw, paired ? "yes" : "no", gv_sensor_public_key (s) ? "yes" : "no");
      if (g_strcmp0 (fw, GV_EXPECTED_APP)) return 2;
    }
  return 0;
}
