/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "maintenance.h"

static void
boundaries (void)
{
  for (guint i = 0; i <= 100; i++)
    {
      g_autofree char *capacity = g_strdup_printf ("%u", i);
      g_assert_cmpint (gv_power_allowed ("1", capacity, "1"), ==, i >= 30);
      g_assert_cmpint (gv_power_allowed ("0", capacity, "1"), ==, i >= 50);
    }
}

static void
bad_values (void)
{
  const char *bad[] = { NULL, "", "100%", "-1", "101", " 95", "0xff", "55x", "unknown", "+90" };
  for (guint i = 0; i < G_N_ELEMENTS (bad); i++)
    {
      g_assert_false (gv_power_allowed (bad[i], "100", "1"));
      g_assert_false (gv_power_allowed ("1", bad[i], "1"));
      g_assert_false (gv_power_allowed ("0", "100", bad[i]));
    }
  g_assert_false (gv_power_allowed ("2", "100", "1"));
  g_assert_false (gv_power_allowed ("1", "100", "0"));
}

int
main (int argc, char **argv)
{
  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/power/boundaries", boundaries);
  g_test_add_func ("/power/invalid", bad_values);
  return g_test_run ();
}
