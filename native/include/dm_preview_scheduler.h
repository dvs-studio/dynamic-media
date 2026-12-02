#ifndef DM_PREVIEW_SCHEDULER_H
#define DM_PREVIEW_SCHEDULER_H

#include "dm_types.h"

#define DM_SCHEDULER_MAX_QUEUE 2048

typedef struct DmPreviewJob {
    uint64_t request_id;
    uint64_t folder_generation;
    size_t entry_index;
    char file_path[DM_MAX_PATH];
    bool is_selected;
    DmFocusTier focus_tier;
    int32_t max_dim;
    int32_t target_fps;
    int32_t max_duration_ms;
    size_t reserved_bytes;
} DmPreviewJob;

typedef struct DmPreviewScheduler {
    uint64_t folder_generation;
    uint64_t next_request_id;
    int32_t max_concurrent_jobs;
    int32_t active_jobs;
    bool paused_inactive;
    size_t memory_budget_bytes;
    size_t current_memory_bytes;
    size_t reserved_memory_bytes;
    DmPreviewJob queue[DM_SCHEDULER_MAX_QUEUE];
    size_t queue_count;
    size_t rr_cursor;

    /* Focus-zone & adaptive-load diagnostics */
    size_t hot_count;
    size_t warm_count;
    size_t cold_count;
    size_t deferred_count;
    size_t active_playing_count;
    int32_t effective_fps;
    int32_t degrade_level;
    bool degraded_under_load;
    uint64_t cache_hits;
    uint64_t decode_failures;
} DmPreviewScheduler;

void dm_scheduler_init(
    DmPreviewScheduler *sched,
    int32_t max_concurrent_jobs,
    size_t memory_budget_bytes
);

void dm_scheduler_set_limits(
    DmPreviewScheduler *sched,
    int32_t max_concurrent_jobs,
    size_t memory_budget_bytes
);

void dm_scheduler_reset_folder(DmPreviewScheduler *sched, uint64_t new_generation);
void dm_scheduler_set_paused_inactive(DmPreviewScheduler *sched, bool paused);

bool dm_scheduler_enqueue_tiered(
    DmPreviewScheduler *sched,
    size_t entry_index,
    const char *file_path,
    bool is_selected,
    DmFocusTier focus_tier,
    int32_t max_dim,
    int32_t target_fps,
    uint64_t *out_request_id
);

bool dm_scheduler_enqueue(
    DmPreviewScheduler *sched,
    size_t entry_index,
    const char *file_path,
    bool is_selected,
    int32_t max_dim,
    int32_t target_fps,
    uint64_t *out_request_id
);

void dm_scheduler_cancel_entry(DmPreviewScheduler *sched, size_t entry_index);
bool dm_scheduler_pop_next(DmPreviewScheduler *sched, DmPreviewJob *out_job);
void dm_scheduler_job_finished(DmPreviewScheduler *sched);

size_t dm_scheduler_estimate_job_bytes(int32_t max_dim, int32_t target_fps, int32_t max_duration_ms);
void dm_scheduler_release_reservation(DmPreviewScheduler *sched, size_t reserved_bytes);

bool dm_scheduler_should_accept_result(
    const DmPreviewScheduler *sched,
    uint64_t result_folder_gen,
    uint64_t result_request_id,
    const char *result_path,
    uint64_t card_expected_request_id,
    const char *card_current_path
);

size_t dm_scheduler_estimate_media_bytes(const DmDecodedMedia *media);
void dm_scheduler_account_alloc(DmPreviewScheduler *sched, size_t bytes);
void dm_scheduler_account_free(DmPreviewScheduler *sched, size_t bytes);
bool dm_scheduler_over_budget(const DmPreviewScheduler *sched);

void dm_scheduler_update_focus_stats(
    DmPreviewScheduler *sched,
    size_t hot_count,
    size_t warm_count,
    size_t cold_count,
    size_t deferred_count,
    size_t active_playing_count,
    int32_t requested_fps
);

void dm_scheduler_release_card_preview(DmPreviewScheduler *sched, DmCardPreviewState *state);

/* Returns true if current_frame_idx changed and the card needs dirty-rect repaint. */
bool dm_scheduler_step_card_playback(
    DmCardPreviewState *state,
    int64_t delta_ms,
    DmPreviewLoopMode loop_mode
);

bool dm_scheduler_step_card_playback_tiered(
    DmCardPreviewState *state,
    int64_t delta_ms,
    DmPreviewLoopMode loop_mode,
    DmFocusTier tier
);

void dm_scheduler_restart_card_segment(DmCardPreviewState *state);

#endif /* DM_PREVIEW_SCHEDULER_H */
