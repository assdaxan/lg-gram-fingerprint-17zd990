/* SPDX-License-Identifier: LGPL-2.1-or-later */
#pragma once
#include <openssl/ssl.h>
static guint8 client_psk[32];
static const guint8 server_psk[32] = { 0xcc, 0xfa, 0x19, 0x99, [31] = 0xa5 };

static unsigned int
psk_cb (SSL *ssl, const char *hint, char *identity, unsigned int max_id,
        unsigned char *psk, unsigned int max_psk)
{
  g_strlcpy (identity, "Client_identity", max_id);
  memcpy (psk, client_psk, sizeof client_psk);
  return sizeof client_psk;
}

typedef struct {
  SSL_CTX *ctx;
  SSL     *ssl;
  BIO     *in, *out;   /* in: server -> client, out: client -> server */
} Client;

static void
client_init (Client *c)
{
  c->ctx = SSL_CTX_new (TLS_client_method ());
  SSL_CTX_set_min_proto_version (c->ctx, TLS1_2_VERSION);
  SSL_CTX_set_max_proto_version (c->ctx, TLS1_2_VERSION);
  SSL_CTX_set_cipher_list (c->ctx, "PSK-AES128-CBC-SHA256");
  SSL_CTX_set_psk_client_callback (c->ctx, psk_cb);
  c->ssl = SSL_new (c->ctx);
  c->in = BIO_new (BIO_s_mem ());
  c->out = BIO_new (BIO_s_mem ());
  SSL_set_bio (c->ssl, c->in, c->out);
  SSL_set_connect_state (c->ssl);
}

static void
client_clear (Client *c)
{
  SSL_free (c->ssl);
  SSL_CTX_free (c->ctx);
}

static GBytes *
client_drain (Client *c)
{
  g_autoptr(GByteArray) a = g_byte_array_new ();
  guint8 buf[4096];
  int n;

  while ((n = BIO_read (c->out, buf, sizeof buf)) > 0)
    g_byte_array_append (a, buf, n);
  return g_byte_array_free_to_bytes (g_steal_pointer (&a));
}

static void
client_feed (Client *c, GBytes *b)
{
  BIO_write (c->in, g_bytes_get_data (b, NULL), g_bytes_get_size (b));
}
