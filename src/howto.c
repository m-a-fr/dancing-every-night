#include "howto.h"
#include "config.h"
#include "shapes.h"
#include "ui.h"
#include <math.h>
#include <stdio.h>

#define TUTO_PASSED_MS 900.0f    /* « GREAT! » avant la suite */
#define TUTO_RETRY_MS  1400.0f   /* « ALMOST » avant de rejouer l'essai */
#define TUTO_END_MS    450.0f    /* après la dernière note : le jugement reste lisible */
#define TUTO_READ_MS   1200.0f   /* délai de lecture avant la première note d'une étape */

/* Mini-cartes (ms, triées par temps) : partie guidée puis essai en rythme, pour chaque étape */
static const Note TAP_GUIDED[] = {
    { .time_ms = 0,   .lane = BTN_CROSS, .type = NOTE_TAP },
    { .time_ms = 900, .lane = BTN_UP,    .type = NOTE_TAP },
};
static const Note TAP_PRACTICE[] = {
    { .time_ms = 0,    .lane = BTN_CROSS,    .type = NOTE_TAP },
    { .time_ms = 700,  .lane = BTN_TRIANGLE, .type = NOTE_TAP },
    { .time_ms = 1400, .lane = BTN_UP,       .type = NOTE_TAP },
    { .time_ms = 2100, .lane = BTN_DOWN,     .type = NOTE_TAP },
    { .time_ms = 2800, .lane = BTN_CIRCLE,   .type = NOTE_TAP },
    { .time_ms = 3500, .lane = BTN_LEFT,     .type = NOTE_TAP },
};
static const Note HOLD_GUIDED[] = {
    { .time_ms = 0, .lane = BTN_CIRCLE, .type = NOTE_HOLD, .duration_ms = 1200 },
};
static const Note HOLD_PRACTICE[] = {
    { .time_ms = 0,    .lane = BTN_TRIANGLE, .type = NOTE_HOLD, .duration_ms = 900 },
    { .time_ms = 1800, .lane = BTN_LEFT,     .type = NOTE_HOLD, .duration_ms = 900 },
};
static const Note DOUBLE_GUIDED[] = {
    { .time_ms = 0, .lane = BTN_LEFT, .lane2 = BTN_CIRCLE, .type = NOTE_DOUBLE },
};
static const Note DOUBLE_PRACTICE[] = {
    { .time_ms = 0,    .lane = BTN_UP,   .lane2 = BTN_TRIANGLE, .type = NOTE_DOUBLE },
    { .time_ms = 900,  .lane = BTN_DOWN, .lane2 = BTN_CROSS,    .type = NOTE_DOUBLE },
    { .time_ms = 1800, .lane = BTN_LEFT, .lane2 = BTN_CIRCLE,   .type = NOTE_DOUBLE },
};
static const Note SCRATCH_GUIDED[] = {
    { .time_ms = 0, .type = NOTE_SCRATCH },
};
static const Note SCRATCH_PRACTICE[] = {
    { .time_ms = 0,    .type = NOTE_SCRATCH },
    { .time_ms = 900,  .lane = BTN_CROSS, .type = NOTE_TAP },
    { .time_ms = 1800, .type = NOTE_SCRATCH, .scratch_ccw = true },
};

#define N(a) ((int)(sizeof a / sizeof a[0]))
static const struct { const Note *guided, *practice; int n_guided, n_practice; const char *title; } STEPS[HOWTO_STEPS] = {
    { TAP_GUIDED,     TAP_PRACTICE,     N(TAP_GUIDED),     N(TAP_PRACTICE),     "TAP" },
    { HOLD_GUIDED,    HOLD_PRACTICE,    N(HOLD_GUIDED),    N(HOLD_PRACTICE),    "HOLD" },
    { DOUBLE_GUIDED,  DOUBLE_PRACTICE,  N(DOUBLE_GUIDED),  N(DOUBLE_PRACTICE),  "DOUBLE" },
    { SCRATCH_GUIDED, SCRATCH_PRACTICE, N(SCRATCH_GUIDED), N(SCRATCH_PRACTICE), "SCRATCH" },
};

static void load(Tutorial *t) {
    if (t->loaded) rhythm_shutdown(&t->rh);
    const int s = t->step;
    rhythm_init_demo(&t->rh, t->practice ? STEPS[s].practice : STEPS[s].guided,
                     t->practice ? STEPS[s].n_practice : STEPS[s].n_guided);
    t->loaded = t->rh.chart_loaded;
    t->rh.wait_notes = !t->practice;
    if (!t->practice) t->rh.song_time_ms -= TUTO_READ_MS;   /* le temps de lire la consigne */
    t->phase = TUTO_PLAY;
    t->phase_ms = 0.0f;
}

void howto_start(Tutorial *t, int step) {
    t->step = step;
    t->practice = false;
    load(t);
}

void howto_stop(Tutorial *t) {
    if (t->loaded) rhythm_shutdown(&t->rh);
    t->loaded = false;
}

bool howto_update(Tutorial *t, const Input *in, float dt) {
    if (!t->loaded) return true;   /* mini-carte impossible à charger (mémoire) : on passe l'étape */
    rhythm_update(&t->rh, in, dt);
    t->phase_ms += dt * 1000.0f;
    const RhythmState *rh = &t->rh;
    if (t->phase == TUTO_PLAY) {
        bool done = rh->song_time_ms > rh->song_end_ms + TUTO_END_MS;
        for (int i = 0; done && i < rh->chart.note_count; i++)
            if (!rh->note_runtime[i].judged || rh->note_runtime[i].hold_active) done = false;
        if (done) {
            t->phase = rh->judgment_count[JUDGE_MISS] ? TUTO_RETRY : TUTO_PASSED;
            t->phase_ms = 0.0f;
        }
    } else if (t->phase == TUTO_RETRY && t->phase_ms >= TUTO_RETRY_MS) {
        load(t);
    } else if (t->phase == TUTO_PASSED && t->phase_ms >= TUTO_PASSED_MS) {
        if (t->practice) return true;
        t->practice = true;
        load(t);
    }
    return false;
}

/* Consigne de l'étape : une ligne sur la règle, adaptée au style de boutons pour la scratch */
static const char *explain(int step, const Sprites *s, char *buf, size_t n) {
    switch (step) {
    case 0: return "Press a note's button when it reaches its target.";
    case 1: return "Press as the note arrives, keep holding until its tail ends.";
    case 2: return "Two notes joined by a bar: press both buttons together.";
    default:
        if (s->glyphs == GLYPH_KEYS) { snprintf(buf, n, "When the blue ring reaches the targets, press %s.", s->scratch_key); return buf; }
        return s->glyphs == GLYPH_XBOX ? "When the blue ring reaches the targets: flick a stick, or LB / RB."
                                       : "When the blue ring reaches the targets: flick a stick, or L / R.";
    }
}

/* Texte centré en (cx, cy) : milieu des capitales */
static void mid(const Font *f, SDL_Renderer *r, FontFace face, float cx, float cy, SDL_Color c, const char *text) {
    font_draw(f, r, face, cx, cy - (float)font_cap_height(f, face) * 0.5f, ALIGN_CENTER, c, text);
}

/* Halo qui bat autour d'une cible à jouer */
static void target_halo(SDL_Renderer *r, Button lane, float time) {
    float x, y;
    rhythm_lane_target(lane, &x, &y);
    const float pulse = 0.5f + 0.5f * sinf(time * 7.0f);
    shapes_circle_outline(r, x, y, 44.0f + 8.0f * pulse, 3.0f, ui_alpha(AH_IVORY, (Uint8)(110 + 130 * pulse)));
}

/* Ce que le joueur doit faire maintenant, au centre de l'écran : la cible à frapper et un mot */
static void draw_prompt(const Tutorial *t, SDL_Renderer *r, const Font *font, const Sprites *s, float time) {
    const RhythmState *rh = &t->rh;
    const float cx = SCREEN_W * 0.5f, cy = SCREEN_H * 0.5f;
    int held = -1;
    for (int i = 0; i < rh->chart.note_count; i++)
        if (rh->note_runtime[i].hold_active) held = i;
    if (held >= 0) {
        const Note *n = &rh->chart.notes[held];
        target_halo(r, n->lane, time);
        sprite_draw_target(s, r, n->lane, cx, cy - 14.0f, 255);
        mid(font, r, FONT_AH_ROW, cx, cy + 30.0f, AH_MINT, "KEEP HOLDING");
        return;
    }
    if (!rh->waiting) return;
    const Note *n = &rh->chart.notes[rh->waiting - 1];
    const NoteRuntime *nr = &rh->note_runtime[rh->waiting - 1];
    char buf[48];
    const char *label;
    if (n->type == NOTE_SCRATCH) {
        if (s->glyphs == GLYPH_KEYS) { snprintf(buf, sizeof buf, "PRESS %s", s->scratch_key); label = buf; }
        else label = s->glyphs == GLYPH_XBOX ? "FLICK A STICK OR PRESS LB / RB" : "FLICK A STICK OR PRESS L / R";
        mid(font, r, FONT_AH_ROW, cx, cy, AH_MINT, label);
        return;
    }
    if (n->type == NOTE_DOUBLE) {
        if (!nr->a_hit) target_halo(r, n->lane, time);
        if (!nr->b_hit) target_halo(r, n->lane2, time);
        sprite_draw_target(s, r, n->lane, cx - 34.0f, cy - 14.0f, nr->a_hit ? 110 : 255);
        mid(font, r, FONT_AH_ROW, cx, cy - 14.0f, AH_IVORY, "+");
        sprite_draw_target(s, r, n->lane2, cx + 34.0f, cy - 14.0f, nr->b_hit ? 110 : 255);
        label = "PRESS BOTH";
    } else {
        target_halo(r, n->lane, time);
        sprite_draw_target(s, r, n->lane, cx, cy - 14.0f, 255);
        label = n->type == NOTE_HOLD ? "PRESS AND HOLD" : "PRESS";
    }
    mid(font, r, FONT_AH_ROW, cx, cy + 30.0f, AH_MINT, label);
}

void howto_draw(const Tutorial *t, SDL_Renderer *r, const Font *font, const Sprites *s, float time) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    ui_veil_radial(r);
    if (t->loaded) rhythm_draw(&t->rh, r, font, s, NULL, NULL, -1, false, 0);

    /* consigne en haut, entre les deux cibles du haut */
    char title[48], buf[96];
    snprintf(title, sizeof title, "%d / %d   %s", t->step + 1, HOWTO_STEPS, STEPS[t->step].title);
    ui_panel(r, (SDL_FRect){ 190.0f, 12.0f, 580.0f, 94.0f }, 6.0f, ui_alpha(AH_NIGHT, 200), UI_NONE, 0.0f);
    font_draw(font, r, FONT_AH_ROW, SCREEN_W * 0.5f, 22.0f, ALIGN_CENTER, AH_MINT, title);
    font_draw(font, r, FONT_CARD, SCREEN_W * 0.5f, 54.0f, ALIGN_CENTER, AH_IVORY, explain(t->step, s, buf, sizeof buf));
    font_draw(font, r, FONT_CARD, SCREEN_W * 0.5f, 78.0f, ALIGN_CENTER, AH_MUTED,
              t->practice ? "Now in rhythm: the notes no longer wait." : "Each note waits for you on its target.");

    if (t->phase == TUTO_PLAY) draw_prompt(t, r, font, s, time);
    else if (t->phase == TUTO_PASSED)
        mid(font, r, FONT_AH_TITLE, SCREEN_W * 0.5f, SCREEN_H * 0.5f, AH_MINT,
                             t->practice ? "GREAT!" : "NICE!");
    else {
        bool tail = false;   /* une note tenue lâchée trop tôt : le dire, c'est l'erreur la plus fréquente */
        for (int i = 0; i < t->rh.chart.note_count; i++) tail = tail || t->rh.note_runtime[i].hold_broken;
        mid(font, r, FONT_AH_ROW, SCREEN_W * 0.5f, SCREEN_H * 0.5f - 14.0f, AH_LILAC, "ALMOST! TRY AGAIN");
        mid(font, r, FONT_CARD, SCREEN_W * 0.5f, SCREEN_H * 0.5f + 16.0f, AH_IVORY,
            tail ? "Keep the button down until the tail ends." : "Press as each note reaches its target.");
    }

    /* en bas au centre : les arcs passent dans les coins */
    const Button start = BTN_START;
    const float w = ui_button_hint_pop_width(font, s, &start, 1, "SKIP");
    ui_button_hint_pop(r, font, s, (SCREEN_W - w) * 0.5f, SCREEN_H - 26.0f, &start, 1, "SKIP");
}

void howto_draw_calib(SDL_Renderer *r, const Font *font, const Sprites *sprites, float time) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    const float px = SCREEN_W - 32.0f - 480.0f, py = 136.0f, pw = 480.0f, ph = 272.0f;
    font_draw(font, r, FONT_AH_ROW, 42.0f, 150.0f, ALIGN_LEFT, AH_MINT, "SET YOUR AUDIO TIMING");
    font_draw(font, r, FONT_CARD, 42.0f, 184.0f, ALIGN_LEFT, AH_IVORY, "Speakers and headphones add a delay.");
    font_draw(font, r, FONT_CARD, 42.0f, 210.0f, ALIGN_LEFT, AH_IVORY, "Tap along a click for 15 seconds");
    font_draw(font, r, FONT_CARD, 42.0f, 236.0f, ALIGN_LEFT, AH_IVORY, "so that your hits are judged fairly.");
    font_draw(font, r, FONT_CARD, 42.0f, 292.0f, ALIGN_LEFT, AH_MUTED, "You can do it later: OPTIONS > CALIBRATE.");
    {   /* la règle de la calibration : frappes en avance (menthe) et en retard (lilas) autour du temps juste */
        ui_panel(r, (SDL_FRect){px, py, pw, ph}, 4.0f, ui_alpha(AH_PANEL, 224), UI_NONE, 0.0f);
        const float cx = px + pw * 0.5f, half = 150.0f, cy = py + ph * 0.5f;
        shapes_thick_line(r, cx - half, cy, cx, cy, 2.0f, ui_alpha(AH_MINT, 110));
        shapes_thick_line(r, cx, cy, cx + half, cy, 2.0f, ui_alpha(AH_LILAC, 110));
        for (int k = -3; k <= 3; k++)
            if (k) shapes_thick_line(r, cx + half * (float)k / 3.0f, cy - 6.0f, cx + half * (float)k / 3.0f, cy + 6.0f, 2.0f, ui_alpha(AH_IVORY, 90));
        static const float TAPS[5] = { -0.42f, -0.12f, 0.06f, 0.25f, 0.5f };
        for (int k = 0; k < 5; k++)
            shapes_thick_line(r, cx + half * TAPS[k], cy - 16.0f, cx + half * TAPS[k], cy + 16.0f, 3.0f, ui_alpha(TAPS[k] < 0.0f ? AH_MINT : AH_LILAC, 220));
        shapes_thick_line(r, cx, cy - 26.0f, cx, cy + 26.0f, 2.0f, ui_alpha(AH_IVORY, 190));
        const float sweep = cx + half * 0.8f * sinf(time * 1.6f);
        shapes_thick_line(r, sweep, cy - 22.0f, sweep, cy + 22.0f, 4.0f, AH_IVORY);
        font_draw(font, r, FONT_CARD_BOLD, cx - half, cy + 44.0f, ALIGN_LEFT, AH_MINT, "EARLY");
        font_draw(font, r, FONT_CARD_BOLD, cx + half, cy + 44.0f, ALIGN_RIGHT, AH_LILAC, "LATE");
    }
    const float hy = SCREEN_H - 26.0f;
    float x = 34.0f;
    x = ui_button_hint_pop(r, font, sprites, x, hy, (const Button[]){BTN_CROSS}, 1, "CALIBRATE") + 18.0f;
    x = ui_button_hint_pop(r, font, sprites, x, hy, (const Button[]){BTN_TRIANGLE}, 1, "LATER") + 18.0f;
    ui_button_hint_pop(r, font, sprites, x, hy, (const Button[]){BTN_CIRCLE}, 1, "BACK");
}
