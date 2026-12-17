/* Modified 2026-12-18 for the 17ZD990 port. See NOTICE. */
/* SPDX-License-Identifier: LGPL-2.1-or-later
 * TLS server for a single SPI session. All TLS processing stays in libssl.
 * No sockets, no resumption, no system-wide overrides, no key log callbacks.
 */
#include "tls.h"
#include "compat.h"
#include "error.h"
#include <string.h>
#include <openssl/ssl.h>
#include <openssl/err.h>

enum State { EXPECT_HELLO, EXPECT_FINISHED, ESTABLISHED, FAILED };
struct _GvTls
{
  SSL *ssl;
  guint8 psk[32];
  enum State state;
};

static unsigned int
provide_key (SSL *ssl, const char *identity, unsigned char *out, unsigned int max_len)
{
  GvTls *tls = SSL_get_app_data (ssl);
  if (!tls || tls->state != EXPECT_FINISHED || max_len < sizeof tls->psk ||
      g_strcmp0 (identity, "Client_identity") != 0)
    return 0;
  memcpy (out, tls->psk, sizeof tls->psk);
  return sizeof tls->psk;
}

GvTls *
gv_tls_new (const guint8 *psk, gsize psk_len)
{
  g_autoptr(GvTls) tls = g_new0 (GvTls, 1);
  if (!psk || psk_len != sizeof tls->psk || CRYPTO_memcmp (psk, (guint8[32]) {0}, 32) == 0)
    return NULL;
  SSL_CTX *ctx = SSL_CTX_new (TLS_server_method ());
  if (!ctx)
    return NULL;
  SSL_CTX_set_options (ctx, SSL_OP_NO_TICKET | SSL_OP_NO_COMPRESSION | SSL_OP_NO_RENEGOTIATION);
  SSL_CTX_set_session_cache_mode (ctx, SSL_SESS_CACHE_OFF);
  SSL_CTX_set_psk_server_callback (ctx, provide_key);
  if (SSL_CTX_set_min_proto_version (ctx, TLS1_2_VERSION) &&
      SSL_CTX_set_max_proto_version (ctx, TLS1_2_VERSION) &&
      SSL_CTX_set_cipher_list (ctx, "PSK-AES128-CBC-SHA256"))
    tls->ssl = SSL_new (ctx);
  SSL_CTX_free (ctx);
  if (!tls->ssl || !SSL_set_app_data (tls->ssl, tls))
    return NULL;
  BIO *in = BIO_new (BIO_s_mem ());
  BIO *out = BIO_new (BIO_s_mem ());
  if (!in || !out)
    {
      BIO_free (in);
      BIO_free (out);
      return NULL;
    }
  SSL_set_bio (tls->ssl, in, out);
  SSL_set_accept_state (tls->ssl);
  memcpy (tls->psk, psk, sizeof tls->psk);
  tls->state = EXPECT_HELLO;
  return g_steal_pointer (&tls);
}

void
gv_tls_free (GvTls *tls)
{
  if (!tls)
    return;
  SSL_free (tls->ssl);
  OPENSSL_cleanse (tls, sizeof *tls);
  g_free (tls);
}

static GBytes *
fail (GvTls *tls, GError **error)
{
  if (tls)
    {
      tls->state = FAILED;
      OPENSSL_cleanse (tls->psk, sizeof tls->psk);
    }
  ERR_clear_error ();
  return gv_error_null (error, GV_ERROR_PROTO, "TLS session failed");
}

/* Both unencrypted handshake messages must go to the small MCU in one SPI
 * pack. Coalescing whole records here leaves the TLS handshake transcript intact. */
static GBytes *
first_flight (const guint8 *p, gsize len)
{
  g_autoptr(GByteArray) out = g_byte_array_new ();
  guint8 header[5] = { GV_TLS_CT_HANDSHAKE, 3, 3, 0, 0 };
  g_byte_array_append (out, header, sizeof header);
  for (gsize off = 0; off < len;)
    {
      if (len - off < 5 || p[off] != GV_TLS_CT_HANDSHAKE || p[off+1] != 3 || p[off+2] != 3)
        return NULL;
      gsize n = (p[off+3] << 8) | p[off+4];
      off += 5;
      if (!n || n > len - off)
        return NULL;
      g_byte_array_append (out, p + off, n);
      off += n;
    }
  if (out->len < 5 + 42 + 4 || out->data[5] != 2 ||
      memcmp (out->data + out->len - 4, (guint8[]) {14,0,0,0}, 4))
    return NULL;
  out->data[3] = (out->len - 5) >> 8;
  out->data[4] = (out->len - 5) & 255;
  return g_byte_array_free_to_bytes (g_steal_pointer (&out));
}

static GBytes *
flight (GvTls *tls, const guint8 *data, gsize len, gboolean first, GError **error)
{
  const guint8 *output = NULL;
  if (!tls || !data || !len || len > 4096 ||
      tls->state != (first ? EXPECT_HELLO : EXPECT_FINISHED))
    return fail (tls, error);
  BIO *in = SSL_get_rbio (tls->ssl);
  BIO *out = SSL_get_wbio (tls->ssl);
  ERR_clear_error ();
  if (BIO_write (in, data, (int)len) != (int)len)
    return fail (tls, error);
  int result = SSL_do_handshake (tls->ssl);
  if (first ? (result >= 0 || SSL_get_error (tls->ssl, result) != SSL_ERROR_WANT_READ)
            : (result != 1 || !SSL_is_init_finished (tls->ssl)))
    return fail (tls, error);
  long n = BIO_get_mem_data (out, &output);
  if (n <= 0 || n > 512 || BIO_ctrl_pending (in) != 0)
    return fail (tls, error);
  g_autoptr(GBytes) response = first ? first_flight (output, n) : g_bytes_new (output, n);
  if (!response || BIO_reset (out) <= 0)
    return fail (tls, error);
  tls->state = first ? EXPECT_FINISHED : ESTABLISHED;
  if (!first)
    OPENSSL_cleanse (tls->psk, sizeof tls->psk);
  return g_steal_pointer (&response);
}

GBytes *
gv_tls_on_client_hello (GvTls *tls, const guint8 *rec, gsize len, GError **error)
{
  GvOffer offer;
  if (!gv_parse_offer (rec, len, &offer) || !offer.have_psk || offer.version != 0x0303 ||
      len != 5u + (rec[3] << 8) + rec[4])
    return fail (tls, error);
  return flight (tls, rec, len, TRUE, error);
}

GBytes *
gv_tls_on_client_flight (GvTls *tls, const guint8 *data, gsize len, GError **error)
{
  return flight (tls, data, len, FALSE, error);
}

static void
wipe_plain (gpointer p)
{
  OPENSSL_cleanse (p, SSL3_RT_MAX_PLAIN_LENGTH);
  g_free (p);
}

GBytes *
gv_tls_decrypt (GvTls *tls, guint8 type, const guint8 *body, gsize len, GError **error)
{
  guint8 header[5] = { type, 3, 3, len >> 8, len & 255 };
  if (!tls || tls->state != ESTABLISHED || type != GV_TLS_CT_APPDATA || !body ||
      len < 64 || len > SSL3_RT_MAX_ENCRYPTED_LENGTH)
    return fail (tls, error);
  BIO *in = SSL_get_rbio (tls->ssl);
  ERR_clear_error ();
  if (BIO_write (in, header, 5) != 5 || BIO_write (in, body, (int)len) != (int)len)
    return fail (tls, error);
  guint8 *plain = g_malloc (SSL3_RT_MAX_PLAIN_LENGTH);
  size_t n = 0;
  if (!SSL_read_ex (tls->ssl, plain, SSL3_RT_MAX_PLAIN_LENGTH, &n) ||
      n == 0 || SSL_pending (tls->ssl) || BIO_ctrl_pending (in))
    {
      wipe_plain (plain);
      return fail (tls, error);
    }
  return g_bytes_new_with_free_func (plain, n, wipe_plain, plain);
}
