/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Test-only loopback transport. Does not load a TOD module, connect to system
 * services, touch real devices, or persist keys, templates or images. */
#include <glib.h>
#include "device.h"
#include "sensor.h"
#include "hw.h"
#include "match.h"
#include "tpm-credential.h"
#include "error.h"
#include "tls-client.h"
#include "ridges.h"

struct _GvDevice {
  Client cl;
  guint8 response[20000];
  guint ack_after_reads;
  gboolean down;
};
enum { OK_KEY, MISSING, WRONG };
static int local_mode,variant;
static guint images, handshakes, device_opens, device_closes;
static guint resets, firmware_reads, pairing_reads;
static guint8 drop_once;
static gboolean fail_reset, stale_firmware, delayed_ack;
static GCancellable *cancel_probe;
static gint hold_down, waiting_down;
static gboolean bad_firmware, bad_config, bad_credential_reply, short_image;
static guint damaged_frames;
static GCancellable *cancel_finger;
static guint16 expected[GV_IMG_PIXELS];

gboolean __wrap_gv_key_read (GvKey *k, GError **error)
{
  if (local_mode == MISSING)
    return gv_error_false (error, GV_ERROR_NOT_PROVISIONED, "Missing test credential");
  memcpy (k->data, server_psk, sizeof server_psk);
  if (local_mode == WRONG) k->data[0] ^= 1;
  return TRUE;
}

GvDevice *gv_device_open (const char *path, const char *gpio, guint pin, GError **e)
{
  g_assert_cmpstr (path, ==, "test-only");
  device_opens++;
  GvDevice *d = g_new0 (GvDevice, 1);
  if (stale_firmware)
    {
      guint8 msg[128];
      gsize n = gv_msg_encode (GV_CMD_FW_VERSION, (const guint8 *) GV_EXPECTED_APP,
                               strlen (GV_EXPECTED_APP), msg);
      gv_pack_encode (GV_FLAG_PLAIN, msg, n, d->response);
    }
  return d;
}
void gv_device_close (GvDevice *d)
{
  if (d) device_closes++;
  if (d && d->cl.ssl) client_clear (&d->cl);
  g_free (d);
}
gboolean gv_device_reset (GvDevice *d, GError **e)
{
  resets++;
  if (fail_reset)
    return gv_error_false (e, GV_ERROR_IO, "simulated reset failure");
  if (d->cl.ssl) client_clear (&d->cl);
  memset (d,0,sizeof *d);
  return TRUE;
}
gboolean gv_device_read (GvDevice *d, guint8 *out, gsize n, GError **e)
{
  g_assert_cmpuint (n, <=, sizeof d->response);
  if (d->ack_after_reads)
    {
      memset (out, 0, n);
      if (--d->ack_after_reads == 0)
        {
          const guint8 cmd = GV_CMD_FW_VERSION;
          guint8 msg[8];
          gsize len = gv_msg_encode (GV_CMD_ACK, &cmd, 1, msg);
          g_assert_cmpuint (len + 4, <=, n);
          gv_pack_encode (GV_FLAG_PLAIN, msg, len, out);
        }
      return TRUE;
    }
  memcpy (out,d->response,n);
  return TRUE;
}

static void
image_reply (GvDevice *d)
{
  guint16 bg[GV_IMG_PIXELS];
  guint8 raw[GV_IMG_PLAIN]={0};
  g_assert_true (SSL_is_init_finished (d->cl.ssl));
  synth (bg,expected,variant==2?5:3,variant==2?6.5:8,
         variant==1?5:0,variant==1?-3:0,variant+1);
  const guint16 *f = d->down ? expected : bg;
  for (int i=0,j=0; i<GV_IMG_PIXELS; i+=4,j+=6)
    {
      raw[j]=(f[i]>>8)|(f[i+1]<<4);
      raw[j+1]=f[i];
      raw[j+2]=f[i+2];
      raw[j+3]=f[i+1]>>4;
      raw[j+4]=f[i+3]>>4;
      raw[j+5]=(f[i+2]>>8)|(f[i+3]<<4);
    }
  g_assert_cmpint (SSL_write (d->cl.ssl,raw,sizeof raw), ==, sizeof raw);
  g_autoptr(GBytes) enc=client_drain (&d->cl);
  gsize n;
  const guint8 *p=g_bytes_get_data (enc,&n);
  guint8 body[14334]={0};
  gv_pack_encode (GV_FLAG_TLS_DATA,body,sizeof body,d->response);
  g_assert_cmpuint (n+1400, <, sizeof d->response);
  memcpy (d->response+1400,p,n);
  if (damaged_frames)
    {
      damaged_frames--;
      d->response[1400+n-12] ^= 1;
    }
  if (short_image)
    {
      d->response[1]--;
      d->response[3]--;
    }
  images++;
}

gboolean gv_device_write (GvDevice *d,const guint8 *buf,gsize n,GError **e)
{
  guint8 flag,cmd, resp[128]={0}, message[180]={0};
  const guint8 *body,*payload;
  gsize bl,pl,rl=0;
  memset (d->response,0,sizeof d->response);
  g_assert_true (gv_pack_decode (buf,n,&flag,&body,&bl));
  if (flag==GV_FLAG_TLS)
    {
      g_autoptr(GBytes) rx=g_bytes_new (body,bl);
      client_feed (&d->cl,rx);
    }
  else
    {
      g_assert_cmpint (flag,==,GV_FLAG_PLAIN);
      g_assert_true (gv_msg_decode (body,bl,&cmd,&payload,&pl));
      if (cmd == GV_CMD_FW_VERSION) firmware_reads++;
      if (cmd == GV_CMD_PSK_READ) pairing_reads++;
      if (cmd == drop_once)
        {
          drop_once = 0;
          if (cancel_probe) g_cancellable_cancel (cancel_probe);
          return TRUE;
        }
      switch (cmd) {
        case GV_CMD_FW_VERSION:
          if (delayed_ack) d->ack_after_reads = 3;
          rl=strlen (GV_EXPECTED_APP);
          memcpy (resp,GV_EXPECTED_APP,rl);
          if (bad_firmware) resp[rl-1] ^= 1;
          break;
        case GV_CMD_PSK_READ:
          g_assert_cmpuint (pl,==,16);
          memcpy (resp+1,payload+8,4);
          memcpy (resp+5,payload,4);
          g_assert_true (EVP_Digest (server_psk,32,resp+9,NULL,EVP_sha256 (),NULL)); rl=41;
          if (bad_credential_reply) resp[5] ^= 1;
          break;
        case GV_CMD_READ_OTP: resp[23]=255; rl=24; break;
        case GV_CMD_REQUEST_TLS:
          memcpy (client_psk,server_psk,32);
          client_init (&d->cl);
          handshakes++;
          break;
        case GV_CMD_TLS_STATE:
          g_assert_true (SSL_is_init_finished (d->cl.ssl));
          resp[0]=GV_TLS_STATE_OVER; rl=1;
          break;
        case GV_CMD_UPLOAD_CFG:
          g_assert_true (SSL_is_init_finished (d->cl.ssl));
          g_assert_cmpuint (pl,==,GV_CFG_SIZE);
          g_assert_cmpuint (gv_cfg_checksum (payload),==,payload[254]+256*payload[255]);
          resp[0]=1; rl=2;
          break;
        case GV_CMD_FDT_MANUAL:
        case GV_CMD_FDT_DOWN:
        case GV_CMD_FDT_UP:
          if (cmd==GV_CMD_FDT_DOWN && g_atomic_int_get (&hold_down)) {
            memset (d->response,0,sizeof d->response);
            g_atomic_int_set (&waiting_down,1);
            return TRUE;
          }
          if (cmd==GV_CMD_FDT_DOWN && cancel_finger) g_cancellable_cancel (cancel_finger);
          if (cmd!=GV_CMD_FDT_MANUAL) d->down=cmd==GV_CMD_FDT_DOWN;
          rl=4+2*GV_FDT_CHANNELS;
          for (gsize i=4;i<rl;i+=2) {resp[i]=d->down?4:89;resp[i+1]=1;}
          break;
        case GV_CMD_GET_IMAGE: image_reply (d);return TRUE;
        default: g_assert_not_reached ();
      }
      if (cmd!=GV_CMD_REQUEST_TLS) {
        gsize size=gv_msg_encode (cmd,resp,rl,message);
        gv_pack_encode (GV_FLAG_PLAIN,message,size,d->response);
        return TRUE;
      }
    }
  int result=SSL_do_handshake (d->cl.ssl);
  if (result!=1) g_assert_cmpint (SSL_get_error (d->cl.ssl,result),==,SSL_ERROR_WANT_READ);
  g_autoptr(GBytes) out=client_drain (&d->cl);
  gsize l;
  const guint8 *msg=g_bytes_get_data (out,&l);
  if (l) gv_pack_encode (GV_FLAG_TLS,msg,l,d->response);
  return TRUE;
}

static GvSensor *open_test (int mode)
{
  images=handshakes=0;
  local_mode=mode;
  guint8 cfg[GV_CFG_SIZE]={0};
  gv_cfg_fix_checksum (cfg);
  return gv_sensor_new ("test-only","test-only",49,cfg,NULL);
}
static void rejected (void)
{
  for (int i=MISSING; i<=WRONG; i++) {
    device_opens=0;
    g_autoptr(GvSensor) s=open_test (i);
    if (i == MISSING)
      {
        g_assert_null (s);
        g_assert_cmpuint (device_opens,==,0);
        continue;
      }
    g_assert_nonnull (s);
    g_autoptr(GError) err=NULL;
    g_assert_false (gv_sensor_start (s,NULL,&err));
    g_assert_error (err,GV_ERROR,GV_ERROR_NOT_PROVISIONED);
    g_assert_cmpuint (images+handshakes,==,0);
  }
}
static void roundtrip (void)
{
  g_autoptr(GvSensor) s=open_test (OK_KEY);
  g_autoptr(GError) e=NULL;
  g_autoptr(GvFeatures) saved=NULL;
  for (variant=0; variant<3; variant++) {
    guint16 frame[GV_IMG_PIXELS],bg[GV_IMG_PIXELS];
    GvCaptureResult result;
    if (variant==2) gv_sensor_invalidate (s);
    gboolean ok=gv_sensor_capture (s,frame,bg,&result,NULL,&e);
    g_assert_no_error (e);
    g_assert_true (ok);
    g_assert_cmpint (result,==,GV_CAPTURE_OK);
    g_assert_cmpmem (frame,sizeof frame,expected,sizeof expected);
    g_autoptr(GvFeatures) probe=gv_features_extract (bg,frame);
    g_assert_nonnull (probe);
    if (!variant) {
      g_autoptr(GBytes) sample=gv_features_serialize (probe);
      saved=gv_features_deserialize (g_bytes_get_data (sample,NULL),g_bytes_get_size (sample));
      g_assert_nonnull (saved);
    } else {
      int score=gv_features_score (probe,saved);
      g_test_message ("synthetic %s score %d",variant==1?"same":"other",score);
      if (variant==1) g_assert_cmpint (score,>=,GV_MATCH_THRESHOLD);
      else g_assert_cmpint (score,<,GV_MATCH_THRESHOLD);
    }
    g_assert_true (gv_sensor_wait_lift (s,NULL,&e));
    g_assert_no_error (e);
  }
  g_assert_cmpuint (handshakes,==,2);
  g_assert_cmpuint (images,==,8);
}
static void integrity (void)
{
  guint16 bg[GV_IMG_PIXELS], frame[GV_IMG_PIXELS];
  GvCaptureResult result;
  g_autoptr(GError) err = NULL;
  g_autoptr(GvSensor) s = open_test (OK_KEY);
  variant=0;
  bad_credential_reply=TRUE;
  g_assert_false (gv_sensor_start (s, NULL, &err));
  g_assert_error (err, GV_ERROR, GV_ERROR_PROTO);
  g_assert_cmpuint (handshakes+images,==,0);
  g_clear_error (&err);
  bad_credential_reply=FALSE;
  damaged_frames=1;
  g_assert_true (gv_sensor_capture (s,frame,bg,&result,NULL,&err));
  g_assert_no_error (err);
  g_assert_cmpuint (handshakes,==,2);
  g_assert_cmpuint (images,==,3);
  g_assert_cmpmem (frame,sizeof frame,expected,sizeof expected);
  gv_sensor_invalidate (s);
  short_image=TRUE;
  memset (frame,0,sizeof frame);
  g_assert_false (gv_sensor_capture (s,frame,bg,&result,NULL,&err));
  g_assert_error (err,GV_ERROR,GV_ERROR_PROTO);
  for (gsize i=0;i<GV_IMG_PIXELS;i++) g_assert_cmpuint (frame[i],==,0);
  short_image=FALSE;
}
static void cancel_capture (void)
{
  guint16 bg[GV_IMG_PIXELS], frame[GV_IMG_PIXELS];
  GvCaptureResult result;
  g_autoptr(GError) err = NULL;
  g_autoptr(GvSensor) s = open_test (OK_KEY);
  variant=0;
  g_autoptr(GCancellable) cancel=g_cancellable_new ();
  g_cancellable_cancel (cancel);
  g_assert_false (gv_sensor_capture (s,frame,bg,&result,cancel,&err));
  g_assert_error (err,G_IO_ERROR,G_IO_ERROR_CANCELLED);
  g_assert_cmpuint (images+handshakes,==,0);
  g_clear_error (&err);
  g_cancellable_reset (cancel);
  cancel_finger=cancel;
  g_assert_false (gv_sensor_capture (s,frame,bg,&result,cancel,&err));
  g_assert_error (err,G_IO_ERROR,G_IO_ERROR_CANCELLED);
  g_assert_cmpuint (images,==,1);  /* background only */
  cancel_finger=NULL;
  g_clear_error (&err);
  g_assert_true (gv_sensor_capture (s,frame,bg,&result,NULL,&err));
  g_assert_no_error (err);
  g_assert_cmpint (result,==,GV_CAPTURE_OK);
  g_assert_cmpuint (images,==,2);
}
#include "tod-case.h"

static void ready_sensor (void)
{
  g_autoptr(GError) error = NULL;
  resets = firmware_reads = pairing_reads = images = handshakes = 0;
  local_mode = OK_KEY;
  g_autoptr(FpDevice) dev = new_test_device (&error);
  g_assert_no_error (error);
  g_assert_nonnull (dev);
  g_assert_cmpuint (images + handshakes + resets, ==, 0);
  for (guint n = 1; n <= 2; n++)
    {
      g_assert_true (fp_device_open_sync (dev, NULL, &error));
      g_assert_no_error (error);
      g_assert_cmpuint (handshakes, ==, n);
      g_assert_cmpuint (firmware_reads, ==, n + 1);
      g_assert_cmpuint (pairing_reads, ==, n + 1);
      g_assert_cmpuint (images + resets, ==, 0);
      g_assert_true (fp_device_close_sync (dev, NULL, &error));
      g_assert_no_error (error);
    }
}

static void startup_fallback (void)
{
  /* A lost reply anywhere in startup must restart all checks exactly once. */
  const guint8 drop[] = { GV_CMD_FW_VERSION, GV_CMD_PSK_READ, GV_CMD_READ_OTP,
                          GV_CMD_REQUEST_TLS, GV_CMD_TLS_STATE, GV_CMD_UPLOAD_CFG };
  for (guint i = 0; i < G_N_ELEMENTS (drop); i++)
    {
      g_autoptr(GError) err = NULL;
      g_autoptr(GvSensor) s = open_test (OK_KEY);
      resets = firmware_reads = pairing_reads = 0;
      drop_once = drop[i];
      g_assert_true (gv_sensor_prepare_tod (s, FALSE, NULL, &err));
      g_assert_no_error (err);
      g_assert_cmpuint (resets, ==, 1);
      g_assert_cmpuint (firmware_reads, ==, 2);
      g_assert_cmpuint (pairing_reads, ==, i == 0 ? 1 : 2);
      g_assert_cmpuint (handshakes, ==, i >= 4 ? 2 : 1);
      g_assert_cmpuint (images, ==, 0);
    }
}

static void stale_probe (void)
{
  g_autoptr(GError) err = NULL;
  stale_firmware = TRUE;
  g_autoptr(GvSensor) s = open_test (OK_KEY);
  stale_firmware = FALSE;
  resets = firmware_reads = pairing_reads = 0;
  g_assert_true (gv_sensor_prepare_tod (s, TRUE, NULL, &err));
  g_assert_no_error (err);
  g_assert_cmpuint (resets, ==, 1);
  g_assert_cmpuint (firmware_reads, ==, 2);
  g_assert_cmpuint (pairing_reads, ==, 1);
  g_assert_cmpuint (images + handshakes, ==, 0);
}

static void acknowledged_probe (void)
{
  /* Two empty polls, a fresh ACK, then a reply identical to the old one. */
  g_autoptr(GError) err = NULL;
  stale_firmware = TRUE;
  g_autoptr(GvSensor) s = open_test (OK_KEY);
  stale_firmware = FALSE;
  resets = firmware_reads = pairing_reads = 0;
  delayed_ack = TRUE;
  g_assert_true (gv_sensor_prepare_tod (s, TRUE, NULL, &err));
  delayed_ack = FALSE;
  g_assert_no_error (err);
  g_assert_cmpuint (images + handshakes + resets, ==, 0);
  g_assert_cmpuint (firmware_reads, ==, 1);
  g_assert_cmpuint (pairing_reads, ==, 1);
}

static void startup_errors (void)
{
  g_autoptr(GError) err = NULL;
  g_autoptr(GCancellable) cancel = g_cancellable_new ();
  g_autoptr(GvSensor) s = open_test (OK_KEY);
  resets = 0;
  cancel_probe = cancel;
  drop_once = GV_CMD_FW_VERSION;
  g_assert_false (gv_sensor_prepare_tod (s, TRUE, cancel, &err));
  g_assert_error (err, G_IO_ERROR, G_IO_ERROR_CANCELLED);
  g_clear_error (&err);
  cancel_probe = NULL;
  bad_credential_reply = TRUE;
  g_assert_false (gv_sensor_prepare_tod (s, FALSE, NULL, &err));
  g_assert_error (err, GV_ERROR, GV_ERROR_PROTO);
  g_clear_error (&err);
  bad_credential_reply = FALSE;
  bad_firmware = TRUE;
  g_assert_false (gv_sensor_prepare_tod (s, TRUE, NULL, &err));
  g_assert_error (err, GV_ERROR, GV_ERROR_NO_FIRMWARE);
  g_clear_error (&err);
  bad_firmware = FALSE;
  g_assert_cmpuint (images + handshakes + resets, ==, 0);
  g_autoptr(GvSensor) wrong = open_test (WRONG);
  g_assert_false (gv_sensor_prepare_tod (wrong, FALSE, NULL, &err));
  g_assert_error (err, GV_ERROR, GV_ERROR_NOT_PROVISIONED);
  g_clear_error (&err);
  local_mode = OK_KEY;
  g_assert_cmpuint (images + handshakes + resets, ==, 0);

  fail_reset = TRUE;
  drop_once = GV_CMD_FW_VERSION;
  g_assert_false (gv_sensor_prepare_tod (s, FALSE, NULL, &err));
  g_assert_error (err, GV_ERROR, GV_ERROR_IO);
  g_assert_cmpuint (resets, ==, 1);
  g_assert_cmpuint (images + handshakes, ==, 0);
  fail_reset = FALSE;
}

/* Exercise the actual TOD callbacks with the project's in-memory transport. */
static void suspend_during_identify (void)
{
  g_autoptr(GError) error = NULL;
  g_autoptr(GPtrArray) prints = g_ptr_array_new ();
  g_autoptr(GAsyncResult) res = NULL;
  local_mode = OK_KEY;
  variant = 0;
  g_autoptr(FpDevice) dev = new_test_device (&error);
  g_assert_no_error (error);
  g_assert_true (fp_device_open_sync (dev, NULL, &error));
  FpPrint *t = fp_print_new (dev);
  fp_print_set_finger (t, FP_FINGER_RIGHT_INDEX);
  int count = 0;
  g_autoptr(FpPrint) enrolled = fp_device_enroll_sync (dev, t, NULL, progress, &count, &error);
  g_assert_no_error (error);
  g_assert_nonnull (enrolled);
  g_assert_cmpint (count, ==, 12);
  g_ptr_array_add (prints, enrolled);
  const guint before_close = device_closes, before_open = device_opens;
  g_atomic_int_set (&waiting_down, 0);
  g_atomic_int_set (&hold_down, 1);
  fp_device_identify (dev, prints, NULL, NULL, NULL, NULL, init_result, &res);
  gint64 until = g_get_monotonic_time () + 3 * G_USEC_PER_SEC;
  while (!g_atomic_int_get (&waiting_down) && g_get_monotonic_time () < until)
    {
      g_main_context_iteration (NULL, FALSE);
      g_usleep (1000);
    }
  g_assert_true (g_atomic_int_get (&waiting_down));
  g_assert_null (res);
  g_assert_false (fp_device_suspend_sync (dev, NULL, &error));
  g_assert_error (error, FP_DEVICE_ERROR, FP_DEVICE_ERROR_NOT_SUPPORTED);
  g_clear_error (&error);
  while (!res) g_main_context_iteration (NULL, TRUE);
  g_assert_false (fp_device_identify_finish (dev, res, NULL, NULL, &error));
  g_assert_error (error, FP_DEVICE_ERROR, FP_DEVICE_ERROR_BUSY);
  g_test_message ("Identification cancelled (%s)", error->message);
  g_clear_error (&error);
  g_assert_false (fp_device_close_sync (dev, NULL, &error));
  g_assert_error (error, FP_DEVICE_ERROR, FP_DEVICE_ERROR_BUSY);
  g_assert_true (fp_device_is_open (dev));
  g_assert_cmpuint (device_closes, ==, before_close);
  g_test_message ("Close returned BUSY before reaching the transport");
  g_clear_error (&error);
  g_assert_true (fp_device_resume_sync (dev, NULL, &error));
  g_assert_false (fp_device_open_sync (dev, NULL, &error));
  g_assert_error (error, FP_DEVICE_ERROR, FP_DEVICE_ERROR_ALREADY_OPEN);
  g_assert_cmpuint (device_opens, ==, before_open);
  g_test_message ("Direct open after resume returned ALREADY_OPEN");
  g_clear_error (&error);
  g_assert_true (fp_device_close_sync (dev, NULL, &error));
  g_assert_cmpuint (device_closes, ==, before_close + 1);
  g_assert_false (fp_device_is_open (dev));
  g_atomic_int_set (&hold_down, 0);
  g_assert_true (fp_device_open_sync (dev, NULL, &error));
  g_assert_cmpuint (device_opens, ==, before_open + 1);
  for (variant=1;variant<=2;variant++) {
    g_autoptr(FpPrint) found=NULL;
    g_assert_true (fp_device_identify_sync (dev, prints, NULL, NULL, NULL, &found, NULL, &error));
    g_assert_no_error (error);
    g_assert_true (found == (variant==1 ? enrolled : NULL));
    g_test_message ("LG after deferred close + fresh open: %s",found ? "synthetic match" : "synthetic non-match");
  }
  g_assert_true (fp_device_close_sync (dev, NULL, &error));
  g_assert_no_error (error);
}

int main (int argc,char **argv)
{
  g_test_init (&argc,&argv,NULL);
  g_test_add_func ("/session/no-credential",rejected);
  g_test_add_func ("/session/openssl-roundtrip",roundtrip);
  g_test_add_func ("/session/libfprint-probe",tod_reject);
  g_test_add_func ("/session/libfprint-12-stage",tod_roundtrip);
  g_test_add_func ("/session/integrity",integrity);
  g_test_add_func ("/session/cancel",cancel_capture);
  g_test_add_func ("/session/suspend-identify", suspend_during_identify);
  g_test_add_func ("/session/ready-sensor", ready_sensor);
  g_test_add_func ("/session/startup-fallback", startup_fallback);
  g_test_add_func ("/session/stale-probe", stale_probe);
  g_test_add_func ("/session/acknowledged-probe", acknowledged_probe);
  g_test_add_func ("/session/startup-errors", startup_errors);
  return g_test_run ();
}
