#include "dm_resampler.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

void dm_compute_fit_dims(
    int32_t src_w,
    int32_t src_h,
    int32_t max_dim,
    bool allow_upscale,
    int32_t *out_w,
    int32_t *out_h
) {
    if (src_w <= 0) src_w = 1;
    if (src_h <= 0) src_h = 1;
    if (max_dim <= 0 || (!allow_upscale && src_w <= max_dim && src_h <= max_dim)) {
        *out_w = src_w;
        *out_h = src_h;
        return;
    }
    if (src_w >= src_h) {
        *out_w = max_dim;
        int32_t h = (int32_t)(((int64_t)src_h * (int64_t)max_dim + (src_w / 2)) / src_w);
        *out_h = h > 0 ? h : 1;
    } else {
        *out_h = max_dim;
        int32_t w = (int32_t)(((int64_t)src_w * (int64_t)max_dim + (src_h / 2)) / src_h);
        *out_w = w > 0 ? w : 1;
    }
}

static uint8_t clamp_u8(double v) {
    if (v <= 0.0) return 0u;
    if (v >= 255.0) return 255u;
    return (uint8_t)(v + 0.5);
}

uint8_t *dm_resample_bgra_area(
    const uint8_t *src,
    int32_t sw,
    int32_t sh,
    int32_t dw,
    int32_t dh
) {
    if (!src || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) {
        return NULL;
    }
    size_t out_bytes = (size_t)dw * (size_t)dh * 4u;
    uint8_t *dst = (uint8_t *)malloc(out_bytes);
    if (!dst) {
        return NULL;
    }
    if (sw == dw && sh == dh) {
        memcpy(dst, src, out_bytes);
        return dst;
    }

    const double scale_x = (double)sw / (double)dw;
    const double scale_y = (double)sh / (double)dh;

    for (int32_t dy = 0; dy < dh; ++dy) {
        double sy0 = (double)dy * scale_y;
        double sy1 = (double)(dy + 1) * scale_y;
        if (sy1 > (double)sh) sy1 = (double)sh;
        int32_t iy0 = (int32_t)floor(sy0);
        int32_t iy1 = (int32_t)ceil(sy1) - 1;
        if (iy0 < 0) iy0 = 0;
        if (iy1 >= sh) iy1 = sh - 1;
        if (iy1 < iy0) iy1 = iy0;

        uint8_t *dst_row = dst + (size_t)dy * (size_t)dw * 4u;
        for (int32_t dx = 0; dx < dw; ++dx) {
            double sx0 = (double)dx * scale_x;
            double sx1 = (double)(dx + 1) * scale_x;
            if (sx1 > (double)sw) sx1 = (double)sw;
            int32_t ix0 = (int32_t)floor(sx0);
            int32_t ix1 = (int32_t)ceil(sx1) - 1;
            if (ix0 < 0) ix0 = 0;
            if (ix1 >= sw) ix1 = sw - 1;
            if (ix1 < ix0) ix1 = ix0;

            double sum_b = 0.0, sum_g = 0.0, sum_r = 0.0, sum_a = 0.0;
            double sum_w = 0.0;

            for (int32_t sy = iy0; sy <= iy1; ++sy) {
                double y_start = (double)sy > sy0 ? (double)sy : sy0;
                double y_end = (double)(sy + 1) < sy1 ? (double)(sy + 1) : sy1;
                double wy = y_end - y_start;
                if (wy <= 0.0) wy = 1.0;

                const uint8_t *srow = src + (size_t)sy * (size_t)sw * 4u;
                for (int32_t sx = ix0; sx <= ix1; ++sx) {
                    double x_start = (double)sx > sx0 ? (double)sx : sx0;
                    double x_end = (double)(sx + 1) < sx1 ? (double)(sx + 1) : sx1;
                    double wx = x_end - x_start;
                    if (wx <= 0.0) wx = 1.0;

                    double w = wx * wy;
                    const uint8_t *px = srow + (size_t)sx * 4u;
                    double a = (double)px[3] / 255.0;
                    sum_b += (double)px[0] * a * w;
                    sum_g += (double)px[1] * a * w;
                    sum_r += (double)px[2] * a * w;
                    sum_a += (double)px[3] * w;
                    sum_w += w;
                }
            }

            uint8_t *out_px = dst_row + (size_t)dx * 4u;
            if (sum_w <= 0.0) {
                memset(out_px, 0, 4u);
                continue;
            }
            double avg_a = sum_a / sum_w;
            if (avg_a <= 0.5) {
                out_px[0] = 0;
                out_px[1] = 0;
                out_px[2] = 0;
                out_px[3] = 0;
            } else {
                double inv_a = 255.0 / (avg_a * sum_w);
                out_px[0] = clamp_u8(sum_b * inv_a);
                out_px[1] = clamp_u8(sum_g * inv_a);
                out_px[2] = clamp_u8(sum_r * inv_a);
                out_px[3] = clamp_u8(avg_a);
            }
        }
    }
    return dst;
}

uint8_t *dm_resample_bgra_bilinear(
    const uint8_t *src,
    int32_t sw,
    int32_t sh,
    int32_t dw,
    int32_t dh
) {
    if (!src || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) {
        return NULL;
    }
    size_t out_bytes = (size_t)dw * (size_t)dh * 4u;
    uint8_t *dst = (uint8_t *)malloc(out_bytes);
    if (!dst) {
        return NULL;
    }
    if (sw == dw && sh == dh) {
        memcpy(dst, src, out_bytes);
        return dst;
    }

    for (int32_t dy = 0; dy < dh; ++dy) {
        double fy = ((double)dy + 0.5) * ((double)sh / (double)dh) - 0.5;
        if (fy < 0.0) fy = 0.0;
        if (fy > (double)(sh - 1)) fy = (double)(sh - 1);
        int32_t y0 = (int32_t)floor(fy);
        int32_t y1 = y0 + 1;
        if (y1 >= sh) y1 = sh - 1;
        double wy1 = fy - (double)y0;
        double wy0 = 1.0 - wy1;

        const uint8_t *row0 = src + (size_t)y0 * (size_t)sw * 4u;
        const uint8_t *row1 = src + (size_t)y1 * (size_t)sw * 4u;
        uint8_t *dst_row = dst + (size_t)dy * (size_t)dw * 4u;

        for (int32_t dx = 0; dx < dw; ++dx) {
            double fx = ((double)dx + 0.5) * ((double)sw / (double)dw) - 0.5;
            if (fx < 0.0) fx = 0.0;
            if (fx > (double)(sw - 1)) fx = (double)(sw - 1);
            int32_t x0 = (int32_t)floor(fx);
            int32_t x1 = x0 + 1;
            if (x1 >= sw) x1 = sw - 1;
            double wx1 = fx - (double)x0;
            double wx0 = 1.0 - wx1;

            const uint8_t *p00 = row0 + (size_t)x0 * 4u;
            const uint8_t *p10 = row0 + (size_t)x1 * 4u;
            const uint8_t *p01 = row1 + (size_t)x0 * 4u;
            const uint8_t *p11 = row1 + (size_t)x1 * 4u;

            double w00 = wx0 * wy0;
            double w10 = wx1 * wy0;
            double w01 = wx0 * wy1;
            double w11 = wx1 * wy1;

            double a00 = (double)p00[3] / 255.0;
            double a10 = (double)p10[3] / 255.0;
            double a01 = (double)p01[3] / 255.0;
            double a11 = (double)p11[3] / 255.0;

            double out_a = (double)p00[3] * w00 + (double)p10[3] * w10 +
                           (double)p01[3] * w01 + (double)p11[3] * w11;
            double prem_b = (double)p00[0] * a00 * w00 + (double)p10[0] * a10 * w10 +
                            (double)p01[0] * a01 * w01 + (double)p11[0] * a11 * w11;
            double prem_g = (double)p00[1] * a00 * w00 + (double)p10[1] * a10 * w10 +
                            (double)p01[1] * a01 * w01 + (double)p11[1] * a11 * w11;
            double prem_r = (double)p00[2] * a00 * w00 + (double)p10[2] * a10 * w10 +
                            (double)p01[2] * a01 * w01 + (double)p11[2] * a11 * w11;

            uint8_t *out_px = dst_row + (size_t)dx * 4u;
            if (out_a <= 0.5) {
                memset(out_px, 0, 4u);
            } else {
                double inv = 255.0 / out_a;
                out_px[0] = clamp_u8(prem_b * inv);
                out_px[1] = clamp_u8(prem_g * inv);
                out_px[2] = clamp_u8(prem_r * inv);
                out_px[3] = clamp_u8(out_a);
            }
        }
    }
    return dst;
}

uint8_t *dm_resample_bgra_auto(
    const uint8_t *src,
    int32_t sw,
    int32_t sh,
    int32_t dw,
    int32_t dh
) {
    if (!src || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) {
        return NULL;
    }
    if (sw == dw && sh == dh) {
        size_t bytes = (size_t)dw * (size_t)dh * 4u;
        uint8_t *out = (uint8_t *)malloc(bytes);
        if (out) memcpy(out, src, bytes);
        return out;
    }
    if (dw < sw || dh < sh) {
        return dm_resample_bgra_area(src, sw, sh, dw, dh);
    }
    return dm_resample_bgra_bilinear(src, sw, sh, dw, dh);
}

uint8_t *dm_composite_bgra_over_rgb(
    const uint8_t *src_bgra,
    int32_t w,
    int32_t h,
    uint32_t rgb_backdrop
) {
    if (!src_bgra || w <= 0 || h <= 0) {
        return NULL;
    }
    size_t count = (size_t)w * (size_t)h;
    uint8_t *out = (uint8_t *)malloc(count * 4u);
    if (!out) {
        return NULL;
    }

    const uint32_t bg_r = (rgb_backdrop >> 16) & 0xFFu;
    const uint32_t bg_g = (rgb_backdrop >> 8) & 0xFFu;
    const uint32_t bg_b = rgb_backdrop & 0xFFu;

    for (size_t i = 0; i < count; ++i) {
        const uint8_t *s = src_bgra + i * 4u;
        uint8_t *d = out + i * 4u;
        uint32_t a = s[3];
        if (a == 255u) {
            d[0] = s[0];
            d[1] = s[1];
            d[2] = s[2];
            d[3] = 255u;
        } else if (a == 0u) {
            d[0] = (uint8_t)bg_b;
            d[1] = (uint8_t)bg_g;
            d[2] = (uint8_t)bg_r;
            d[3] = 255u;
        } else {
            uint32_t inv_a = 255u - a;
            d[0] = (uint8_t)((s[0] * a + bg_b * inv_a + 127u) / 255u);
            d[1] = (uint8_t)((s[1] * a + bg_g * inv_a + 127u) / 255u);
            d[2] = (uint8_t)((s[2] * a + bg_r * inv_a + 127u) / 255u);
            d[3] = 255u;
        }
    }
    return out;
}

uint8_t *dm_composite_bgra_over_checkerboard(
    const uint8_t *src_bgra,
    int32_t w,
    int32_t h,
    int32_t cell_px,
    uint32_t rgb_a,
    uint32_t rgb_b
) {
    if (!src_bgra || w <= 0 || h <= 0) {
        return NULL;
    }
    if (cell_px <= 0) cell_px = 8;
    size_t count = (size_t)w * (size_t)h;
    uint8_t *out = (uint8_t *)malloc(count * 4u);
    if (!out) {
        return NULL;
    }

    for (int32_t y = 0; y < h; ++y) {
        int32_t cy = y / cell_px;
        for (int32_t x = 0; x < w; ++x) {
            int32_t cx = x / cell_px;
            uint32_t bg = (((cx + cy) & 1) == 0) ? rgb_a : rgb_b;
            uint32_t bg_r = (bg >> 16) & 0xFFu;
            uint32_t bg_g = (bg >> 8) & 0xFFu;
            uint32_t bg_b = bg & 0xFFu;

            size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 4u;
            const uint8_t *s = src_bgra + idx;
            uint8_t *d = out + idx;
            uint32_t a = s[3];
            if (a == 255u) {
                d[0] = s[0];
                d[1] = s[1];
                d[2] = s[2];
                d[3] = 255u;
            } else if (a == 0u) {
                d[0] = (uint8_t)bg_b;
                d[1] = (uint8_t)bg_g;
                d[2] = (uint8_t)bg_r;
                d[3] = 255u;
            } else {
                uint32_t inv_a = 255u - a;
                d[0] = (uint8_t)((s[0] * a + bg_b * inv_a + 127u) / 255u);
                d[1] = (uint8_t)((s[1] * a + bg_g * inv_a + 127u) / 255u);
                d[2] = (uint8_t)((s[2] * a + bg_r * inv_a + 127u) / 255u);
                d[3] = 255u;
            }
        }
    }
    return out;
}
