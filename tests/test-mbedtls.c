/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Independent client simulation using Mbed TLS. Test-only RAM buffers. */
#include <mbedtls/ssl.h>
#include <openssl/rand.h>
#include <string.h>
#include "tls.h"
#include "compat.h"
#include "proto.h"

typedef struct {
  GByteArray *rx;
  GByteArray *tx;
} Mail;

static int rng (void *ctx, unsigned char *out, size_t n)
{
  return n <= G_MAXINT && RAND_bytes (out, n) == 1 ? 0 : -1;
}
static int send_record (void *p, const unsigned char *buf, size_t n)
{
  Mail *m = p;
  g_byte_array_append (m->tx, buf, n);
  return n;
}
static int recv_record (void *p, unsigned char *buf, size_t max)
{
  Mail *m = p;
  if (!m->rx->len) return MBEDTLS_ERR_SSL_WANT_READ;
  gsize n = MIN (max, m->rx->len);
  memcpy (buf, m->rx->data, n);
  g_byte_array_remove_range (m->rx, 0, n);
  return n;
}
static void feed (Mail *m, GBytes *b)
{
  g_byte_array_set_size (m->tx, 0);
  g_byte_array_append (m->rx, g_bytes_get_data (b, NULL), g_bytes_get_size (b));
}
static void test_mbed (gconstpointer minimal)
{
  const int suites[] = { MBEDTLS_TLS_PSK_WITH_AES_128_CBC_SHA256, 0 };
  const unsigned char identity[] = "Client_identity";
  guint8 test_key[32];
  g_assert_cmpint (RAND_bytes (test_key, sizeof test_key), ==, 1);
  g_autoptr(GvTls) tls = gv_tls_new (test_key, sizeof test_key);
  g_assert_nonnull (tls);
  g_autoptr(GByteArray) rx = g_byte_array_new ();
  g_autoptr(GByteArray) tx = g_byte_array_new ();
  Mail m = { rx, tx };
  mbedtls_ssl_context ssl;
  mbedtls_ssl_config conf;
  mbedtls_ssl_init (&ssl);
  mbedtls_ssl_config_init (&conf);
  g_assert_cmpint (mbedtls_ssl_config_defaults (&conf, MBEDTLS_SSL_IS_CLIENT,
                   MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT), ==, 0);
  mbedtls_ssl_conf_rng (&conf, rng, NULL);
  mbedtls_ssl_conf_min_tls_version (&conf, MBEDTLS_SSL_VERSION_TLS1_2);
  mbedtls_ssl_conf_max_tls_version (&conf, MBEDTLS_SSL_VERSION_TLS1_2);
  mbedtls_ssl_conf_ciphersuites (&conf, suites);
  if (minimal)
    {
      mbedtls_ssl_conf_session_tickets (&conf, MBEDTLS_SSL_SESSION_TICKETS_DISABLED);
      mbedtls_ssl_conf_extended_master_secret (&conf, MBEDTLS_SSL_EXTENDED_MS_DISABLED);
      mbedtls_ssl_conf_encrypt_then_mac (&conf, MBEDTLS_SSL_ETM_DISABLED);
    }
  g_assert_cmpint (mbedtls_ssl_conf_psk (&conf, test_key, 32, identity,
                                        sizeof identity - 1), ==, 0);
  g_assert_cmpint (mbedtls_ssl_setup (&ssl, &conf), ==, 0);
  mbedtls_ssl_set_bio (&ssl, &m, send_record, recv_record, NULL);
  g_assert_cmpint (mbedtls_ssl_handshake (&ssl), ==, MBEDTLS_ERR_SSL_WANT_READ);
  GvOffer o;
  g_assert_true (gv_parse_offer (tx->data, tx->len, &o));
  g_assert_cmpint (o.version, ==, 0x303);
  g_assert_cmpuint (o.count, ==, 2);
  g_assert_cmpuint (o.codes[0], ==, 0xae);
  g_assert_cmpuint (o.codes[1], ==, 0xff);
  g_autoptr(GError) e = NULL;
  g_autoptr(GBytes) hello = gv_tls_on_client_hello (tls, tx->data, tx->len, &e);
  g_assert_no_error (e);
  g_assert_nonnull (hello);
  feed (&m, hello);
  g_assert_cmpint (mbedtls_ssl_handshake (&ssl), ==, MBEDTLS_ERR_SSL_WANT_READ);
  g_autoptr(GBytes) fin = gv_tls_on_client_flight (tls, tx->data, tx->len, &e);
  g_assert_no_error (e);
  g_assert_nonnull (fin);
  feed (&m, fin);
  g_assert_cmpint (mbedtls_ssl_handshake (&ssl), ==, 0);
  guint8 data[GV_IMG_PLAIN];
  g_assert_cmpint (RAND_bytes (data, sizeof data), ==, 1);
  g_assert_cmpint (mbedtls_ssl_write (&ssl, data, sizeof data), ==, sizeof data);
  g_assert_cmpuint (tx->len, ==, 14325);
  g_assert_cmpuint (tx->data[0], ==, GV_TLS_CT_APPDATA);
  g_autoptr(GBytes) decoded = gv_tls_decrypt (tls, tx->data[0], tx->data+5, tx->len-5, &e);
  g_assert_no_error (e);
  g_assert_nonnull (decoded);
  g_assert_cmpmem (g_bytes_get_data (decoded, NULL), g_bytes_get_size (decoded), data, sizeof data);
  g_test_message ("Mbed TLS, handshake response %zu bytes, image %u -> %zu bytes",
                  g_bytes_get_size (hello), tx->len, g_bytes_get_size (decoded));
  g_assert_null (gv_tls_decrypt (tls, tx->data[0], tx->data+5, tx->len-5, &e));
  g_assert_nonnull (e);
  mbedtls_ssl_free (&ssl);
  mbedtls_ssl_config_free (&conf);
}
int main (int argc, char **argv)
{
  g_test_init (&argc, &argv, NULL);
  g_test_add_data_func ("/mbedtls/minimal", GINT_TO_POINTER (1), test_mbed);
  g_test_add_data_func ("/mbedtls/default", NULL, test_mbed);
  return g_test_run ();
}
