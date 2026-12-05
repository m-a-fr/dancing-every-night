#ifndef HOWTO_H
#define HOWTO_H
#include "sdl.h"
#include "font.h"
#include "sprites.h"

/* HOW TO PLAY : trois pages sur les notes, puis l'offre de calibration. Affiché au premier lancement et depuis OPTIONS ;
   la navigation est dans game.c, ce module ne fait que dessiner (le fond et l'en-tête sont ceux du jeu). */
#define HOWTO_PAGES 4
#define HOWTO_CALIB (HOWTO_PAGES - 1)   /* dernière page : proposer la calibration */

/* Symboles et textes suivent le style de `sprites` */
void howto_draw(int page, SDL_Renderer *r, const Font *font, const Sprites *sprites, float time);

#endif
