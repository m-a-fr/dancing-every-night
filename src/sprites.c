#include "sprites.h"
#include "config.h"
#include <stdio.h>
#include <math.h>
#include "third_party/stb_image.h"

/* Tailles de cellule des atlas (voir tools/svg2atlas.py). Réduire une image de plus de 2x en bilinéaire
   la crénelle : on choisit la plus petite cellule au moins aussi grande que l'affichage (comme un mipmap). */
static const int CELLS[3] = { 128, 64, 32 };
static const char *const ATLAS_FILES[3] = {
    ASSET_PATH("ui/pad_icons.png"), ASSET_PATH("ui/pad_icons_64.png"), ASSET_PATH("ui/pad_icons_32.png")
};

static const char *const XBOX_FILES[3] = {
    ASSET_PATH("ui/xbox_icons.png"), ASSET_PATH("ui/xbox_icons_64.png"), ASSET_PATH("ui/xbox_icons_32.png")
};

/* Liseré des cibles : anneau net + halo, en px écran. Le disque d'une cible fait ~26 px de rayon. */
#define RING_TEX        128
#define RING_DRAW_SIZE 116.0f   /* anneau + halo : 2 x (TARGET_RING_RADIUS + ~3 x NEON_GLOW_WIDTH) */

static SDL_Texture *make_ring_texture(SDL_Renderer *r, NeonColor color);
static SDL_Texture *make_disc_texture(SDL_Renderer *r, float inner_radius, float outer_radius);

/* Textures de disque des notes : 1 texel = 1 px écran à la taille finale (agrandies/réduites peu) ; assez
   grandes pour le contour posé autour du disque */
#define NOTE_TEX 72

static int lane_column(Button lane) {
    switch (lane) {
    case BTN_TRIANGLE: return 0;
    case BTN_CIRCLE:   return 1;
    case BTN_CROSS:    return 2;
    case BTN_UP:       return 3;
    case BTN_LEFT:     return 4;
    case BTN_DOWN:     return 5;
    default:           return -1;
    }
}

static SDL_Texture *load_atlas(SDL_Renderer *r, const char *path) {
    int w, h, n;
    unsigned char *px = stbi_load(path, &w, &h, &n, 4);
    if (!px) { fprintf(stderr, "sprites: impossible de charger '%s'\n", path); return NULL; }
    SDL_Texture *t = NULL;
    SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormatFrom(px, w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32);
    if (surf) {
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");   /* bilinéaire */
        t = SDL_CreateTextureFromSurface(r, surf);
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
        SDL_FreeSurface(surf);
    }
    stbi_image_free(px);
    if (!t) { fprintf(stderr, "sprites: texture: %s\n", SDL_GetError()); return NULL; }
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    return t;
}

/* Atlas à utiliser pour une cellule affichée à `display` px ; *cell = taille de sa cellule */
static SDL_Texture *atlas_for(const Sprites *s, float display, int *cell) {
    for (int i = 2; i >= 0; i--)
        if (s->atlas[i] && (CELLS[i] >= display || i == 0)) { *cell = CELLS[i]; return s->atlas[i]; }
    return NULL;
}

bool sprites_init(Sprites *s, SDL_Renderer *r) {
    *s = (Sprites){0};
    for (int i = 0; i < 3; i++) s->atlas[i] = load_atlas(r, ATLAS_FILES[i]);
    for (int i = 0; i < 3; i++) s->xbox[i] = load_atlas(r, XBOX_FILES[i]);
    if (!s->atlas[0]) return false;   /* les petites tailles sont facultatives */
    for (int i = 0; i < NEON_COLOR_COUNT; i++)
        s->ring[i] = make_ring_texture(r, (NeonColor)i);   /* facultatif : sans lui, pas de liseré */
    s->note_disc = make_disc_texture(r, 0.0f, NOTE_DISC_RADIUS);
    s->note_border = make_disc_texture(r, NOTE_DISC_RADIUS, NOTE_DISC_RADIUS + NOTE_BORDER_WIDTH);
    return true;
}

/* Texture de l'anneau néon (profil NEON_* de sprites.h, identique aux arcs de rhythm.c) */
SDL_Color neon_glow_color(NeonColor n) { return n == NEON_MAGENTA ? NEON_MAGENTA_GLOW_COLOR : NEON_GLOW_COLOR; }
SDL_Color neon_core_color(NeonColor n) { return n == NEON_MAGENTA ? NEON_MAGENTA_CORE_COLOR : NEON_CORE_COLOR; }

NeonColor neon_for_lane(Button lane) {
    return (lane == BTN_TRIANGLE || lane == BTN_CIRCLE || lane == BTN_CROSS) ? NEON_MAGENTA : NEON_TEAL;
}

static SDL_Texture *make_ring_texture(SDL_Renderer *r, NeonColor color) {
    SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormat(0, RING_TEX, RING_TEX, 32, SDL_PIXELFORMAT_RGBA32);
    if (!surf) return NULL;
    const float px = RING_DRAW_SIZE / RING_TEX;   /* taille d'un texel en px écran */
    const SDL_Color gc = neon_glow_color(color), cc = neon_core_color(color);
    for (int y = 0; y < RING_TEX; y++) {
        Uint8 *row = (Uint8 *)surf->pixels + y * surf->pitch;
        for (int x = 0; x < RING_TEX; x++) {
            float dx = (x + 0.5f - RING_TEX / 2.0f) * px, dy = (y + 0.5f - RING_TEX / 2.0f) * px;
            float dist = fabsf(sqrtf(dx * dx + dy * dy) - TARGET_RING_RADIUS);
            float core = NEON_CORE_HALF_WIDTH + 0.5f - dist;     /* bord adouci sur ~1 px */
            core = core < 0.0f ? 0.0f : core > 1.0f ? 1.0f : core;
            float g = dist / NEON_GLOW_WIDTH;
            float glow = NEON_GLOW_PEAK * expf(-g * g);
            float a = core > glow ? core : glow;
            Uint8 *p = row + x * 4;
            p[0] = (Uint8)(gc.r + (cc.r - gc.r) * core);
            p[1] = (Uint8)(gc.g + (cc.g - gc.g) * core);
            p[2] = (Uint8)(gc.b + (cc.b - gc.b) * core);
            p[3] = (Uint8)(a * 255.0f + 0.5f);
        }
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    SDL_Texture *t = SDL_CreateTextureFromSurface(r, surf);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_FreeSurface(surf);
    return t;
}

void sprites_shutdown(Sprites *s) {
    for (int i = 0; i < 3; i++) {
        if (s->atlas[i]) SDL_DestroyTexture(s->atlas[i]);
        s->atlas[i] = NULL;
        if (s->xbox[i]) SDL_DestroyTexture(s->xbox[i]);
        s->xbox[i] = NULL;
    }
    for (int i = 0; i < NEON_COLOR_COUNT; i++) {
        if (s->ring[i]) SDL_DestroyTexture(s->ring[i]);
        s->ring[i] = NULL;
    }
    if (s->note_disc) SDL_DestroyTexture(s->note_disc);
    if (s->note_border) SDL_DestroyTexture(s->note_border);
    s->note_disc = s->note_border = NULL;
    for (int i = 0; i < 2; i++) {
        if (s->arc[i]) SDL_DestroyTexture(s->arc[i]);
        s->arc[i] = NULL;
    }
}

void sprite_draw_target_ring(const Sprites *s, SDL_Renderer *r, NeonColor color, float cx, float cy, float boost) {
    SDL_Texture *ring = s->ring[color];
    if (!ring) return;
    SDL_FRect dst = { cx - RING_DRAW_SIZE / 2.0f, cy - RING_DRAW_SIZE / 2.0f, RING_DRAW_SIZE, RING_DRAW_SIZE };
    SDL_SetTextureBlendMode(ring, SDL_BLENDMODE_BLEND);
    SDL_SetTextureAlphaMod(ring, 255);
    SDL_RenderCopyF(r, ring, NULL, &dst);
    if (boost > 0.0f) {
        SDL_SetTextureBlendMode(ring, SDL_BLENDMODE_ADD);
        SDL_SetTextureAlphaMod(ring, (Uint8)(255.0f * (boost > 1.0f ? 1.0f : boost)));
        SDL_RenderCopyF(r, ring, NULL, &dst);
    }
}

static void draw_tinted(SDL_Renderer *r, SDL_Texture *t, float cx, float cy, float size, SDL_Color c) {
    if (!t || c.a == 0) return;
    float w = NOTE_TEX * size;
    SDL_FRect dst = { cx - w / 2.0f, cy - w / 2.0f, w, w };
    SDL_SetTextureColorMod(t, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(t, c.a);
    SDL_RenderCopyF(r, t, NULL, &dst);
}

void sprites_set_glyphs(Sprites *s, GlyphStyle style, const Font *font, const int keys[KEY_ACTION_COUNT], bool pause) {
    s->glyphs = style;
    s->font = font;
    if (style != GLYPH_KEYS) return;
    static const Button LANE[KEY_SCRATCH] = { BTN_UP, BTN_LEFT, BTN_DOWN, BTN_TRIANGLE, BTN_CIRCLE, BTN_CROSS };
    for (int i = 0; i < KEY_SCRATCH; i++) input_key_label(keys[i], s->lane_key[LANE[i]], (int)sizeof s->lane_key[0]);
    input_key_label(keys[KEY_SCRATCH], s->scratch_key, (int)sizeof s->scratch_key);
    static const struct { Button b; int sc; } MENU[] = {
        { BTN_SQUARE, SDL_SCANCODE_U }, { BTN_TRIANGLE, SDL_SCANCODE_I }, { BTN_L, SDL_SCANCODE_Q },
        { BTN_R, SDL_SCANCODE_E }, { BTN_START, SDL_SCANCODE_F },
    };
    for (size_t i = 0; i < sizeof MENU / sizeof MENU[0]; i++)
        input_key_label(MENU[i].sc, s->menu_key[MENU[i].b], (int)sizeof s->menu_key[0]);
    snprintf(s->menu_key[BTN_CROSS], sizeof s->menu_key[0], "ENTER");
    snprintf(s->menu_key[BTN_CIRCLE], sizeof s->menu_key[0], "ESC");
    snprintf(s->menu_key[BTN_SELECT], sizeof s->menu_key[0], "BKSP");
    if (pause) snprintf(s->menu_key[BTN_START], sizeof s->menu_key[0], "ESC");
}

const char *sprite_lane_text(const Sprites *s, Button b) {
    if (s->glyphs == GLYPH_KEYS) return lane_column(b) >= 0 ? s->lane_key[b] : NULL;
    return NULL;
}

static int xbox_column(Button b) {
    switch (b) {
    case BTN_TRIANGLE: return 0;
    case BTN_CIRCLE:   return 1;
    case BTN_CROSS:    return 2;
    case BTN_SQUARE:   return 3;
    case BTN_L:        return 4;
    case BTN_R:        return 5;
    case BTN_START:    return 6;
    case BTN_SELECT:   return 7;
    default:           return -1;
    }
}

/* row 0 = bouton, 1 = symbole blanc ; `box` = côté de la cellule affichée ; tint teinte le symbole */
static bool xbox_cell(const Sprites *s, SDL_Renderer *r, Button b, int row, float cx, float cy, float box, SDL_Color tint) {
    const int col = xbox_column(b);
    if (col < 0) return false;
    SDL_Texture *t = NULL;
    int cell = 0;
    for (int i = 2; i >= 0 && !t; i--)
        if (s->xbox[i] && (CELLS[i] >= box || i == 0)) { t = s->xbox[i]; cell = CELLS[i]; }
    if (!t) return false;
    SDL_Rect src = { col * cell, row * cell, cell, cell };
    SDL_FRect dst = { cx - box / 2.0f, cy - box / 2.0f, box, box };
    SDL_SetTextureColorMod(t, tint.r, tint.g, tint.b);
    SDL_SetTextureAlphaMod(t, tint.a);
    SDL_RenderCopyF(r, t, &src, &dst);
    return true;
}

bool sprite_draw_xbox(const Sprites *s, SDL_Renderer *r, Button b, float cx, float cy, float size, Uint8 alpha) {
    /* même proportion que les icônes du jeu : le bouton occupe 48 des 64 px de l'image */
    return xbox_cell(s, r, b, 0, cx, cy, size * 64.0f / 48.0f, (SDL_Color){255, 255, 255, alpha});
}

/* En style Xbox, les boutons de droite viennent de leur propre atlas ; la croix directionnelle reste celle du jeu */
static bool xbox_face(const Sprites *s, Button b) {
    return s->glyphs == GLYPH_XBOX && (b == BTN_CROSS || b == BTN_CIRCLE || b == BTN_TRIANGLE);
}

void sprite_draw_letter(const Sprites *s, SDL_Renderer *r, const char *text, float cx, float cy, float maxw, float maxh,
                        SDL_Color c) {
    if (!s->font || !text[0]) return;
    const FontFace face = FONT_BODY_BOLD;
    const float cap = (float)font_cap_height(s->font, face);
    float sc = maxh / cap;
    if (!text[1] && (text[0] == ',' || text[0] == '.' || text[0] == '_')) sc *= 1.5f;   /* trop petits à l'échelle des lettres */
    SDL_FRect box;
    if (!font_ink_box(s->font, face, text, &box)) return;
    if (box.w * sc > maxw) sc = maxw / box.w;
    font_draw_centered(s->font, r, face, cx, cy, sc, c, text);
}

/* Couleur d'un symbole de note quand il est écrit (mêmes teintes que les images) */
static SDL_Color letter_color(Button b) {
    switch (b) {
    case BTN_TRIANGLE: return (SDL_Color){8, 191, 181, 255};
    case BTN_CIRCLE:   return (SDL_Color){214, 92, 92, 255};
    case BTN_CROSS:    return (SDL_Color){130, 144, 186, 255};
    case BTN_UP:       return (SDL_Color){174, 220, 217, 255};
    case BTN_LEFT:     return (SDL_Color){225, 178, 178, 255};
    default:           return (SDL_Color){180, 187, 208, 255};
    }
}

/* Cible écrite : pastille claire (diamètre `d`) et lettre sombre, comme les images */
static void draw_letter_target(const Sprites *s, SDL_Renderer *r, const char *text, float cx, float cy, float d, Uint8 alpha) {
    draw_tinted(r, s->note_disc, cx, cy, d / (2.0f * NOTE_DISC_RADIUS), (SDL_Color){175, 193, 209, alpha});
    sprite_draw_letter(s, r, text, cx, cy, d * 0.76f, d * 0.42f, (SDL_Color){27, 28, 45, alpha});
}

static void draw_cell(const Sprites *s, SDL_Renderer *r, int row, Button lane, float cx, float cy, Uint8 alpha, float scale) {
    int col = lane_column(lane), cell;
    float size = SPRITE_DRAW_SIZE * scale;
    SDL_Texture *atlas = atlas_for(s, size, &cell);
    if (!atlas || col < 0) return;
    SDL_Rect src = { col * cell, row * cell, cell, cell };
    SDL_FRect dst = { cx - size / 2.0f, cy - size / 2.0f, size, size };
    SDL_SetTextureAlphaMod(atlas, alpha);
    SDL_RenderCopyF(r, atlas, &src, &dst);
}

void sprite_draw_target(const Sprites *s, SDL_Renderer *r, Button lane, float cx, float cy, Uint8 alpha) {
    if (xbox_face(s, lane) && sprite_draw_xbox(s, r, lane, cx, cy, SPRITE_DRAW_SIZE * 0.75f, alpha)) return;
    const char *text = sprite_lane_text(s, lane);
    if (text) draw_letter_target(s, r, text, cx, cy, SPRITE_DRAW_SIZE * 0.75f, alpha);
    else draw_cell(s, r, 0, lane, cx, cy, alpha, 1.0f);
}

/* Symbole d'une note : l'image (ligne `row` de l'atlas) ou la lettre dans la même teinte */
static void draw_symbol(const Sprites *s, SDL_Renderer *r, int row, Button lane, float cx, float cy, float scale, Uint8 alpha) {
    if (xbox_face(s, lane)) {
        SDL_Color tint = row == 2 ? (SDL_Color){255, 255, 255, 255} : letter_color(lane);
        tint.a = alpha;
        if (xbox_cell(s, r, lane, 1, cx, cy, SPRITE_DRAW_SIZE * scale, tint)) return;
    }
    const char *text = sprite_lane_text(s, lane);
    if (!text) { draw_cell(s, r, row, lane, cx, cy, alpha, scale); return; }
    SDL_Color c = row == 2 ? (SDL_Color){255, 255, 255, 255} : letter_color(lane);
    c.a = alpha;
    const float size = SPRITE_DRAW_SIZE * scale;
    sprite_draw_letter(s, r, text, cx, cy, size * 0.66f, size * 0.42f, c);
}

void sprite_draw_note_white(const Sprites *s, SDL_Renderer *r, Button lane, float cx, float cy, float scale, Uint8 alpha) {
    draw_symbol(s, r, 2, lane, cx, cy, scale, alpha);
}

void sprite_draw_note(const Sprites *s, SDL_Renderer *r, Button lane, float cx, float cy, float scale, Uint8 alpha) {
    draw_symbol(s, r, 1, lane, cx, cy, scale, alpha);
}

static void draw_pad_icon(const Sprites *s, SDL_Renderer *r, Button b, float cx, float cy, float size, Uint8 alpha);

void sprite_draw_arrow(const Sprites *s, SDL_Renderer *r, Button b, float cx, float cy, float size) {
    draw_pad_icon(s, r, b, cx, cy, size, 255);
}

void sprite_draw_icon(const Sprites *s, SDL_Renderer *r, Button b, float cx, float cy, float size, Uint8 alpha) {
    if (xbox_face(s, b) && sprite_draw_xbox(s, r, b, cx, cy, size, alpha)) return;
    const char *text = sprite_lane_text(s, b);
    if (text) { draw_letter_target(s, r, text, cx, cy, size, alpha); return; }
    draw_pad_icon(s, r, b, cx, cy, size, alpha);
}

static void draw_pad_icon(const Sprites *s, SDL_Renderer *r, Button b, float cx, float cy, float size, Uint8 alpha) {
    bool flip = (b == BTN_RIGHT);
    int col = lane_column(flip ? BTN_LEFT : b), cell;
    /* le sprite occupe 24/32 de sa cellule (voir SPRITE_DRAW_SIZE) : on agrandit la cellule d'autant */
    float shown = size * 32.0f / 24.0f;
    SDL_Texture *atlas = atlas_for(s, shown, &cell);
    if (!atlas || col < 0) return;
    SDL_Rect src = { col * cell, 0, cell, cell };
    SDL_FRect dst = { cx - shown / 2.0f, cy - shown / 2.0f, shown, shown };
    SDL_SetTextureAlphaMod(atlas, alpha);
    SDL_RenderCopyExF(r, atlas, &src, &dst, 0.0, NULL, flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
}

bool sprite_has_icon(Button b) {
    return b == BTN_RIGHT || lane_column(b) >= 0;
}

/* Anneau blanc entre inner_radius et outer_radius (inner_radius = 0 : disque plein), couverture
   calculée par sur-échantillonnage 4x4 : bords lissés. Teinté au dessin par SDL_SetTextureColorMod. */
static SDL_Texture *make_disc_texture(SDL_Renderer *r, float inner_radius, float outer_radius) {
    enum { SS = 4 };
    SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormat(0, NOTE_TEX, NOTE_TEX, 32, SDL_PIXELFORMAT_RGBA32);
    if (!surf) return NULL;
    const float c = NOTE_TEX / 2.0f, r2 = outer_radius * outer_radius, i2 = inner_radius * inner_radius;
    for (int y = 0; y < NOTE_TEX; y++) {
        Uint8 *row = (Uint8 *)surf->pixels + y * surf->pitch;
        for (int x = 0; x < NOTE_TEX; x++) {
            int inside = 0;
            for (int sy = 0; sy < SS; sy++)
                for (int sx = 0; sx < SS; sx++) {
                    float dx = x + (sx + 0.5f) / SS - c, dy = y + (sy + 0.5f) / SS - c;
                    float d2 = dx * dx + dy * dy;
                    if (d2 <= r2 && d2 >= i2) inside++;
                }
            Uint8 *p = row + x * 4;
            p[0] = p[1] = p[2] = 255;
            p[3] = (Uint8)(inside * 255 / (SS * SS));
        }
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    SDL_Texture *t = SDL_CreateTextureFromSurface(r, surf);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_FreeSurface(surf);
    if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    return t;
}

void sprite_draw_note_disc(const Sprites *s, SDL_Renderer *r, float cx, float cy, float size,
                           SDL_Color fill, SDL_Color border) {
    draw_tinted(r, s->note_disc, cx, cy, size, fill);
    draw_tinted(r, s->note_border, cx, cy, size, border);
}

/* --- arcs de l'écran de jeu --- */

#define ARC_INK_HALF    8.0f    /* trait d'encre de 16 px */
#define ARC_COLOR_HALF  4.5f    /* aplat de couleur de 9 px, centré dessus */
#define ARC_STEPS      180
#define ARC_EDGE_PX      1.5f   /* largeur du dégradé de bord (px) : les arcs sont presque verticaux, un bord à 1 px
                                   de large y fait des marches visibles ; 1,5 les efface sans flouter l'ensemble */

static float seg_dist(float px, float py, float ax, float ay, float bx, float by) {
    float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
    float t = l2 > 0.0f ? ((px - ax) * dx + (py - ay) * dy) / l2 : 0.0f;
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    float qx = ax + dx * t - px, qy = ay + dy * t - py;
    return sqrtf(qx * qx + qy * qy);
}

static SDL_Texture *make_arc_texture(SDL_Renderer *r, float cx, float cy, float rx, float ry, float a0, float a1,
                                     SDL_Color color, SDL_FRect *dst) {
    float pts[ARC_STEPS + 1][2], x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (int i = 0; i <= ARC_STEPS; i++) {
        float a = (a0 + (a1 - a0) * i / ARC_STEPS) * 3.14159265f / 180.0f;
        pts[i][0] = cx + sinf(a) * rx;
        pts[i][1] = cy - cosf(a) * ry;
        if (pts[i][0] < x0) x0 = pts[i][0];
        if (pts[i][0] > x1) x1 = pts[i][0];
        if (pts[i][1] < y0) y0 = pts[i][1];
        if (pts[i][1] > y1) y1 = pts[i][1];
    }
    int ox = (int)floorf(x0 - ARC_INK_HALF - 3.0f), oy = (int)floorf(y0 - ARC_INK_HALF - 3.0f);
    int w = (int)ceilf(x1 + ARC_INK_HALF + 3.0f) - ox, h = (int)ceilf(y1 + ARC_INK_HALF + 3.0f) - oy;
    SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA32);
    if (!surf) return NULL;
    const SDL_Color ink = { 11, 7, 32, 255 };   /* CH_INK */
    for (int y = 0; y < h; y++) {
        Uint8 *row = (Uint8 *)surf->pixels + y * surf->pitch;
        float py = (float)(oy + y) + 0.5f;
        for (int x = 0; x < w; x++) {
            float px = (float)(ox + x) + 0.5f, d = 1e9f;
            for (int i = 0; i < ARC_STEPS; i++) {
                /* l'arc est monotone en y : on ne teste que les segments assez proches de la ligne */
                float ya = pts[i][1], yb = pts[i + 1][1];
                float lo = ya < yb ? ya : yb, hi = ya < yb ? yb : ya;
                if (py < lo - ARC_INK_HALF - 3.0f || py > hi + ARC_INK_HALF + 3.0f) continue;
                float di = seg_dist(px, py, pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1]);
                if (di < d) d = di;
            }
            /* couverture du bord, rampe centrée sur le vrai bord et large de ARC_EDGE_PX */
            float ci = (ARC_INK_HALF - d) / ARC_EDGE_PX + 0.5f, cc = (ARC_COLOR_HALF - d) / ARC_EDGE_PX + 0.5f;
            ci = ci < 0.0f ? 0.0f : ci > 1.0f ? 1.0f : ci;
            cc = cc < 0.0f ? 0.0f : cc > 1.0f ? 1.0f : cc;
            ci = ci * ci * (3.0f - 2.0f * ci);   /* lissé en S : plus de marches aux extrémités de la rampe */
            cc = cc * cc * (3.0f - 2.0f * cc);
            Uint8 *p = row + x * 4;
            p[0] = (Uint8)(ink.r + (color.r - ink.r) * cc);
            p[1] = (Uint8)(ink.g + (color.g - ink.g) * cc);
            p[2] = (Uint8)(ink.b + (color.b - ink.b) * cc);
            p[3] = (Uint8)(ci * 255.0f + 0.5f);
        }
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");   /* bilinéaire, comme les autres images du jeu */
    SDL_Texture *t = SDL_CreateTextureFromSurface(r, surf);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_FreeSurface(surf);
    if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    *dst = (SDL_FRect){ (float)ox, (float)oy, (float)w, (float)h };
    return t;
}

bool sprites_build_arcs(Sprites *s, SDL_Renderer *r, float left_cx, float right_cx, float cy, float rx, float ry) {
    const SDL_Color cyan = { 79, 200, 240, 255 }, pink = { 247, 12, 147, 255 };   /* CH_CYAN, CH_PINK */
    s->arc[0] = make_arc_texture(r, left_cx, cy, rx, ry, 198.0f, 342.0f, cyan, &s->arc_dst[0]);
    s->arc[1] = make_arc_texture(r, right_cx, cy, rx, ry, 18.0f, 162.0f, pink, &s->arc_dst[1]);
    return s->arc[0] && s->arc[1];
}


/* Un arc de cercle (moitié gauche si left, sinon droite) : trait net de 3 px + halo en trois couches, rastérisé sur la
   partie de l'écran qu'il traverse (distance analytique au cercle, bords lissés sur 1 px) */
static SDL_Texture *make_big_arc_texture(SDL_Renderer *r, float cx, float cy, float radius, bool left, SDL_Color color,
                                         SDL_Color core, SDL_FRect *dst) {
    static const float HALF[4] = { 1.6f, 3.6f, 6.6f, 11.0f }, ALPHA[4] = { 1.0f, 0.42f, 0.2f, 0.1f };
    const float margin = HALF[3] + 2.0f;
    /* étendue horizontale du demi-cercle dans l'écran (0..SCREEN_H en y) */
    float xs = 1e9f, xe = -1e9f;
    for (int y = 0; y <= SCREEN_H; y += 4) {
        float dy = (float)y - cy, q = radius * radius - dy * dy;
        if (q < 0.0f) continue;
        float x = cx + (left ? -1.0f : 1.0f) * sqrtf(q);
        if (x < xs) xs = x;
        if (x > xe) xe = x;
    }
    if (xs > xe) return NULL;
    int ox = (int)floorf(xs - margin), oy = 0, w = (int)ceilf(xe + margin) - ox, h = SCREEN_H;
    SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA32);
    if (!surf) return NULL;
    for (int y = 0; y < h; y++) {
        Uint8 *row = (Uint8 *)surf->pixels + y * surf->pitch;
        for (int x = 0; x < w; x++) {
            const float px = (float)(ox + x) + 0.5f, py = (float)(oy + y) + 0.5f;
            float d = fabsf(sqrtf((px - cx) * (px - cx) + (py - cy) * (py - cy)) - radius);
            if ((px < cx) != left) d = 1e9f;   /* l'autre moitié */
            float keep = 1.0f;   /* alpha cumulé : 1 - produit des (1 - couche) */
            float core_w = 0.0f;
            for (int k = 0; k < 4; k++) {
                float c = (HALF[k] - d) + 0.5f;
                c = c < 0.0f ? 0.0f : c > 1.0f ? 1.0f : c;
                keep *= 1.0f - c * ALPHA[k];
                if (k == 0) core_w = c;
            }
            const float a = 1.0f - keep;
            Uint8 *p = row + x * 4;
            p[0] = (Uint8)(color.r + (core.r - color.r) * core_w);
            p[1] = (Uint8)(color.g + (core.g - color.g) * core_w);
            p[2] = (Uint8)(color.b + (core.b - color.b) * core_w);
            p[3] = (Uint8)(a * 255.0f + 0.5f);
        }
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    SDL_Texture *t = SDL_CreateTextureFromSurface(r, surf);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_FreeSurface(surf);
    if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    *dst = (SDL_FRect){ (float)ox, (float)oy, (float)w, (float)h };
    return t;
}

bool sprites_build_big_arcs(Sprites *s, SDL_Renderer *r, float cx, float cy, float radius) {
    s->arc[0] = make_big_arc_texture(r, cx, cy, radius, true, NEON_GLOW_COLOR, NEON_CORE_COLOR, &s->arc_dst[0]);
    s->arc[1] = make_big_arc_texture(r, cx, cy, radius, false, NEON_MAGENTA_GLOW_COLOR, NEON_MAGENTA_CORE_COLOR, &s->arc_dst[1]);
    return s->arc[0] && s->arc[1];
}

void sprite_draw_arcs(const Sprites *s, SDL_Renderer *r) {
    for (int i = 0; i < 2; i++)
        if (s->arc[i]) SDL_RenderCopyF(r, s->arc[i], NULL, &s->arc_dst[i]);
}
