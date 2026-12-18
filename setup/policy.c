/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "maintenance.h"
#include "error.h"
#include <signal.h>
#include <string.h>

/* Hardware-specific policy. A missing battery or an unknown supply is unsafe. */
gboolean
gv_power_allowed (const char *online, const char *capacity, const char *present)
{
  guint64 percent = 0;
  if (g_strcmp0 (present, "1") || (g_strcmp0 (online, "0") && g_strcmp0 (online, "1")) ||
      !capacity || !g_ascii_string_to_unsigned (capacity, 10, 0, 100, &percent, NULL))
    return FALSE;
  return percent >= (g_str_equal (online, "1") ? 30 : 50);
}

gboolean
gv_write_power_ok (void)
{
  g_autofree char *ac = NULL, *bat = NULL, *present = NULL;
  return g_file_get_contents ("/sys/class/power_supply/CMB0/present", &present, NULL, NULL) &&
         g_file_get_contents ("/sys/class/power_supply/CMB0/capacity", &bat, NULL, NULL) &&
         g_file_get_contents ("/sys/class/power_supply/ADP1/online", &ac, NULL, NULL) &&
         gv_power_allowed (g_strchomp (ac), g_strchomp (bat), g_strchomp (present));
}

gboolean
gv_prepare_write (gpointer data, GError **error)
{
  sigset_t block;
  sigemptyset (&block);
  sigaddset (&block, SIGINT);
  sigaddset (&block, SIGTERM);
  sigaddset (&block, SIGHUP);
  sigaddset (&block, SIGPIPE);
  if (sigprocmask (SIG_BLOCK, &block, NULL))
    return gv_error_false (error, GV_ERROR_IO, "Signal protection failed");
  if (!gv_write_power_ok ())
    return gv_error_false (error, GV_ERROR_IO,
                           "Power check failed. Need 30 percent on AC or 50 percent on battery.");
  return TRUE;
}
