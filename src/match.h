/* Modified 2026-12-18 for the 17ZD990 port. See NOTICE. */
/* SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Fingerprint features and matching. The 108x88 sensor is too small for minutiae (NBIS finds
 * 3-9), so we use SIGFM: SIFT keypoints + geometric consistency of matched pairs.
 */
#pragma once

#include <glib.h>

G_BEGIN_DECLS

/* Experimental upstream threshold. Accuracy on the 17ZD990 has not been measured. */
#define GV_MATCH_THRESHOLD 100
/* Captures with fewer keypoints carry too little detail to enroll or match. */
#define GV_MIN_KEYPOINTS   25

typedef struct _GvFeatures GvFeatures;

/* Preprocess (background subtraction, normalisation, 2x upscale, CLAHE) and extract features
 * from a capture; both arrays are GV_IMG_PIXELS 12-bit pixels. */
GvFeatures *gv_features_extract (const guint16 *background, const guint16 *frame);
void        gv_features_free (GvFeatures *f);
int         gv_features_keypoints (GvFeatures *f);

GBytes     *gv_features_serialize (GvFeatures *f);
GvFeatures *gv_features_deserialize (const guint8 *data, gsize len);

/* Similarity of a probe against one enrolled capture (higher = more similar). */
int         gv_features_score (GvFeatures *probe, GvFeatures *enrolled);

G_DEFINE_AUTOPTR_CLEANUP_FUNC (GvFeatures, gv_features_free)

G_END_DECLS
