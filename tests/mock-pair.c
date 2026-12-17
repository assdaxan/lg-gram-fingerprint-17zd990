/* SPDX-License-Identifier: LGPL-2.1-or-later
 * No hardware or persistent keys. A simulated MCU checks the staged image,
 * the fresh-key envelope and refusal paths. No device I/O linked here. */
#include <glib.h>
#include "hw.h"
#include "maintenance.h"

struct _GvSensor {
  const char *fw;
  gboolean paired, reject, fail_io;
  int erased, writes, set_key;
  gsize offset;
  guint8 received[GV_FIRMWARE_SIZE + 8];
};

static GvKey test_key;
static gboolean delivered;
static void report (const char *s, double frac, gpointer u) { g_assert_true (frac >= 0 && frac <= 1); }
gboolean __wrap_gv_key_read (GvKey *k, GError **e) {
  if (!delivered) return FALSE;
  *k = test_key;
  return TRUE;
}
void __wrap_g_usleep (gulong usec) {}

gboolean gv_sensor_status (GvSensor *s, gboolean reset, char **fw, gboolean *match,
                            GCancellable *c, GError **e)
{
  *fw = g_strdup (s->fw);
  *match = s->paired;
  return TRUE;
}

gboolean gv_sensor_reset (GvSensor *s, GError **e)
{
  if (s->offset == sizeof s->received) s->fw = GV_EXPECTED_APP;
  return TRUE;
}

static guint32 u32 (const guint8 *b)
{
  guint32 n;
  memcpy (&n, b, 4);
  return GUINT32_FROM_LE (n);
}

GBytes *gv_sensor_command (GvSensor *s, guint8 cmd, const guint8 *payload, gsize len,
                            guint ms, GCancellable *c, GError **e)
{
  guint8 ok = 1, want[96];
  switch (cmd) {
    case GV_CMD_ERASE_APP:
      g_assert_cmpstr (s->fw, ==, GV_EXPECTED_APP);
      s->erased++;
      s->fw = GV_EXPECTED_IAP;
      break;
    case GV_CMD_PSK_WRITE:
      g_assert_cmpstr (s->fw, ==, GV_EXPECTED_IAP);
      g_assert_cmpuint (len, ==, 126);
      g_assert_cmpuint (u32 (payload + 26), ==, sizeof want);
      g_assert_true (gv_wrap_key (test_key.data, want));
      g_assert_cmpmem (want, 96, payload + 30, 96);
      s->paired = !s->reject;
      s->set_key++;
      break;
    case GV_CMD_WRITE_FW:
      s->writes++;
      g_assert_true (s->paired);
      g_assert_cmpuint (u32 (payload), ==, s->offset);
      g_assert_cmpuint (u32 (payload + 4), ==, len - 12);
      g_assert_cmpuint (u32 (payload + 8), ==, 2);
      g_assert_cmpuint (len - 12, <=, 256);
      g_assert_cmpuint (s->offset + len - 12, <=, sizeof s->received);
      if (s->fail_io) return NULL;
      memcpy (s->received + s->offset, payload + 12, len - 12);
      s->offset += len - 12;
      break;
    default: g_assert_not_reached ();
  }
  return g_bytes_new (&ok, 1);
}

int main (int argc, char **argv)
{
  g_autofree char *image = NULL;
  gsize len;
  g_assert_cmpint (argc, ==, 2);
  g_assert_true (g_file_get_contents (argv[1], &image, &len, NULL));
  g_assert_cmpuint (len, ==, GV_FIRMWARE_SIZE);
  for (int i = 0; i < 32; ++i) test_key.data[i] = i;
  GvSensor dev = { .fw = GV_EXPECTED_APP };
  gboolean resume = FALSE;
  #define RUN() gv_provision (&dev, (const guint8 *)image, len, resume, report, NULL, NULL)
  /* An absent TPM credential must block both operations before any write. */
  g_assert_false (RUN ());
  dev.fw = GV_EXPECTED_IAP;
  resume = TRUE;
  g_assert_false (RUN ());
  g_assert_cmpint (dev.erased + dev.set_key + dev.writes, ==, 0);
  dev.fw = GV_EXPECTED_APP;
  resume = FALSE;
  delivered = TRUE;
  image[0] ^= 1;
  g_assert_false (RUN ());
  g_assert_cmpint (dev.erased, ==, 0);
  image[0] ^= 1;
  dev.fw = "unrecognized";
  g_assert_false (RUN ());
  g_assert_cmpint (dev.erased + dev.set_key + dev.writes, ==, 0);
  dev.fw = GV_EXPECTED_APP;
  resume = TRUE;
  g_assert_false (RUN ());
  g_assert_cmpint (dev.erased + dev.set_key + dev.writes, ==, 0);
  resume = FALSE;
  dev.reject = TRUE;
  g_assert_false (RUN ());
  g_assert_cmpint (dev.writes, ==, 0);
  dev.reject = FALSE;
  g_assert_false (RUN ());
  g_assert_cmpint (dev.set_key, ==, 1);
  resume = TRUE;
  dev.fail_io = TRUE;
  g_assert_false (RUN ());
  g_assert_cmpint (dev.writes, ==, 3);
  dev.fail_io = FALSE;
  g_assert_true (RUN ());
  g_assert_cmpint (dev.erased, ==, 1);
  g_assert_cmpuint (dev.offset, ==, len + 8);
  g_assert_cmpmem (dev.received + 12, len - 4, image, len - 4);
  g_assert_cmpuint (u32 (dev.received + 4), ==, len - 4);
  g_assert_false (RUN ());
  resume = FALSE;
  g_assert_true (RUN ());
  g_assert_cmpint (dev.erased, ==, 1);
  g_assert_cmpint (dev.writes, ==, 3 + 104);
  dev = (GvSensor) { .fw = GV_EXPECTED_APP };
  g_assert_true (RUN ());
  g_assert_cmpint (dev.erased, ==, 1);
  g_assert_cmpint (dev.set_key, ==, 1);
  g_assert_cmpint (dev.writes, ==, 104);
  g_autofree char *sha = g_compute_checksum_for_data (G_CHECKSUM_SHA256, dev.received, dev.offset);
  g_assert_cmpstr (sha, ==, "699c5a4be00fe17ddd70db5535502d727e1dfef78c49943b1fb42af7f920779c");
  g_print ("PASS mock: missing TPM credential, corrupted image, wrong device, rejected key, I/O failure, recovery, idempotence, full transfer\n");
  g_print ("Framed SHA256 %s\n", sha);
  return 0;
}
