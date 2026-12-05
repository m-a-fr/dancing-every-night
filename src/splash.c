#include "splash.h"
#include "config.h"
#include "shapes.h"
#include "ui.h"
#include <stdio.h>
#include "third_party/stb_image.h"

/* Barre : à la place de « Press to start » de l'écran titre */
#define BAR_X    40.0f
#define BAR_W   300.0f
#define BAR_H     8.0f
#define BAR_Y   (276.0f + 6.0f)

void splash_init(Splash *s, SDL_Renderer *r) {
    *s = (Splash){0};
    int w, h, n;
    unsigned char *px = stbi_load(ASSET_PATH("ui/city_title.jpg"), &w, &h, &n, 4);
    if (!px) { fprintf(stderr, "splash: image introuvable\n"); return; }
    SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormatFrom(px, w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32);
    if (surf) {
        s->image = SDL_CreateTextureFromSurface(r, surf);
        SDL_FreeSurface(surf);
    }
    stbi_image_free(px);
}

void splash_show(const Splash *s, SDL_Renderer *r, float progress) {
    splash_show_label(s, r, progress, NULL, NULL);
}

void splash_show_label(const Splash *s, SDL_Renderer *r, float progress, const Font *font, const char *label) {
    if (progress < 0.0f) progress = 0.0f;
    if (progress > 1.0f) progress = 1.0f;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, AH_NIGHT.r, AH_NIGHT.g, AH_NIGHT.b, 255);
    SDL_RenderClear(r);
    if (s->image) SDL_RenderCopy(r, s->image, NULL, NULL);

    const Font *f = font ? font : s->font;
    if (f) {
        font_draw(f, r, FONT_AH_LOGO1, 40.0f, 56.0f, ALIGN_LEFT, AH_IVORY, "DANCING");
        font_draw(f, r, FONT_AH_LOGO2, 40.0f, 134.0f, ALIGN_LEFT, AH_IVORY, "EVERY NIGHT");
        font_draw(f, r, FONT_AH_ROW, BAR_X, BAR_Y - 20.0f - (float)font_cap_height(f, FONT_AH_ROW), ALIGN_LEFT, AH_IVORY,
                  label ? label : "Loading");
    }
    shapes_rounded_rect(r, (SDL_FRect){BAR_X, BAR_Y, BAR_W, BAR_H}, BAR_H * 0.5f, ui_alpha(AH_NIGHT, 190));
    shapes_rounded_rect(r, (SDL_FRect){BAR_X, BAR_Y, BAR_H + (BAR_W - BAR_H) * progress, BAR_H}, BAR_H * 0.5f, AH_MINT);
    SDL_RenderPresent(r);
}

void splash_shutdown(Splash *s) {
    if (s->image) SDL_DestroyTexture(s->image);
    s->image = NULL;
}
