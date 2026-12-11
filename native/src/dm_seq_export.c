#include "dm_seq_export.h"
#include "dm_decoder.h"
#include "dm_integrations.h"
#include "dm_paths.h"
#include "dm_resampler.h"
#include "dm_theme.h"

#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/channel_layout.h>
#include <libavutil/imgutils.h>
#include <libavutil/mathematics.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#endif

/* ============================================================================
 * Portable File & Time Helpers
 * ========================================================================== */

static uint64_t seq_monotonic_ms(void) {
#ifdef _WIN32
    return (uint64_t)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000L);
#endif
}

static bool seq_file_exists(const char *path, int64_t *out_size) {
    if (out_size) *out_size = 0;
    if (!path || !*path) return false;
#ifdef _WIN32
    wchar_t wpath[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, DM_MAX_PATH) <= 0) return false;
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExW(wpath, GetFileExInfoStandard, &fad)) return false;
    if ((fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) return false;
    if (out_size) {
        ULARGE_INTEGER sz = { .LowPart = fad.nFileSizeLow, .HighPart = fad.nFileSizeHigh };
        *out_size = (int64_t)sz.QuadPart;
    }
    return true;
#else
    struct stat st;
    if (stat(path, &st) != 0 || S_ISDIR(st.st_mode)) return false;
    if (out_size) *out_size = (int64_t)st.st_size;
    return true;
#endif
}

static bool seq_dir_exists(const char *path) {
    if (!path || !*path) return false;
#ifdef _WIN32
    wchar_t wpath[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, DM_MAX_PATH) <= 0) return false;
    DWORD attr = GetFileAttributesW(wpath);
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
#else
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
#endif
}

static bool seq_ensure_dir(const char *path) {
    if (!path || !*path) return false;
    if (seq_dir_exists(path)) return true;
#ifdef _WIN32
    wchar_t wpath[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, DM_MAX_PATH) <= 0) return false;
    return CreateDirectoryW(wpath, NULL) != FALSE || GetLastError() == ERROR_ALREADY_EXISTS;
#else
    return mkdir(path, 0755) == 0;
#endif
}

static void seq_delete_file(const char *path) {
    if (!path || !*path) return;
#ifdef _WIN32
    wchar_t wpath[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, DM_MAX_PATH) > 0) {
        DeleteFileW(wpath);
    }
#else
    unlink(path);
#endif
}

static bool seq_atomic_move(const char *tmp_path, const char *final_path) {
#ifdef _WIN32
    wchar_t wtmp[DM_MAX_PATH], wdst[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, tmp_path, -1, wtmp, DM_MAX_PATH) <= 0 ||
        MultiByteToWideChar(CP_UTF8, 0, final_path, -1, wdst, DM_MAX_PATH) <= 0) {
        return false;
    }
    return MoveFileExW(wtmp, wdst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
#else
    return rename(tmp_path, final_path) == 0;
#endif
}

static uint64_t seq_fnv1a_str(const char *s, uint64_t seed) {
    uint64_t h = seed;
    if (!s) return h;
    while (*s) {
        h ^= (unsigned char)*s++;
        h *= 1099511628211ULL;
    }
    return h;
}

/* ============================================================================
 * Natural Sort, Escaping & Pattern Parsing
 * ========================================================================== */

int dm_seq_natural_cmp(const char *a, const char *b) {
    if (!a && !b) return 0;
    if (!a) return -1;
    if (!b) return 1;

    while (*a && *b) {
        if (isdigit((unsigned char)*a) && isdigit((unsigned char)*b)) {
            const char *za = a;
            const char *zb = b;
            while (*a == '0') ++a;
            while (*b == '0') ++b;
            const char *da = a;
            const char *db = b;
            while (isdigit((unsigned char)*da)) ++da;
            while (isdigit((unsigned char)*db)) ++db;
            size_t lena = (size_t)(da - a);
            size_t lenb = (size_t)(db - b);
            if (lena != lenb) {
                return (lena < lenb) ? -1 : 1;
            }
            for (size_t i = 0; i < lena; ++i) {
                if (a[i] != b[i]) {
                    return ((unsigned char)a[i] < (unsigned char)b[i]) ? -1 : 1;
                }
            }
            size_t tlena = (size_t)(da - za);
            size_t tlenb = (size_t)(db - zb);
            if (tlena != tlenb) {
                return (tlena < tlenb) ? -1 : 1;
            }
            a = da;
            b = db;
        } else {
            int ca = tolower((unsigned char)*a);
            int cb = tolower((unsigned char)*b);
            if (ca != cb) return (ca < cb) ? -1 : 1;
            ++a;
            ++b;
        }
    }
    if (*a == *b) return 0;
    return (*a == '\0') ? -1 : 1;
}

bool dm_seq_escape_concat_path(const char *path, char *out_buf, size_t out_cap) {
    if (!path || !*path || !out_buf || out_cap < 4) {
        if (out_buf && out_cap > 0) out_buf[0] = '\0';
        return false;
    }
    size_t pos = 0;
    out_buf[pos++] = '\'';
    for (const char *p = path; *p; ++p) {
        if (*p == '\n' || *p == '\r') {
            out_buf[0] = '\0';
            return false;
        }
        if (*p == '\'') {
            if (pos + 4 >= out_cap) {
                out_buf[0] = '\0';
                return false;
            }
            out_buf[pos++] = '\'';
            out_buf[pos++] = '\\';
            out_buf[pos++] = '\'';
            out_buf[pos++] = '\'';
        } else if (*p == '\\') {
            /* FFmpeg concat syntax requires literal backslashes to be escaped. */
            if (pos + 3 >= out_cap) {
                out_buf[0] = '\0';
                return false;
            }
            out_buf[pos++] = '\\';
            out_buf[pos++] = '\\';
        } else {
            if (pos + 2 >= out_cap) {
                out_buf[0] = '\0';
                return false;
            }
            out_buf[pos++] = *p;
        }
    }
    if (pos + 1 >= out_cap) {
        out_buf[0] = '\0';
        return false;
    }
    out_buf[pos++] = '\'';
    out_buf[pos] = '\0';
    return true;
}

static bool seq_parse_numbered_name(
    const char *file_name,
    char *out_prefix,
    size_t prefix_cap,
    char *out_ext,
    size_t ext_cap,
    int32_t *out_num,
    int32_t *out_width
) {
    if (!file_name || !*file_name || !out_prefix || !out_ext || !out_num || !out_width) return false;
    const char *dot = strrchr(file_name, '.');
    if (!dot || dot == file_name || dot[1] == '\0') return false;
    dm_copy_str(out_ext, ext_cap, dot);

    const char *p = dot;
    while (p > file_name && isdigit((unsigned char)p[-1])) --p;
    int width = (int)(dot - p);
    if (width <= 0 || width > 9) return false;

    char num_buf[16];
    memcpy(num_buf, p, (size_t)width);
    num_buf[width] = '\0';
    char *end = NULL;
    long val = strtol(num_buf, &end, 10);
    if (!end || *end != '\0' || val < 0 || val > 100000000L) return false;

    size_t plen = (size_t)(p - file_name);
    if (plen >= prefix_cap) plen = prefix_cap - 1;
    if (plen > 0) memcpy(out_prefix, file_name, plen);
    out_prefix[plen] = '\0';
    *out_num = (int32_t)val;
    *out_width = (int32_t)width;
    return true;
}

static int seq_item_cmp_num(const void *pa, const void *pb) {
    const DmSeqFrameItem *a = (const DmSeqFrameItem *)pa;
    const DmSeqFrameItem *b = (const DmSeqFrameItem *)pb;
    if (a->frame_num != b->frame_num) return (a->frame_num < b->frame_num) ? -1 : 1;
    return dm_seq_natural_cmp(a->file_name, b->file_name);
}

static int seq_item_cmp_nat(const void *pa, const void *pb) {
    const DmSeqFrameItem *a = (const DmSeqFrameItem *)pa;
    const DmSeqFrameItem *b = (const DmSeqFrameItem *)pb;
    return dm_seq_natural_cmp(a->file_name, b->file_name);
}

static void seq_analyze_gaps(DmSeqPlan *plan) {
    if (!plan) return;
    plan->gap_count = 0;
    plan->has_duplicate_numbers = false;
    if (!plan->is_numbered_sequence || plan->item_count < 2) return;

    int32_t *nums = (int32_t *)malloc(plan->item_count * sizeof(int32_t));
    if (!nums) return;
    for (size_t i = 0; i < plan->item_count; ++i) {
        nums[i] = plan->items[i].frame_num;
    }
    for (size_t i = 0; i + 1 < plan->item_count; ++i) {
        for (size_t j = i + 1; j < plan->item_count; ++j) {
            if (nums[j] < nums[i]) {
                int32_t t = nums[i];
                nums[i] = nums[j];
                nums[j] = t;
            }
        }
    }
    plan->first_frame = nums[0];
    plan->last_frame = nums[plan->item_count - 1];
    for (size_t i = 0; i + 1 < plan->item_count; ++i) {
        if (nums[i + 1] == nums[i]) {
            plan->has_duplicate_numbers = true;
        } else if (nums[i + 1] > nums[i] + 1) {
            if (plan->gap_count < DM_SEQ_MAX_GAPS) {
                plan->gaps[plan->gap_count].start_frame = nums[i] + 1;
                plan->gaps[plan->gap_count].end_frame = nums[i + 1] - 1;
                ++plan->gap_count;
            }
        }
    }
    free(nums);
}

bool dm_seq_build_plan_from_selection(
    const DmMediaEntry *entries,
    size_t entry_count,
    const size_t *sel_indices,
    size_t sel_count,
    bool preserve_explicit_order,
    DmSeqPlan *out_plan
) {
    if (!out_plan) return false;
    memset(out_plan, 0, sizeof(*out_plan));
    if (!entries || entry_count == 0 || !sel_indices || sel_count == 0) return false;

    /* Single selection -> look for confident numbered image sequence in parent dir */
    if (sel_count == 1) {
        size_t sidx = sel_indices[0];
        if (sidx >= entry_count) return false;
        const DmMediaEntry *sel = &entries[sidx];
        if (!dm_is_still_image_kind(sel->kind)) return false;

        char stem[DM_MAX_NAME] = "", ext[32] = "";
        int32_t fnum = 0, dwidth = 0;
        if (!seq_parse_numbered_name(sel->file_name, stem, sizeof(stem), ext, sizeof(ext), &fnum, &dwidth)) {
            return false;
        }
        char sel_parent[DM_MAX_PATH] = "";
        dm_path_parent(sel->file_path, sel_parent, sizeof(sel_parent));

        size_t cap = 64, n = 0;
        DmSeqFrameItem *items = (DmSeqFrameItem *)calloc(cap, sizeof(DmSeqFrameItem));
        if (!items) return false;

        for (size_t i = 0; i < entry_count; ++i) {
            const DmMediaEntry *cand = &entries[i];
            if (!dm_is_still_image_kind(cand->kind)) continue;
            if (dm_is_xcache_dir_name(cand->file_name)) continue;

            char cparent[DM_MAX_PATH] = "";
            dm_path_parent(cand->file_path, cparent, sizeof(cparent));
            if (dm_strcasecmp_ascii(sel_parent, cparent) != 0) continue;

            char cstem[DM_MAX_NAME] = "", cext[32] = "";
            int32_t cnum = 0, cwidth = 0;
            if (!seq_parse_numbered_name(cand->file_name, cstem, sizeof(cstem), cext, sizeof(cext), &cnum, &cwidth)) {
                continue;
            }
            if (cwidth != dwidth ||
                dm_strcasecmp_ascii(stem, cstem) != 0 ||
                dm_strcasecmp_ascii(ext, cext) != 0) {
                continue;
            }
            if (n == cap) {
                cap *= 2;
                DmSeqFrameItem *grown = (DmSeqFrameItem *)realloc(items, cap * sizeof(DmSeqFrameItem));
                if (!grown) {
                    free(items);
                    return false;
                }
                items = grown;
            }
            memset(&items[n], 0, sizeof(items[n]));
            dm_copy_str(items[n].file_path, sizeof(items[n].file_path), cand->file_path);
            dm_copy_str(items[n].file_name, sizeof(items[n].file_name), cand->file_name);
            items[n].frame_num = cnum;
            ++n;
        }

        if (n < 2) {
            free(items);
            return false;
        }
        qsort(items, n, sizeof(items[0]), seq_item_cmp_num);

        out_plan->is_valid = true;
        out_plan->is_numbered_sequence = true;
        out_plan->preserve_explicit_order = false;
        dm_copy_str(out_plan->source_dir, sizeof(out_plan->source_dir), sel_parent);
        dm_copy_str(out_plan->prefix, sizeof(out_plan->prefix), stem);
        dm_copy_str(out_plan->extension, sizeof(out_plan->extension), ext);
        out_plan->digit_width = dwidth;
        out_plan->items = items;
        out_plan->item_count = n;
        out_plan->filter_start_frame = 0;
        out_plan->filter_end_frame = (int32_t)(n - 1);
        seq_analyze_gaps(out_plan);
    } else {
        /* Explicit multi-image selection */
        size_t cap = sel_count, n = 0;
        DmSeqFrameItem *items = (DmSeqFrameItem *)calloc(cap, sizeof(DmSeqFrameItem));
        if (!items) return false;

        for (size_t k = 0; k < sel_count; ++k) {
            size_t idx = sel_indices[k];
            if (idx >= entry_count) continue;
            const DmMediaEntry *ent = &entries[idx];
            if (!dm_is_still_image_kind(ent->kind)) continue;
            memset(&items[n], 0, sizeof(items[n]));
            dm_copy_str(items[n].file_path, sizeof(items[n].file_path), ent->file_path);
            dm_copy_str(items[n].file_name, sizeof(items[n].file_name), ent->file_name);
            char tmp_stem[DM_MAX_NAME], tmp_ext[32];
            int32_t fn = (int32_t)n, dw = 0;
            if (seq_parse_numbered_name(ent->file_name, tmp_stem, sizeof(tmp_stem), tmp_ext, sizeof(tmp_ext), &fn, &dw)) {
                items[n].frame_num = fn;
            } else {
                items[n].frame_num = (int32_t)n;
            }
            ++n;
        }
        if (n < 2) {
            free(items);
            return false;
        }
        if (!preserve_explicit_order) {
            qsort(items, n, sizeof(items[0]), seq_item_cmp_nat);
        }

        char parent0[DM_MAX_PATH] = "";
        dm_path_parent(items[0].file_path, parent0, sizeof(parent0));

        /* Check if all selected stills share a numbered sequence pattern */
        char p0[DM_MAX_NAME] = "", e0[32] = "";
        int32_t fn0 = 0, dw0 = 0;
        bool uniform_seq = seq_parse_numbered_name(items[0].file_name, p0, sizeof(p0), e0, sizeof(e0), &fn0, &dw0);
        if (uniform_seq) {
            for (size_t i = 1; i < n; ++i) {
                char pi[DM_MAX_NAME] = "", ei[32] = "", par_i[DM_MAX_PATH] = "";
                int32_t fni = 0, dwi = 0;
                dm_path_parent(items[i].file_path, par_i, sizeof(par_i));
                if (!seq_parse_numbered_name(items[i].file_name, pi, sizeof(pi), ei, sizeof(ei), &fni, &dwi) ||
                    dwi != dw0 ||
                    dm_strcasecmp_ascii(p0, pi) != 0 ||
                    dm_strcasecmp_ascii(e0, ei) != 0 ||
                    dm_strcasecmp_ascii(parent0, par_i) != 0) {
                    uniform_seq = false;
                    break;
                }
            }
        }

        out_plan->is_valid = true;
        out_plan->is_numbered_sequence = uniform_seq;
        out_plan->preserve_explicit_order = preserve_explicit_order;
        dm_copy_str(out_plan->source_dir, sizeof(out_plan->source_dir), parent0);
        if (uniform_seq) {
            dm_copy_str(out_plan->prefix, sizeof(out_plan->prefix), p0);
            dm_copy_str(out_plan->extension, sizeof(out_plan->extension), e0);
            out_plan->digit_width = dw0;
        } else {
            dm_copy_str(out_plan->prefix, sizeof(out_plan->prefix), "selection");
            dm_copy_str(out_plan->extension, sizeof(out_plan->extension), ".img");
            out_plan->digit_width = 0;
        }
        out_plan->items = items;
        out_plan->item_count = n;
        out_plan->filter_start_frame = 0;
        out_plan->filter_end_frame = (int32_t)(n - 1);
        out_plan->first_frame = 0;
        out_plan->last_frame = (int32_t)(n - 1);
        if (uniform_seq) {
            seq_analyze_gaps(out_plan);
        }
    }

    uint64_t fp = 14695981039346656037ULL;
    for (size_t i = 0; i < out_plan->item_count; ++i) {
        fp = seq_fnv1a_str(out_plan->items[i].file_path, fp);
    }
    snprintf(out_plan->fingerprint_hex, sizeof(out_plan->fingerprint_hex), "%016llx", (unsigned long long)fp);
    return true;
}

static bool seq_probe_single_frame(const char *path, int32_t *out_w, int32_t *out_h, bool *out_alpha) {
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (out_alpha) *out_alpha = false;
    if (!path || !*path) return false;

    AVFormatContext *fmt = NULL;
    if (avformat_open_input(&fmt, path, NULL, NULL) >= 0) {
        bool ok = false;
        if (avformat_find_stream_info(fmt, NULL) >= 0) {
            for (unsigned i = 0; i < fmt->nb_streams; ++i) {
                AVStream *st = fmt->streams[i];
                if (st && st->codecpar && st->codecpar->codec_type == AVMEDIA_TYPE_VIDEO &&
                    st->codecpar->width > 0 && st->codecpar->height > 0) {
                    if (out_w) *out_w = st->codecpar->width;
                    if (out_h) *out_h = st->codecpar->height;
                    enum AVPixelFormat pf = (enum AVPixelFormat)st->codecpar->format;
                    if (out_alpha) {
                        *out_alpha = (pf == AV_PIX_FMT_RGBA || pf == AV_PIX_FMT_BGRA ||
                                      pf == AV_PIX_FMT_ARGB || pf == AV_PIX_FMT_ABGR ||
                                      pf == AV_PIX_FMT_RGBA64LE || pf == AV_PIX_FMT_PAL8);
                    }
                    ok = true;
                    break;
                }
            }
        }
        avformat_close_input(&fmt);
        if (ok) return true;
    }

    DmDecodedMedia m;
    if (dm_decode_still_preview(path, 256, &m)) {
        if (m.frame_count > 0) {
            if (out_w) *out_w = (m.source_width > 0) ? m.source_width : m.frames[0].width;
            if (out_h) *out_h = (m.source_height > 0) ? m.source_height : m.frames[0].height;
        }
        dm_decoded_media_free(&m);
        return (*out_w > 0 && *out_h > 0);
    }
    return false;
}

bool dm_seq_inspect_frames(DmSeqPlan *plan) {
    if (!plan || !plan->is_valid || !plan->items || plan->item_count == 0) return false;
    plan->min_w = 0;
    plan->min_h = 0;
    plan->max_w = 0;
    plan->max_h = 0;
    plan->has_mixed_sizes = false;
    plan->any_alpha = false;

    size_t probed_ok = 0;
    for (size_t i = 0; i < plan->item_count; ++i) {
        DmSeqFrameItem *it = &plan->items[i];
        int32_t w = 0, h = 0;
        bool alpha = false;
        if (seq_probe_single_frame(it->file_path, &w, &h, &alpha)) {
            it->width = w;
            it->height = h;
            it->has_alpha = alpha;
            it->probed = true;
            if (probed_ok == 0) {
                plan->min_w = plan->max_w = w;
                plan->min_h = plan->max_h = h;
            } else {
                if (w != plan->min_w || h != plan->min_h) plan->has_mixed_sizes = true;
                if (w < plan->min_w) plan->min_w = w;
                if (h < plan->min_h) plan->min_h = h;
                if (w > plan->max_w) plan->max_w = w;
                if (h > plan->max_h) plan->max_h = h;
                if (plan->min_w != plan->max_w || plan->min_h != plan->max_h) {
                    plan->has_mixed_sizes = true;
                }
            }
            if (alpha) plan->any_alpha = true;
            ++probed_ok;
        }
    }
    return probed_ok > 0;
}

void dm_seq_plan_free(DmSeqPlan *plan) {
    if (!plan) return;
    free(plan->items);
    memset(plan, 0, sizeof(*plan));
}

/* ============================================================================
 * Runtime FFmpeg Capabilities & Encoder Selection
 * ========================================================================== */

static bool codec_supports_pixfmt(const AVCodec *c, enum AVPixelFormat target) {
    if (!c) return false;
#if LIBAVCODEC_VERSION_MAJOR >= 61
    const void *cfgs = NULL;
    int num = 0;
    if (avcodec_get_supported_config(NULL, c, AV_CODEC_CONFIG_PIX_FORMAT, 0, &cfgs, &num) >= 0 && cfgs && num > 0) {
        const enum AVPixelFormat *fmts = (const enum AVPixelFormat *)cfgs;
        for (int i = 0; i < num; ++i) {
            if (fmts[i] == target) return true;
        }
        return false;
    }
    return (target == AV_PIX_FMT_YUV420P);
#else
    if (!c->pix_fmts) return (target == AV_PIX_FMT_YUV420P);
    for (const enum AVPixelFormat *p = c->pix_fmts; *p != AV_PIX_FMT_NONE; ++p) {
        if (*p == target) return true;
    }
    return false;
#endif
}

static bool probe_first_encoder(const char *const *names, size_t count, char *out_name, size_t out_cap) {
    for (size_t i = 0; i < count; ++i) {
        const AVCodec *c = avcodec_find_encoder_by_name(names[i]);
        if (c && c->type == AVMEDIA_TYPE_VIDEO) {
            dm_copy_str(out_name, out_cap, names[i]);
            return true;
        }
    }
    out_name[0] = '\0';
    return false;
}

static bool probe_first_audio_encoder(const char *const *names, size_t count, char *out_name, size_t out_cap) {
    for (size_t i = 0; i < count; ++i) {
        const AVCodec *c = avcodec_find_encoder_by_name(names[i]);
        if (c && c->type == AVMEDIA_TYPE_AUDIO) {
            dm_copy_str(out_name, out_cap, names[i]);
            return true;
        }
    }
    out_name[0] = '\0';
    return false;
}

static void add_enumerated_video_encoder(DmSeqExportCapabilities *caps, const AVCodec *c) {
    if (!caps || !c || caps->video_encoder_count >= DM_SEQ_MAX_ENCODERS) return;
    for (size_t i = 0; i < caps->video_encoder_count; ++i) {
        if (dm_strcasecmp_ascii(caps->video_encoders[i].encoder_name, c->name) == 0) return;
    }
    DmSeqCodecChoice *ch = &caps->video_encoders[caps->video_encoder_count++];
    memset(ch, 0, sizeof(*ch));
    dm_copy_str(ch->encoder_name, sizeof(ch->encoder_name), c->name ? c->name : "unknown");
    dm_copy_str(ch->long_name, sizeof(ch->long_name), c->long_name ? c->long_name : ch->encoder_name);

    bool is_vp = (strstr(ch->encoder_name, "vpx") != NULL);
    bool is_ffv1 = (strcmp(ch->encoder_name, "ffv1") == 0);
    bool is_prores = (strstr(ch->encoder_name, "prores") != NULL);
    bool is_x264 = (strcmp(ch->encoder_name, "libx264") == 0);
    bool is_x265 = (strcmp(ch->encoder_name, "libx265") == 0);

    if (is_vp) {
        dm_copy_str(ch->default_muxer, sizeof(ch->default_muxer), av_guess_format("webm", NULL, NULL) ? "webm" : "matroska");
    } else if (is_ffv1) {
        dm_copy_str(ch->default_muxer, sizeof(ch->default_muxer), "matroska");
    } else if (is_prores) {
        dm_copy_str(ch->default_muxer, sizeof(ch->default_muxer), av_guess_format("mov", NULL, NULL) ? "mov" : "matroska");
    } else {
        dm_copy_str(ch->default_muxer, sizeof(ch->default_muxer), av_guess_format("mp4", NULL, NULL) ? "mp4" : "matroska");
    }

    if (codec_supports_pixfmt(c, AV_PIX_FMT_YUVA420P)) {
        ch->supports_alpha = true;
    }
    if (codec_supports_pixfmt(c, AV_PIX_FMT_YUV420P)) {
        dm_copy_str(ch->pix_fmt_name, sizeof(ch->pix_fmt_name), "yuv420p");
        ch->requires_even_dims = true;
    } else if (codec_supports_pixfmt(c, AV_PIX_FMT_BGRA)) {
        dm_copy_str(ch->pix_fmt_name, sizeof(ch->pix_fmt_name), "bgra");
        ch->supports_alpha = true;
    } else if (codec_supports_pixfmt(c, AV_PIX_FMT_YUV422P10LE)) {
        dm_copy_str(ch->pix_fmt_name, sizeof(ch->pix_fmt_name), "yuv422p10le");
        ch->requires_even_dims = true;
    } else {
        dm_copy_str(ch->pix_fmt_name, sizeof(ch->pix_fmt_name), "yuv420p");
        ch->requires_even_dims = true;
    }

    if (is_x264 || is_x265) {
        ch->supports_crf = true;
        ch->supports_lossless = true;
        ch->min_q = 0; ch->max_q = 51; ch->default_q = is_x265 ? 24 : 20;
    } else if (is_vp) {
        ch->supports_crf = true;
        ch->supports_lossless = true;
        ch->min_q = 0; ch->max_q = 63; ch->default_q = 31;
    } else if (is_ffv1) {
        ch->supports_crf = false;
        ch->supports_lossless = true;
        ch->min_q = 0; ch->max_q = 0; ch->default_q = 0;
    } else {
        ch->supports_crf = false;
        ch->supports_lossless = false;
        ch->min_q = 1; ch->max_q = 31; ch->default_q = 4;
    }
}

void dm_seq_probe_capabilities(DmSeqExportCapabilities *out_caps) {
    if (!out_caps) return;
    memset(out_caps, 0, sizeof(*out_caps));

    const bool has_mp4 = (av_guess_format("mp4", NULL, NULL) != NULL);
    const bool has_webm = (av_guess_format("webm", NULL, NULL) != NULL);
    const bool has_mkv = (av_guess_format("matroska", NULL, NULL) != NULL);
    const bool has_mov = (av_guess_format("mov", NULL, NULL) != NULL);

    /* Preset 0: Balanced MP4 (H.264) */
    {
        const char *h264_cands[] = { "libx264", "libopenh264", "h264_mf", "h264_nvenc" };
        DmSeqPresetStatus *ps = &out_caps->presets[DM_SEQ_PRESET_BALANCED_MP4];
        dm_copy_str(ps->muxer_name, sizeof(ps->muxer_name), "mp4");
        dm_copy_str(ps->extension, sizeof(ps->extension), ".mp4");
        if (has_mp4 && probe_first_encoder(h264_cands, 4, ps->encoder_name, sizeof(ps->encoder_name))) {
            ps->available = true;
            snprintf(ps->reason, sizeof(ps->reason), "Available (%s + mp4)", ps->encoder_name);
        } else {
            dm_copy_str(ps->reason, sizeof(ps->reason), has_mp4 ? "H.264 encoder not compiled in FFmpeg" : "MP4 muxer unavailable");
        }
    }

    /* Preset 1: High Quality MP4 (HEVC or H.264) */
    {
        const char *hq_cands[] = { "libx265", "hevc_mf", "libx264", "h264_mf" };
        DmSeqPresetStatus *ps = &out_caps->presets[DM_SEQ_PRESET_HQ_MP4];
        dm_copy_str(ps->muxer_name, sizeof(ps->muxer_name), "mp4");
        dm_copy_str(ps->extension, sizeof(ps->extension), ".mp4");
        if (has_mp4 && probe_first_encoder(hq_cands, 4, ps->encoder_name, sizeof(ps->encoder_name))) {
            ps->available = true;
            snprintf(ps->reason, sizeof(ps->reason), "Available (%s + mp4)", ps->encoder_name);
        } else {
            dm_copy_str(ps->reason, sizeof(ps->reason), "HEVC/H.264 encoder unavailable");
        }
    }

    /* Preset 2: Compact WebM (VP9/VP8) */
    {
        const char *vp_cands[] = { "libvpx-vp9", "libvpx" };
        DmSeqPresetStatus *ps = &out_caps->presets[DM_SEQ_PRESET_COMPACT_WEBM];
        dm_copy_str(ps->muxer_name, sizeof(ps->muxer_name), "webm");
        dm_copy_str(ps->extension, sizeof(ps->extension), ".webm");
        if (has_webm && probe_first_encoder(vp_cands, 2, ps->encoder_name, sizeof(ps->encoder_name))) {
            ps->available = true;
            snprintf(ps->reason, sizeof(ps->reason), "Available (%s + webm)", ps->encoder_name);
        } else {
            dm_copy_str(ps->reason, sizeof(ps->reason), has_webm ? "VP8/VP9 encoder not compiled in FFmpeg" : "WebM muxer unavailable");
        }
    }

    /* Preset 3: Editing / Intermediate (FFV1/ProRes/UtVideo) */
    {
        const char *ed_cands[] = { "prores_ks", "ffv1", "utvideo" };
        DmSeqPresetStatus *ps = &out_caps->presets[DM_SEQ_PRESET_INTERMEDIATE];
        if (probe_first_encoder(ed_cands, 3, ps->encoder_name, sizeof(ps->encoder_name)) && (has_mkv || has_mov)) {
            bool is_prores = (strstr(ps->encoder_name, "prores") != NULL && has_mov);
            dm_copy_str(ps->muxer_name, sizeof(ps->muxer_name), is_prores ? "mov" : "matroska");
            dm_copy_str(ps->extension, sizeof(ps->extension), is_prores ? ".mov" : ".mkv");
            ps->available = true;
            snprintf(ps->reason, sizeof(ps->reason), "Available (%s + %s; large intra/lossless file)", ps->encoder_name, ps->muxer_name);
        } else {
            dm_copy_str(ps->muxer_name, sizeof(ps->muxer_name), "matroska");
            dm_copy_str(ps->extension, sizeof(ps->extension), ".mkv");
            dm_copy_str(ps->reason, sizeof(ps->reason), "ProRes/FFV1/UtVideo encoder unavailable");
        }
    }

    for (int i = 0; i < 4; ++i) {
        if (out_caps->presets[i].available) out_caps->any_preset_available = true;
    }

    /* Preferred manual encoders first, then remaining installed video encoders */
    static const char *const pref_video[] = {
        "libx264", "libx265", "libvpx-vp9", "libvpx", "libsvtav1", "libaom-av1",
        "ffv1", "prores_ks", "utvideo", "mpeg4", "mjpeg", "h264_mf", "hevc_mf"
    };
    for (size_t i = 0; i < sizeof(pref_video) / sizeof(pref_video[0]); ++i) {
        const AVCodec *c = avcodec_find_encoder_by_name(pref_video[i]);
        if (c && c->type == AVMEDIA_TYPE_VIDEO) {
            add_enumerated_video_encoder(out_caps, c);
        }
    }
    void *iter = NULL;
    const AVCodec *c = NULL;
    while ((c = av_codec_iterate(&iter)) != NULL && out_caps->video_encoder_count < DM_SEQ_MAX_ENCODERS) {
        if (av_codec_is_encoder(c) && c->type == AVMEDIA_TYPE_VIDEO && c->name) {
            /* Exclude raw image single-frame codecs from video list unless needed */
            if (strcmp(c->name, "png") == 0 || strcmp(c->name, "mjpeg") == 0 ||
                strcmp(c->name, "bmp") == 0 || strcmp(c->name, "tiff") == 0) {
                continue;
            }
            if (codec_supports_pixfmt(c, AV_PIX_FMT_YUV420P) ||
                codec_supports_pixfmt(c, AV_PIX_FMT_BGRA) ||
                codec_supports_pixfmt(c, AV_PIX_FMT_YUV422P10LE)) {
                add_enumerated_video_encoder(out_caps, c);
            }
        }
    }
    /* Fallback: if nothing else was found, include mjpeg/rawvideo if present */
    if (out_caps->video_encoder_count == 0) {
        const AVCodec *mj = avcodec_find_encoder_by_name("mjpeg");
        if (mj) add_enumerated_video_encoder(out_caps, mj);
    }
    out_caps->has_any_video_encoder = (out_caps->video_encoder_count > 0);

    static const char *const pref_audio[] = { "aac", "libopus", "libvorbis", "pcm_s16le", "mp2" };
    for (size_t i = 0; i < sizeof(pref_audio) / sizeof(pref_audio[0]); ++i) {
        const AVCodec *ac = avcodec_find_encoder_by_name(pref_audio[i]);
        if (ac && ac->type == AVMEDIA_TYPE_AUDIO && out_caps->audio_encoder_count < DM_SEQ_MAX_ENCODERS) {
            DmSeqCodecChoice *ach = &out_caps->audio_encoders[out_caps->audio_encoder_count++];
            memset(ach, 0, sizeof(*ach));
            dm_copy_str(ach->encoder_name, sizeof(ach->encoder_name), ac->name);
            dm_copy_str(ach->long_name, sizeof(ach->long_name), ac->long_name ? ac->long_name : ac->name);
        }
    }
}

void dm_seq_default_config(
    const DmSeqPlan *plan,
    const DmSeqExportCapabilities *caps,
    DmSeqExportConfig *out_cfg
) {
    if (!out_cfg) return;
    memset(out_cfg, 0, sizeof(*out_cfg));

    out_cfg->fps_num = 24;
    out_cfg->fps_den = 1;
    out_cfg->gap_policy = DM_SEQ_GAP_STOP;
    out_cfg->natural_sort = !(plan && plan->preserve_explicit_order);
    out_cfg->start_index = 0;
    out_cfg->end_index = (plan && plan->item_count > 0) ? (int32_t)(plan->item_count - 1) : 0;

    out_cfg->size_mode = DM_SEQ_SIZE_AUTO;
    out_cfg->ignore_mixed_sizes = false;
    out_cfg->aspect_lock = true;
    out_cfg->enforce_even_dims = true;
    out_cfg->manual_width = (plan && plan->max_w > 0) ? ((plan->max_w + 1) & ~1) : 1920;
    out_cfg->manual_height = (plan && plan->max_h > 0) ? ((plan->max_h + 1) & ~1) : 1080;
    out_cfg->fit_mode = DM_SEQ_FIT_CONTAIN;
    out_cfg->backdrop_rgb = 0x000000u;

    out_cfg->alpha_policy = DM_SEQ_ALPHA_FLATTEN;
    out_cfg->quality_mode = DM_SEQ_QMODE_CRF;
    out_cfg->quality_value = 20;
    out_cfg->bitrate_kbps = 8000;
    out_cfg->gop_size = 48;
    dm_copy_str(out_cfg->encoder_preset, sizeof(out_cfg->encoder_preset), "medium");

    out_cfg->include_audio = false;
    out_cfg->audio_sample_rate = 48000;
    out_cfg->audio_bitrate_kbps = 192;
    if (caps && caps->audio_encoder_count > 0) {
        dm_copy_str(out_cfg->audio_encoder, sizeof(out_cfg->audio_encoder), caps->audio_encoders[0].encoder_name);
    }

    DmSeqPresetId chosen = DM_SEQ_PRESET_MANUAL;
    if (caps) {
        for (int i = 0; i < 4; ++i) {
            if (caps->presets[i].available) {
                chosen = (DmSeqPresetId)i;
                break;
            }
        }
    }
    out_cfg->preset = chosen;

    const char *ext = ".mp4";
    if (chosen != DM_SEQ_PRESET_MANUAL && caps) {
        dm_copy_str(out_cfg->container_muxer, sizeof(out_cfg->container_muxer), caps->presets[chosen].muxer_name);
        dm_copy_str(out_cfg->video_encoder, sizeof(out_cfg->video_encoder), caps->presets[chosen].encoder_name);
        dm_copy_str(out_cfg->pix_fmt, sizeof(out_cfg->pix_fmt), "yuv420p");
        ext = caps->presets[chosen].extension;
        if (chosen == DM_SEQ_PRESET_HQ_MP4) out_cfg->quality_value = 18;
        else if (chosen == DM_SEQ_PRESET_COMPACT_WEBM) out_cfg->quality_value = 30;
        else if (chosen == DM_SEQ_PRESET_INTERMEDIATE) {
            out_cfg->quality_mode = DM_SEQ_QMODE_LOSSLESS;
            out_cfg->quality_value = 0;
        }
    } else if (caps && caps->video_encoder_count > 0) {
        const DmSeqCodecChoice *vc = &caps->video_encoders[0];
        dm_copy_str(out_cfg->container_muxer, sizeof(out_cfg->container_muxer), vc->default_muxer);
        dm_copy_str(out_cfg->video_encoder, sizeof(out_cfg->video_encoder), vc->encoder_name);
        dm_copy_str(out_cfg->pix_fmt, sizeof(out_cfg->pix_fmt), vc->pix_fmt_name);
        out_cfg->quality_mode = vc->supports_crf ? DM_SEQ_QMODE_CRF : DM_SEQ_QMODE_BITRATE;
        out_cfg->quality_value = vc->default_q;
        if (strcmp(vc->default_muxer, "matroska") == 0) ext = ".mkv";
        else if (strcmp(vc->default_muxer, "webm") == 0) ext = ".webm";
        else if (strcmp(vc->default_muxer, "mov") == 0) ext = ".mov";
    } else {
        dm_copy_str(out_cfg->container_muxer, sizeof(out_cfg->container_muxer), "matroska");
        dm_copy_str(out_cfg->pix_fmt, sizeof(out_cfg->pix_fmt), "yuv420p");
        ext = ".mkv";
    }

    if (plan && plan->source_dir[0]) {
        const char *stem = (plan->prefix[0]) ? plan->prefix : "sequence";
        char clean_stem[DM_MAX_NAME];
        dm_copy_str(clean_stem, sizeof(clean_stem), stem);
        size_t sl = strlen(clean_stem);
        while (sl > 0 && (clean_stem[sl - 1] == '_' || clean_stem[sl - 1] == '-' || clean_stem[sl - 1] == '.')) {
            clean_stem[--sl] = '\0';
        }
        if (!clean_stem[0]) dm_copy_str(clean_stem, sizeof(clean_stem), "sequence");
        char out_name[DM_MAX_NAME];
        snprintf(out_name, sizeof(out_name), "%s_render%s", clean_stem, ext);
        dm_path_join(plan->source_dir, out_name, out_cfg->output_path, sizeof(out_cfg->output_path));
    }
}

/* ============================================================================
 * Output Geometry, Fit, Validation & Summary
 * ========================================================================== */

bool dm_seq_compute_output_canvas(
    const DmSeqPlan *plan,
    const DmSeqExportConfig *cfg,
    bool require_even,
    int32_t *out_w,
    int32_t *out_h
) {
    if (!cfg || !out_w || !out_h) return false;
    int32_t w = 0, h = 0;
    if (cfg->size_mode == DM_SEQ_SIZE_AUTO) {
        if (!plan || plan->max_w <= 0 || plan->max_h <= 0) return false;
        w = plan->max_w;
        h = plan->max_h;
    } else {
        w = cfg->manual_width;
        h = cfg->manual_height;
    }
    if (w <= 0 || h <= 0 || w > DM_SEQ_MAX_WIDTH || h > DM_SEQ_MAX_HEIGHT) return false;
    if ((int64_t)w * (int64_t)h > DM_SEQ_MAX_PIXELS) return false;
    if (require_even || cfg->enforce_even_dims) {
        w = (w + 1) & ~1;
        h = (h + 1) & ~1;
        if (w > DM_SEQ_MAX_WIDTH) w = DM_SEQ_MAX_WIDTH;
        if (h > DM_SEQ_MAX_HEIGHT) h = DM_SEQ_MAX_HEIGHT;
    }
    if (w < 16) w = 16;
    if (h < 16) h = 16;
    *out_w = w;
    *out_h = h;
    return true;
}

void dm_seq_compute_fit_rect(
    int32_t src_w,
    int32_t src_h,
    int32_t dst_w,
    int32_t dst_h,
    DmSeqFitMode fit,
    int32_t *out_dx,
    int32_t *out_dy,
    int32_t *out_dw,
    int32_t *out_dh,
    int32_t *out_sx,
    int32_t *out_sy,
    int32_t *out_sw,
    int32_t *out_sh
) {
    if (src_w <= 0 || src_h <= 0 || dst_w <= 0 || dst_h <= 0) return;
    int32_t sx = 0, sy = 0, sw = src_w, sh = src_h;
    int32_t dx = 0, dy = 0, dw = dst_w, dh = dst_h;

    if (fit == DM_SEQ_FIT_STRETCH) {
        /* Exact stretch: full source to full dest */
    } else if (fit == DM_SEQ_FIT_COVER) {
        double src_ar = (double)src_w / (double)src_h;
        double dst_ar = (double)dst_w / (double)dst_h;
        if (src_ar > dst_ar) {
            sw = (int32_t)((double)src_h * dst_ar + 0.5);
            if (sw < 1) sw = 1;
            if (sw > src_w) sw = src_w;
            sx = (src_w - sw) / 2;
        } else if (src_ar < dst_ar) {
            sh = (int32_t)((double)src_w / dst_ar + 0.5);
            if (sh < 1) sh = 1;
            if (sh > src_h) sh = src_h;
            sy = (src_h - sh) / 2;
        }
    } else {
        /* DM_SEQ_FIT_CONTAIN */
        double scale_w = (double)dst_w / (double)src_w;
        double scale_h = (double)dst_h / (double)src_h;
        double s = (scale_w < scale_h) ? scale_w : scale_h;
        dw = (int32_t)((double)src_w * s + 0.5);
        dh = (int32_t)((double)src_h * s + 0.5);
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
        if (dw > dst_w) dw = dst_w;
        if (dh > dst_h) dh = dst_h;
        dx = (dst_w - dw) / 2;
        dy = (dst_h - dh) / 2;
    }

    if (out_dx) *out_dx = dx;
    if (out_dy) *out_dy = dy;
    if (out_dw) *out_dw = dw;
    if (out_dh) *out_dh = dh;
    if (out_sx) *out_sx = sx;
    if (out_sy) *out_sy = sy;
    if (out_sw) *out_sw = sw;
    if (out_sh) *out_sh = sh;
}

bool dm_seq_validate_config(
    const DmSeqPlan *plan,
    const DmSeqExportCapabilities *caps,
    const DmSeqExportConfig *cfg,
    char *out_err,
    size_t err_cap
) {
    if (out_err && err_cap > 0) out_err[0] = '\0';
    if (!plan || !plan->is_valid || plan->item_count < 2) {
        if (out_err) dm_copy_str(out_err, err_cap, "Sequence must contain at least 2 still images.");
        return false;
    }
    if (!cfg) {
        if (out_err) dm_copy_str(out_err, err_cap, "Missing export configuration.");
        return false;
    }
    if (!cfg->output_path[0]) {
        if (out_err) dm_copy_str(out_err, err_cap, "Output path is required.");
        return false;
    }
    if (cfg->fps_num <= 0 || cfg->fps_den <= 0 || ((double)cfg->fps_num / (double)cfg->fps_den) > 240.0) {
        if (out_err) dm_copy_str(out_err, err_cap, "Frame rate must be positive and <= 240 FPS.");
        return false;
    }
    if (cfg->start_index < 0 || cfg->end_index < cfg->start_index ||
        (size_t)cfg->end_index >= plan->item_count ||
        (cfg->end_index - cfg->start_index + 1) < 2) {
        if (out_err) dm_copy_str(out_err, err_cap, "Selected frame range must cover at least 2 valid frames.");
        return false;
    }
    if (plan->gap_count > 0 && cfg->gap_policy == DM_SEQ_GAP_STOP) {
        if (out_err) {
            snprintf(out_err, err_cap,
                     "Sequence has %zu missing frame range(s) (first gap: %d-%d). Choose 'Skip missing frames' or fix source frames.",
                     plan->gap_count,
                     (int)plan->gaps[0].start_frame,
                     (int)plan->gaps[0].end_frame);
        }
        return false;
    }
    if (plan->has_mixed_sizes && !cfg->ignore_mixed_sizes) {
        if (out_err) {
            snprintf(out_err, err_cap,
                     "Input frames have mixed sizes (%dx%d to %dx%d). Enable 'Ignore source-size differences' to normalize all frames.",
                     (int)plan->min_w, (int)plan->min_h, (int)plan->max_w, (int)plan->max_h);
        }
        return false;
    }
    int32_t ow = 0, oh = 0;
    if (!dm_seq_compute_output_canvas(plan, cfg, cfg->enforce_even_dims, &ow, &oh)) {
        if (out_err) dm_copy_str(out_err, err_cap, "Output dimensions must be positive and within 7680x4320.");
        return false;
    }
    if (!cfg->video_encoder[0] || !avcodec_find_encoder_by_name(cfg->video_encoder)) {
        if (out_err) {
            snprintf(out_err, err_cap, "Selected video encoder '%s' is not available in this FFmpeg build.",
                     cfg->video_encoder[0] ? cfg->video_encoder : "(none)");
        }
        return false;
    }
    if (!cfg->container_muxer[0] || !av_guess_format(cfg->container_muxer, NULL, NULL)) {
        if (out_err) dm_copy_str(out_err, err_cap, "Selected container muxer is unavailable in this FFmpeg build.");
        return false;
    }
    if (caps && cfg->preset != DM_SEQ_PRESET_MANUAL && !caps->presets[cfg->preset].available) {
        if (out_err) dm_copy_str(out_err, err_cap, caps->presets[cfg->preset].reason);
        return false;
    }
    /* Ensure output doesn't collide with any source frame */
    for (size_t i = 0; i < plan->item_count; ++i) {
        if (dm_strcasecmp_ascii(plan->items[i].file_path, cfg->output_path) == 0) {
            if (out_err) dm_copy_str(out_err, err_cap, "Output file path cannot match an input sequence image.");
            return false;
        }
    }
    if (cfg->include_audio && !seq_file_exists(cfg->audio_path, NULL)) {
        if (out_err) dm_copy_str(out_err, err_cap, "Audio track is enabled, but the selected audio file does not exist.");
        return false;
    }
    return true;
}

void dm_seq_format_human_summary(
    const DmSeqPlan *plan,
    const DmSeqExportConfig *cfg,
    char *out_buf,
    size_t out_cap
) {
    if (!out_buf || out_cap == 0) return;
    if (!cfg) { out_buf[0] = '\0'; return; }

    int32_t w = 0, h = 0;
    if (!dm_seq_compute_output_canvas(plan, cfg, cfg->enforce_even_dims, &w, &h)) {
        w = cfg->manual_width;
        h = cfg->manual_height;
    }
    const char *mux = (strcmp(cfg->container_muxer, "mp4") == 0) ? "MP4" :
                      (strcmp(cfg->container_muxer, "webm") == 0) ? "WebM" :
                      (strcmp(cfg->container_muxer, "mov") == 0) ? "MOV" : "MKV";
    const char *qual = (cfg->preset == DM_SEQ_PRESET_BALANCED_MP4) ? "balanced quality" :
                       (cfg->preset == DM_SEQ_PRESET_HQ_MP4) ? "high quality" :
                       (cfg->preset == DM_SEQ_PRESET_COMPACT_WEBM) ? "compact web" :
                       (cfg->preset == DM_SEQ_PRESET_INTERMEDIATE) ? "editing intermediate" :
                       (cfg->quality_mode == DM_SEQ_QMODE_LOSSLESS ? "lossless" : "manual quality");
    double fps = (cfg->fps_den > 0) ? ((double)cfg->fps_num / (double)cfg->fps_den) : 24.0;
    snprintf(out_buf, out_cap, "%s \xC2\xB7 %dx%d \xC2\xB7 %.3g FPS \xC2\xB7 %s \xC2\xB7 %s",
             mux, (int)w, (int)h, fps,
             cfg->video_encoder[0] ? cfg->video_encoder : "none",
             qual);
}

void dm_seq_cleanup_abandoned_jobs(const char *jobs_dir) {
    if (!jobs_dir || !*jobs_dir || !seq_dir_exists(jobs_dir)) return;
#ifdef _WIN32
    char pat[DM_MAX_PATH];
    if (!dm_path_join(jobs_dir, "seq_*", pat, sizeof(pat))) return;
    wchar_t wpat[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, pat, -1, wpat, DM_MAX_PATH) <= 0) return;
    WIN32_FIND_DATAW fd;
    HANDLE hf = FindFirstFileW(wpat, &fd);
    if (hf != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) continue;
            wchar_t full[DM_MAX_PATH];
            wchar_t wdir[DM_MAX_PATH];
            if (MultiByteToWideChar(CP_UTF8, 0, jobs_dir, -1, wdir, DM_MAX_PATH) > 0) {
                _snwprintf(full, DM_MAX_PATH, L"%ls\\%ls", wdir, fd.cFileName);
                full[DM_MAX_PATH - 1] = L'\0';
                DeleteFileW(full);
            }
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
#else
    DIR *d = opendir(jobs_dir);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (strncmp(de->d_name, "seq_", 4) == 0) {
            char full[DM_MAX_PATH];
            if (dm_path_join(jobs_dir, de->d_name, full, sizeof(full))) {
                unlink(full);
            }
        }
    }
    closedir(d);
#endif
}

/* ============================================================================
 * Output Verification & Library-Mode Encoding
 * ========================================================================== */

bool dm_seq_verify_output(
    const char *video_path,
    int32_t expected_w,
    int32_t expected_h,
    int32_t *out_w,
    int32_t *out_h,
    double *out_duration_s
) {
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (out_duration_s) *out_duration_s = 0.0;
    int64_t fsz = 0;
    if (!seq_file_exists(video_path, &fsz) || fsz <= 0) return false;

    AVFormatContext *fmt = NULL;
    if (avformat_open_input(&fmt, video_path, NULL, NULL) < 0) return false;
    if (avformat_find_stream_info(fmt, NULL) < 0) {
        avformat_close_input(&fmt);
        return false;
    }
    int vidx = -1;
    for (unsigned i = 0; i < fmt->nb_streams; ++i) {
        if (fmt->streams[i] && fmt->streams[i]->codecpar &&
            fmt->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            vidx = (int)i;
            break;
        }
    }
    if (vidx < 0) {
        avformat_close_input(&fmt);
        return false;
    }
    AVCodecParameters *par = fmt->streams[vidx]->codecpar;
    if (par->width <= 0 || par->height <= 0 ||
        (expected_w > 0 && par->width != expected_w) ||
        (expected_h > 0 && par->height != expected_h)) {
        avformat_close_input(&fmt);
        return false;
    }
    if (out_w) *out_w = par->width;
    if (out_h) *out_h = par->height;
    if (out_duration_s && fmt->duration > 0) {
        *out_duration_s = (double)fmt->duration / (double)AV_TIME_BASE;
    }

    const AVCodec *dec = avcodec_find_decoder(par->codec_id);
    if (!dec) {
        avformat_close_input(&fmt);
        return false;
    }
    AVCodecContext *dctx = avcodec_alloc_context3(dec);
    if (!dctx || avcodec_parameters_to_context(dctx, par) < 0 || avcodec_open2(dctx, dec, NULL) < 0) {
        if (dctx) avcodec_free_context(&dctx);
        avformat_close_input(&fmt);
        return false;
    }

    AVPacket *pkt = av_packet_alloc();
    AVFrame *frm = av_frame_alloc();
    bool decoded_one = false;
    if (pkt && frm) {
        while (!decoded_one && av_read_frame(fmt, pkt) >= 0) {
            if (pkt->stream_index == vidx) {
                if (avcodec_send_packet(dctx, pkt) >= 0) {
                    if (avcodec_receive_frame(dctx, frm) >= 0 && frm->width > 0 && frm->height > 0) {
                        decoded_one = true;
                        av_frame_unref(frm);
                    }
                }
            }
            av_packet_unref(pkt);
        }
        if (!decoded_one) {
            avcodec_send_packet(dctx, NULL);
            if (avcodec_receive_frame(dctx, frm) >= 0 && frm->width > 0 && frm->height > 0) {
                decoded_one = true;
                av_frame_unref(frm);
            }
        }
    }
    av_frame_free(&frm);
    av_packet_free(&pkt);
    avcodec_free_context(&dctx);
    avformat_close_input(&fmt);
    return decoded_one;
}

static enum AVPixelFormat choose_target_pixfmt(const AVCodec *enc, const DmSeqExportConfig *cfg, bool *out_keep_alpha) {
    if (out_keep_alpha) *out_keep_alpha = false;
    if (cfg->alpha_policy == DM_SEQ_ALPHA_KEEP) {
        if (codec_supports_pixfmt(enc, AV_PIX_FMT_YUVA420P)) {
            if (out_keep_alpha) *out_keep_alpha = true;
            return AV_PIX_FMT_YUVA420P;
        }
        if (codec_supports_pixfmt(enc, AV_PIX_FMT_BGRA)) {
            if (out_keep_alpha) *out_keep_alpha = true;
            return AV_PIX_FMT_BGRA;
        }
    }
    if (strcmp(cfg->pix_fmt, "yuv422p10le") == 0 && codec_supports_pixfmt(enc, AV_PIX_FMT_YUV422P10LE)) {
        return AV_PIX_FMT_YUV422P10LE;
    }
    if (codec_supports_pixfmt(enc, AV_PIX_FMT_YUV420P)) return AV_PIX_FMT_YUV420P;
    if (codec_supports_pixfmt(enc, AV_PIX_FMT_YUV422P)) return AV_PIX_FMT_YUV422P;
    if (codec_supports_pixfmt(enc, AV_PIX_FMT_BGRA)) return AV_PIX_FMT_BGRA;
    return AV_PIX_FMT_YUV420P;
}

static void render_frame_to_canvas_bgra(
    const uint8_t *src_bgra,
    int32_t src_w,
    int32_t src_h,
    uint8_t *canvas_bgra,
    int32_t dst_w,
    int32_t dst_h,
    DmSeqFitMode fit,
    uint32_t backdrop_rgb,
    bool preserve_alpha
) {
    uint8_t br = (uint8_t)((backdrop_rgb >> 16) & 0xFFu);
    uint8_t bg = (uint8_t)((backdrop_rgb >> 8) & 0xFFu);
    uint8_t bb = (uint8_t)(backdrop_rgb & 0xFFu);
    uint8_t ba = preserve_alpha ? 0u : 255u;

    size_t total_px = (size_t)dst_w * (size_t)dst_h;
    for (size_t i = 0; i < total_px; ++i) {
        canvas_bgra[i * 4 + 0] = bb;
        canvas_bgra[i * 4 + 1] = bg;
        canvas_bgra[i * 4 + 2] = br;
        canvas_bgra[i * 4 + 3] = ba;
    }

    int32_t dx = 0, dy = 0, dw = dst_w, dh = dst_h;
    int32_t sx = 0, sy = 0, sw = src_w, sh = src_h;
    dm_seq_compute_fit_rect(src_w, src_h, dst_w, dst_h, fit, &dx, &dy, &dw, &dh, &sx, &sy, &sw, &sh);

    uint8_t *cropped = (uint8_t *)malloc((size_t)sw * (size_t)sh * 4u);
    if (!cropped) {
        return;
    }
    for (int32_t y = 0; y < sh; ++y) {
        memcpy(cropped + (size_t)y * (size_t)sw * 4u,
               src_bgra + ((size_t)(sy + y) * (size_t)src_w + (size_t)sx) * 4u,
               (size_t)sw * 4u);
    }

    uint8_t *scaled = dm_resample_bgra_auto(cropped, sw, sh, dw, dh);
    if (!scaled) {
        free(cropped);
        return;
    }
    for (int32_t y = 0; y < dh; ++y) {
        const uint8_t *srow = scaled + (size_t)y * (size_t)dw * 4u;
        uint8_t *drow = canvas_bgra + ((size_t)(dy + y) * (size_t)dst_w + (size_t)dx) * 4u;
        if (preserve_alpha) {
            memcpy(drow, srow, (size_t)dw * 4u);
        } else {
            for (int32_t x = 0; x < dw; ++x) {
                uint32_t a = srow[x * 4 + 3];
                if (a == 255u) {
                    drow[x * 4 + 0] = srow[x * 4 + 0];
                    drow[x * 4 + 1] = srow[x * 4 + 1];
                    drow[x * 4 + 2] = srow[x * 4 + 2];
                    drow[x * 4 + 3] = 255u;
                } else if (a > 0u) {
                    uint32_t inv = 255u - a;
                    drow[x * 4 + 0] = (uint8_t)((srow[x * 4 + 0] * a + bb * inv) / 255u);
                    drow[x * 4 + 1] = (uint8_t)((srow[x * 4 + 1] * a + bg * inv) / 255u);
                    drow[x * 4 + 2] = (uint8_t)((srow[x * 4 + 2] * a + br * inv) / 255u);
                    drow[x * 4 + 3] = 255u;
                }
            }
        }
    }
    free(cropped);
    free(scaled);
}

static void emit_progress(
    DmSeqProgressFn cb,
    void *user_data,
    DmSeqStage stage,
    size_t cur,
    size_t total,
    uint64_t t0,
    bool measurable,
    const char *msg
) {
    if (!cb) return;
    DmSeqExportProgress p;
    memset(&p, 0, sizeof(p));
    p.stage = stage;
    p.current_frame = cur;
    p.total_frames = total;
    p.measurable = measurable;
    p.elapsed_ms = (int64_t)(seq_monotonic_ms() - t0);
    if (measurable && total > 0) {
        p.percent = (double)cur * 100.0 / (double)total;
        if (cur > 0 && cur < total) {
            p.eta_ms = (int64_t)(((double)p.elapsed_ms / (double)cur) * (double)(total - cur));
        }
    }
    dm_copy_str(p.status_line, sizeof(p.status_line), msg ? msg : "");
    cb(&p, user_data);
}

bool dm_seq_export_execute(
    const DmSeqPlan *plan,
    const DmSeqExportConfig *cfg,
    const char *jobs_dir,
    DmSeqProgressFn on_progress,
    bool (*should_cancel_cb)(void *user_data),
    void *user_data,
    char *out_diag,
    size_t diag_cap,
    char *out_error,
    size_t err_cap
) {
    if (out_diag && diag_cap > 0) out_diag[0] = '\0';
    if (out_error && err_cap > 0) out_error[0] = '\0';

    DmSeqExportCapabilities caps;
    dm_seq_probe_capabilities(&caps);
    if (!dm_seq_validate_config(plan, &caps, cfg, out_error, err_cap)) {
        return false;
    }

    uint64_t t0 = seq_monotonic_ms();
    size_t range_count = (size_t)(cfg->end_index - cfg->start_index + 1);
    emit_progress(on_progress, user_data, DM_SEQ_STAGE_PREPARING, 0, range_count, t0, true, "Initializing FFmpeg encoder...");

    const AVCodec *venc = avcodec_find_encoder_by_name(cfg->video_encoder);
    if (!venc) {
        if (out_error) dm_copy_str(out_error, err_cap, "Video encoder not found.");
        return false;
    }

    bool keep_alpha = false;
    enum AVPixelFormat target_pix = choose_target_pixfmt(venc, cfg, &keep_alpha);
    int32_t out_w = 0, out_h = 0;
    if (!dm_seq_compute_output_canvas(plan, cfg, cfg->enforce_even_dims, &out_w, &out_h)) {
        if (out_error) dm_copy_str(out_error, err_cap, "Invalid output dimensions.");
        return false;
    }

    /* Prepare unique atomic temp path under .Xcache/jobs (never among source frames) */
    char tmp_dir[DM_MAX_PATH] = "";
    if (jobs_dir && *jobs_dir) {
        dm_copy_str(tmp_dir, sizeof(tmp_dir), jobs_dir);
    } else {
        dm_path_parent(cfg->output_path, tmp_dir, sizeof(tmp_dir));
    }
    seq_ensure_dir(tmp_dir);

    const char *ext = ".mkv";
    if (strcmp(cfg->container_muxer, "mp4") == 0) ext = ".mp4";
    else if (strcmp(cfg->container_muxer, "webm") == 0) ext = ".webm";
    else if (strcmp(cfg->container_muxer, "mov") == 0) ext = ".mov";

    char tmp_name[128];
    snprintf(tmp_name, sizeof(tmp_name), "seq_%llu.tmp%s", (unsigned long long)seq_monotonic_ms(), ext);
    char tmp_path[DM_MAX_PATH];
    if (!dm_path_join(tmp_dir, tmp_name, tmp_path, sizeof(tmp_path))) {
        if (out_error) dm_copy_str(out_error, err_cap, "Cannot construct temporary job file path.");
        return false;
    }
    seq_delete_file(tmp_path);

    AVFormatContext *out_fmt = NULL;
    if (avformat_alloc_output_context2(&out_fmt, NULL, cfg->container_muxer, tmp_path) < 0 || !out_fmt) {
        if (out_error) dm_copy_str(out_error, err_cap, "Failed to allocate FFmpeg muxer context.");
        return false;
    }

    AVStream *v_st = avformat_new_stream(out_fmt, venc);
    AVCodecContext *v_ctx = avcodec_alloc_context3(venc);
    if (!v_st || !v_ctx) {
        avcodec_free_context(&v_ctx);
        avformat_free_context(out_fmt);
        if (out_error) dm_copy_str(out_error, err_cap, "Failed to allocate video stream.");
        return false;
    }

    v_ctx->codec_id = venc->id;
    v_ctx->codec_type = AVMEDIA_TYPE_VIDEO;
    v_ctx->width = out_w;
    v_ctx->height = out_h;
    v_ctx->pix_fmt = target_pix;
    v_ctx->time_base = (AVRational){ cfg->fps_den, cfg->fps_num };
    v_ctx->framerate = (AVRational){ cfg->fps_num, cfg->fps_den };
    v_ctx->gop_size = (cfg->gop_size > 0) ? cfg->gop_size : cfg->fps_num * 2;
    if (out_fmt->oformat->flags & AVFMT_GLOBALHEADER) {
        v_ctx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    if (cfg->quality_mode == DM_SEQ_QMODE_CRF) {
        char qstr[16];
        snprintf(qstr, sizeof(qstr), "%d", (int)cfg->quality_value);
        av_opt_set(v_ctx->priv_data, "crf", qstr, 0);
        if (strcmp(cfg->video_encoder, "libvpx-vp9") == 0 || strcmp(cfg->video_encoder, "libvpx") == 0) {
            v_ctx->bit_rate = 0;
        }
    } else if (cfg->quality_mode == DM_SEQ_QMODE_LOSSLESS) {
        if (strcmp(cfg->video_encoder, "libx264") == 0 || strcmp(cfg->video_encoder, "libx265") == 0) {
            av_opt_set(v_ctx->priv_data, "crf", "0", 0);
        } else if (strcmp(cfg->video_encoder, "libvpx-vp9") == 0) {
            av_opt_set(v_ctx->priv_data, "lossless", "1", 0);
        }
    } else {
        v_ctx->bit_rate = (int64_t)(cfg->bitrate_kbps > 100 ? cfg->bitrate_kbps : 4000) * 1000LL;
    }
    if (cfg->encoder_preset[0]) {
        av_opt_set(v_ctx->priv_data, "preset", cfg->encoder_preset, 0);
    }

    if (avcodec_open2(v_ctx, venc, NULL) < 0 || avcodec_parameters_from_context(v_st->codecpar, v_ctx) < 0) {
        avcodec_free_context(&v_ctx);
        avformat_free_context(out_fmt);
        if (out_error) dm_copy_str(out_error, err_cap, "Failed to open FFmpeg video encoder.");
        return false;
    }
    v_st->time_base = v_ctx->time_base;

    /* Optional audio stream setup */
    AVFormatContext *a_in_fmt = NULL;
    AVCodecContext *a_dec = NULL;
    AVCodecContext *a_enc = NULL;
    AVStream *a_out_st = NULL;
    SwrContext *swr = NULL;
    int a_in_idx = -1;
    if (cfg->include_audio && cfg->audio_path[0] && cfg->audio_encoder[0]) {
        const AVCodec *ac_enc = avcodec_find_encoder_by_name(cfg->audio_encoder);
        if (ac_enc && avformat_open_input(&a_in_fmt, cfg->audio_path, NULL, NULL) >= 0) {
            if (avformat_find_stream_info(a_in_fmt, NULL) >= 0) {
                for (unsigned i = 0; i < a_in_fmt->nb_streams; ++i) {
                    if (a_in_fmt->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
                        a_in_idx = (int)i;
                        break;
                    }
                }
            }
            if (a_in_idx >= 0) {
                const AVCodec *ac_dec = avcodec_find_decoder(a_in_fmt->streams[a_in_idx]->codecpar->codec_id);
                a_dec = ac_dec ? avcodec_alloc_context3(ac_dec) : NULL;
                if (a_dec &&
                    avcodec_parameters_to_context(a_dec, a_in_fmt->streams[a_in_idx]->codecpar) >= 0 &&
                    avcodec_open2(a_dec, ac_dec, NULL) >= 0) {
                    a_out_st = avformat_new_stream(out_fmt, ac_enc);
                    a_enc = avcodec_alloc_context3(ac_enc);
                    if (a_out_st && a_enc) {
                        a_enc->sample_rate = (cfg->audio_sample_rate > 0) ? cfg->audio_sample_rate : 48000;
                        a_enc->bit_rate = (int64_t)(cfg->audio_bitrate_kbps > 32 ? cfg->audio_bitrate_kbps : 192) * 1000LL;
                        a_enc->sample_fmt = AV_SAMPLE_FMT_FLTP;
                        if (strcmp(cfg->audio_encoder, "pcm_s16le") == 0) a_enc->sample_fmt = AV_SAMPLE_FMT_S16;
                        a_enc->time_base = (AVRational){ 1, a_enc->sample_rate };
#if LIBAVCODEC_VERSION_MAJOR >= 60
                        av_channel_layout_default(&a_enc->ch_layout, 2);
#else
                        a_enc->channels = 2;
                        a_enc->channel_layout = AV_CH_LAYOUT_STEREO;
#endif
                        if (out_fmt->oformat->flags & AVFMT_GLOBALHEADER) {
                            a_enc->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
                        }
                        if (avcodec_open2(a_enc, ac_enc, NULL) >= 0 &&
                            avcodec_parameters_from_context(a_out_st->codecpar, a_enc) >= 0) {
                            a_out_st->time_base = a_enc->time_base;
#if LIBAVCODEC_VERSION_MAJOR >= 60
                            swr_alloc_set_opts2(&swr, &a_enc->ch_layout, a_enc->sample_fmt, a_enc->sample_rate,
                                                &a_dec->ch_layout, a_dec->sample_fmt, a_dec->sample_rate, 0, NULL);
#else
                            swr = swr_alloc_set_opts(NULL,
                                                     (int64_t)a_enc->channel_layout, a_enc->sample_fmt, a_enc->sample_rate,
                                                     (int64_t)(a_dec->channel_layout ? a_dec->channel_layout : AV_CH_LAYOUT_STEREO),
                                                     a_dec->sample_fmt, a_dec->sample_rate, 0, NULL);
#endif
                            if (swr && swr_init(swr) < 0) {
                                swr_free(&swr);
                            }
                        } else {
                            avcodec_free_context(&a_enc);
                            a_out_st = NULL;
                        }
                    }
                }
            }
        }
    }

    if (!(out_fmt->oformat->flags & AVFMT_NOFILE)) {
        if (avio_open(&out_fmt->pb, tmp_path, AVIO_FLAG_WRITE) < 0) {
            if (swr) swr_free(&swr);
            if (a_enc) avcodec_free_context(&a_enc);
            if (a_dec) avcodec_free_context(&a_dec);
            if (a_in_fmt) avformat_close_input(&a_in_fmt);
            avcodec_free_context(&v_ctx);
            avformat_free_context(out_fmt);
            if (out_error) dm_copy_str(out_error, err_cap, "Cannot open temporary output file for writing.");
            return false;
        }
    }

    AVDictionary *mux_opts = NULL;
    if (strcmp(cfg->container_muxer, "mp4") == 0) {
        av_dict_set(&mux_opts, "movflags", "+faststart", 0);
    }
    if (avformat_write_header(out_fmt, &mux_opts) < 0) {
        av_dict_free(&mux_opts);
        if (out_fmt->pb) avio_closep(&out_fmt->pb);
        if (swr) swr_free(&swr);
        if (a_enc) avcodec_free_context(&a_enc);
        if (a_dec) avcodec_free_context(&a_dec);
        if (a_in_fmt) avformat_close_input(&a_in_fmt);
        avcodec_free_context(&v_ctx);
        avformat_free_context(out_fmt);
        seq_delete_file(tmp_path);
        if (out_error) dm_copy_str(out_error, err_cap, "Failed to write container header.");
        return false;
    }
    av_dict_free(&mux_opts);

    struct SwsContext *sws = sws_getContext(
        out_w, out_h, AV_PIX_FMT_BGRA,
        out_w, out_h, target_pix,
        SWS_BILINEAR, NULL, NULL, NULL);
    AVFrame *enc_frm = av_frame_alloc();
    AVPacket *pkt = av_packet_alloc();
    uint8_t *canvas = (uint8_t *)malloc((size_t)out_w * (size_t)out_h * 4u);
    if (!sws || !enc_frm || !pkt || !canvas) {
        free(canvas);
        if (sws) sws_freeContext(sws);
        av_frame_free(&enc_frm);
        av_packet_free(&pkt);
        if (out_fmt->pb) avio_closep(&out_fmt->pb);
        if (swr) swr_free(&swr);
        if (a_enc) avcodec_free_context(&a_enc);
        if (a_dec) avcodec_free_context(&a_dec);
        if (a_in_fmt) avformat_close_input(&a_in_fmt);
        avcodec_free_context(&v_ctx);
        avformat_free_context(out_fmt);
        seq_delete_file(tmp_path);
        if (out_error) dm_copy_str(out_error, err_cap, "Out of memory initializing encoder frames.");
        return false;
    }

    enc_frm->format = target_pix;
    enc_frm->width = out_w;
    enc_frm->height = out_h;
    if (av_frame_get_buffer(enc_frm, 32) < 0) {
        free(canvas);
        sws_freeContext(sws);
        av_frame_free(&enc_frm);
        av_packet_free(&pkt);
        if (out_fmt->pb) avio_closep(&out_fmt->pb);
        if (swr) swr_free(&swr);
        if (a_enc) avcodec_free_context(&a_enc);
        if (a_dec) avcodec_free_context(&a_dec);
        if (a_in_fmt) avformat_close_input(&a_in_fmt);
        avcodec_free_context(&v_ctx);
        avformat_free_context(out_fmt);
        seq_delete_file(tmp_path);
        if (out_error) dm_copy_str(out_error, err_cap, "Failed to allocate AVFrame pixel buffer.");
        return false;
    }

    bool ok = true;
    bool cancelled = false;
    size_t done_frames = 0;

    for (int32_t idx = cfg->start_index; idx <= cfg->end_index; ++idx) {
        if (should_cancel_cb && should_cancel_cb(user_data)) {
            cancelled = true;
            ok = false;
            break;
        }
        const DmSeqFrameItem *it = &plan->items[idx];
        char msg[256];
        snprintf(msg, sizeof(msg), "Encoding frame %zu / %zu: %s", done_frames + 1, range_count, it->file_name);
        emit_progress(on_progress, user_data, DM_SEQ_STAGE_ENCODING, done_frames, range_count, t0, true, msg);

        DmDecodedMedia dec;
        memset(&dec, 0, sizeof(dec));
        if (!dm_decode_still_preview(it->file_path, DM_SEQ_MAX_WIDTH, &dec) || dec.frame_count == 0) {
            dm_decoded_media_free(&dec);
            ok = false;
            if (out_error) snprintf(out_error, err_cap, "Failed to decode source image: %s", it->file_name);
            break;
        }
        const DmFrame *sf = &dec.frames[0];
        render_frame_to_canvas_bgra(
            sf->bgra, sf->width, sf->height,
            canvas, out_w, out_h,
            cfg->fit_mode, cfg->backdrop_rgb, keep_alpha);
        dm_decoded_media_free(&dec);

        av_frame_make_writable(enc_frm);
        const uint8_t *src_slices[1] = { canvas };
        int src_strides[1] = { out_w * 4 };
        sws_scale(sws, src_slices, src_strides, 0, out_h, enc_frm->data, enc_frm->linesize);
        enc_frm->pts = (int64_t)done_frames;

        if (avcodec_send_frame(v_ctx, enc_frm) < 0) {
            ok = false;
            if (out_error) dm_copy_str(out_error, err_cap, "FFmpeg rejected video frame during encoding.");
            break;
        }
        while (avcodec_receive_packet(v_ctx, pkt) >= 0) {
            av_packet_rescale_ts(pkt, v_ctx->time_base, v_st->time_base);
            pkt->stream_index = v_st->index;
            if (av_interleaved_write_frame(out_fmt, pkt) < 0) {
                ok = false;
                if (out_error) dm_copy_str(out_error, err_cap, "Failed writing encoded video packet.");
                av_packet_unref(pkt);
                break;
            }
            av_packet_unref(pkt);
        }
        if (!ok) break;
        ++done_frames;
    }

    /* Flush video encoder */
    if (ok) {
        emit_progress(on_progress, user_data, DM_SEQ_STAGE_FINALIZING, range_count, range_count, t0, true, "Flushing video stream...");
        avcodec_send_frame(v_ctx, NULL);
        while (avcodec_receive_packet(v_ctx, pkt) >= 0) {
            av_packet_rescale_ts(pkt, v_ctx->time_base, v_st->time_base);
            pkt->stream_index = v_st->index;
            if (av_interleaved_write_frame(out_fmt, pkt) < 0) {
                ok = false;
                av_packet_unref(pkt);
                break;
            }
            av_packet_unref(pkt);
        }
    }

    /* Encode optional audio truncated to sequence duration */
    if (ok && a_in_fmt && a_dec && a_enc && a_out_st && swr) {
        int64_t max_samples = (int64_t)(((double)done_frames * (double)cfg->fps_den / (double)cfg->fps_num) * (double)a_enc->sample_rate);
        int64_t written_samples = 0;
        AVPacket *apkt = av_packet_alloc();
        AVFrame *afrm = av_frame_alloc();
        AVFrame *rs_frm = av_frame_alloc();
        if (apkt && afrm && rs_frm) {
            int fsize = (a_enc->frame_size > 0) ? a_enc->frame_size : 1024;
            uint8_t *rs_buf[8] = { NULL };
            int rs_linesize = 0;
            int out_ch = 2;
            int max_out_cap = fsize * 4;
            if (av_samples_alloc(rs_buf, &rs_linesize, out_ch, max_out_cap, a_enc->sample_fmt, 0) >= 0) {
                int64_t next_pts = 0;
                for (int pass = 0; pass < 2 && ok && written_samples < max_samples; ++pass) {
                    for (;;) {
                        if (should_cancel_cb && should_cancel_cb(user_data)) {
                            cancelled = true;
                            ok = false;
                            break;
                        }
                        int rr = (pass == 0) ? av_read_frame(a_in_fmt, apkt) : AVERROR_EOF;
                        if (pass == 0 && rr < 0) break;
                        if (pass == 0 && apkt->stream_index != a_in_idx) {
                            av_packet_unref(apkt);
                            continue;
                        }
                        avcodec_send_packet(a_dec, pass == 0 ? apkt : NULL);
                        if (pass == 0) av_packet_unref(apkt);
                        while (avcodec_receive_frame(a_dec, afrm) >= 0 && written_samples < max_samples) {
                            int conv = swr_convert(swr, rs_buf, max_out_cap,
                                                   (const uint8_t **)afrm->data, afrm->nb_samples);
                            if (conv > 0) {
                                if (written_samples + conv > max_samples) {
                                    conv = (int)(max_samples - written_samples);
                                }
                                int off = 0;
                                while (off < conv && ok) {
                                    int take = (conv - off > fsize) ? fsize : (conv - off);
                                    av_frame_unref(rs_frm);
                                    rs_frm->format = a_enc->sample_fmt;
                                    rs_frm->sample_rate = a_enc->sample_rate;
                                    rs_frm->nb_samples = take;
#if LIBAVCODEC_VERSION_MAJOR >= 60
                                    av_channel_layout_copy(&rs_frm->ch_layout, &a_enc->ch_layout);
#else
                                    rs_frm->channels = a_enc->channels;
                                    rs_frm->channel_layout = a_enc->channel_layout;
#endif
                                    if (av_frame_get_buffer(rs_frm, 0) < 0) break;
                                    int bps = av_get_bytes_per_sample(a_enc->sample_fmt);
                                    if (av_sample_fmt_is_planar(a_enc->sample_fmt)) {
                                        for (int c = 0; c < out_ch; ++c) {
                                            memcpy(rs_frm->data[c], rs_buf[c] + off * bps, (size_t)take * (size_t)bps);
                                        }
                                    } else {
                                        memcpy(rs_frm->data[0], rs_buf[0] + off * bps * out_ch, (size_t)take * (size_t)bps * (size_t)out_ch);
                                    }
                                    rs_frm->pts = next_pts;
                                    next_pts += take;
                                    written_samples += take;
                                    off += take;
                                    avcodec_send_frame(a_enc, rs_frm);
                                    while (avcodec_receive_packet(a_enc, pkt) >= 0) {
                                        av_packet_rescale_ts(pkt, a_enc->time_base, a_out_st->time_base);
                                        pkt->stream_index = a_out_st->index;
                                        av_interleaved_write_frame(out_fmt, pkt);
                                        av_packet_unref(pkt);
                                    }
                                }
                            }
                            av_frame_unref(afrm);
                        }
                        if (pass == 1 || written_samples >= max_samples) break;
                    }
                }
                avcodec_send_frame(a_enc, NULL);
                while (avcodec_receive_packet(a_enc, pkt) >= 0) {
                    av_packet_rescale_ts(pkt, a_enc->time_base, a_out_st->time_base);
                    pkt->stream_index = a_out_st->index;
                    av_interleaved_write_frame(out_fmt, pkt);
                    av_packet_unref(pkt);
                }
                av_freep(&rs_buf[0]);
            }
        }
        av_frame_free(&rs_frm);
        av_frame_free(&afrm);
        av_packet_free(&apkt);
    }

    if (ok) {
        if (av_write_trailer(out_fmt) < 0) {
            ok = false;
            if (out_error) dm_copy_str(out_error, err_cap, "Failed writing container trailer.");
        }
    }

    free(canvas);
    sws_freeContext(sws);
    av_frame_free(&enc_frm);
    av_packet_free(&pkt);
    if (out_fmt->pb) avio_closep(&out_fmt->pb);
    if (swr) swr_free(&swr);
    if (a_enc) avcodec_free_context(&a_enc);
    if (a_dec) avcodec_free_context(&a_dec);
    if (a_in_fmt) avformat_close_input(&a_in_fmt);
    avcodec_free_context(&v_ctx);
    avformat_free_context(out_fmt);

    if (cancelled) {
        seq_delete_file(tmp_path);
        emit_progress(on_progress, user_data, DM_SEQ_STAGE_CANCELLED, done_frames, range_count, t0, true, "Export cancelled; temporary files cleaned up.");
        if (out_error && !out_error[0]) dm_copy_str(out_error, err_cap, "Export cancelled by user.");
        return false;
    }
    if (!ok) {
        seq_delete_file(tmp_path);
        emit_progress(on_progress, user_data, DM_SEQ_STAGE_FAILED, done_frames, range_count, t0, true, out_error ? out_error : "Encode failed");
        return false;
    }

    /* Validate encoded temp file via FFmpeg before touching final destination */
    emit_progress(on_progress, user_data, DM_SEQ_STAGE_VALIDATING, range_count, range_count, t0, true, "Validating rendered video output...");
    int32_t vw = 0, vh = 0;
    double vdur = 0.0;
    if (!dm_seq_verify_output(tmp_path, out_w, out_h, &vw, &vh, &vdur)) {
        seq_delete_file(tmp_path);
        emit_progress(on_progress, user_data, DM_SEQ_STAGE_FAILED, range_count, range_count, t0, true, "Validation failed on rendered output.");
        if (out_error) dm_copy_str(out_error, err_cap, "Output probe validation failed; destination untouched.");
        return false;
    }

    if (seq_file_exists(cfg->output_path, NULL) && !cfg->allow_overwrite) {
        seq_delete_file(tmp_path);
        emit_progress(on_progress, user_data, DM_SEQ_STAGE_FAILED, range_count, range_count, t0, true, "Destination already exists.");
        if (out_error) dm_copy_str(out_error, err_cap, "Destination already exists and overwrite is disabled.");
        return false;
    }

    if (!seq_atomic_move(tmp_path, cfg->output_path)) {
        seq_delete_file(tmp_path);
        emit_progress(on_progress, user_data, DM_SEQ_STAGE_FAILED, range_count, range_count, t0, true, "Could not move output file to destination.");
        if (out_error) dm_copy_str(out_error, err_cap, "Failed atomic move to destination path.");
        return false;
    }

    if (out_diag && diag_cap > 0) {
        snprintf(out_diag, diag_cap,
                 "Encoded %zu frames -> %dx%d (%.2fs) using %s in %s -> %s",
                 done_frames, (int)vw, (int)vh, vdur,
                 cfg->video_encoder, cfg->container_muxer, cfg->output_path);
    }
    emit_progress(on_progress, user_data, DM_SEQ_STAGE_COMPLETED, range_count, range_count, t0, true, "Render completed and verified.");
    return true;
}

/* ============================================================================
 * Win32 Review / Manual Settings Modal & Non-Blocking Progress Loader
 * ========================================================================== */

#ifdef _WIN32

static void seq_u8_to_w(const char *u8, wchar_t *out_w, int cap) {
    if (!out_w || cap <= 0) return;
    out_w[0] = L'\0';
    if (!u8 || !*u8) return;
    MultiByteToWideChar(CP_UTF8, 0, u8, -1, out_w, cap);
    out_w[cap - 1] = L'\0';
}

static void seq_w_to_u8(const wchar_t *w, char *out_u8, int cap) {
    if (!out_u8 || cap <= 0) return;
    out_u8[0] = '\0';
    if (!w || !*w) return;
    WideCharToMultiByte(CP_UTF8, 0, w, -1, out_u8, cap, NULL, NULL);
    out_u8[cap - 1] = '\0';
}

#define WM_DM_SEQ_PROGRESS (WM_APP + 61)
#define WM_DM_SEQ_DONE     (WM_APP + 62)

typedef struct DmSeqProgMsg {
    DmSeqExportProgress prog;
    bool success;
    char diag[512];
    char error[256];
} DmSeqProgMsg;

typedef struct DmSeqProgWndState {
    HWND hwnd;
    HFONT font_ui;
    HFONT font_bold;
    HWND lbl_title;
    HWND lbl_stage;
    HWND prog_bar;
    HWND lbl_counts;
    HWND edit_diag;
    HWND btn_cancel;
    HWND btn_open_folder;
    HWND btn_close;

    DmSeqPlan plan;
    DmSeqExportConfig cfg;
    DmSettings settings;
    DmThemePalette pal;
    HBRUSH brush_bg;
    HBRUSH brush_ctrl;
    bool has_settings;
    char jobs_dir[DM_MAX_PATH];
    volatile LONG cancel_flag;
    bool finished;
    bool succeeded;
    bool show_diag;
} DmSeqProgWndState;

static void seq_prog_on_cb(const DmSeqExportProgress *prog, void *user) {
    DmSeqProgWndState *st = (DmSeqProgWndState *)user;
    if (!st || !st->hwnd || !IsWindow(st->hwnd) || !prog) return;
    DmSeqProgMsg *msg = (DmSeqProgMsg *)calloc(1, sizeof(DmSeqProgMsg));
    if (!msg) return;
    msg->prog = *prog;
    if (!PostMessageW(st->hwnd, WM_DM_SEQ_PROGRESS, 0, (LPARAM)msg)) {
        free(msg);
    }
}

static bool seq_prog_should_cancel(void *user) {
    DmSeqProgWndState *st = (DmSeqProgWndState *)user;
    return st && InterlockedCompareExchange(&st->cancel_flag, 0, 0) != 0;
}

static DWORD WINAPI seq_export_worker_proc(LPVOID param) {
    DmSeqProgWndState *st = (DmSeqProgWndState *)param;
    DmSeqProgMsg *done = (DmSeqProgMsg *)calloc(1, sizeof(DmSeqProgMsg));
    char diag[512] = "", err[256] = "";
    bool ok = dm_seq_export_execute(
        &st->plan, &st->cfg, st->jobs_dir,
        seq_prog_on_cb, seq_prog_should_cancel, st,
        diag, sizeof(diag), err, sizeof(err));
    if (done) {
        done->success = ok;
        dm_copy_str(done->diag, sizeof(done->diag), diag);
        dm_copy_str(done->error, sizeof(done->error), err);
        if (!PostMessageW(st->hwnd, WM_DM_SEQ_DONE, 0, (LPARAM)done)) {
            free(done);
        }
    }
    return 0;
}

enum {
    IDC_SP_CANCEL = 6101,
    IDC_SP_OPEN_DIR = 6102,
    IDC_SP_CLOSE = 6103,
    IDC_SP_TOGGLE_DIAG = 6104
};

static LRESULT CALLBACK seq_prog_wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    DmSeqProgWndState *st = (DmSeqProgWndState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
            st = (DmSeqProgWndState *)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
            st->hwnd = hwnd;

            st->font_ui = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            st->font_bold = CreateFontW(-16, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

            wchar_t wout[DM_MAX_PATH];
            seq_u8_to_w(st->cfg.output_path, wout, DM_MAX_PATH);
            st->lbl_title = CreateWindowExW(0, L"STATIC", wout, WS_CHILD | WS_VISIBLE | SS_PATHELLIPSIS, 16, 14, 468, 24, hwnd, NULL, NULL, NULL);
            st->lbl_stage = CreateWindowExW(0, L"STATIC", L"Preparing export...", WS_CHILD | WS_VISIBLE, 16, 44, 468, 22, hwnd, NULL, NULL, NULL);
            st->prog_bar = CreateWindowExW(0, PROGRESS_CLASSW, NULL, WS_CHILD | WS_VISIBLE | PBS_SMOOTH, 16, 72, 468, 22, hwnd, NULL, NULL, NULL);
            SendMessageW(st->prog_bar, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
            st->lbl_counts = CreateWindowExW(0, L"STATIC", L"Frame 0", WS_CHILD | WS_VISIBLE, 16, 102, 468, 20, hwnd, NULL, NULL, NULL);

            CreateWindowExW(0, L"BUTTON", L"Details", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 16, 134, 88, 30, hwnd, (HMENU)(INT_PTR)IDC_SP_TOGGLE_DIAG, NULL, NULL);
            st->btn_open_folder = CreateWindowExW(0, L"BUTTON", L"Open Output Folder", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_DISABLED, 198, 134, 150, 30, hwnd, (HMENU)(INT_PTR)IDC_SP_OPEN_DIR, NULL, NULL);
            st->btn_cancel = CreateWindowExW(0, L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 356, 134, 128, 30, hwnd, (HMENU)(INT_PTR)IDC_SP_CANCEL, NULL, NULL);
            st->btn_close = CreateWindowExW(0, L"BUTTON", L"Close", WS_CHILD | BS_PUSHBUTTON, 356, 134, 128, 30, hwnd, (HMENU)(INT_PTR)IDC_SP_CLOSE, NULL, NULL);

            st->edit_diag = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_BORDER | ES_MULTILINE | ES_READONLY | WS_VSCROLL, 16, 174, 468, 100, hwnd, NULL, NULL, NULL);

            HWND ctrls[] = { st->lbl_title, st->lbl_stage, st->lbl_counts, st->btn_open_folder, st->btn_cancel, st->btn_close, st->edit_diag };
            for (size_t i = 0; i < sizeof(ctrls) / sizeof(ctrls[0]); ++i) {
                SendMessageW(ctrls[i], WM_SETFONT, (WPARAM)(i == 0 ? st->font_bold : st->font_ui), TRUE);
            }
            dm_theme_apply_window_chrome(hwnd, st->has_settings ? &st->settings : NULL, &st->pal, false, true, NULL);

            HANDLE hth = CreateThread(NULL, 0, seq_export_worker_proc, st, 0, NULL);
            if (hth) CloseHandle(hth);
            return 0;
        }
        case WM_ACTIVATE:
            if (st) {
                dm_theme_apply_window_chrome(hwnd, st->has_settings ? &st->settings : NULL, &st->pal, false, (LOWORD(wParam) != WA_INACTIVE), NULL);
            }
            return 0;
        case WM_ERASEBKGND:
            if (st && st->brush_bg) {
                RECT rc; GetClientRect(hwnd, &rc);
                FillRect((HDC)wParam, &rc, st->brush_bg);
                return 1;
            }
            break;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
            if (st && st->brush_bg) {
                HDC hdc = (HDC)wParam;
                SetTextColor(hdc, (COLORREF)dm_rgb_to_colorref(st->pal.text_primary));
                SetBkColor(hdc, (COLORREF)dm_rgb_to_colorref(st->pal.window_bg));
                SetBkMode(hdc, TRANSPARENT);
                return (LRESULT)st->brush_bg;
            }
            break;
        case WM_CTLCOLOREDIT:
            if (st && st->brush_ctrl) {
                HDC hdc = (HDC)wParam;
                SetTextColor(hdc, (COLORREF)dm_rgb_to_colorref(st->pal.text_primary));
                SetBkColor(hdc, (COLORREF)dm_rgb_to_colorref(st->pal.surface_2));
                return (LRESULT)st->brush_ctrl;
            }
            break;
        case WM_DM_SEQ_PROGRESS: {
            DmSeqProgMsg *pm = (DmSeqProgMsg *)lParam;
            if (pm) {
                if (st) {
                    wchar_t wst[256];
                    seq_u8_to_w(pm->prog.status_line, wst, 256);
                    SetWindowTextW(st->lbl_stage, wst);
                    int pct = (int)(pm->prog.percent + 0.5);
                    if (pct < 0) pct = 0; if (pct > 100) pct = 100;
                    SendMessageW(st->prog_bar, PBM_SETPOS, (WPARAM)pct, 0);
                    wchar_t wcnt[160];
                    _snwprintf(wcnt, 160, L"Frame %zu / %zu  |  Elapsed %.1fs",
                               pm->prog.current_frame, pm->prog.total_frames, (double)pm->prog.elapsed_ms / 1000.0);
                    SetWindowTextW(st->lbl_counts, wcnt);
                }
                free(pm);
            }
            return 0;
        }
        case WM_DM_SEQ_DONE: {
            DmSeqProgMsg *pm = (DmSeqProgMsg *)lParam;
            if (pm) {
                if (st) {
                    st->finished = true;
                    st->succeeded = pm->success;
                    wchar_t wmsg[512];
                    seq_u8_to_w(pm->success ? pm->diag : pm->error, wmsg, 512);
                    SetWindowTextW(st->lbl_stage, pm->success ? L"Completed & Verified" : L"Export Stopped");
                    SetWindowTextW(st->edit_diag, wmsg);
                    if (pm->success) {
                        SendMessageW(st->prog_bar, PBM_SETPOS, 100, 0);
                        EnableWindow(st->btn_open_folder, TRUE);
                    }
                    ShowWindow(st->btn_cancel, SW_HIDE);
                    ShowWindow(st->btn_close, SW_SHOW);
                }
                free(pm);
            }
            return 0;
        }
        case WM_COMMAND: {
            if (!st) break;
            int id = LOWORD(wParam);
            if (id == IDC_SP_CANCEL) {
                InterlockedExchange(&st->cancel_flag, 1);
                EnableWindow(st->btn_cancel, FALSE);
                SetWindowTextW(st->lbl_stage, L"Cancelling and cleaning up temp files...");
                return 0;
            }
            if (id == IDC_SP_OPEN_DIR && st->succeeded) {
                char browse_err[128];
                dm_browse_open_location(st->cfg.output_path, browse_err, sizeof(browse_err));
                return 0;
            }
            if (id == IDC_SP_CLOSE) {
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDC_SP_TOGGLE_DIAG) {
                st->show_diag = !st->show_diag;
                ShowWindow(st->edit_diag, st->show_diag ? SW_SHOW : SW_HIDE);
                RECT wr;
                GetWindowRect(hwnd, &wr);
                SetWindowPos(hwnd, NULL, 0, 0, wr.right - wr.left, st->show_diag ? 330 : 215, SWP_NOMOVE | SWP_NOZORDER);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            if (st && !st->finished) {
                InterlockedExchange(&st->cancel_flag, 1);
                return 0;
            }
            DestroyWindow(hwnd);
            return 0;
        case WM_NCDESTROY:
            if (st) {
                if (st->font_ui) DeleteObject(st->font_ui);
                if (st->font_bold) DeleteObject(st->font_bold);
                if (st->brush_bg) DeleteObject(st->brush_bg);
                if (st->brush_ctrl) DeleteObject(st->brush_ctrl);
                dm_seq_plan_free(&st->plan);
                free(st);
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            }
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

enum {
    IDC_SD_INFO = 6201,
    IDC_SD_OUT_EDIT,
    IDC_SD_OUT_BROWSE,
    IDC_SD_FPS,
    IDC_SD_CUSTOM_FPS,
    IDC_SD_PRESET,
    IDC_SD_SIZEMODE,
    IDC_SD_IGNORE_MIXED,
    IDC_SD_FIT,
    IDC_SD_GAPS,
    IDC_SD_AUDIO_CHK,
    IDC_SD_AUDIO_EDIT,
    IDC_SD_AUDIO_BROWSE,
    IDC_SD_SUMMARY,
    IDC_SD_ADVANCED,
    IDC_SD_RENDER,
    IDC_SD_CANCEL,

    IDC_MA_MUXER = 6301,
    IDC_MA_CODEC,
    IDC_MA_WIDTH,
    IDC_MA_HEIGHT,
    IDC_MA_ASPECT,
    IDC_MA_EVEN,
    IDC_MA_ALPHA,
    IDC_MA_QMODE,
    IDC_MA_QVAL,
    IDC_MA_KBPS,
    IDC_MA_GOP,
    IDC_MA_OVERWRITE,
    IDC_MA_OK,
    IDC_MA_CANCEL
};

typedef struct DmSeqDlgCtx {
    HWND hwnd;
    HFONT font_ui;
    HBRUSH brush_bg;
    HBRUSH brush_ctrl;
    DmSettings settings;
    DmThemePalette pal;
    bool has_settings;
    const DmSeqPlan *plan;
    DmSeqExportCapabilities caps;
    DmSeqExportConfig cfg;
    bool accepted;
    bool running;
} DmSeqDlgCtx;

static LRESULT CALLBACK seq_manual_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    DmSeqDlgCtx *ctx = (DmSeqDlgCtx *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
            ctx = (DmSeqDlgCtx *)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)ctx);
            int y = 14;
            CreateWindowExW(0, L"STATIC", L"Container Muxer:", WS_CHILD | WS_VISIBLE, 16, y, 140, 22, hwnd, NULL, NULL, NULL);
            HWND cmux = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 165, y, 240, 140, hwnd, (HMENU)(INT_PTR)IDC_MA_MUXER, NULL, NULL);
            const char *muxers[] = { "mp4", "matroska", "webm", "mov" };
            int m_sel = 0;
            for (int i = 0; i < 4; ++i) {
                wchar_t wm[32]; seq_u8_to_w(muxers[i], wm, 32);
                SendMessageW(cmux, CB_ADDSTRING, 0, (LPARAM)wm);
                if (strcmp(ctx->cfg.container_muxer, muxers[i]) == 0) m_sel = i;
            }
            SendMessageW(cmux, CB_SETCURSEL, (WPARAM)m_sel, 0);
            y += 32;

            CreateWindowExW(0, L"STATIC", L"Video Encoder:", WS_CHILD | WS_VISIBLE, 16, y, 140, 22, hwnd, NULL, NULL, NULL);
            HWND cenc = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 165, y, 240, 200, hwnd, (HMENU)(INT_PTR)IDC_MA_CODEC, NULL, NULL);
            int e_sel = 0;
            for (size_t i = 0; i < ctx->caps.video_encoder_count; ++i) {
                wchar_t we[64]; seq_u8_to_w(ctx->caps.video_encoders[i].encoder_name, we, 64);
                SendMessageW(cenc, CB_ADDSTRING, 0, (LPARAM)we);
                if (strcmp(ctx->cfg.video_encoder, ctx->caps.video_encoders[i].encoder_name) == 0) e_sel = (int)i;
            }
            if (ctx->caps.video_encoder_count > 0) SendMessageW(cenc, CB_SETCURSEL, (WPARAM)e_sel, 0);
            y += 32;

            wchar_t wnum[32];
            CreateWindowExW(0, L"STATIC", L"Manual Width x Height:", WS_CHILD | WS_VISIBLE, 16, y, 140, 22, hwnd, NULL, NULL, NULL);
            _snwprintf(wnum, 32, L"%d", (int)ctx->cfg.manual_width);
            CreateWindowExW(0, L"EDIT", wnum, WS_CHILD | WS_VISIBLE | WS_BORDER, 165, y, 90, 24, hwnd, (HMENU)(INT_PTR)IDC_MA_WIDTH, NULL, NULL);
            _snwprintf(wnum, 32, L"%d", (int)ctx->cfg.manual_height);
            CreateWindowExW(0, L"EDIT", wnum, WS_CHILD | WS_VISIBLE | WS_BORDER, 265, y, 90, 24, hwnd, (HMENU)(INT_PTR)IDC_MA_HEIGHT, NULL, NULL);
            y += 32;

            HWND ch_even = CreateWindowExW(0, L"BUTTON", L"Enforce even dimensions", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 16, y, 210, 24, hwnd, (HMENU)(INT_PTR)IDC_MA_EVEN, NULL, NULL);
            SendMessageW(ch_even, BM_SETCHECK, ctx->cfg.enforce_even_dims ? BST_CHECKED : BST_UNCHECKED, 0);
            HWND ch_alpha = CreateWindowExW(0, L"BUTTON", L"Keep alpha (if codec supports)", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 230, y, 220, 24, hwnd, (HMENU)(INT_PTR)IDC_MA_ALPHA, NULL, NULL);
            SendMessageW(ch_alpha, BM_SETCHECK, (ctx->cfg.alpha_policy == DM_SEQ_ALPHA_KEEP) ? BST_CHECKED : BST_UNCHECKED, 0);
            y += 32;

            CreateWindowExW(0, L"STATIC", L"Quality Mode / Val:", WS_CHILD | WS_VISIBLE, 16, y, 140, 22, hwnd, NULL, NULL, NULL);
            HWND cqm = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 165, y, 140, 120, hwnd, (HMENU)(INT_PTR)IDC_MA_QMODE, NULL, NULL);
            SendMessageW(cqm, CB_ADDSTRING, 0, (LPARAM)L"Constant Quality (CRF)");
            SendMessageW(cqm, CB_ADDSTRING, 0, (LPARAM)L"Target Bitrate (kbps)");
            SendMessageW(cqm, CB_ADDSTRING, 0, (LPARAM)L"Lossless");
            SendMessageW(cqm, CB_SETCURSEL, (WPARAM)ctx->cfg.quality_mode, 0);
            _snwprintf(wnum, 32, L"%d", (int)ctx->cfg.quality_value);
            CreateWindowExW(0, L"EDIT", wnum, WS_CHILD | WS_VISIBLE | WS_BORDER, 315, y, 90, 24, hwnd, (HMENU)(INT_PTR)IDC_MA_QVAL, NULL, NULL);
            y += 32;

            CreateWindowExW(0, L"STATIC", L"Bitrate kbps / GOP:", WS_CHILD | WS_VISIBLE, 16, y, 140, 22, hwnd, NULL, NULL, NULL);
            _snwprintf(wnum, 32, L"%d", (int)ctx->cfg.bitrate_kbps);
            CreateWindowExW(0, L"EDIT", wnum, WS_CHILD | WS_VISIBLE | WS_BORDER, 165, y, 110, 24, hwnd, (HMENU)(INT_PTR)IDC_MA_KBPS, NULL, NULL);
            _snwprintf(wnum, 32, L"%d", (int)ctx->cfg.gop_size);
            CreateWindowExW(0, L"EDIT", wnum, WS_CHILD | WS_VISIBLE | WS_BORDER, 285, y, 120, 24, hwnd, (HMENU)(INT_PTR)IDC_MA_GOP, NULL, NULL);
            y += 32;

            HWND ch_ovr = CreateWindowExW(0, L"BUTTON", L"Allow overwriting existing output path", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 16, y, 320, 24, hwnd, (HMENU)(INT_PTR)IDC_MA_OVERWRITE, NULL, NULL);
            SendMessageW(ch_ovr, BM_SETCHECK, ctx->cfg.allow_overwrite ? BST_CHECKED : BST_UNCHECKED, 0);
            y += 40;

            CreateWindowExW(0, L"BUTTON", L"Apply Manual Settings", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 190, y, 160, 32, hwnd, (HMENU)(INT_PTR)IDC_MA_OK, NULL, NULL);
            CreateWindowExW(0, L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 360, y, 90, 32, hwnd, (HMENU)(INT_PTR)IDC_MA_CANCEL, NULL, NULL);
            for (HWND ch = GetWindow(hwnd, GW_CHILD); ch; ch = GetWindow(ch, GW_HWNDNEXT)) {
                SendMessageW(ch, WM_SETFONT, (WPARAM)ctx->font_ui, TRUE);
            }
            dm_theme_apply_window_chrome(hwnd, ctx->has_settings ? &ctx->settings : NULL, &ctx->pal, true, true, NULL);
            return 0;
        }
        case WM_ACTIVATE:
            if (ctx) {
                dm_theme_apply_window_chrome(hwnd, ctx->has_settings ? &ctx->settings : NULL, &ctx->pal, true, (LOWORD(wParam) != WA_INACTIVE), NULL);
            }
            return 0;
        case WM_ERASEBKGND:
            if (ctx && ctx->brush_bg) {
                RECT rc; GetClientRect(hwnd, &rc);
                FillRect((HDC)wParam, &rc, ctx->brush_bg);
                return 1;
            }
            break;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
            if (ctx && ctx->brush_bg) {
                HDC hdc = (HDC)wParam;
                SetTextColor(hdc, (COLORREF)dm_rgb_to_colorref(ctx->pal.text_primary));
                SetBkColor(hdc, (COLORREF)dm_rgb_to_colorref(ctx->pal.window_bg));
                SetBkMode(hdc, TRANSPARENT);
                return (LRESULT)ctx->brush_bg;
            }
            break;
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
            if (ctx && ctx->brush_ctrl) {
                HDC hdc = (HDC)wParam;
                SetTextColor(hdc, (COLORREF)dm_rgb_to_colorref(ctx->pal.text_primary));
                SetBkColor(hdc, (COLORREF)dm_rgb_to_colorref(ctx->pal.surface_2));
                return (LRESULT)ctx->brush_ctrl;
            }
            break;
        case WM_COMMAND: {
            if (!ctx) break;
            int id = LOWORD(wParam);
            if (id == IDC_MA_OK) {
                const char *muxers[] = { "mp4", "matroska", "webm", "mov" };
                int ms = (int)SendMessageW(GetDlgItem(hwnd, IDC_MA_MUXER), CB_GETCURSEL, 0, 0);
                if (ms >= 0 && ms < 4) dm_copy_str(ctx->cfg.container_muxer, sizeof(ctx->cfg.container_muxer), muxers[ms]);
                int es = (int)SendMessageW(GetDlgItem(hwnd, IDC_MA_CODEC), CB_GETCURSEL, 0, 0);
                if (es >= 0 && (size_t)es < ctx->caps.video_encoder_count) {
                    dm_copy_str(ctx->cfg.video_encoder, sizeof(ctx->cfg.video_encoder), ctx->caps.video_encoders[es].encoder_name);
                    dm_copy_str(ctx->cfg.pix_fmt, sizeof(ctx->cfg.pix_fmt), ctx->caps.video_encoders[es].pix_fmt_name);
                }
                wchar_t b[32];
                GetDlgItemTextW(hwnd, IDC_MA_WIDTH, b, 32); ctx->cfg.manual_width = _wtoi(b);
                GetDlgItemTextW(hwnd, IDC_MA_HEIGHT, b, 32); ctx->cfg.manual_height = _wtoi(b);
                ctx->cfg.enforce_even_dims = (SendMessageW(GetDlgItem(hwnd, IDC_MA_EVEN), BM_GETCHECK, 0, 0) == BST_CHECKED);
                ctx->cfg.alpha_policy = (SendMessageW(GetDlgItem(hwnd, IDC_MA_ALPHA), BM_GETCHECK, 0, 0) == BST_CHECKED) ? DM_SEQ_ALPHA_KEEP : DM_SEQ_ALPHA_FLATTEN;
                ctx->cfg.quality_mode = (DmSeqQualityMode)SendMessageW(GetDlgItem(hwnd, IDC_MA_QMODE), CB_GETCURSEL, 0, 0);
                GetDlgItemTextW(hwnd, IDC_MA_QVAL, b, 32); ctx->cfg.quality_value = _wtoi(b);
                GetDlgItemTextW(hwnd, IDC_MA_KBPS, b, 32); ctx->cfg.bitrate_kbps = _wtoi(b);
                GetDlgItemTextW(hwnd, IDC_MA_GOP, b, 32); ctx->cfg.gop_size = _wtoi(b);
                ctx->cfg.allow_overwrite = (SendMessageW(GetDlgItem(hwnd, IDC_MA_OVERWRITE), BM_GETCHECK, 0, 0) == BST_CHECKED);
                ctx->cfg.preset = DM_SEQ_PRESET_MANUAL;
                ctx->running = false;
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDC_MA_CANCEL) {
                ctx->running = false;
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            if (ctx) ctx->running = false;
            DestroyWindow(hwnd);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void seq_dlg_refresh_summary(DmSeqDlgCtx *ctx) {
    char sum[256];
    dm_seq_format_human_summary(ctx->plan, &ctx->cfg, sum, sizeof(sum));
    wchar_t wsum[256];
    seq_u8_to_w(sum, wsum, 256);
    SetWindowTextW(GetDlgItem(ctx->hwnd, IDC_SD_SUMMARY), wsum);
}

static LRESULT CALLBACK seq_dialog_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    DmSeqDlgCtx *ctx = (DmSeqDlgCtx *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
            ctx = (DmSeqDlgCtx *)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)ctx);
            ctx->hwnd = hwnd;

            wchar_t winfo[512];
            _snwprintf(winfo, 512,
                       L"Frames: %zu  |  Canvas: %dx%d to %dx%d%ls  |  Gaps: %zu",
                       ctx->plan->item_count,
                       (int)ctx->plan->min_w, (int)ctx->plan->min_h,
                       (int)ctx->plan->max_w, (int)ctx->plan->max_h,
                       ctx->plan->has_mixed_sizes ? L" (MIXED SIZES)" : L"",
                       ctx->plan->gap_count);
            int y = 14;
            CreateWindowExW(0, L"STATIC", winfo, WS_CHILD | WS_VISIBLE, 16, y, 528, 26, hwnd, (HMENU)(INT_PTR)IDC_SD_INFO, NULL, NULL);
            y += 32;

            CreateWindowExW(0, L"STATIC", L"Output File:", WS_CHILD | WS_VISIBLE, 16, y, 120, 22, hwnd, NULL, NULL, NULL);
            wchar_t wout[DM_MAX_PATH]; seq_u8_to_w(ctx->cfg.output_path, wout, DM_MAX_PATH);
            CreateWindowExW(0, L"EDIT", wout, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 140, y, 310, 24, hwnd, (HMENU)(INT_PTR)IDC_SD_OUT_EDIT, NULL, NULL);
            CreateWindowExW(0, L"BUTTON", L"Browse...", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 456, y, 88, 24, hwnd, (HMENU)(INT_PTR)IDC_SD_OUT_BROWSE, NULL, NULL);
            y += 34;

            CreateWindowExW(0, L"STATIC", L"Frame Rate:", WS_CHILD | WS_VISIBLE, 16, y, 120, 22, hwnd, NULL, NULL, NULL);
            HWND cfps = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 140, y, 190, 160, hwnd, (HMENU)(INT_PTR)IDC_SD_FPS, NULL, NULL);
            const wchar_t *fps_lbls[] = { L"12 FPS", L"24 FPS", L"25 FPS", L"30 FPS", L"60 FPS", L"23.976 FPS", L"29.97 FPS" };
            for (int i = 0; i < 7; ++i) SendMessageW(cfps, CB_ADDSTRING, 0, (LPARAM)fps_lbls[i]);
            SendMessageW(cfps, CB_SETCURSEL, 1, 0);
            y += 34;

            CreateWindowExW(0, L"STATIC", L"Preset:", WS_CHILD | WS_VISIBLE, 16, y, 120, 22, hwnd, NULL, NULL, NULL);
            HWND cpre = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 140, y, 404, 180, hwnd, (HMENU)(INT_PTR)IDC_SD_PRESET, NULL, NULL);
            const wchar_t *pnames[4] = { L"Balanced MP4 (H.264)", L"High Quality MP4 (HEVC/H.264)", L"Compact WebM (VP9)", L"Editing / Intermediate" };
            for (int i = 0; i < 4; ++i) {
                wchar_t row[200];
                if (ctx->caps.presets[i].available) {
                    _snwprintf(row, 200, L"%ls", pnames[i]);
                } else {
                    wchar_t wr[96]; seq_u8_to_w(ctx->caps.presets[i].reason, wr, 96);
                    _snwprintf(row, 200, L"%ls [Unavailable: %ls]", pnames[i], wr);
                }
                SendMessageW(cpre, CB_ADDSTRING, 0, (LPARAM)row);
            }
            SendMessageW(cpre, CB_ADDSTRING, 0, (LPARAM)L"Manual Settings");
            SendMessageW(cpre, CB_SETCURSEL, (WPARAM)ctx->cfg.preset, 0);
            y += 34;

            CreateWindowExW(0, L"STATIC", L"Output Sizing:", WS_CHILD | WS_VISIBLE, 16, y, 120, 22, hwnd, NULL, NULL, NULL);
            HWND csiz = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 140, y, 190, 120, hwnd, (HMENU)(INT_PTR)IDC_SD_SIZEMODE, NULL, NULL);
            SendMessageW(csiz, CB_ADDSTRING, 0, (LPARAM)L"Auto-size output");
            SendMessageW(csiz, CB_ADDSTRING, 0, (LPARAM)L"Manual size");
            SendMessageW(csiz, CB_SETCURSEL, 0, 0);
            HWND cfit = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 338, y, 206, 120, hwnd, (HMENU)(INT_PTR)IDC_SD_FIT, NULL, NULL);
            SendMessageW(cfit, CB_ADDSTRING, 0, (LPARAM)L"Fit: Contain / Pad");
            SendMessageW(cfit, CB_ADDSTRING, 0, (LPARAM)L"Fit: Cover / Crop");
            SendMessageW(cfit, CB_ADDSTRING, 0, (LPARAM)L"Fit: Stretch (Warning)");
            SendMessageW(cfit, CB_SETCURSEL, 0, 0);
            y += 32;

            CreateWindowExW(0, L"BUTTON", L"Ignore source-size differences (normalize mixed resolutions)", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 140, y, 404, 24, hwnd, (HMENU)(INT_PTR)IDC_SD_IGNORE_MIXED, NULL, NULL);
            y += 30;

            CreateWindowExW(0, L"STATIC", L"Missing Frames:", WS_CHILD | WS_VISIBLE, 16, y, 120, 22, hwnd, NULL, NULL, NULL);
            HWND cgap = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 140, y, 404, 100, hwnd, (HMENU)(INT_PTR)IDC_SD_GAPS, NULL, NULL);
            SendMessageW(cgap, CB_ADDSTRING, 0, (LPARAM)L"Stop and report gaps (default)");
            SendMessageW(cgap, CB_ADDSTRING, 0, (LPARAM)L"Skip missing frames (warning: timing changes)");
            SendMessageW(cgap, CB_SETCURSEL, 0, 0);
            y += 34;

            CreateWindowExW(0, L"BUTTON", L"Audio Track:", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 16, y, 120, 24, hwnd, (HMENU)(INT_PTR)IDC_SD_AUDIO_CHK, NULL, NULL);
            CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 140, y, 310, 24, hwnd, (HMENU)(INT_PTR)IDC_SD_AUDIO_EDIT, NULL, NULL);
            CreateWindowExW(0, L"BUTTON", L"Browse...", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 456, y, 88, 24, hwnd, (HMENU)(INT_PTR)IDC_SD_AUDIO_BROWSE, NULL, NULL);
            y += 34;

            CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE, 16, y, 528, 24, hwnd, (HMENU)(INT_PTR)IDC_SD_SUMMARY, NULL, NULL);
            y += 34;

            CreateWindowExW(0, L"BUTTON", L"Advanced...", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 16, y, 118, 32, hwnd, (HMENU)(INT_PTR)IDC_SD_ADVANCED, NULL, NULL);
            CreateWindowExW(0, L"BUTTON", L"Render", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 326, y, 108, 32, hwnd, (HMENU)(INT_PTR)IDC_SD_RENDER, NULL, NULL);
            CreateWindowExW(0, L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 442, y, 102, 32, hwnd, (HMENU)(INT_PTR)IDC_SD_CANCEL, NULL, NULL);

            for (HWND ch = GetWindow(hwnd, GW_CHILD); ch; ch = GetWindow(ch, GW_HWNDNEXT)) {
                SendMessageW(ch, WM_SETFONT, (WPARAM)ctx->font_ui, TRUE);
            }
            seq_dlg_refresh_summary(ctx);
            dm_theme_apply_window_chrome(hwnd, ctx->has_settings ? &ctx->settings : NULL, &ctx->pal, false, true, NULL);
            return 0;
        }
        case WM_ACTIVATE:
            if (ctx) {
                dm_theme_apply_window_chrome(hwnd, ctx->has_settings ? &ctx->settings : NULL, &ctx->pal, false, (LOWORD(wParam) != WA_INACTIVE), NULL);
            }
            return 0;
        case WM_ERASEBKGND:
            if (ctx && ctx->brush_bg) {
                RECT rc; GetClientRect(hwnd, &rc);
                FillRect((HDC)wParam, &rc, ctx->brush_bg);
                return 1;
            }
            break;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
            if (ctx && ctx->brush_bg) {
                HDC hdc = (HDC)wParam;
                SetTextColor(hdc, (COLORREF)dm_rgb_to_colorref(ctx->pal.text_primary));
                SetBkColor(hdc, (COLORREF)dm_rgb_to_colorref(ctx->pal.window_bg));
                SetBkMode(hdc, TRANSPARENT);
                return (LRESULT)ctx->brush_bg;
            }
            break;
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
            if (ctx && ctx->brush_ctrl) {
                HDC hdc = (HDC)wParam;
                SetTextColor(hdc, (COLORREF)dm_rgb_to_colorref(ctx->pal.text_primary));
                SetBkColor(hdc, (COLORREF)dm_rgb_to_colorref(ctx->pal.surface_2));
                return (LRESULT)ctx->brush_ctrl;
            }
            break;
        case WM_COMMAND: {
            if (!ctx) break;
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);
            if (id == IDC_SD_FPS && code == CBN_SELCHANGE) {
                static const int nums[] = { 12, 24, 25, 30, 60, 24000, 30000 };
                static const int dens[] = { 1, 1, 1, 1, 1, 1001, 1001 };
                int s = (int)SendMessageW(GetDlgItem(hwnd, IDC_SD_FPS), CB_GETCURSEL, 0, 0);
                if (s >= 0 && s < 7) { ctx->cfg.fps_num = nums[s]; ctx->cfg.fps_den = dens[s]; }
                seq_dlg_refresh_summary(ctx);
                return 0;
            }
            if (id == IDC_SD_PRESET && code == CBN_SELCHANGE) {
                int p = (int)SendMessageW(GetDlgItem(hwnd, IDC_SD_PRESET), CB_GETCURSEL, 0, 0);
                if (p >= 0 && p < 4 && ctx->caps.presets[p].available) {
                    ctx->cfg.preset = (DmSeqPresetId)p;
                    dm_copy_str(ctx->cfg.container_muxer, sizeof(ctx->cfg.container_muxer), ctx->caps.presets[p].muxer_name);
                    dm_copy_str(ctx->cfg.video_encoder, sizeof(ctx->cfg.video_encoder), ctx->caps.presets[p].encoder_name);
                } else {
                    ctx->cfg.preset = DM_SEQ_PRESET_MANUAL;
                }
                seq_dlg_refresh_summary(ctx);
                return 0;
            }
            if (id == IDC_SD_SIZEMODE && code == CBN_SELCHANGE) {
                ctx->cfg.size_mode = (DmSeqSizeMode)SendMessageW(GetDlgItem(hwnd, IDC_SD_SIZEMODE), CB_GETCURSEL, 0, 0);
                seq_dlg_refresh_summary(ctx);
                return 0;
            }
            if (id == IDC_SD_FIT && code == CBN_SELCHANGE) {
                ctx->cfg.fit_mode = (DmSeqFitMode)SendMessageW(GetDlgItem(hwnd, IDC_SD_FIT), CB_GETCURSEL, 0, 0);
                return 0;
            }
            if (id == IDC_SD_GAPS && code == CBN_SELCHANGE) {
                ctx->cfg.gap_policy = (DmSeqGapPolicy)SendMessageW(GetDlgItem(hwnd, IDC_SD_GAPS), CB_GETCURSEL, 0, 0);
                return 0;
            }
            if (id == IDC_SD_IGNORE_MIXED) {
                ctx->cfg.ignore_mixed_sizes = (SendMessageW(GetDlgItem(hwnd, IDC_SD_IGNORE_MIXED), BM_GETCHECK, 0, 0) == BST_CHECKED);
                return 0;
            }
            if (id == IDC_SD_OUT_BROWSE) {
                wchar_t wout[DM_MAX_PATH] = L"";
                GetDlgItemTextW(hwnd, IDC_SD_OUT_EDIT, wout, DM_MAX_PATH);
                OPENFILENAMEW ofn; memset(&ofn, 0, sizeof(ofn));
                ofn.lStructSize = sizeof(ofn);
                ofn.hwndOwner = hwnd;
                ofn.lpstrFilter = L"Video Files (*.mp4;*.mkv;*.webm;*.mov)\0*.mp4;*.mkv;*.webm;*.mov\0All Files (*.*)\0*.*\0";
                ofn.lpstrFile = wout;
                ofn.nMaxFile = DM_MAX_PATH;
                ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
                if (GetSaveFileNameW(&ofn)) {
                    SetDlgItemTextW(hwnd, IDC_SD_OUT_EDIT, wout);
                }
                return 0;
            }
            if (id == IDC_SD_AUDIO_BROWSE) {
                wchar_t waud[DM_MAX_PATH] = L"";
                OPENFILENAMEW ofn; memset(&ofn, 0, sizeof(ofn));
                ofn.lStructSize = sizeof(ofn);
                ofn.hwndOwner = hwnd;
                ofn.lpstrFilter = L"Audio Files (*.wav;*.mp3;*.flac;*.ogg;*.m4a;*.aac)\0*.wav;*.mp3;*.flac;*.ogg;*.m4a;*.aac\0All Files (*.*)\0*.*\0";
                ofn.lpstrFile = waud;
                ofn.nMaxFile = DM_MAX_PATH;
                ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
                if (GetOpenFileNameW(&ofn)) {
                    SetDlgItemTextW(hwnd, IDC_SD_AUDIO_EDIT, waud);
                    SendMessageW(GetDlgItem(hwnd, IDC_SD_AUDIO_CHK), BM_SETCHECK, BST_CHECKED, 0);
                }
                return 0;
            }
            if (id == IDC_SD_ADVANCED) {
                WNDCLASSEXW mwc = { sizeof(mwc), 0, seq_manual_proc, 0, 0, GetModuleHandleW(NULL), NULL, LoadCursorW(NULL, IDC_ARROW), (HBRUSH)(COLOR_WINDOW + 1), NULL, L"DMSeqManualClass", NULL };
                RegisterClassExW(&mwc);
                ctx->running = true;
                HWND mw = CreateWindowExW(WS_EX_DLGMODALFRAME, L"DMSeqManualClass", L"Manual Sequence Export Settings", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                                          CW_USEDEFAULT, CW_USEDEFAULT, 480, 320, hwnd, NULL, GetModuleHandleW(NULL), ctx);
                if (mw) {
                    EnableWindow(hwnd, FALSE);
                    MSG m;
                    while (ctx->running && IsWindow(mw) && GetMessageW(&m, NULL, 0, 0) > 0) {
                        TranslateMessage(&m);
                        DispatchMessageW(&m);
                    }
                    EnableWindow(hwnd, TRUE);
                    SetForegroundWindow(hwnd);
                }
                ctx->running = true;
                SendMessageW(GetDlgItem(hwnd, IDC_SD_PRESET), CB_SETCURSEL, (WPARAM)ctx->cfg.preset, 0);
                seq_dlg_refresh_summary(ctx);
                return 0;
            }
            if (id == IDC_SD_RENDER) {
                wchar_t wout[DM_MAX_PATH] = L"";
                GetDlgItemTextW(hwnd, IDC_SD_OUT_EDIT, wout, DM_MAX_PATH);
                seq_w_to_u8(wout, ctx->cfg.output_path, DM_MAX_PATH);
                ctx->cfg.include_audio = (SendMessageW(GetDlgItem(hwnd, IDC_SD_AUDIO_CHK), BM_GETCHECK, 0, 0) == BST_CHECKED);
                wchar_t waud[DM_MAX_PATH] = L"";
                GetDlgItemTextW(hwnd, IDC_SD_AUDIO_EDIT, waud, DM_MAX_PATH);
                seq_w_to_u8(waud, ctx->cfg.audio_path, DM_MAX_PATH);

                if (seq_file_exists(ctx->cfg.output_path, NULL) && !ctx->cfg.allow_overwrite) {
                    if (MessageBoxW(hwnd, L"Destination file already exists. Overwrite it?", L"Confirm Overwrite", MB_YESNO | MB_ICONWARNING) == IDYES) {
                        ctx->cfg.allow_overwrite = true;
                    } else {
                        return 0;
                    }
                }
                char err[256] = "";
                if (!dm_seq_validate_config(ctx->plan, &ctx->caps, &ctx->cfg, err, sizeof(err))) {
                    wchar_t werr[256]; seq_u8_to_w(err, werr, 256);
                    MessageBoxW(hwnd, werr, L"Sequence Export Validation", MB_OK | MB_ICONWARNING);
                    return 0;
                }
                ctx->accepted = true;
                ctx->running = false;
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDC_SD_CANCEL) {
                ctx->accepted = false;
                ctx->running = false;
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            if (ctx) { ctx->accepted = false; ctx->running = false; }
            DestroyWindow(hwnd);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void dm_seq_export_open_dialog(
    HWND owner,
    HINSTANCE hinst,
    const DmDatabase *db,
    const DmSettings *settings,
    const DmSeqPlan *initial_plan
) {
    if (!initial_plan || !initial_plan->is_valid || initial_plan->item_count < 2) return;

    DmSeqPlan inspected;
    memset(&inspected, 0, sizeof(inspected));
    inspected = *initial_plan;
    inspected.items = (DmSeqFrameItem *)malloc(initial_plan->item_count * sizeof(DmSeqFrameItem));
    if (!inspected.items) return;
    memcpy(inspected.items, initial_plan->items, initial_plan->item_count * sizeof(DmSeqFrameItem));
    dm_seq_inspect_frames(&inspected);

    DmSeqDlgCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.plan = &inspected;
    if (settings) {
        ctx.settings = *settings;
        ctx.has_settings = true;
    }
    dm_theme_resolve_palette(ctx.has_settings ? &ctx.settings : NULL, &ctx.pal);
    ctx.brush_bg = CreateSolidBrush((COLORREF)dm_rgb_to_colorref(ctx.pal.window_bg));
    ctx.brush_ctrl = CreateSolidBrush((COLORREF)dm_rgb_to_colorref(ctx.pal.surface_2));
    dm_seq_probe_capabilities(&ctx.caps);
    dm_seq_default_config(&inspected, &ctx.caps, &ctx.cfg);
    ctx.font_ui = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    ctx.running = true;

    WNDCLASSEXW wc = { sizeof(wc), 0, seq_dialog_proc, 0, 0, hinst, NULL, LoadCursorW(NULL, IDC_ARROW), NULL, NULL, L"DMSeqExportDlgClass", NULL };
    RegisterClassExW(&wc);

    HWND dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        L"DMSeqExportDlgClass",
        L"Render Image Sequence to Video",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, 570, 390,
        owner, NULL, hinst, &ctx);
    if (dlg) {
        if (owner) EnableWindow(owner, FALSE);
        MSG m;
        while (ctx.running && IsWindow(dlg) && GetMessageW(&m, NULL, 0, 0) > 0) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        if (owner) {
            EnableWindow(owner, TRUE);
            SetForegroundWindow(owner);
        }
    }
    if (ctx.font_ui) DeleteObject(ctx.font_ui);
    if (ctx.brush_bg) DeleteObject(ctx.brush_bg);
    if (ctx.brush_ctrl) DeleteObject(ctx.brush_ctrl);

    if (!ctx.accepted) {
        dm_seq_plan_free(&inspected);
        return;
    }

    /* Spawn non-blocking top-level progress/loader window and background encode worker */
    DmSeqProgWndState *pw = (DmSeqProgWndState *)calloc(1, sizeof(DmSeqProgWndState));
    if (!pw) {
        dm_seq_plan_free(&inspected);
        return;
    }
    pw->plan = inspected; /* ownership transferred to modeless progress window */
    pw->cfg = ctx.cfg;
    pw->settings = ctx.settings;
    pw->pal = ctx.pal;
    pw->has_settings = ctx.has_settings;
    pw->brush_bg = CreateSolidBrush((COLORREF)dm_rgb_to_colorref(pw->pal.window_bg));
    pw->brush_ctrl = CreateSolidBrush((COLORREF)dm_rgb_to_colorref(pw->pal.surface_2));
    if (db && dm_db_xcache_root(db)[0]) {
        dm_path_join(dm_db_xcache_root(db), "jobs", pw->jobs_dir, sizeof(pw->jobs_dir));
    }

    WNDCLASSEXW pwc = { sizeof(pwc), 0, seq_prog_wnd_proc, 0, 0, hinst, NULL, LoadCursorW(NULL, IDC_ARROW), NULL, NULL, L"DMSeqExportProgressClass", NULL };
    RegisterClassExW(&pwc);
    CreateWindowExW(
        0,
        L"DMSeqExportProgressClass",
        L"Rendering Sequence...",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, 516, 215,
        owner, NULL, hinst, pw);
}

#endif /* _WIN32 */
