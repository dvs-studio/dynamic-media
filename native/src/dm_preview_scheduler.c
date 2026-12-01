#include "dm_preview_scheduler.h"
#include "dm_paths.h"

#include <stdlib.h>
#include <string.h>

void dm_scheduler_init(
    DmPreviewScheduler *sched,
    int32_t max_concurrent_jobs,
    size_t memory_budget_bytes
) {
    if (!sched) return;
    memset(sched, 0, sizeof(*sched));
    sched->folder_generation = 1;
    sched->next_request_id = 1;
    dm_scheduler_set_limits(sched, max_concurrent_jobs, memory_budget_bytes);
}

void dm_scheduler_set_limits(
    DmPreviewScheduler *sched,
    int32_t max_concurrent_jobs,
    size_t memory_budget_bytes
) {
    if (!sched) return;
    if (max_concurrent_jobs < 1) max_concurrent_jobs = 1;
    if (max_concurrent_jobs > 4) max_concurrent_jobs = 4;
    sched->max_concurrent_jobs = max_concurrent_jobs;
    sched->memory_budget_bytes = memory_budget_bytes > 0
        ? memory_budget_bytes
        : DM_DEFAULT_CACHE_MEMORY_BUDGET_BYTES;
}

void dm_scheduler_reset_folder(DmPreviewScheduler *sched, uint64_t new_generation) {
    if (!sched) return;
    sched->folder_generation = new_generation;
    sched->queue_count = 0;
    sched->current_memory_bytes = 0;
    sched->reserved_memory_bytes = 0;
}

void dm_scheduler_set_paused_inactive(DmPreviewScheduler *sched, bool paused) {
    if (!sched) return;
    sched->paused_inactive = paused;
}

size_t dm_scheduler_estimate_job_bytes(int32_t max_dim, int32_t target_fps, int32_t max_duration_ms) {
    int32_t dim = max_dim > 0 ? max_dim : DM_GALLERY_DEFAULT_MAX_DIM;
    if (dim < 64) dim = 64;
    if (dim > 640) dim = 640;

    int32_t fps = target_fps > 0 ? target_fps : DM_GALLERY_DEFAULT_FPS;
    if (fps < 8) fps = 8;
    if (fps > 30) fps = 30;

    int32_t dur = max_duration_ms > 0 ? max_duration_ms : DM_GALLERY_PREVIEW_MAX_MS;
    if (dur < 500) dur = 500;
    if (dur > DM_GALLERY_PREVIEW_MAX_MS) dur = DM_GALLERY_PREVIEW_MAX_MS;

    size_t retained_frames = (size_t)(((int64_t)dur * (int64_t)fps + 999LL) / 1000LL) + 2u;
    if (retained_frames > DM_MAX_ANIM_FRAMES) {
        retained_frames = DM_MAX_ANIM_FRAMES;
    }
    return (size_t)dim * (size_t)dim * 4u * retained_frames;
}

void dm_scheduler_release_reservation(DmPreviewScheduler *sched, size_t reserved_bytes) {
    if (!sched || reserved_bytes == 0) return;
    if (reserved_bytes >= sched->reserved_memory_bytes) {
        sched->reserved_memory_bytes = 0;
    } else {
        sched->reserved_memory_bytes -= reserved_bytes;
    }
}

bool dm_scheduler_enqueue(
    DmPreviewScheduler *sched,
    size_t entry_index,
    const char *file_path,
    bool is_selected,
    int32_t max_dim,
    int32_t target_fps,
    uint64_t *out_request_id
) {
    if (!sched || !file_path || !*file_path) return false;

    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(file_path, norm, sizeof(norm))) {
        return false;
    }

    for (size_t i = 0; i < sched->queue_count; ++i) {
        if (sched->queue[i].folder_generation == sched->folder_generation &&
            sched->queue[i].entry_index == entry_index &&
            dm_strcasecmp_ascii(sched->queue[i].file_path, norm) == 0) {
            if (is_selected) {
                sched->queue[i].is_selected = true;
            }
            if (out_request_id) *out_request_id = sched->queue[i].request_id;
            return true;
        }
    }

    if (sched->queue_count >= DM_SCHEDULER_MAX_QUEUE) {
        if (!is_selected) {
            return false;
        }
        --sched->queue_count;
    }

    uint64_t req_id = sched->next_request_id++;
    if (req_id == 0) req_id = sched->next_request_id++;

    DmPreviewJob *job = &sched->queue[sched->queue_count++];
    memset(job, 0, sizeof(*job));
    job->request_id = req_id;
    job->folder_generation = sched->folder_generation;
    job->entry_index = entry_index;
    dm_copy_str(job->file_path, sizeof(job->file_path), norm);
    job->is_selected = is_selected;
    job->max_dim = max_dim > 0 ? max_dim : DM_GALLERY_DEFAULT_MAX_DIM;
    job->target_fps = target_fps > 0 ? target_fps : DM_GALLERY_DEFAULT_FPS;
    job->max_duration_ms = DM_GALLERY_PREVIEW_MAX_MS;
    job->reserved_bytes = dm_scheduler_estimate_job_bytes(job->max_dim, job->target_fps, job->max_duration_ms);

    if (out_request_id) {
        *out_request_id = req_id;
    }
    return true;
}

void dm_scheduler_cancel_entry(DmPreviewScheduler *sched, size_t entry_index) {
    if (!sched) return;
    size_t w = 0;
    for (size_t i = 0; i < sched->queue_count; ++i) {
        if (sched->queue[i].entry_index != entry_index) {
            if (w != i) {
                sched->queue[w] = sched->queue[i];
            }
            ++w;
        }
    }
    sched->queue_count = w;
}

bool dm_scheduler_pop_next(DmPreviewScheduler *sched, DmPreviewJob *out_job) {
    if (!sched || !out_job || sched->paused_inactive || sched->queue_count == 0) {
        return false;
    }
    if (sched->active_jobs >= sched->max_concurrent_jobs) {
        return false;
    }
    if (sched->current_memory_bytes + sched->reserved_memory_bytes >= sched->memory_budget_bytes) {
        return false;
    }

    size_t pick = (size_t)-1;
    bool saw_current_gen = false;
    for (size_t i = 0; i < sched->queue_count; ++i) {
        if (sched->queue[i].folder_generation != sched->folder_generation) {
            continue;
        }
        saw_current_gen = true;
        size_t est = sched->queue[i].reserved_bytes;
        if (est == 0) {
            est = dm_scheduler_estimate_job_bytes(
                sched->queue[i].max_dim,
                sched->queue[i].target_fps,
                sched->queue[i].max_duration_ms
            );
        }
        if (sched->current_memory_bytes + sched->reserved_memory_bytes + est > sched->memory_budget_bytes) {
            continue;
        }
        if (pick == (size_t)-1) {
            pick = i;
        }
        if (sched->queue[i].is_selected) {
            pick = i;
            break;
        }
    }

    if (!saw_current_gen) {
        sched->queue_count = 0;
        return false;
    }
    if (pick == (size_t)-1) {
        return false;
    }

    *out_job = sched->queue[pick];
    if (out_job->reserved_bytes == 0) {
        out_job->reserved_bytes = dm_scheduler_estimate_job_bytes(
            out_job->max_dim, out_job->target_fps, out_job->max_duration_ms);
    }
    if (pick + 1 < sched->queue_count) {
        memmove(
            &sched->queue[pick],
            &sched->queue[pick + 1],
            (sched->queue_count - pick - 1) * sizeof(DmPreviewJob)
        );
    }
    --sched->queue_count;
    ++sched->active_jobs;
    sched->reserved_memory_bytes += out_job->reserved_bytes;
    return true;
}

void dm_scheduler_job_finished(DmPreviewScheduler *sched) {
    if (!sched) return;
    if (sched->active_jobs > 0) {
        --sched->active_jobs;
    }
}

bool dm_scheduler_should_accept_result(
    const DmPreviewScheduler *sched,
    uint64_t result_folder_gen,
    uint64_t result_request_id,
    const char *result_path,
    uint64_t card_expected_request_id,
    const char *card_current_path
) {
    if (!sched || !result_path || !*result_path || !card_current_path || !*card_current_path) {
        return false;
    }
    if (result_folder_gen != sched->folder_generation) {
        return false;
    }
    if (result_request_id == 0 || result_request_id != card_expected_request_id) {
        return false;
    }
    char norm_res[DM_MAX_PATH];
    char norm_card[DM_MAX_PATH];
    if (!dm_normalize_path(result_path, norm_res, sizeof(norm_res)) ||
        !dm_normalize_path(card_current_path, norm_card, sizeof(norm_card))) {
        return false;
    }
    return dm_strcasecmp_ascii(norm_res, norm_card) == 0;
}

size_t dm_scheduler_estimate_media_bytes(const DmDecodedMedia *media) {
    if (!media || !media->frames) return 0;
    size_t total = 0;
    for (size_t i = 0; i < media->frame_count; ++i) {
        if (media->frames[i].bgra && media->frames[i].width > 0 && media->frames[i].height > 0) {
            total += (size_t)media->frames[i].width * (size_t)media->frames[i].height * 4u;
        }
    }
    return total;
}

void dm_scheduler_account_alloc(DmPreviewScheduler *sched, size_t bytes) {
    if (!sched) return;
    sched->current_memory_bytes += bytes;
}

void dm_scheduler_account_free(DmPreviewScheduler *sched, size_t bytes) {
    if (!sched) return;
    if (bytes >= sched->current_memory_bytes) {
        sched->current_memory_bytes = 0;
    } else {
        sched->current_memory_bytes -= bytes;
    }
}

bool dm_scheduler_over_budget(const DmPreviewScheduler *sched) {
    if (!sched) return false;
    return sched->current_memory_bytes > sched->memory_budget_bytes;
}

void dm_scheduler_release_card_preview(DmPreviewScheduler *sched, DmCardPreviewState *state) {
    if (!state) return;
    size_t bytes = state->accounted_bytes > 0
        ? state->accounted_bytes
        : dm_scheduler_estimate_media_bytes(&state->media);
    if (state->media.frames) {
        for (size_t i = 0; i < state->media.frame_count; ++i) {
            free(state->media.frames[i].bgra);
        }
        free(state->media.frames);
    }
    memset(&state->media, 0, sizeof(state->media));
    state->ready = false;
    state->loading = false;
    state->finished_segment = false;
    state->paused = false;
    state->accounted_bytes = 0;
    state->current_frame_idx = 0;
    state->elapsed_ms = 0;
    state->loops_completed = 0;
    if (sched && bytes > 0) {
        dm_scheduler_account_free(sched, bytes);
    }
}

void dm_scheduler_restart_card_segment(DmCardPreviewState *state) {
    if (!state) return;
    state->current_frame_idx = 0;
    state->elapsed_ms = 0;
    state->finished_segment = false;
    state->paused = false;
    state->loops_completed = 0;
}

static int64_t frame_pts_or_accum(const DmDecodedMedia *m, size_t idx) {
    int64_t pts = m->frames[idx].pts_ms;
    if (idx == 0) return pts >= 0 ? pts : 0;
    if (pts > m->frames[0].pts_ms) return pts;
    int64_t acc = 0;
    for (size_t k = 0; k < idx; ++k) {
        int32_t d = m->frames[k].delay_ms;
        if (d < 10) d = 33;
        acc += d;
    }
    return acc;
}

bool dm_scheduler_step_card_playback(
    DmCardPreviewState *state,
    int64_t delta_ms,
    DmPreviewLoopMode loop_mode
) {
    if (!state || !state->ready || state->paused || state->finished_segment ||
        !state->media.frames || delta_ms <= 0) {
        return false;
    }
    if (state->media.frame_count <= 1) {
        return false;
    }

    DmPreviewLoopMode eff_mode = state->has_loop_override ? state->loop_override : loop_mode;
    size_t old_idx = state->current_frame_idx;
    state->elapsed_ms += delta_ms;

    if (state->media.kind == DM_MEDIA_VIDEO) {
        const DmFrame *last = &state->media.frames[state->media.frame_count - 1];
        int32_t last_d = last->delay_ms > 0 ? last->delay_ms : 33;
        int64_t seg_end_ms = frame_pts_or_accum(&state->media, state->media.frame_count - 1) + last_d;
        if (seg_end_ms <= 0) seg_end_ms = DM_GALLERY_PREVIEW_MAX_MS;
        if (seg_end_ms > DM_GALLERY_PREVIEW_MAX_MS) seg_end_ms = DM_GALLERY_PREVIEW_MAX_MS;

        bool loop_video = (eff_mode == DM_LOOP_INFINITE || eff_mode == DM_LOOP_LOOP);
        if (state->elapsed_ms >= seg_end_ms) {
            if (loop_video) {
                int64_t wraps = state->elapsed_ms / seg_end_ms;
                state->elapsed_ms = state->elapsed_ms % seg_end_ms;
                state->loops_completed += (int32_t)wraps;
                state->current_frame_idx = 0;
            } else {
                state->current_frame_idx = state->media.frame_count - 1;
                state->elapsed_ms = seg_end_ms;
                state->finished_segment = true;
                return state->current_frame_idx != old_idx;
            }
        }

        /* Binary or forward scan to active PTS within [0, seg_end_ms) */
        size_t idx = 0;
        while (idx + 1 < state->media.frame_count) {
            int64_t next_pts = frame_pts_or_accum(&state->media, idx + 1);
            if (next_pts <= state->elapsed_ms && next_pts < seg_end_ms) {
                ++idx;
            } else {
                break;
            }
        }
        state->current_frame_idx = idx;
        return state->current_frame_idx != old_idx;
    }

    /* Animated images (GIF / WebP / APNG) */
    int32_t curr_delay = state->media.frames[state->current_frame_idx].delay_ms;
    if (curr_delay < 16) curr_delay = 80;
    if (curr_delay > 5000) curr_delay = 5000;

    /* Compute bounded sequence duration if delta_ms is very large to prevent runaway catch-up */
    if (state->elapsed_ms > 4000) {
        int64_t cycle_ms = 0;
        for (size_t i = 0; i < state->media.frame_count; ++i) {
            int32_t d = state->media.frames[i].delay_ms;
            if (d < 16) d = 80;
            if (d > 5000) d = 5000;
            cycle_ms += d;
        }
        if (cycle_ms > 0) {
            if (eff_mode == DM_LOOP_INFINITE ||
                (eff_mode != DM_LOOP_OFF && state->media.loop_count == 0)) {
                int64_t full = state->elapsed_ms / cycle_ms;
                state->loops_completed += (int32_t)full;
                state->elapsed_ms %= cycle_ms;
            } else if (state->elapsed_ms > cycle_ms * 8) {
                state->elapsed_ms = cycle_ms * 8;
            }
        }
    }

    int guard = 0;
    while (state->elapsed_ms >= curr_delay && guard < 256) {
        ++guard;
        state->elapsed_ms -= curr_delay;
        if (state->current_frame_idx + 1 < state->media.frame_count) {
            ++state->current_frame_idx;
        } else {
            bool can_loop = false;
            if (eff_mode == DM_LOOP_INFINITE) {
                can_loop = true;
            } else if (eff_mode == DM_LOOP_OFF) {
                can_loop = false;
            } else {
                /* DM_LOOP_SOURCE or DM_LOOP_LOOP: honor embedded finite count cleanly */
                if (state->media.loop_count == 0) {
                    can_loop = true;
                } else if (state->media.loop_count > 0) {
                    can_loop = (state->loops_completed + 1 < state->media.loop_count);
                } else if (eff_mode == DM_LOOP_LOOP) {
                    can_loop = true;
                }
            }
            if (can_loop) {
                ++state->loops_completed;
                state->current_frame_idx = 0;
            } else {
                state->finished_segment = true;
                state->elapsed_ms = 0;
                break;
            }
        }
        curr_delay = state->media.frames[state->current_frame_idx].delay_ms;
        if (curr_delay < 16) curr_delay = 80;
        if (curr_delay > 5000) curr_delay = 5000;
    }

    return state->current_frame_idx != old_idx;
}
