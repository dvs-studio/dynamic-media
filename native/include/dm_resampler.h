#ifndef DM_RESAMPLER_H
#define DM_RESAMPLER_H

#include "dm_types.h"

void dm_compute_fit_dims(
    int32_t src_w,
    int32_t src_h,
    int32_t max_dim,
    bool allow_upscale,
    int32_t *out_w,
    int32_t *out_h
);

/* Premultiplied-alpha box/area averaging downsampler (BGRA 32bpp). */
uint8_t *dm_resample_bgra_area(
    const uint8_t *src,
    int32_t sw,
    int32_t sh,
    int32_t dw,
    int32_t dh
);

/* Premultiplied-alpha bilinear resampler (BGRA 32bpp). */
uint8_t *dm_resample_bgra_bilinear(
    const uint8_t *src,
    int32_t sw,
    int32_t sh,
    int32_t dw,
    int32_t dh
);

/* Selects area-averaging when downscaling, bilinear when upscaling, memcpy when 1:1. */
uint8_t *dm_resample_bgra_auto(
    const uint8_t *src,
    int32_t sw,
    int32_t sh,
    int32_t dw,
    int32_t dh
);

#endif /* DM_RESAMPLER_H */
