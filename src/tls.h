/* Modified 2026-12-18 for the 17ZD990 port. See NOTICE. */
/* SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * TLS 1.2 server for the SPI mailbox, using OpenSSL memory BIOs.
 * One host response is transmitted in a single pack.
 */
#pragma once

#include <glib.h>

typedef struct _GvTls GvTls;

GvTls  *gv_tls_new (const guint8 *psk, gsize psk_len);
void    gv_tls_free (GvTls *tls);
G_DEFINE_AUTOPTR_CLEANUP_FUNC (GvTls, gv_tls_free)

/* ClientHello record -> ServerHello + ServerHelloDone (one record, one pack). */
GBytes *gv_tls_on_client_hello (GvTls *tls, const guint8 *rec, gsize len, GError **error);

/* The chip's ClientKeyExchange, ChangeCipherSpec and Finished records (any grouping) ->
 * our ChangeCipherSpec + Finished. Fails if the chip's Finished does not verify (wrong PSK). */
GBytes *gv_tls_on_client_flight (GvTls *tls, const guint8 *data, gsize len, GError **error);

/* Decrypt the payload of one client record (after its 5-byte header). */
GBytes *gv_tls_decrypt (GvTls *tls, guint8 content_type,
                        const guint8 *body, gsize len, GError **error);

enum {
  GV_TLS_CT_CCS       = 20,
  GV_TLS_CT_HANDSHAKE = 22,
  GV_TLS_CT_APPDATA   = 23,
};
