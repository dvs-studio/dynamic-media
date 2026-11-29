#include "dm_paths.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    assert(dm_detect_media_kind("clip.mp4") == DM_MEDIA_VIDEO);
    assert(dm_detect_media_kind("render.MOV") == DM_MEDIA_VIDEO);
    assert(dm_detect_media_kind("anim.gif") == DM_MEDIA_GIF);
    assert(dm_detect_media_kind("sprite.WEBP") == DM_MEDIA_WEBP);
    assert(dm_detect_media_kind("frame.png") == DM_MEDIA_PNG);
    assert(dm_detect_media_kind("notes.txt") == DM_MEDIA_UNKNOWN);
    assert(dm_detect_media_kind("") == DM_MEDIA_UNKNOWN);

    assert(strcmp(dm_media_kind_label(DM_MEDIA_VIDEO), "VIDEO") == 0);
    assert(strcmp(dm_media_kind_label(DM_MEDIA_WEBP), "WEBP") == 0);

    char norm[DM_MAX_PATH];
    assert(dm_normalize_path("\"C:/Assets/Renders/\"", norm, sizeof(norm)));
#ifdef _WIN32
    assert(strcmp(norm, "C:\\Assets\\Renders") == 0);
#else
    assert(strcmp(norm, "C:/Assets/Renders") == 0);
#endif

    char base[DM_MAX_PATH];
    assert(dm_path_basename(norm, base, sizeof(base)));
    assert(strcmp(base, "Renders") == 0);

    char joined[DM_MAX_PATH];
    assert(dm_path_join(norm, "hero.webp", joined, sizeof(joined)));

    char thumb_a[64];
    char thumb_b[64];
    assert(dm_make_thumb_filename("C:/Assets/Hero.png", thumb_a, sizeof(thumb_a)));
    assert(dm_make_thumb_filename("C:/Assets/Hero.png", thumb_b, sizeof(thumb_b)));
    assert(strcmp(thumb_a, thumb_b) == 0);
    assert(strstr(thumb_a, ".dmthumb") != NULL);

    printf("test_paths_and_formats: PASSED\n");
    return 0;
}
