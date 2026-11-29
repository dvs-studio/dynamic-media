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
    if (max_concurrent_jobs > 6) max_concurrent_jobs = 6;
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
}

void dm_scheduler_set_paused_inactive(DmPreviewScheduler *sched, bool paused) {
    if (!sched) return;
    sched->paused_inactive = paused;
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

    /* Deduplicate pending request for the same entry/path */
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
        /* Evict lowest-priority trailing non-selected item to make room for selection */
        size_t evict_idx = sched->queue_count - 1;
        memmove(&sched->queue[evict_idx], &sched->queue[evict_idx + 1], 0);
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
    if (sched->current_memory_bytes >= sched->memory_budget_bytes) {
        return false;
    }

    /* Pick first selected job matching current folder_generation; else FIFO visible item */
    size_t pick = (size_t)-1;
    for (size_t i = 0; i < sched->queue_count; ++i) {
        if (sched->queue[i].folder_generation != sched->folder_generation) {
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

    if (pick == (size_t)-1) {
        sched->queue_count = 0;
        return false;
    }

    *out_job = sched->queue[pick];
    if (pick + 1 < sched->queue_count) {
        memmove(
            &sched->queue[pick],
            &sched->queue[pick + 1],
            (sched->queue_count - pick - 1) * sizeof(DmPreviewJob)
        );
    }
    --sched->queue_count;
    ++sched->active_jobs;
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
    size_t bytes = dm_scheduler_estimate_media_bytes(&state->media);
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
    state->loops_completed = 0;
}

bool dm_scheduler_step_card_playback(
    DmCardPreviewState *state,
    int64_t delta_ms,
    bool loop_animated_images
) {
    if (!state || !state->ready || state->finished_segment ||
        state->media.frame_count <= 1 || !state->media.frames || delta_ms <= 0) {
        return false;
    }

    size_t old_idx = state->current_frame_idx;
    state->elapsed_ms += delta_ms;

    if (state->media.kind == DM_MEDIA_VIDEO) {
        /* Video contract: hard stop & hold at end of 5-second silent segment; NEVER loop */
        if (state->elapsed_ms >= DM_GALLERY_PREVIEW_MAX_MS) {
            state->current_frame_idx = state->media.frame_count - 1;
            state->finished_segment = true;
            return state->current_frame_idx != old_idx;
        }
        while (state->current_frame_idx + 1 < state->media.frame_count) {
            int64_t next_pts = state->media.frames[state->current_frame_idx + 1].pts_ms;
            if (next_pts <= 0) {
                /* Fallback accumulate via delay_ms if pts_ms == 0 */
                int64_t acc = 0;
                for (size_t k = 0; k <= state->current_frame_idx; ++k) {
                    int32_t d = state->media.frames[k].delay_ms > 0 ? state->media.frames[k].delay_ms : 33;
                    acc += d;
                }
                next_pts = acc;
            }
            if (next_pts <= state->elapsed_ms && next_pts <= DM_GALLERY_PREVIEW_MAX_MS) {
                ++state->current_frame_idx;
            } else {
                break;
            }
        }
        if (state->current_frame_idx + 1 >= state->media.frame_count) {
            const DmFrame *last = &state->media.frames[state->media.frame_count - 1];
            int64_t end_ms = last->pts_ms + (last->delay_ms > 0 ? last->delay_ms : 33);
            if (state->elapsed_ms >= end_ms) {
                state->finished_segment = true;
            }
        }
        return state->current_frame_idx != old_idx;
    }

    /* Animated images (GIF / WebP / APNG) */
    int32_t curr_delay = state->media.frames[state->current_frame_idx].delay_ms;
    if (curr_delay < 16) curr_delay = 80;

    /* Drop late frames gracefully without runaway lag */
    if (state->elapsed_ms > (int64_t)curr_delay * 4 && state->elapsed_ms > 500) {
        state->elapsed_ms = curr_delay;
    }

    while (state->elapsed_ms >= curr_delay) {
        state->elapsed_ms -= curr_delay;
        if (state->current_frame_idx + 1 < state->media.frame_count) {
            ++state->current_frame_idx;
        } else {
            bool can_loop = loop_animated_images &&
                (state->media.loop_count == 0 ||
                 (state->media.loop_count > 0 && state->loops_completed + 1 < state->media.loop_count));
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
    }

    return state->current_frame_idx != old_idx;
}
