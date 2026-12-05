#ifndef INPUT_H
#define INPUT_H
#include <stdbool.h>

/* Boutons logiques, nommés comme sur la Vita. Le jeu ne lit QUE cette structure. */
typedef enum {
    BTN_CROSS, BTN_CIRCLE, BTN_SQUARE, BTN_TRIANGLE,
    BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT,
    BTN_L, BTN_R, BTN_START, BTN_SELECT,
    BTN_COUNT
} Button;

/* Clavier (desktop). En jeu, les six cibles et la scratch sont réglables (position physique de la touche : le même
   geste en AZERTY, QWERTY, etc.) ; Échap (pause) et Retour arrière (relancer) sont fixes. Hors jeu, les touches sont
   fixes : flèches, Entrée / Espace = Croix, Échap = Rond (= Start en pause), U Carré, I Triangle, Q L, E R, F Start,
   Retour arrière Select (positions QWERTY). */
typedef enum { KEY_UP, KEY_LEFT, KEY_DOWN, KEY_TRIANGLE, KEY_CIRCLE, KEY_CROSS, KEY_SCRATCH, KEY_ACTION_COUNT } KeyAction;
typedef enum { INPUT_MENU, INPUT_PAUSE, INPUT_PLAY } InputMode;

typedef struct {
    InputMode mode;            /* choisi par le jeu avant chaque lecture (game_input_config) */
    int   keys[KEY_ACTION_COUNT];   /* touches de jeu (SDL_Scancode) ; 0 = touche par défaut */
    int   key;                 /* touche du clavier qui vient d'être enfoncée (SDL_Scancode), 0 = aucune */
    bool  keyboard;            /* le dernier appui venait du clavier */
    bool  pad_xbox;            /* la dernière manette utilisée n'est pas une PlayStation (desktop) */

    bool  held[BTN_COUNT];     /* enfoncé cette frame */
    bool  pressed[BTN_COUNT];  /* vient d'être enfoncé (front montant) */
    float lx, ly;              /* stick gauche, [-1, 1], zone morte appliquée */
    float rx, ry;              /* stick droit */
    /* "Kick" (scratch, à la manière du jeu de référence) : à vrai une seule image, quand le stick gauche OU
       droit part du neutre vers une forte déflexion en peu de temps (un coup sec, pas une pression
       lente). Sens déterminé par la direction dominante du coup : bas/gauche = horaire, haut/droite =
       antihoraire. Indépendant de lx/ly (qui reçoivent aussi la croix directionnelle : un flick sur
       le stick réel, jamais un appui sur la croix). */
    bool  scratch_cw, scratch_ccw;
    bool  quit_requested;      /* fermeture fenêtre (desktop) */
} Input;

/* Touche par défaut d'une action ; une touche réservée (Échap, Entrée, Retour arrière) ne peut pas être choisie */
int  input_default_key(KeyAction a);
bool input_key_reserved(int scancode);
/* Nom imprimé sur le clavier du joueur à la position `scancode` (suit la disposition active) */
void input_key_label(int scancode, char *out, int cap);

void input_init(void);
bool input_starts_on_keyboard(void);   /* desktop sans manette branchée */
void input_poll(Input *in, float dt);
void input_shutdown(void);

#endif
