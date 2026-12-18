/* SPDX-License-Identifier: LGPL-2.1-or-later
 * No hardware or persistent keys. A simulated MCU checks the staged image,
 * the fresh-key envelope and refusal paths. No device I/O linked here. */
#include <glib.h>
#include <glib/gstdio.h>
#include <unistd.h>
#include "hw.h"
#include "maintenance.h"

struct _GvSensor {
  const char *fw;
  gboolean paired, reject, fail_io;
  int erased, writes, set_key;
  int reads, fail_read, change_read, match_read, wrong_version;
  gboolean blank_id;
  gsize offset;
  guint8 received[GV_FIRMWARE_SIZE + 8];
};

static GvKey test_key;
static gboolean delivered;
static gboolean safe_power = TRUE, guard_ok = TRUE;
static guint guard_calls;
gboolean gv_write_power_ok (void) { return safe_power; }
static gboolean guard (gpointer data, GError **error) { guard_calls++; return guard_ok; }
static void report (const char *s, double frac, gpointer u) { g_assert_true (frac >= 0 && frac <= 1); }
gboolean __wrap_gv_key_read (GvKey *k, GError **e) {
  if (!delivered) return FALSE;
  *k = test_key;
  return TRUE;
}
void __wrap_g_usleep (gulong usec) {}

gboolean gv_maintenance_status (GvSensor *s, gboolean reset, char **fw, gboolean *match,
                               GvPairingId *id, GError **e)
{
  s->reads++;
  if (s->fail_read == s->reads) return FALSE;
  *fw = g_strdup (s->wrong_version == s->reads ? "unknown" : s->fw);
  *match = s->paired || s->match_read == s->reads;
  if (id)
    *id = (GvPairingId) {{s->blank_id ? 0 : s->reads == s->change_read ? 7 : 1}};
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
  GvPairingId initial = {{1}};
  #define RUN() gv_provision (&dev, (const guint8 *)image, len, resume, resume ? NULL : &initial, guard, report, NULL, NULL)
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
  #define AUTO() gv_autopair (&dev, (const guint8 *) image, len, guard, NULL, NULL)
  #define FRESH(...) dev = (GvSensor){ .fw = GV_EXPECTED_APP, __VA_ARGS__ }; guard_calls = 0
  #define UNTOUCHED() g_assert_cmpint (dev.erased + dev.set_key + dev.writes, ==, 0)
  FRESH (.paired = TRUE);
  g_assert_true (AUTO ());
  UNTOUCHED ();
  g_assert_cmpuint (guard_calls, ==, 0);
  FRESH ();
  dev.fw = GV_EXPECTED_IAP;
  g_assert_false (AUTO ());
  UNTOUCHED ();
  for (int read = 1; read <= 2; ++read)
    {
      FRESH (.fail_read = read);
      g_assert_false (AUTO ());
      UNTOUCHED ();
      FRESH (.wrong_version = read);
      g_assert_false (AUTO ());
      UNTOUCHED ();
    }
  FRESH (.blank_id = TRUE);
  g_assert_false (AUTO ());
  UNTOUCHED ();
  FRESH (.change_read = 2);
  g_assert_false (AUTO ());
  UNTOUCHED ();
  FRESH (.match_read = 2);
  g_assert_true (AUTO ());
  UNTOUCHED ();
  FRESH ();
  delivered = FALSE;
  g_assert_false (AUTO ());
  delivered = TRUE;
  UNTOUCHED ();
  image[0] ^= 1;
  g_assert_false (AUTO ());
  image[0] ^= 1;
  UNTOUCHED ();
  safe_power = FALSE;
  g_assert_true (AUTO ());
  safe_power = TRUE;
  UNTOUCHED ();
  g_assert_cmpuint (guard_calls, ==, 0);
  guard_ok = FALSE;
  g_assert_false (AUTO ());
  UNTOUCHED ();
  g_assert_cmpuint (guard_calls, ==, 1);
  guard_ok = TRUE;
  FRESH (.fail_io = TRUE);
  g_assert_false (AUTO ());
  g_assert_cmpuint (guard_calls, ==, 1);
  g_assert_cmpint (dev.erased, ==, 1);
  g_assert_cmpint (dev.writes, ==, 3);
  FRESH ();
  g_assert_true (AUTO ());
  g_assert_true (AUTO ());
  g_assert_true (dev.paired);
  g_assert_cmpuint (guard_calls, ==, 1);
  g_assert_cmpint (dev.erased, ==, 1);
  g_assert_cmpint (dev.set_key, ==, 1);
  g_assert_cmpint (dev.writes, ==, 104);

  g_autofree char *dir = g_dir_make_tmp ("lgfp-claim-XXXXXX", NULL);
  g_assert_nonnull (dir);
  g_autofree char *boot = g_build_filename (dir, "boot", NULL);
  g_autofree char *pending = g_build_filename (dir, "pending", NULL);
  g_assert_true (gv_reserve_attempt (boot, pending, NULL));
  g_assert_false (gv_reserve_attempt (boot, pending, NULL));
  g_assert_cmpint (unlink (boot), ==, 0);  /* reboot after interruption */
  g_assert_false (gv_reserve_attempt (boot, pending, NULL));
  g_assert_cmpint (unlink (pending), ==, 0);
  g_assert_false (gv_reserve_attempt (boot, pending, NULL));
  g_assert_cmpint (unlink (boot), ==, 0);
  g_assert_cmpint (rmdir (dir), ==, 0);
  g_print ("PASS autopair: stable mismatch only, power gates, 104 blocks, guards across boots\n");
  return 0;
}
