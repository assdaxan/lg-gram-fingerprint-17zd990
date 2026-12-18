/* SPDX-License-Identifier: LGPL-2.1-or-later */
#pragma once
#include <glib.h>
#include <openssl/crypto.h>

#define GV_CREDENTIAL_ID "lg-gram-fp-pairing"
#define GV_CREDENTIAL_STORE "/etc/credstore.encrypted"
#define GV_CREDENTIAL_PATH GV_CREDENTIAL_STORE "/" GV_CREDENTIAL_ID
#define GV_DIAG_UNIT "lg-gram-fp-compat.service"
#define GV_DIAG_CRED_DIR "/run/credentials/" GV_DIAG_UNIT
#define GV_SETUP_CRED_DIR "/run/credentials/lg-gram-fp-setup.service"
#define GV_AUTOPAIR_CRED_DIR "/run/credentials/lg-gram-fp-autopair.service"
#define GV_DAEMON_CRED_DIR "/run/credentials/fprintd.service"

typedef struct { guint8 data[32]; } GvKey;
static inline void gv_key_clear (GvKey *key) { OPENSSL_cleanse (key, sizeof *key); }
G_DEFINE_AUTO_CLEANUP_CLEAR_FUNC (GvKey, gv_key_clear)

/* No caller-supplied path or fallback. Only a protected systemd service can use this. */
gboolean gv_key_read (GvKey *key, GError **error);
/* A failed comparison operation must never count as a confirmed mismatch. */
gboolean gv_key_compare (const GvKey *key, const guint8 *hash, gboolean *matches);
gboolean gv_key_matches (const GvKey *key, const guint8 *hash);
