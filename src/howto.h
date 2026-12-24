#ifndef HOWTO_H
#define HOWTO_H
#include <stdbool.h>
#include "sdl.h"
#include "font.h"
#include "sprites.h"
#include "rhythm.h"

/* HOW TO PLAY : un tutoriel jouable sur le vrai écran de jeu (TAP, HOLD, DOUBLE, SCRATCH), puis l'offre de calibration.
   Affiché au premier lancement et depuis OPTIONS ; Start le passe à tout moment (la navigation est dans game.c).
   Chaque étape : une mini-carte guidée (chaque note attend le joueur sur sa cible), puis un essai en rythme, rejoué
   tant qu'il y a un MISS. */
#define HOWTO_STEPS 4
#define HOWTO_CALIB HOWTO_STEPS   /* dernière page : proposer la calibration */

typedef enum { TUTO_PLAY, TUTO_PASSED, TUTO_RETRY } TutoPhase;

typedef struct {
    int         step;       /* 0 .. HOWTO_STEPS - 1 */
    bool        practice;   /* false : notes guidées (elles attendent), true : essai en rythme */
    TutoPhase   phase;
    float       phase_ms;   /* temps passé dans la phase */
    RhythmState rh;         /* valide si loaded */
    bool        loaded;
} Tutorial;

/* Charge la partie guidée de l'étape `step` */
void howto_start(Tutorial *t, int step);
void howto_stop(Tutorial *t);
/* Joue l'étape ; true quand elle est réussie (guidée puis essai) : passer à la suivante */
bool howto_update(Tutorial *t, const Input *in, float dt);
/* L'écran de jeu de l'étape et ses consignes ; symboles et textes suivent le style de `sprites` */
void howto_draw(const Tutorial *t, SDL_Renderer *r, const Font *font, const Sprites *sprites, float time);
/* Page de l'offre de calibration (sur le fond des menus) */
void howto_draw_calib(SDL_Renderer *r, const Font *font, const Sprites *sprites, float time);

#endif
