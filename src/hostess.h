#ifndef HOSTESS_H
#define HOSTESS_H
#include <stdbool.h>
#include "sdl.h"

/* L'hôtesse : une image par moment du jeu (rangs de fin de partie, chargement, pause), chargées au démarrage depuis
   assets/ui/hostess/<nom>.png. Le joueur peut en remplacer une en posant son PNG (RGBA, côté ≤ 2048 px) dans
   custom/ui/hostess/ à côté de ses sauvegardes (CUSTOM_DIR, voir asset_resolve) ; une image absente n'est pas dessinée. */
typedef enum { HOST_RANK_S, HOST_RANK_A, HOST_RANK_B, HOST_RANK_CD, HOST_LOADING, HOST_PAUSE,
               /* sous-titres japonais de ses répliques de fin de partie (images blanches, une par moitié de phrase :
                  S, A, B, C/D) : l'atlas de polices n'a pas de japonais */
               HOST_CAP_S1, HOST_CAP_S2, HOST_CAP_A1, HOST_CAP_A2, HOST_CAP_B1, HOST_CAP_B2, HOST_CAP_CD1, HOST_CAP_CD2,
               HOST_COUNT } HostPose;

typedef struct {
    SDL_Texture *tex[HOST_COUNT];
    int w[HOST_COUNT], h[HOST_COUNT];
} Hostess;

void hostess_init(Hostess *h, SDL_Renderer *r);
void hostess_shutdown(Hostess *h);
/* Dessine la pose ancrée en bas de l'écran, centrée en cx, de hauteur height (px écran) ; pop : 0..1 de l'apparition
   (0 = hors cadre à droite et transparente, 1 = en place) ; no-op si l'image manque */
void hostess_draw(const Hostess *h, SDL_Renderer *r, HostPose pose, float cx, float height, float pop);

/* Comme hostess_draw, avec l'opacité maximale `alpha` (0..1) indépendante de l'apparition : pop ne fait que glisser */
void hostess_draw_alpha(const Hostess *h, SDL_Renderer *r, HostPose pose, float cx, float height, float pop, float alpha);
/* Image à sa taille (× scale), coin haut-gauche en (x, y), teintée de `color` (le blanc des sous-titres) ; retourne la
   largeur affichée (0 si l'image manque) */
float hostess_draw_image(const Hostess *h, SDL_Renderer *r, HostPose pose, float x, float y, float scale, SDL_Color color);
float hostess_image_width(const Hostess *h, HostPose pose);

#endif
