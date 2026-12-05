#include "settings.h"
#include "config.h"
#include "files.h"
#include <stdio.h>
#include <string.h>
#include <stdbool.h>


#define SETTINGS_FILE SAVE_DIR "settings.txt"

static const char *const KEY_NAMES[KEY_ACTION_COUNT] = { "UP", "LEFT", "DOWN", "TRIANGLE", "CIRCLE", "CROSS", "SCRATCH" };

int settings_clamp_offset(int ms) {
    return ms < SETTINGS_OFFSET_MIN ? SETTINGS_OFFSET_MIN : ms > SETTINGS_OFFSET_MAX ? SETTINGS_OFFSET_MAX : ms;
}

#ifdef LEGACY_SAVE_DIR
static void copy_file(const char *src, const char *dst) {
    FILE *in = fopen(src, "rb");
    if (!in) return;
    FILE *out = fopen(dst, "wb");
    if (out) {
        char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, in)) > 0) fwrite(buf, 1, n, out);
        fclose(out);
    }
    fclose(in);
}
#endif

void settings_migrate_legacy(void) {
#ifdef LEGACY_SAVE_DIR
    static const char *const FILES[] = { "settings.txt", "scores_v2.txt" };
    for (size_t i = 0; i < sizeof FILES / sizeof FILES[0]; i++) {
        char src[128], dst[128];
        snprintf(src, sizeof src, "%s%s", LEGACY_SAVE_DIR, FILES[i]);
        snprintf(dst, sizeof dst, "%s%s", SAVE_DIR, FILES[i]);
        FILE *f = fopen(dst, "r");
        if (f) { fclose(f); continue; }   /* déjà là : on n'écrase jamais */
        files_mkdir(SAVE_DIR);
        copy_file(src, dst);
    }
#endif
}

void settings_load(Settings *s) {
    *s = (Settings){ .audio_offset_ms = 0, .update_check = 1, .note_style = 1, .music_vol = 10, .sfx_vol = 10, .voice_vol = 10 };
    for (int i = 0; i < KEY_ACTION_COUNT; i++) s->keys[i] = input_default_key((KeyAction)i);
    FILE *f = fopen(SETTINGS_FILE, "r");
    if (!f) return;
    char line[256];
    int v;
    char name[16];
    while (fgets(line, sizeof line, f))
    {
        const bool song = !strncmp(line, "LAST_SONG ", 10), diff = !strncmp(line, "LAST_DIFF ", 10);
        if (song || diff) {   /* le reste de la ligne : un nom peut contenir des espaces */
            line[strcspn(line, "\r\n")] = '\0';
            if (song) snprintf(s->last_song, sizeof s->last_song, "%s", line + 10);
            else snprintf(s->last_diff, sizeof s->last_diff, "%s", line + 10);
        }
        else if (sscanf(line, "KEY_%15s %d", name, &v) == 2) {
            for (int i = 0; i < KEY_ACTION_COUNT; i++)
                if (!strcmp(name, KEY_NAMES[i]) && v > 0 && v < 512 && !input_key_reserved(v)) s->keys[i] = v;
        }
        else if (sscanf(line, "BUTTON_STYLE %d", &v) == 1) s->button_style = v < 0 || v > 3 ? 0 : v;
        else if (sscanf(line, "AUDIO_OFFSET_MS %d", &v) == 1) s->audio_offset_ms = settings_clamp_offset(v);
        else if (sscanf(line, "UPDATE_CHECK %d", &v) == 1) s->update_check = v != 0;
        else if (sscanf(line, "MUSIC_VOL %d", &v) == 1) s->music_vol = v < 0 ? 0 : v > 10 ? 10 : v;
        else if (sscanf(line, "SFX_VOL %d", &v) == 1) s->sfx_vol = v < 0 ? 0 : v > 10 ? 10 : v;
        else if (sscanf(line, "VOICE_VOL %d", &v) == 1) s->voice_vol = v < 0 ? 0 : v > 10 ? 10 : v;
        else if (sscanf(line, "TUTORIAL_SEEN %d", &v) == 1) s->tutorial_seen = v != 0;
        else if (sscanf(line, "SONG_SORT %d", &v) == 1) s->song_sort = v < 0 || v > 3 ? 0 : v;
        else if (sscanf(line, "NOTE_STYLE %d", &v) == 1) s->note_style = v < 0 ? 0 : v > 3 ? 3 : v;
    }
    fclose(f);
}

void settings_save(const Settings *s) {
    files_mkdir(SAVE_DIR);
    FILE *f = fopen(SETTINGS_FILE, "w");
    if (!f) { fprintf(stderr, "settings: impossible d'écrire %s\n", SETTINGS_FILE); return; }
    fprintf(f, "AUDIO_OFFSET_MS %d\nUPDATE_CHECK %d\nNOTE_STYLE %d\nSONG_SORT %d\nTUTORIAL_SEEN %d\n", s->audio_offset_ms, s->update_check ? 1 : 0, s->note_style, s->song_sort,
            s->tutorial_seen);
    fprintf(f, "MUSIC_VOL %d\nSFX_VOL %d\nVOICE_VOL %d\n", s->music_vol, s->sfx_vol, s->voice_vol);
    fprintf(f, "BUTTON_STYLE %d\n", s->button_style);
    if (s->last_song[0]) fprintf(f, "LAST_SONG %s\nLAST_DIFF %s\n", s->last_song, s->last_diff);
    for (int i = 0; i < KEY_ACTION_COUNT; i++) fprintf(f, "KEY_%s %d\n", KEY_NAMES[i], s->keys[i]);
    fclose(f);
}
