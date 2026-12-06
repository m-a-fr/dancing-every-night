#ifndef KEYS_H
#define KEYS_H
/* Clavier (desktop) : rappel des touches de jeu et écran OPTIONS > KEYBOARD */
#include "font.h"
#include "input.h"
#include "settings.h"
#include "sprites.h"

#define KEYS_ROWS (KEY_ACTION_COUNT + 1)   /* les actions puis « RESET TO DEFAULTS » */

typedef struct {
    int  sel;
    bool waiting;   /* la prochaine touche enfoncée sera affectée à l'action choisie */
    bool refused;   /* la dernière touche essayée est réservée */
} KeyConfig;

typedef enum { KEYS_NONE, KEYS_BACK, KEYS_MOVED, KEYS_CONFIRM, KEYS_CHANGED, KEYS_CANCEL } KeysEvent;

/* Modifie s->keys (à sauvegarder sur KEYS_CHANGED) ; une touche déjà prise est échangée */
KeysEvent keys_update(KeyConfig *k, Settings *s, const Input *in);
void keys_draw(const KeyConfig *k, const Settings *s, SDL_Renderer *r, const Font *f, const Sprites *sp);
/* Les six cibles avec leur touche, disposées comme à l'écran de jeu, puis scratch et pause.
   Occupe KEYS_MAP_W x KEYS_MAP_H à partir de (x, y). */
#define KEYS_MAP_W 298.0f
#define KEYS_MAP_H 136.0f
void keys_draw_map(const Settings *s, SDL_Renderer *r, const Font *f, const Sprites *sp, float x, float y);

#endif
