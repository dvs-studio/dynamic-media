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

/* Composites straight-alpha BGRA pixels onto an opaque 0xRRGGBB canvas backdrop. */
uint8_t *dm_composite_bgra_over_rgb(
    const uint8_t *src_bgra,
    int32_t w,
    int32_t h,
    uint32_t rgb_backdrop
);

/* Composites straight-alpha BGRA pixels onto a deterministic checkerboard backdrop. */
uint8_t *dm_composite_bgra_over_checkerboard(
    const uint8_t *src_bgra,
    int32_t w,
    int32_t h,
    int32_t cell_px,
    uint32_t rgb_a,
    uint32_t rgb_b
);

#endif /* DM_RESAMPLER_H */
