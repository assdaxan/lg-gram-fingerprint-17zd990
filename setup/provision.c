/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Adapted 2026-12-18 from Viet Ngo's lg-gram-fingerprint-linux.
 * Verified 17ZD990 image and a TPM-backed key only. */
#include "maintenance.h"
#include "error.h"
#include "hw.h"

#include <string.h>

static const guint8 PSK_PRE_FLAGS[10] = { 0x56, 0xa5, 0xbb, 0x95, 0x6b, 0x7c, 0x8d, 0x9e, 0x00, 0x00 };
#define PSK_FLAGS_WRITE  0xbb010003

static guint32
crc32_mpeg2 (const guint8 *d, gsize n)
{
  guint32 crc = 0xffffffff;

  for (gsize i = 0; i < n; i++)
    {
      crc ^= (guint32) d[i] << 24;
      for (int b = 0; b < 8; b++)
        crc = crc & 0x80000000 ? (crc << 1) ^ 0x04c11db7 : crc << 1;
    }
  return crc;
}

static void
put32 (guint8 *p, guint32 v)
{
  p[0] = v;
  p[1] = v >> 8;
  p[2] = v >> 16;
  p[3] = v >> 24;
}

static gboolean
status_ok (GBytes *r, guint8 want)
{
  return r && g_bytes_get_size (r) >= 1 && ((const guint8 *) g_bytes_get_data (r, NULL))[0] == want;
}

/* Once the app is erased the sensor only runs its bootloader until provisioning completes:
 * say so, and how to recover. */
static GError **
gv_set (GError **error, char *msg)
{
  if (error && !*error)
    *error = g_error_new_literal (GV_ERROR, GV_ERROR_PROTO, msg);
  g_free (msg);
  return error;
}

static gboolean
in_bootloader (GError **error)
{
  if (error && *error)
    g_prefix_error (error, "sensor pairing incomplete, it may be in bootloader mode. "
                           "Keep the original TPM credential and check status before retrying. ");
  return FALSE;
}

gboolean
gv_provision (GvSensor *s, const guint8 *firmware, gsize len, gboolean resume,
              const GvPairingId *previous, GvWriteGuard guard,
              GvProgressFunc progress, gpointer user_data, GError **error)
{
  static const guint8 erase_req[2] = { 0x00, 50 };
  g_autofree guint8 *img = NULL;
  g_autofree char *fw = NULL;
  g_autoptr(GBytes) r = NULL;
  guint8 psk_req[12 + 114] = {0};
  gsize code_len, img_len;
  gboolean psk_ok = FALSE;
  GvPairingId current = {0};

  g_auto(GvKey) key = {0};
  if (!guard || (!resume && !previous) || (resume && previous))
    return gv_error_false (error, GV_ERROR_PROTO, "Missing or invalid maintenance guard");
  g_autofree char *sum = g_compute_checksum_for_data (G_CHECKSUM_SHA256, firmware, len);
  if (len != GV_FIRMWARE_SIZE || !g_str_equal (sum, GV_FIRMWARE_SHA256))
    return gv_error_false (error, GV_ERROR_PROTO, "Sensor firmware hash or length mismatch");
  if (!gv_key_read (&key, error))
    return FALSE;

  /* Require the same mode as the one the user explicitly confirmed. */
  if (!gv_maintenance_status (s, TRUE, &fw, &psk_ok, &current, error))
    return FALSE;
  if (!g_str_equal (fw, resume ? GV_EXPECTED_IAP : GV_EXPECTED_APP))
    return gv_error_false (error, GV_ERROR_PROTO, "Unexpected sensor firmware, refusing to write");
  if (g_str_equal (fw, GV_EXPECTED_APP) && psk_ok)
    return TRUE;
  if (previous && CRYPTO_memcmp (current.bytes, previous->bytes, sizeof current.bytes))
    return gv_error_false (error, GV_ERROR_PROTO, "Sensor pairing changed during checks");
  if (!gv_wrap_key (key.data, psk_req + 30))
    {
      OPENSSL_cleanse (psk_req, sizeof psk_req);
      return gv_error_false (error, GV_ERROR_PROTO, "Key preparation failed");
    }
  /* Last gate before the first destructive command. Never abort a transfer
   * halfway through solely because power conditions changed later. */
  if (!guard (user_data, error))
    {
      OPENSSL_cleanse (psk_req, sizeof psk_req);
      return FALSE;
    }
  if (g_str_equal (fw, GV_EXPECTED_APP))
    {
      progress ("Erasing sensor application", 0.0, user_data);
      r = gv_sensor_command (s, GV_CMD_ERASE_APP, erase_req, sizeof erase_req, 6000, NULL, error);
      if (!r)
        {
          OPENSSL_cleanse (psk_req, sizeof psk_req);
          return in_bootloader (error);
        }
      g_clear_pointer (&r, g_bytes_unref);
      g_usleep (G_USEC_PER_SEC);
      if (!gv_sensor_reset (s, error))
        {
          OPENSSL_cleanse (psk_req, sizeof psk_req);
          return in_bootloader (error);
        }
    }
  g_clear_pointer (&fw, g_free);

  /* 2. Write the TPM-protected PSK and check the sensor reply. */
  progress ("Writing pairing key", 0.1, user_data);
  put32 (psk_req, sizeof psk_req - 12);         /* total */
  put32 (psk_req + 4, sizeof psk_req - 12);     /* chunk length */
  put32 (psk_req + 8, 0);                       /* offset */
  memcpy (psk_req + 12, PSK_PRE_FLAGS, 10);
  put32 (psk_req + 22, PSK_FLAGS_WRITE);
  put32 (psk_req + 26, 96);
  r = gv_sensor_command (s, GV_CMD_PSK_WRITE, psk_req, sizeof psk_req, 4000, NULL, error);
  OPENSSL_cleanse (psk_req, sizeof psk_req);
  if (!r)
    return in_bootloader (error);
  g_clear_pointer (&r, g_bytes_unref);
  if (!gv_maintenance_status (s, FALSE, &fw, &psk_ok, NULL, error))
    return in_bootloader (error);
  if (!psk_ok)
    return in_bootloader (gv_set (error, g_strdup ("pairing key was not accepted")));
  g_clear_pointer (&fw, g_free);

  /* 3. Flash the app as the vendor's WriteApp does:
   *    [crc32(size || crc32(code))][size][crc32(code)][code], 256-byte chunks, area 2. */
  code_len = len - 4;
  img_len = 12 + code_len;
  img = g_malloc (img_len);
  put32 (img + 4, code_len);
  put32 (img + 8, crc32_mpeg2 (firmware, code_len));
  put32 (img, crc32_mpeg2 (img + 4, 8));
  memcpy (img + 12, firmware, code_len);
  for (gsize o = 0; o < img_len; o += 256)
    {
      gsize n = MIN (256, img_len - o);
      guint8 req[12 + 256];
      int tries = 0;

      progress ("Writing sensor firmware", 0.15 + 0.8 * o / img_len, user_data);
      put32 (req, o);
      put32 (req + 4, n);
      put32 (req + 8, 2);
      memcpy (req + 12, img + o, n);
      while (!status_ok (r = gv_sensor_command (s, GV_CMD_WRITE_FW, req, 12 + n, 3000, NULL, NULL), 1))
        {
          g_clear_pointer (&r, g_bytes_unref);
          if (++tries == 3)
            return in_bootloader (gv_set (error, g_strdup_printf ("firmware write failed at offset %zu", o)));
        }
      g_clear_pointer (&r, g_bytes_unref);
    }

  /* 4. Boot it and check it runs with our key. */
  progress ("Starting sensor", 0.97, user_data);
  if (!gv_sensor_reset (s, error))
    return in_bootloader (error);
  g_usleep (2 * G_USEC_PER_SEC);
  if (!gv_maintenance_status (s, FALSE, &fw, &psk_ok, NULL, error))
    return in_bootloader (error);
  if (!g_str_equal (fw, GV_EXPECTED_APP) || !psk_ok)
    return in_bootloader (gv_set (error, g_strdup_printf ("sensor did not start (\"%s\")", fw)));
  progress ("Done", 1.0, user_data);
  return TRUE;
}
