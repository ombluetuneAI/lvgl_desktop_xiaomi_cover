#define _GNU_SOURCE
#include "fonts.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include <libgen.h>

static const char *const k_font_candidates[] = {
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/opentype/noto/NotoSansCJKsc-Regular.otf",
    "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/truetype/noto/NotoSansSC-Regular.otf",
    "/usr/share/fonts/truetype/noto/NotoSansSC-Regular.ttf",
    "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc",
    "/usr/share/fonts/truetype/wqy/wqy-microhei.ttf",
    "/usr/share/fonts/opentype/source-han-sans/SourceHanSansSC-Regular.otf",
    "/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf",
    "/usr/share/fonts/truetype/droid/DroidSansFallback.ttf",
    "/usr/share/fonts/truetype/arphic/uming.ttc",
    NULL
};

static bool path_is_readable(const char *path)
{
    return path && path[0] && access(path, R_OK) == 0;
}

static void exe_dir(const char *argv0, char *buf, size_t buflen)
{
    buf[0] = '\0';
    char path[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", path, sizeof(path) - 1);
    if(n > 0) {
        path[n] = '\0';
        char *slash = strrchr(path, '/');
        if(slash) {
            *slash = '\0';
            snprintf(buf, buflen, "%s", path);
            return;
        }
    }
    if(argv0 && argv0[0]) {
        char tmp[PATH_MAX];
        snprintf(tmp, sizeof(tmp), "%s", argv0);
        snprintf(buf, buflen, "%s", dirname(tmp));
    }
}

static const char *resolve_font_path(const char *override_path, const char *argv0,
                                     char *scratch, size_t scratch_len)
{
    if(path_is_readable(override_path)) {
        return override_path;
    }

    char dir[PATH_MAX];
    exe_dir(argv0, dir, sizeof(dir));
    if(dir[0]) {
        static const char *local_names[] = {
            "fonts/NotoSansCJK-Regular.ttc",
            "fonts/NotoSansSC-Regular.otf",
            "fonts/NotoSansSC-Regular.ttf",
            "fonts/wqy-microhei.ttc",
            "fonts/wqy-microhei.ttf",
            NULL
        };
        for(int i = 0; local_names[i]; i++) {
            snprintf(scratch, scratch_len, "%s/%s", dir, local_names[i]);
            if(path_is_readable(scratch)) {
                return scratch;
            }
        }
    }

    for(int i = 0; k_font_candidates[i]; i++) {
        if(path_is_readable(k_font_candidates[i])) {
            return k_font_candidates[i];
        }
    }
    return NULL;
}

static lv_font_t *make_ft(const char *path, uint32_t size)
{
    lv_font_t *font = lv_freetype_font_create(path,
                                              LV_FREETYPE_FONT_RENDER_MODE_BITMAP,
                                              size,
                                              LV_FREETYPE_FONT_STYLE_NORMAL);
    if(!font) {
        fprintf(stderr, "lvgl-shell: FreeType failed to load %s at %upx\n", path, size);
    }
    return font;
}

bool shell_fonts_load(shell_fonts_t *out, const char *override_path, const char *argv0)
{
    memset(out, 0, sizeof(*out));

    /* lv_init() already starts FreeType when LV_USE_FREETYPE is enabled. */

    char scratch[PATH_MAX];
    const char *path = resolve_font_path(override_path, argv0, scratch, sizeof(scratch));
    if(path) {
        /* Keep a stable copy of the path; scratch may be reused. */
        out->path = strdup(path);
        out->small = make_ft(out->path, 18);
        out->body  = make_ft(out->path, 22);
        out->title = make_ft(out->path, 26);
        out->clock = make_ft(out->path, 32);
        out->hero  = make_ft(out->path, 40);
        if(out->body && out->title && out->clock) {
            out->cjk = true;
            fprintf(stderr, "lvgl-shell: using CJK font %s\n", out->path);
            return true;
        }
        /* Partial failure: drop what we created and fall back. */
        shell_fonts_unload(out);
        memset(out, 0, sizeof(*out));
        fprintf(stderr, "lvgl-shell: CJK font loaded only partially, falling back\n");
    } else {
        fprintf(stderr,
                "lvgl-shell: no CJK font found (install fonts-noto-cjk or set --font)\n");
    }

    /* Built-in Montserrat has Latin only; Chinese will render as tofu. */
    out->small = (lv_font_t *)&lv_font_montserrat_14;
    out->body  = (lv_font_t *)&lv_font_montserrat_20;
    out->title = (lv_font_t *)&lv_font_montserrat_24;
    out->clock = (lv_font_t *)&lv_font_montserrat_24;
    out->hero  = (lv_font_t *)&lv_font_montserrat_24;
    out->cjk = false;
    return false;
}

void shell_fonts_unload(shell_fonts_t *fonts)
{
    if(!fonts) {
        return;
    }
    if(fonts->cjk) {
        lv_freetype_font_delete(fonts->small);
        lv_freetype_font_delete(fonts->body);
        lv_freetype_font_delete(fonts->title);
        lv_freetype_font_delete(fonts->clock);
        lv_freetype_font_delete(fonts->hero);
    }
    free((void *)fonts->path);
    memset(fonts, 0, sizeof(*fonts));
    /* lv_deinit() tears down FreeType; do not uninit it here. */
}
