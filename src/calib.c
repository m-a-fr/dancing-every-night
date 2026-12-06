#include "calib.h"
#include "config.h"
#include "settings.h"
#include "shapes.h"
#include "ui.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define SCALE_MS     200.0f    /* l'échelle des frappes va de -SCALE_MS (en avance) à +SCALE_MS (en retard) */
#define SCALE_X0     180.0f
#define SCALE_X1     780.0f
#define SCALE_Y      372.0f

void calib_restart(Calib *c) {
    c->phase = CALIB_RUNNING;
    c->beat_ms = 60000.0f / CALIB_BPM;
    c->n = 0;
    c->last_beat = -1;
    c->median_ms = 0.0f;
    c->result_ms = 0;
    c->tap_flash = 10.0f;
    c->time_ms = -(float)CALIB_LEAD_IN_MS;
    audio_set_calibration(&c->audio, 0);   /* horloge brute : c'est elle qu'on mesure */
    audio_start(&c->audio, CALIB_BPM, 0, CALIB_LEAD_IN_MS);
}

void calib_start(Calib *c, Sfx *sfx) {
    *c = (Calib){0};
    audio_init(&c->audio, NULL);   /* pas de piste : métronome, un clic par temps calé à l'échantillon */
    if (sfx) audio_attach_sfx(&c->audio, sfx);
    calib_restart(c);
}

void calib_stop(Calib *c) {
    audio_shutdown(&c->audio);
}

static int cmp_float(const void *a, const void *b) {
    float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}

static float median(const float *v, int n) {
    float s[CALIB_TAPS];
    for (int i = 0; i < n; i++) s[i] = v[i];
    qsort(s, (size_t)n, sizeof s[0], cmp_float);
    return n % 2 ? s[n / 2] : 0.5f * (s[n / 2 - 1] + s[n / 2]);
}

static void finish(Calib *c) {
    audio_set_paused(&c->audio, true);   /* plus de clic ; les bruitages du menu restent audibles */
    if (c->n < CALIB_MIN_TAPS) { c->phase = CALIB_FAILED; return; }
    c->median_ms = median(c->err, c->n);
    c->result_ms = settings_clamp_offset(-(int)lroundf(c->median_ms));
    c->phase = CALIB_RESULT;
}

void calib_update(Calib *c, const Input *in, float dt) {
    c->tap_flash += dt;
    if (c->phase != CALIB_RUNNING) return;
    if (c->audio.dev) c->time_ms = audio_song_time_ms(&c->audio);
    else              c->time_ms += dt * 1000.0f;   /* sans son : la mesure n'a pas de sens, mais l'écran avance */

    if (in->pressed[BTN_CROSS] && c->time_ms > -c->beat_ms * 0.5f) {
        int beat = (int)lroundf(c->time_ms / c->beat_ms);
        float err = c->time_ms - (float)beat * c->beat_ms;
        bool measured = beat >= CALIB_COUNT_IN && beat < CALIB_COUNT_IN + CALIB_TAPS;
        if (measured && beat != c->last_beat && fabsf(err) < c->beat_ms * 0.4f && c->n < CALIB_TAPS) {
            c->err[c->n++] = err;
            c->last_beat = beat;
            c->tap_flash = 0.0f;
        }
    }
    if (c->time_ms > ((float)(CALIB_COUNT_IN + CALIB_TAPS) - 0.5f) * c->beat_ms) finish(c);
}

/* ---------------------------------------------------------------- Dessin */

static float scale_x(float ms) {
    if (ms < -SCALE_MS) ms = -SCALE_MS;
    if (ms > SCALE_MS) ms = SCALE_MS;
    return SCALE_X0 + (ms + SCALE_MS) / (2.0f * SCALE_MS) * (SCALE_X1 - SCALE_X0);
}

static void label(const Font *f, SDL_Renderer *r, FontFace face, float x, float cy, TextAlign al, SDL_Color c,
                  const char *text) {
    font_draw(f, r, face, x, cy - font_cap_height(f, face) * 0.5f, al, c, text);
}

/* Grand texte centré, dans une police dessinée à 96 px (nette) : sc = taille relative à l'ancien titre agrandi (1 = 46 px) */
static void big(const Font *f, SDL_Renderer *r, float x, float cy, float sc, SDL_Color c, const char *text) {
    sc *= 46.0f / 96.0f;
    font_draw_ex(f, r, FONT_AH_BIG, x, cy - font_cap_height(f, FONT_AH_BIG) * sc * 0.5f, ALIGN_CENTER, sc, c, UI_NONE, text);
}

/* Échelle des frappes : EARLY (menthe) à gauche, LATE (lilas) à droite, 0 au milieu ; un trait par frappe, la dernière en ivoire */
static void draw_scale(const Calib *c, SDL_Renderer *r, const Font *font) {
    ui_panel(r, (SDL_FRect){SCALE_X0 - 24.0f, SCALE_Y - 34.0f, SCALE_X1 - SCALE_X0 + 48.0f, 68.0f}, 4.0f, ui_alpha(AH_PANEL, 220),
             UI_NONE, 0.0f);
    shapes_thick_line(r, SCALE_X0, SCALE_Y, scale_x(0.0f), SCALE_Y, 2.0f, ui_alpha(AH_MINT, 110));
    shapes_thick_line(r, scale_x(0.0f), SCALE_Y, SCALE_X1, SCALE_Y, 2.0f, ui_alpha(AH_LILAC, 110));
    shapes_thick_line(r, scale_x(0.0f), SCALE_Y - 22.0f, scale_x(0.0f), SCALE_Y + 22.0f, 2.0f, ui_alpha(AH_IVORY, 190));
    for (int ms = -150; ms <= 150; ms += 50)
        if (ms) shapes_thick_line(r, scale_x((float)ms), SCALE_Y - 6.0f, scale_x((float)ms), SCALE_Y + 6.0f, 2.0f,
                                  ui_alpha(AH_IVORY, 90));
    label(font, r, FONT_CARD_BOLD, SCALE_X0, SCALE_Y + 52.0f, ALIGN_LEFT, AH_MINT, "EARLY");
    label(font, r, FONT_CARD_BOLD, scale_x(0.0f), SCALE_Y + 52.0f, ALIGN_CENTER, AH_MUTED, "0");
    label(font, r, FONT_CARD_BOLD, SCALE_X1, SCALE_Y + 52.0f, ALIGN_RIGHT, AH_LILAC, "LATE");
    for (int i = 0; i < c->n; i++) {
        bool last = (i == c->n - 1) && c->phase == CALIB_RUNNING;
        float x = scale_x(c->err[i]), h = last ? 26.0f : 18.0f;
        SDL_Color col = c->err[i] < 0.0f ? AH_MINT : AH_LILAC;
        shapes_thick_line(r, x, SCALE_Y - h, x, SCALE_Y + h, last ? 5.0f : 3.0f, last ? AH_IVORY : ui_alpha(col, 220));
    }
    if (c->phase == CALIB_RESULT) {   /* médiane : le retard mesuré */
        float x = scale_x(c->median_ms);
        shapes_thick_line(r, x, SCALE_Y - 30.0f, x, SCALE_Y + 30.0f, 5.0f, AH_IVORY);
    }
}

/* Le fond (ville sombre) et l'en-tête sont dessinés par l'appelant (game.c) */
void calib_draw(const Calib *c, SDL_Renderer *r, const Font *font, const Sprites *sprites, int current_ms) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    label(font, r, FONT_CARD, 34.0f, 84.0f, ALIGN_LEFT, AH_MUTED, "Tap on each click.  \xC2\xB7  Listen, don't watch.");

    char buf[48];
    const float cx = SCREEN_W * 0.5f, cy = 238.0f;
    if (c->phase == CALIB_RUNNING) {
        int beat = (int)floorf(c->time_ms / c->beat_ms + 0.5f);
        if (beat < CALIB_COUNT_IN) {   /* décompte (non mesuré) : seul moment où l'écran suit le temps */
            if (beat < 0) snprintf(buf, sizeof buf, "READY");
            else          snprintf(buf, sizeof buf, "%d", CALIB_COUNT_IN - beat);
            big(font, r, cx, cy, 2.2f, AH_IVORY, buf);
        } else {
            snprintf(buf, sizeof buf, "%d / %d", c->n, CALIB_TAPS);
            float pop = c->tap_flash < 0.15f ? 1.0f - c->tap_flash / 0.15f : 0.0f;
            big(font, r, cx, cy, 2.2f * (1.0f + 0.08f * pop), pop > 0.0f ? AH_IVORY : AH_MINT, buf);
        }
        draw_scale(c, r, font);
    } else if (c->phase == CALIB_RESULT) {
        label(font, r, FONT_CARD_BOLD, cx, 170.0f, ALIGN_CENTER, AH_MUTED, "SUGGESTED AUDIO OFFSET");
        snprintf(buf, sizeof buf, "%+d MS", c->result_ms);
        big(font, r, cx, cy, 2.2f, AH_MINT, buf);
        snprintf(buf, sizeof buf, "CURRENT %+d MS  \xC2\xB7  %d TAPS", current_ms, c->n);
        label(font, r, FONT_CARD, cx, 306.0f, ALIGN_CENTER, AH_MUTED, buf);
        draw_scale(c, r, font);
    } else {
        big(font, r, cx, cy, 1.6f, AH_ERR, "NOT ENOUGH TAPS");
        snprintf(buf, sizeof buf, "%d / %d TAPS ON TIME  \xC2\xB7  TRY AGAIN", c->n, CALIB_MIN_TAPS);
        label(font, r, FONT_CARD, cx, 306.0f, ALIGN_CENTER, AH_MUTED, buf);
    }

    const float hy = SCREEN_H - 26.0f;
    float x = 34.0f;
    if (c->phase == CALIB_RUNNING) {
        x = ui_button_hint_pop(r, font, sprites, x, hy, (const Button[]){BTN_CROSS}, 1, "TAP") + 18.0f;
    } else {
        if (c->phase == CALIB_RESULT)
            x = ui_button_hint_pop(r, font, sprites, x, hy, (const Button[]){BTN_CROSS}, 1, "APPLY") + 18.0f;
        x = ui_button_hint_pop(r, font, sprites, x, hy, (const Button[]){BTN_TRIANGLE}, 1, "RETRY") + 18.0f;
    }
    ui_button_hint_pop(r, font, sprites, x, hy, (const Button[]){BTN_CIRCLE}, 1, "CANCEL");
}
