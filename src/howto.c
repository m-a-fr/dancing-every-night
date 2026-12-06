#include "howto.h"
#include "config.h"
#include "rhythm.h"
#include "shapes.h"
#include "ui.h"
#include <math.h>
#include <stdio.h>

#define ILLU_X  600.0f   /* centre des illustrations, à droite du texte */
#define ILLU_W  328.0f

static void line(const Font *f, SDL_Renderer *r, FontFace face, float x, float y, SDL_Color c, const char *text) {
    font_draw(f, r, face, x, y, ALIGN_LEFT, c, text);
}

/* Un titre et deux lignes d'explication */
static void block(const Font *f, SDL_Renderer *r, float y, const char *head, const char *a, const char *b) {
    line(f, r, FONT_AH_ROW, 42.0f, y, AH_MINT, head);
    line(f, r, FONT_CARD, 42.0f, y + 34.0f, AH_IVORY, a);
    line(f, r, FONT_CARD, 42.0f, y + 60.0f, AH_IVORY, b);
}

/* Cible d'une lane et note qui s'en approche, en boucle */
static void approach(SDL_Renderer *r, const Sprites *s, Button lane, float from_x, float to_x, float y, float t) {
    sprite_draw_icon(s, r, lane, to_x, y, 58.0f, 255);
    rhythm_draw_note_sample(r, s, lane, from_x + (to_x - from_x) * t, y, 0.6f + 0.4f * t);
}

void howto_draw(int page, SDL_Renderer *r, const Font *font, const Sprites *sprites, float time) {
    const bool keys = sprites->glyphs == GLYPH_KEYS, xbox = sprites->glyphs == GLYPH_XBOX;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    const float t = fmodf(time, 1.6f) / 1.6f, x0 = ILLU_X + 20.0f, x1 = ILLU_X + ILLU_W - 40.0f;
    char num[16];
    if (page < HOWTO_CALIB) {
        snprintf(num, sizeof num, "%d / %d", page + 1, HOWTO_CALIB);
        font_draw(font, r, FONT_CARD, SCREEN_W - 32.0f, 36.0f, ALIGN_RIGHT, AH_MUTED, num);
        ui_panel(r, (SDL_FRect){ILLU_X - 16.0f, 130.0f, ILLU_W + 16.0f, 330.0f}, 4.0f, ui_alpha(AH_PANEL, 224), UI_NONE, 0.0f);
    }
    if (page == 0) {
        block(font, r, 140.0f, "TAP", "Notes fly towards the six targets.", "Press the button when the note reaches its target.");
        block(font, r, 280.0f, "HOLD", "A note with a long tail: keep the button down,", "release it when the end reaches the target.");
        approach(r, sprites, BTN_CROSS, x0, x1, 190.0f, t);
        sprite_draw_icon(sprites, r, BTN_CIRCLE, x1, 360.0f, 58.0f, 255);
        const float hx = x0 + (x1 - x0) * (0.45f + 0.55f * t);
        shapes_thick_line(r, x0, 360.0f, hx, 360.0f, 34.0f, ui_alpha(AH_LILAC, 90));
        rhythm_draw_note_sample(r, sprites, BTN_CIRCLE, x0, 360.0f, 0.8f);
        rhythm_draw_note_sample(r, sprites, BTN_CIRCLE, hx, 360.0f, 0.9f);
    } else if (page == 1) {
        block(font, r, 140.0f, "DOUBLE", "Two notes joined by a bar: press both buttons", "at the same time, one with each hand.");
        block(font, r, 280.0f, "COMBO", "PERFECT and GOOD keep your combo and raise the score.", "A MISS breaks it.");
        const float a = ILLU_X + 40.0f, b = ILLU_X + ILLU_W - 56.0f, y = 200.0f + 90.0f * t;
        shapes_thick_line(r, a, y, b, y, 13.0f, (SDL_Color){128, 78, 240, 255});
        rhythm_draw_note_sample(r, sprites, BTN_LEFT, a, y, 1.0f);
        rhythm_draw_note_sample(r, sprites, BTN_CIRCLE, b, y, 1.0f);
        sprite_draw_icon(sprites, r, BTN_LEFT, a, 380.0f, 58.0f, 255);
        sprite_draw_icon(sprites, r, BTN_CIRCLE, b, 380.0f, 58.0f, 255);
    } else if (page == 2) {
        block(font, r, 140.0f, "SCRATCH", "A wide blue ring grows from the centre.", keys ? "When it reaches the targets, press" : "When it reaches the targets, flick a stick");
        char how[64];
        if (keys) snprintf(how, sizeof how, "the %s key.", sprites->scratch_key);
        line(font, r, FONT_CARD, 42.0f, 226.0f, AH_IVORY, keys ? how : xbox ? "in any direction, or press LB or RB." : "in any direction, or press L or R.");
        block(font, r, 300.0f, "PAUSE", keys ? "Esc pauses the song." : xbox ? "Menu pauses the song." : "Start pauses the song.",
              keys ? "Hold Backspace to restart it." : xbox ? "Hold View to restart it." : "Hold Select to restart it.");
        const float cx = ILLU_X + ILLU_W * 0.5f - 8.0f, rad = 40.0f + 90.0f * t;
        shapes_circle_outline(r, cx, 295.0f, rad, 22.0f, (SDL_Color){50, 110, 255, 220});
        shapes_circle_outline(r, cx, 295.0f, 130.0f, 2.0f, ui_alpha(AH_IVORY, 110));
        font_draw(font, r, FONT_AH_ROW, cx, 285.0f, ALIGN_CENTER, AH_IVORY, keys ? sprites->scratch_key : xbox ? "LB / RB" : "L / R");
    } else {
        block(font, r, 150.0f, "SET YOUR AUDIO TIMING", "Speakers and headphones add a delay.",
              "Tap along a click for 15 seconds");
        line(font, r, FONT_CARD, 42.0f, 236.0f, AH_IVORY, "so that your hits are judged fairly.");
        line(font, r, FONT_CARD, 42.0f, 292.0f, AH_MUTED, "You can do it later: OPTIONS > CALIBRATE.");
        {   /* la règle de la calibration : frappes en avance (menthe) et en retard (lilas) autour du temps juste */
            ui_panel(r, (SDL_FRect){ILLU_X - 16.0f, 130.0f, ILLU_W + 16.0f, 330.0f}, 4.0f, ui_alpha(AH_PANEL, 224), UI_NONE, 0.0f);
            const float cx = ILLU_X + ILLU_W * 0.5f - 8.0f, half = 130.0f, cy = 290.0f;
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
    }

    const float hy = SCREEN_H - 26.0f;
    float x = 34.0f;
    x = ui_button_hint_pop(r, font, sprites, x, hy, (const Button[]){BTN_CROSS}, 1,
                           page == HOWTO_CALIB ? "CALIBRATE" : "NEXT") + 18.0f;
    if (page == HOWTO_CALIB) x = ui_button_hint_pop(r, font, sprites, x, hy, (const Button[]){BTN_TRIANGLE}, 1, "LATER") + 18.0f;
    if (page > 0) x = ui_button_hint_pop(r, font, sprites, x, hy, (const Button[]){BTN_CIRCLE}, 1, "BACK") + 18.0f;
    if (page < HOWTO_CALIB) ui_button_hint_pop(r, font, sprites, x, hy, (const Button[]){BTN_START}, 1, "SKIP");
}
