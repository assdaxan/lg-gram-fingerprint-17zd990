/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Check the installed-style TOD loader, without enrolling, verifying or opening any device. */
#include <fprint.h>
#include <unistd.h>
int main (void)
{
  if (geteuid () == 0 || !g_getenv ("FP_TOD_DRIVERS_DIR"))
    return 2;
  g_autoptr(FpContext) context = fp_context_new ();
  if (!context || !g_type_from_name ("FpiDeviceGeneva"))
    return 1;
  g_print ("TOD registration verified\n");
  return 0;
}
