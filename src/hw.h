/* Modified 2026-12-18 for the 17ZD990 port. See NOTICE. */
/* SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Platform facts for the supported machine (LG gram 17ZD990-VX5BK, ACPI GXFP5A8B) and the location
 * of the per-machine sensor configuration extracted from LG's Windows driver.
 */
#pragma once

#include <glib.h>

#define GV_ACPI_ID          "GXFP5A8B"
#define GV_GPIOCHIP         "/dev/gpiochip0"   /* INT34BB:00 */
#define GV_RESET_LINE       49                 /* ACPI pad GFPS */
#define GV_DATA_DIR         "/var/lib/lg-gram-fingerprint"
#define GV_CONFIG_SHA256 "1d661034be3adda17e7c017389ec4fb12a574f52e2f16dc36a234e3fd0b4bda5"
#define GV_CONFIG_PATH      GV_DATA_DIR "/sensor-config.bin"

/* Find /dev/spidevX.Y bound to the GXFP5A8B SPI device (NULL if spidev is not bound). */
char    *gv_find_spidev (void);

/* Load and validate the 256-byte sensor configuration. */
gboolean gv_config_load (const char *path, guint8 *config, GError **error);

#define GV_EXPECTED_APP "GF3268_GM168SEC_APP_20011"
gboolean gv_board_valid (const char *dev);
