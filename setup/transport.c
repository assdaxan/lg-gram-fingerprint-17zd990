/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Adapted 2026-12-18 from Viet Ngo's lg-gram-fingerprint-linux.
 * Isolate first-use transactions from the runtime. No TLS or fingerprint capture. */
#include "maintenance.h"
#include "device.h"
#include "hw.h"
#include "tpm-credential.h"
#include "error.h"

#include <string.h>

#define POLL_MS          20
#define CMD_TIMEOUT_MS   2000

struct _GvSensor
{
  GvDevice *dev;
  GvKey key;
};

static gboolean
nap (guint ms, GCancellable *cancellable, GError **error)
{
  g_usleep (ms * 1000);
  return !g_cancellable_set_error_if_cancelled (cancellable, error);
}

static gboolean
send_msg (GvSensor *s, guint8 cmd, const guint8 *payload, gsize len, GError **error)
{
  if (!((cmd == GV_CMD_FW_VERSION && len == 2) ||
        (cmd == GV_CMD_PSK_READ && gv_allowed_request (cmd, payload, len, FALSE)) ||
        (cmd == GV_CMD_ERASE_APP && len == 2) ||
        (cmd == GV_CMD_PSK_WRITE && len == 126) ||
        (cmd == GV_CMD_WRITE_FW && len > 12 && len <= 268)))
    return gv_error_false (error, GV_ERROR_PROTO, "Unsupported maintenance request");
  g_autofree guint8 *msg = g_malloc (len + 4);
  g_autofree guint8 *pack = g_malloc (len + 8);
  gsize n = gv_msg_encode (cmd, payload, len, msg);

  n = gv_pack_encode (GV_FLAG_PLAIN, msg, n, pack);
  gboolean ok = gv_device_write (s->dev, pack, n, error);
  OPENSSL_cleanse (msg, len + 4);
  OPENSSL_cleanse (pack, n);
  return ok;
}

/* Send a plaintext command and wait for the chip's reply to it (skipping its ACK).
 * timeout_ms == 0 waits until cancelled.
 *
 * The mailbox still holds the previous reply until the chip writes a new one, so a reply is
 * only taken once it differs from what was there before sending, or follows our ACK; an
 * identical reply is accepted after STALE_MS (e.g. repeated polls with the same answer). */
#define STALE_MS 300

static GBytes *
command (GvSensor *s, guint8 cmd, const guint8 *payload, gsize len, guint timeout_ms,
         GCancellable *cancellable, GError **error)
{
  gint64 start = g_get_monotonic_time ();
  gint64 deadline = start + (gint64) timeout_ms * 1000;
  guint8 before[512], buf[512];
  gboolean acked = FALSE;

  if (g_cancellable_set_error_if_cancelled (cancellable, error) ||
      !gv_device_read (s->dev, before, sizeof before, error) ||
      !send_msg (s, cmd, payload, len, error))
    return NULL;
  for (;;)
    {
      guint8 flag, rcmd;
      const guint8 *body, *data;
      gsize body_len, data_len;

      if (!nap (POLL_MS, cancellable, error))
        return NULL;
      if (timeout_ms && g_get_monotonic_time () > deadline)
        return gv_error_null (error, GV_ERROR_TIMEOUT, "no reply to command 0x%02x", cmd);
      if (!gv_device_read (s->dev, buf, sizeof buf, error))
        return NULL;
      if (!gv_pack_decode (buf, sizeof buf, &flag, &body, &body_len) || flag != GV_FLAG_PLAIN ||
          !gv_msg_decode (body, body_len, &rcmd, &data, &data_len))
        continue;
      if (rcmd == GV_CMD_ACK && data_len >= 1 && data[0] == cmd)
        acked = TRUE;
      if (rcmd != cmd)
        continue;
      if (!acked && memcmp (buf, before, 4 + body_len) == 0 &&
          g_get_monotonic_time () - start < STALE_MS * 1000)
        continue;
      return g_bytes_new (data, data_len);
    }
}

/* ---------- session bring-up ---------- */

static gboolean
check_firmware_and_psk (GvSensor *s, char **firmware, gboolean *psk_ok,
                        GvPairingId *id, GError **error)
{
  static const guint8 zero2[2] = { 0, 0 };
  /* 0xE4 PSK read: length 32, offset 0, flags 0xbb020001 (PMK hash), 0 */
  static const guint8 psk_req[16] = { 32, 0, 0, 0, 0, 0, 0, 0, 0x01, 0x00, 0x02, 0xbb, 0, 0, 0, 0 };
  g_autoptr(GBytes) fw = NULL, pmk = NULL;
  const guint8 *d;
  gsize n;

  fw = command (s, GV_CMD_FW_VERSION, zero2, 2, CMD_TIMEOUT_MS, NULL, error);
  if (!fw)
    return FALSE;
  d = g_bytes_get_data (fw, &n);
  if (!d || !n || n > 128 || !d[0])
    return gv_error_false (error, GV_ERROR_PROTO, "Invalid firmware identification");
  *firmware = g_strndup ((const char *) d, n);
  for (gsize i = strlen (*firmware); i < n; i++)
    if (d[i])
      return gv_error_false (error, GV_ERROR_PROTO, "Invalid firmware identification padding");

  /* Works both in the app and in the IAP bootloader. */
  pmk = command (s, GV_CMD_PSK_READ, psk_req, sizeof psk_req, CMD_TIMEOUT_MS, NULL, error);
  if (!pmk)
    return FALSE;
  d = g_bytes_get_data (pmk, &n);
  if (n < 41 || (id && n != 41 && g_str_equal (*firmware, GV_EXPECTED_APP)) ||
      d[0] != 0 || memcmp (d + 1, psk_req + 8, 4) || memcmp (d + 5, psk_req, 4))
    return gv_error_false (error, GV_ERROR_PROTO, "Invalid sensor pairing status");
  if (!gv_key_compare (&s->key, d + 9, psk_ok))
    return gv_error_false (error, GV_ERROR_PROTO, "Could not compare TPM pairing");
  if (id)
    memcpy (id->bytes, d + 9, sizeof id->bytes);
  return TRUE;
}

GvSensor *
gv_sensor_new (const char *spidev, const char *gpiochip, guint reset_line,
               const guint8 *config, GError **error)
{
  g_autoptr(GvSensor) s = g_new0 (GvSensor, 1);

  if (!gv_key_read (&s->key, error))
    return NULL;
  s->dev = gv_device_open (spidev, gpiochip, reset_line, error);
  if (!s->dev)
    return NULL;
  return g_steal_pointer (&s);
}

void
gv_sensor_free (GvSensor *s)
{
  if (!s)
    return;
  gv_device_close (s->dev);
  OPENSSL_cleanse (s, sizeof *s);
  g_free (s);
}

gboolean
gv_maintenance_status (GvSensor *s, gboolean reset, char **firmware, gboolean *psk_ok,
                       GvPairingId *id, GError **error)
{
  *psk_ok = FALSE;
  if (reset && !gv_device_reset (s->dev, error))
    return FALSE;
  return check_firmware_and_psk (s, firmware, psk_ok, id, error);
}

GBytes *
gv_sensor_command (GvSensor *s, guint8 cmd, const guint8 *payload, gsize len,
                   guint timeout_ms, GCancellable *cancellable, GError **error)
{
  return command (s, cmd, payload, len, timeout_ms, cancellable, error);
}

gboolean
gv_sensor_reset (GvSensor *s, GError **error)
{
  return gv_device_reset (s->dev, error);
}
