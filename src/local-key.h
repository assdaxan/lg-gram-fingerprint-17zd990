/* SPDX-License-Identifier: LGPL-2.1-or-later */
#pragma once
#include <glib.h>
#include <openssl/crypto.h>

#define GV_PRIVATE_DIR "/var/lib/lg-gram-fingerprint/private"
#define GV_KEY_NAME "pairing.bin"
#define GV_CREDENTIAL_ID "lg-gram-fp-pairing"
#define GV_CREDENTIAL_STORE "/etc/credstore.encrypted"
#define GV_CREDENTIAL_PATH GV_CREDENTIAL_STORE "/" GV_CREDENTIAL_ID
#define GV_TPM_MARKER GV_PRIVATE_DIR "/tpm2"
#define GV_DIAG_UNIT "lg-gram-fp-compat.service"
#define GV_DIAG_CRED_DIR "/run/credentials/" GV_DIAG_UNIT
#define GV_DAEMON_CRED_DIR "/run/credentials/fprintd.service"
typedef struct { guint8 data[32]; } GvKey;
static inline void gv_key_clear (GvKey *key) { OPENSSL_cleanse (key, sizeof *key); }
G_DEFINE_AUTO_CLEANUP_CLEAR_FUNC (GvKey, gv_key_clear)
gboolean gv_key_read (const char *dir, GvKey *key, GError **error);
gboolean gv_key_matches (const GvKey *key, const guint8 *hash);
gboolean gv_tpm_configured (void);
gboolean gv_service_key_read (const char *dir, GvKey *key, GError **error);
