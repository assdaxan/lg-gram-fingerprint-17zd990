/* Modified 2026-12-18 for the 17ZD990 port. See NOTICE. */
/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "hw.h"
#include "error.h"
#include "proto.h"

#include <string.h>

char *
gv_find_spidev (void)
{
  g_autoptr(GDir) dir = g_dir_open ("/sys/bus/spi/devices", 0, NULL);
  const char *name;

  while (dir && (name = g_dir_read_name (dir)))
    {
      g_autofree char *sub = NULL;
      g_autoptr(GDir) d = NULL;
      const char *node;

      if (!strstr (name, GV_ACPI_ID))
        continue;
      sub = g_build_filename ("/sys/bus/spi/devices", name, "spidev", NULL);
      d = g_dir_open (sub, 0, NULL);
      if (d && (node = g_dir_read_name (d)))
        return g_build_filename ("/dev", node, NULL);
    }
  return NULL;
}

gboolean
gv_config_load (const char *path, guint8 *config, GError **error)
{
  g_autofree char *data = NULL;
  gsize len = 0;
  g_autoptr(GError) e = NULL;

  if (!g_file_get_contents (path, &data, &len, &e))
    return gv_error_false (error, GV_ERROR_NO_CONFIG,
                           "sensor configuration missing (%s); check driver installation",
                           e->message);
  if (len != GV_CFG_SIZE)
    return gv_error_false (error, GV_ERROR_NO_CONFIG, "%s: expected %d bytes, got %zu",
                           path, GV_CFG_SIZE, len);
  memcpy (config, data, GV_CFG_SIZE);
  if (gv_cfg_checksum (config) != (config[254] | (config[255] << 8)))
    return gv_error_false (error, GV_ERROR_NO_CONFIG, "%s: bad checksum", path);
  g_autofree char *sha = g_compute_checksum_for_data (G_CHECKSUM_SHA256, config, GV_CFG_SIZE);
  if (g_strcmp0 (sha, GV_CONFIG_SHA256))
    return gv_error_false (error, GV_ERROR_NO_CONFIG, "Unrecognized sensor configuration");
  return TRUE;
}

static gboolean
attr_equals (const char *path, const char *value)
{
  g_autofree char *data = NULL;
  return g_file_get_contents (path, &data, NULL, NULL) && g_str_equal (g_strstrip (data), value);
}

gboolean
gv_board_valid (const char *dev)
{
  return !g_strcmp0 (dev, "/dev/spidev0.0") &&
    attr_equals ("/sys/class/dmi/id/product_name", "17ZD990-VX5BK") &&
    attr_equals ("/sys/class/dmi/id/board_name", "17Z990") &&
    attr_equals ("/sys/class/dmi/id/bios_version", "W1ZD1210 X64") &&
    attr_equals ("/sys/class/gpio/chip0/label", "INT34BB:00") &&
    attr_equals ("/sys/bus/spi/devices/spi-GXFP5A8B:00/firmware_node/hid", GV_ACPI_ID) &&
    g_file_test ("/sys/bus/spi/devices/spi-GXFP5A8B:00/spidev/spidev0.0", G_FILE_TEST_IS_DIR);
}
