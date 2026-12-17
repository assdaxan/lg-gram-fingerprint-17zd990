/* SPDX-License-Identifier: LGPL-2.1-or-later
 * 17ZD990 first-use maintenance only. Never linked into the installed driver. */
#pragma once
#include "local-key.h"
#include "sensor.h"

#define GV_EXPECTED_IAP "MILAN_GM168SEC_IAP_20003"
#define GV_FIRMWARE_SIZE 26456
#define GV_FIRMWARE_SHA256 "226f0173ba2c61ba6df92f3d1ee15d3e2096646e78752c1a2d3314ccbda0c92f"

enum {
  GV_CMD_ERASE_APP = 0xa4,
  GV_CMD_PSK_WRITE = 0xe0,
  GV_CMD_WRITE_FW = 0xf0,
};

gboolean gv_key_prepare (const char *dir, GvKey *key, GError **error);
gboolean gv_wrap_key (const guint8 psk[32], guint8 blob[96]);
GBytes *gv_sensor_command (GvSensor *sensor, guint8 cmd, const guint8 *payload, gsize len,
                           guint timeout_ms, GCancellable *cancel, GError **error);
gboolean gv_sensor_reset (GvSensor *sensor, GError **error);

typedef void (*GvProgressFunc) (const char *step, double fraction, gpointer user_data);
gboolean gv_provision (GvSensor *sensor, const guint8 *firmware, gsize len, gboolean resume,
                       GvProgressFunc progress, gpointer user_data, GError **error);
