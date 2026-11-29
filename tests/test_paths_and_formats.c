#include "dm_paths.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DM_CHECK(cond)                                                          \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "CHECK FAILED (%s:%d): %s\n", __FILE__, __LINE__,   \
                    #cond);                                                     \
            return 1;                                                           \
        }                                                                       \
    } while (0)

int main(void) {
    DM_CHECK(dm_detect_media_kind("clip.mp4") == DM_MEDIA_VIDEO);
    DM_CHECK(dm_detect_media_kind("render.MOV") == DM_MEDIA_VIDEO);
    DM_CHECK(dm_detect_media_kind("anim.gif") == DM_MEDIA_GIF);
    DM_CHECK(dm_detect_media_kind("sprite.WEBP") == DM_MEDIA_WEBP);
    DM_CHECK(dm_detect_media_kind("frame.png") == DM_MEDIA_PNG);
    DM_CHECK(dm_detect_media_kind("notes.txt") == DM_MEDIA_UNKNOWN);
    DM_CHECK(dm_detect_media_kind("") == DM_MEDIA_UNKNOWN);

    DM_CHECK(strcmp(dm_media_kind_label(DM_MEDIA_VIDEO), "VIDEO") == 0);
    DM_CHECK(strcmp(dm_media_kind_label(DM_MEDIA_WEBP), "WEBP") == 0);

    char norm[DM_MAX_PATH];
    DM_CHECK(dm_normalize_path("\"C:/Assets/Renders/\"", norm, sizeof(norm)));
#ifdef _WIN32
    DM_CHECK(strcmp(norm, "C:\\Assets\\Renders") == 0);
#else
    DM_CHECK(strcmp(norm, "C:/Assets/Renders") == 0);
#endif

    char base[DM_MAX_PATH];
    DM_CHECK(dm_path_basename(norm, base, sizeof(base)));
    DM_CHECK(strcmp(base, "Renders") == 0);

    char joined[DM_MAX_PATH];
    DM_CHECK(dm_path_join(norm, "hero.webp", joined, sizeof(joined)));

    char thumb_a[64];
    char thumb_b[64];
    DM_CHECK(dm_make_thumb_filename("C:/Assets/Hero.png", thumb_a, sizeof(thumb_a)));
    DM_CHECK(dm_make_thumb_filename("C:/Assets/Hero.png", thumb_b, sizeof(thumb_b)));
    DM_CHECK(strcmp(thumb_a, thumb_b) == 0);
    DM_CHECK(strstr(thumb_a, ".dmthumb") != NULL);

    printf("test_paths_and_formats: PASSED\n");
    return 0;
}
