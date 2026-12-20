/* SPDX-License-Identifier: LGPL-2.1-or-later */
#pragma once
#include <glib.h>
#include <openssl/crypto.h>

#define GV_PRIVATE_DIR "/var/lib/lg-gram-fingerprint/private"
#define GV_KEY_NAME "pairing.bin"
typedef struct { guint8 data[32]; } GvKey;
static inline void gv_key_clear (GvKey *key) { OPENSSL_cleanse (key, sizeof *key); }
G_DEFINE_AUTO_CLEANUP_CLEAR_FUNC (GvKey, gv_key_clear)
gboolean gv_key_read (const char *dir, GvKey *key, GError **error);
gboolean gv_key_matches (const GvKey *key, const guint8 *hash);
gboolean gv_key_prepare (const char *dir, GvKey *key, GError **error);
gboolean gv_wrap_key (const guint8 psk[32], guint8 blob[96]);
