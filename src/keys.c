#include "keys.h"
#include "config.h"
#include "ui.h"
#include <stdio.h>

static const char *const LABELS[KEY_ACTION_COUNT] = { "TOP LEFT", "MIDDLE LEFT", "BOTTOM LEFT", "TOP RIGHT", "MIDDLE RIGHT",
                                                    "BOTTOM RIGHT", "SCRATCH" };
static const Button ICONS[KEY_SCRATCH] = { BTN_UP, BTN_LEFT, BTN_DOWN, BTN_TRIANGLE, BTN_CIRCLE, BTN_CROSS };

KeysEvent keys_update(KeyConfig *k, Settings *s, const Input *in) {
    if (k->waiting) {   /* seule la touche brute compte : les boutons qu'elle représente sont ignorés */
        if (in->key == SDL_SCANCODE_ESCAPE || (!in->key && !in->keyboard && in->pressed[BTN_CIRCLE])) {
            k->waiting = k->refused = false;
            return KEYS_CANCEL;
        }
        if (!in->key) return KEYS_NONE;
        if (input_key_reserved(in->key)) { k->refused = true; return KEYS_NONE; }
        for (int i = 0; i < KEY_ACTION_COUNT; i++)
            if (i != k->sel && s->keys[i] == in->key) s->keys[i] = s->keys[k->sel];
        s->keys[k->sel] = in->key;
        k->waiting = k->refused = false;
        return KEYS_CHANGED;
    }
    if (in->pressed[BTN_CIRCLE]) return KEYS_BACK;
    const int step = (in->pressed[BTN_DOWN] ? 1 : 0) - (in->pressed[BTN_UP] ? 1 : 0);
    if (step) { k->sel = (k->sel + step + KEYS_ROWS) % KEYS_ROWS; return KEYS_MOVED; }
    if (!in->pressed[BTN_CROSS]) return KEYS_NONE;
    if (k->sel == KEY_ACTION_COUNT) {
        for (int i = 0; i < KEY_ACTION_COUNT; i++) s->keys[i] = input_default_key((KeyAction)i);
        return KEYS_CHANGED;
    }
    k->waiting = true;
    k->refused = false;
    return KEYS_CONFIRM;
}

/* Touche dessinée : cartouche clair, nom en encre ; centrée en (cx, cy) */
static void cap(SDL_Renderer *r, const Font *f, float cx, float cy, float minw, int sc) {
    char name[32], fit[32];
    input_key_label(sc, name, sizeof name);
    if (sc == SDL_SCANCODE_ESCAPE) snprintf(name, sizeof name, "ESC");
    ui_fit_text(f, FONT_CARD_BOLD, name, 96, fit, sizeof fit);
    float w = (float)font_width(f, FONT_CARD_BOLD, fit) + 16.0f;
    if (w < minw) w = minw;
    ui_panel(r, (SDL_FRect){cx - w * 0.5f, cy - 14.0f, w, 28.0f}, 5.0f, AH_IVORY, UI_NONE, 0.0f);
    font_draw_centered(f, r, FONT_CARD_BOLD, cx, cy, 1.0f, AH_NIGHT, fit);
}

void keys_draw_map(const Settings *s, SDL_Renderer *r, const Font *f, const Sprites *sp, float x, float y) {
    /* arc gauche : 11 h, 9 h, 7 h ; arc droit : 1 h, 3 h, 5 h */
    static const float POS[KEY_SCRATCH][2] = { { 82, 18 }, { 56, 52 }, { 82, 86 }, { 188, 18 }, { 214, 52 }, { 188, 86 } };
    ui_panel(r, (SDL_FRect){x - 8.0f, y - 8.0f, KEYS_MAP_W + 16.0f, KEYS_MAP_H + 16.0f}, 4.0f, ui_alpha(AH_NIGHT, 215), UI_NONE, 0.0f);
    for (int i = 0; i < KEY_SCRATCH; i++) {
        const float side = i < 3 ? -1.0f : 1.0f, cx = x + POS[i][0], cy = y + POS[i][1];
        const bool icon = sp->glyphs != GLYPH_KEYS;   /* sinon l'icône répéterait la touche */
        if (icon) sprite_draw_icon(sp, r, ICONS[i], cx, cy, 24.0f, 255);
        cap(r, f, icon ? cx + side * 36.0f : cx, cy, 30.0f, s->keys[i]);
    }
    const float by = y + KEYS_MAP_H - 14.0f;
    font_draw(f, r, FONT_CARD, x + 6.0f, by - (float)font_cap_height(f, FONT_CARD) * 0.5f, ALIGN_LEFT, AH_MUTED, "SCRATCH");
    cap(r, f, x + 127.0f, by, 60.0f, s->keys[KEY_SCRATCH]);
    font_draw(f, r, FONT_CARD, x + 166.0f, by - (float)font_cap_height(f, FONT_CARD) * 0.5f, ALIGN_LEFT, AH_MUTED, "PAUSE");
    cap(r, f, x + 250.0f, by, 40.0f, SDL_SCANCODE_ESCAPE);
}

void keys_draw(const KeyConfig *k, const Settings *s, SDL_Renderer *r, const Font *f, const Sprites *sp) {
    const float x = 40.0f, w = 440.0f, y0 = 148.0f, step = 36.0f;
    for (int i = 0; i < KEYS_ROWS; i++) {
        const bool on = i == k->sel;
        const float cy = y0 + (float)i * step;
        ui_panel(r, (SDL_FRect){x, cy - 16.0f, w, 32.0f}, 4.0f, on ? AH_MINT : ui_alpha(AH_PANEL, 220), UI_NONE, 0.0f);
        font_draw(f, r, FONT_AH_ROW, x + 16.0f, cy - (float)font_cap_height(f, FONT_AH_ROW) * 0.5f, ALIGN_LEFT,
                  on ? AH_NIGHT : AH_IVORY, i < KEY_ACTION_COUNT ? LABELS[i] : "RESET TO DEFAULTS");
        if (i >= KEY_ACTION_COUNT) continue;
        if (i < KEY_SCRATCH && sp->glyphs != GLYPH_KEYS) sprite_draw_icon(sp, r, ICONS[i], x + 220.0f, cy, 26.0f, 255);
        if (on && k->waiting)
            font_draw(f, r, FONT_CARD_BOLD, x + w - 20.0f, cy - (float)font_cap_height(f, FONT_CARD_BOLD) * 0.5f, ALIGN_RIGHT,
                      AH_NIGHT, "PRESS A KEY...");
        else cap(r, f, x + w - 70.0f, cy, 60.0f, s->keys[i]);
    }
    keys_draw_map(s, r, f, sp, 600.0f, 160.0f);
    const char *help = k->refused ? "ESC, ENTER AND BACKSPACE ARE KEPT FOR THE MENUS"
                     : k->waiting ? "PRESS THE NEW KEY  \xC2\xB7  ESC TO CANCEL"
                                  : "A KEY ALREADY IN USE IS SWAPPED";
    font_draw(f, r, FONT_CARD, 42.0f, 440.0f, ALIGN_LEFT, k->refused ? AH_ERR : AH_MUTED, help);
    const float hy = SCREEN_H - 26.0f;
    float hx = ui_button_hint_pop(r, f, sp, 34.0f, hy, (const Button[]){BTN_UP, BTN_DOWN}, 2, "CHOOSE") + 18.0f;
    hx = ui_button_hint_pop(r, f, sp, hx, hy, (const Button[]){BTN_CROSS}, 1, k->sel == KEY_ACTION_COUNT ? "RESET" : "CHANGE") + 18.0f;
    ui_button_hint_pop(r, f, sp, hx, hy, (const Button[]){BTN_CIRCLE}, 1, "BACK");
}
