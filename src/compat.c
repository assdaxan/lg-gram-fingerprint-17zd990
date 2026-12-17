/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "compat.h"
#include "proto.h"
#include <string.h>

static guint16 u16be (const guint8 *p) { return (p[0] << 8) | p[1]; }

/* Inspect only public negotiated capabilities. Never retain randoms or session IDs. */
gboolean
gv_parse_offer (const guint8 *r, gsize n, GvOffer *out)
{
  GvOffer o = {0};
  if (!r || !out || n < 44 || r[0] != 22 || r[1] != 3 || r[5] != 1) return FALSE;
  gsize end = 5 + u16be (r + 3);
  if (end != n || end < 44 || 9u + (r[6] << 16) + u16be (r+7) != end) return FALSE;
  o.version = u16be (r+9);
  gsize off = 44 + r[43];
  if (r[43] > 32 || off + 2 > end) return FALSE;
  gsize bytes = u16be (r + off);
  off += 2;
  if (bytes == 0 || bytes % 2 || bytes > 2 * G_N_ELEMENTS (o.codes) || off + bytes >= end)
    return FALSE;
  o.count = bytes / 2;
  for (gsize i = 0; i < o.count; i++)
    {
      o.codes[i] = u16be (r + off + i * 2);
      if (o.codes[i] == 0xae) o.have_psk = TRUE;
    }
  off += bytes;
  if (r[off] == 0 || off + 1 + r[off] > end || !memchr (r + off + 1, 0, r[off]))
    return FALSE;
  off += 1 + r[off];
  if (off != end)
    {
      if (off + 2 > end || off + 2 + u16be (r+off) != end) return FALSE;
      off += 2;
      while (off < end)
        {
          if (end - off < 4 || u16be (r+off+2) > end - off - 4) return FALSE;
          off += 4 + u16be (r+off+2);
        }
    }
  *out = o;
  return TRUE;
}

/* Closed command set. Only the public fingerprint of the pairing key may be queried. */
gboolean
gv_allowed_request (guint8 cmd, const guint8 *p, gsize n, gboolean authenticated)
{
  static const guint8 check[16] = {32,0,0,0,0,0,0,0,1,0,2,0xbb,0,0,0,0};
  if (!p) return FALSE;
  switch (cmd) {
    case GV_CMD_FW_VERSION:
    case GV_CMD_READ_OTP:
    case GV_CMD_REQUEST_TLS:
    case GV_CMD_TLS_STATE:
      return n == 2 && !p[0] && !p[1];
    case GV_CMD_PSK_READ:
      return n == sizeof check && !memcmp (p, check, sizeof check);
    case GV_CMD_UPLOAD_CFG: return authenticated && n == GV_CFG_SIZE;
    case GV_CMD_GET_IMAGE: return authenticated && n == 2 && p[0] == 1 && !p[1];
    case GV_CMD_FDT_DOWN:
    case GV_CMD_FDT_UP:
    case GV_CMD_FDT_MANUAL:
      return authenticated && n == 2 + 2 * GV_FDT_CHANNELS && p[1] == 1 &&
        p[0] == (cmd == GV_CMD_FDT_DOWN ? 0x0c : cmd == GV_CMD_FDT_UP ? 0x0e : 0x0d);
    default: return FALSE;
  }
}
