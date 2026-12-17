/* SPDX-License-Identifier: LGPL-2.1-or-later */
#pragma once
#include <glib.h>
typedef struct {
  guint16 version;
  guint16 codes[64];
  gsize count;
  gboolean have_psk;
} GvOffer;

gboolean gv_parse_offer (const guint8 *rec, gsize n, GvOffer *offer);
gboolean gv_allowed_request (guint8 cmd, const guint8 *payload, gsize len, gboolean authenticated);
