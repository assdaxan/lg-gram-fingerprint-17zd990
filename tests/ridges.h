/* SPDX-License-Identifier: LGPL-2.1-or-later */
#pragma once
#include <math.h>
/* A whorl-like ridge pattern; (dx, dy) shifts the finger, (lobes, period) change its shape. */
static void
synth (guint16 *bg, guint16 *frame, double lobes, double period,
       double dx, double dy, guint seed)
{
  GRand *r = g_rand_new_with_seed (seed);

  for (int y = 0; y < GV_IMG_HEIGHT; y++)
    for (int x = 0; x < GV_IMG_WIDTH; x++)
      {
        double u = x - 40 - dx, v = y - 40 - dy;
        double rad = sqrt (u * u + 0.6 * v * v) + 3.0 * sin (atan2 (v, u) * lobes);
        double ridge = 0.5 + 0.5 * cos (rad * 2.0 * G_PI / period);
        int i = y * GV_IMG_WIDTH + x;

        bg[i] = 2400 + g_rand_int_range (r, -4, 5);
        frame[i] = bg[i] - (guint16) (300 + 600 * ridge) + g_rand_int_range (r, -4, 5);
      }
  g_rand_free (r);
}
