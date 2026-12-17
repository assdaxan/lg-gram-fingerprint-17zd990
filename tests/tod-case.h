/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Exercise libfprint locally using its normal asynchronous object lifecycle.
 * This is linked ONLY into test-session, and is never a loadable driver. */
#include <drivers_api.h>
GType fpi_tod_shared_driver_get_type (void);
gpointer __wrap_fpi_device_get_udev_data (FpDevice *dev, FpiDeviceUdevSubtypeFlags type)
{
  g_assert_cmpint (type,==,FPI_DEVICE_UDEV_SUBTYPE_SPIDEV);
  return (gpointer)"test-only";
}
gboolean __wrap_gv_config_load (const char *p, guint8 *cfg, GError **err)
{
  if (bad_config) return FALSE;
  memset (cfg,0,GV_CFG_SIZE);
  gv_cfg_fix_checksum (cfg);
  return TRUE;
}
gboolean __wrap_gv_board_valid (const char *s) {return g_strcmp0 (s,"test-only")==0;}
static void init_result (GObject *obj, GAsyncResult *r, gpointer data)
{
  GAsyncResult **res=data;
  *res=g_object_ref (r);
}
static FpDevice *new_test_device (GError **err)
{
  GType type=fpi_tod_shared_driver_get_type ();
  FpDeviceClass *cls=g_type_class_ref (type);
  fpi_device_class_auto_initialize_features (cls);
  g_autoptr(GAsyncResult) res=NULL;
  g_async_initable_new_async (type,G_PRIORITY_DEFAULT,NULL,init_result,&res,NULL);
  while (!res) g_main_context_iteration (NULL,TRUE);
  g_autoptr(GObject) obj=g_async_result_get_source_object (res);
  GObject *d=g_async_initable_new_finish (G_ASYNC_INITABLE (obj),res,err);
  g_type_class_unref (cls);
  return d ? FP_DEVICE (d) : NULL;
}
static void progress (FpDevice *dev,gint n,FpPrint *p,gpointer data,GError *err)
{
  int *counter=data;
  g_assert_no_error (err);
  (*counter)++;
  g_assert_cmpint (*counter,==,n);
}
static void tod_roundtrip (void)
{
  g_autoptr(GError) e=NULL;
  local_mode=OK_KEY;
  variant=0;
  g_autoptr(FpDevice) dev=new_test_device (&e);
  g_assert_no_error (e);
  g_assert_nonnull (dev);
  g_assert_true (fp_device_open_sync (dev,NULL,&e));
  g_assert_no_error (e);
  FpPrint *t=fp_print_new (dev);
  fp_print_set_finger (t,FP_FINGER_RIGHT_INDEX);
  int counter=0;
  g_autoptr(FpPrint) enrolled=fp_device_enroll_sync (dev,t,NULL,progress,&counter,&e);
  g_assert_no_error (e);
  g_assert_nonnull (enrolled);
  g_assert_cmpint (counter,==,12);
  g_autofree guchar *bytes=NULL;
  gsize len=0;
  g_assert_true (fp_print_serialize (enrolled,&bytes,&len,&e));
  g_assert_no_error (e);
  g_autoptr(FpPrint) saved=fp_print_deserialize (bytes,len,&e);
  g_assert_no_error (e);
  g_assert_nonnull (saved);
  g_assert_true (fp_device_close_sync (dev,NULL,&e));
  g_assert_no_error (e);
  g_assert_true (fp_device_open_sync (dev,NULL,&e));
  g_assert_no_error (e);
  g_autoptr(GPtrArray) gallery=g_ptr_array_new ();
  g_ptr_array_add (gallery,saved);
  for (variant=1;variant<=2;variant++)
    {
      gboolean match=FALSE;
      g_assert_true (fp_device_verify_sync (dev,saved,NULL,NULL,NULL,&match,NULL,&e));
      g_assert_no_error (e);
      g_assert_cmpint (match,==,variant==1);
      g_autoptr(FpPrint) found=NULL;
      g_assert_true (fp_device_identify_sync (dev,gallery,NULL,NULL,NULL,&found,NULL,&e));
      g_assert_no_error (e);
      g_assert_true (found == (variant==1 ? saved : NULL));
    }
  g_assert_true (fp_device_close_sync (dev,NULL,&e));
  g_assert_no_error (e);
}

static void tod_reject (void)
{
  for (int reason=0;reason<4;reason++)
    {
      device_opens=images=handshakes=0;
      local_mode=reason==0 ? MISSING : (reason==1 ? WRONG : OK_KEY);
      bad_firmware=reason==2;
      bad_config=reason==3;
      g_autoptr(GError) e=NULL;
      g_autoptr(FpDevice) dev=new_test_device (&e);
      g_assert_null (dev);
      g_assert_error (e,FP_DEVICE_ERROR,FP_DEVICE_ERROR_NOT_SUPPORTED);
      g_assert_cmpuint (images+handshakes,==,0);
      g_assert_cmpuint (device_opens,==,(reason==1 || reason==2));
    }
  bad_config=bad_firmware=FALSE;
  local_mode=OK_KEY;
  g_autoptr(GError) e=NULL;
  g_autoptr(FpDevice) dev=new_test_device (&e);
  g_assert_no_error (e);
  g_assert_nonnull (dev);
  local_mode=WRONG;  /* pairing changed between probe and open */
  g_assert_false (fp_device_open_sync (dev,NULL,&e));
  g_assert_error (e,FP_DEVICE_ERROR,FP_DEVICE_ERROR_NOT_SUPPORTED);
  g_assert_cmpuint (images+handshakes,==,0);
}
