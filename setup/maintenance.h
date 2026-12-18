/* SPDX-License-Identifier: LGPL-2.1-or-later
 * 17ZD990 maintenance helpers. Never linked into the normal driver. */
#pragma once
#include "tpm-credential.h"
#include "sensor.h"

#define GV_EXPECTED_IAP "MILAN_GM168SEC_IAP_20003"
#define GV_FIRMWARE_SIZE 26456
#define GV_FIRMWARE_SHA256 "226f0173ba2c61ba6df92f3d1ee15d3e2096646e78752c1a2d3314ccbda0c92f"
#define GV_AUTOPAIR_DIR GV_DATA_DIR "/autopair"
#define GV_AUTOPAIR_IMAGE GV_AUTOPAIR_DIR "/firmware.bin"
#define GV_AUTOPAIR_PENDING GV_AUTOPAIR_DIR "/pending"
#define GV_AUTOPAIR_ATTEMPT "/run/lg-gram-fp-autopair/attempted"

enum {
  GV_CMD_ERASE_APP = 0xa4,
  GV_CMD_PSK_WRITE = 0xe0,
  GV_CMD_WRITE_FW = 0xf0,
};

gboolean gv_wrap_key (const guint8 psk[32], guint8 blob[96]);
GBytes *gv_sensor_command (GvSensor *sensor, guint8 cmd, const guint8 *payload, gsize len,
                           guint timeout_ms, GCancellable *cancel, GError **error);
gboolean gv_sensor_reset (GvSensor *sensor, GError **error);

/* Held in memory between independent, reset-separated status reads. */
typedef struct { guint8 bytes[32]; } GvPairingId;
gboolean gv_maintenance_status (GvSensor *sensor, gboolean reset, char **firmware,
                                gboolean *matches, GvPairingId *id, GError **error);
gboolean gv_power_allowed (const char *online, const char *capacity, const char *present);
gboolean gv_write_power_ok (void);
gboolean gv_prepare_write (gpointer data, GError **error);

typedef void (*GvProgressFunc) (const char *step, double fraction, gpointer user_data);
typedef gboolean (*GvWriteGuard) (gpointer data, GError **error);
gboolean gv_provision (GvSensor *sensor, const guint8 *firmware, gsize len, gboolean resume,
                       const GvPairingId *previous, GvWriteGuard guard,
                       GvProgressFunc progress, gpointer user_data, GError **error);
gboolean gv_autopair (GvSensor *sensor, const guint8 *firmware, gsize len,
                      GvWriteGuard guard, gpointer data, GError **error);
gboolean gv_reserve_attempt (const char *attempt, const char *pending, GError **error);
