#include "input.h"
#include "sdl.h"
#include <math.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

/*
 * Une seule API pour les deux plateformes : SDL_GameController.
 * Sur Vita, SDL expose la console comme une manette : Croix = A, Rond = B,
 * Carré = X, Triangle = Y. Sur desktop, clavier + manette éventuelle.
 */

#define DEADZONE 0.20f

/* Détection du "kick" (scratch) sur un stick : il part dès que le stick BOUGE, sur la valeur brute (sans la zone
   morte de 20 % du jeu, qui obligerait à un mouvement déjà franc), sans condition de vitesse ni de bout de course :
   un vrai coup sec est difficile à faire sur les petits sticks de la Vita.
   - SCRATCH_TRIGGER : déflexion brute qui déclenche le coup (0,12 = 12 % de la course, au-dessus de la dérive d'un
     stick au repos, de l'ordre de quelques %) ;
   - SCRATCH_REARM : le stick doit revenir en dessous (quasi neutre) pour qu'un nouveau coup puisse partir dans le
     même sens (sinon un stick maintenu dévié redéclencherait à chaque image). Un coup dans l'autre sens repart
     tout de suite, même sans repasser par le neutre (aller-retour rapide : le stick peut traverser le centre
     entre deux images). */
#define SCRATCH_TRIGGER      0.12f
#define SCRATCH_REARM        0.07f
#define SCRATCH_DIR_MARGIN   1.25f   /* une direction l'emporte si son axe dépasse l'autre de 25 % (diagonales : on ne rebascule pas) */

typedef struct { bool fired; int dir; } KickState;   /* dir du dernier coup : +1 horaire, -1 antihoraire */
static KickState kick_l, kick_r;

static SDL_GameController *pad = NULL;

/* État de l'image précédente, pour calculer les fronts avec la correspondance de l'image courante : une touche déjà
   enfoncée au moment où l'on passe d'un menu au jeu ne compte pas comme un nouvel appui */
static Uint8 last_keys[SDL_NUM_SCANCODES];
static bool  last_pad[BTN_COUNT];

static const int DEFAULT_KEYS[KEY_ACTION_COUNT] = {
    SDL_SCANCODE_E, SDL_SCANCODE_S, SDL_SCANCODE_X,   /* haut, gauche, bas */
    SDL_SCANCODE_I, SDL_SCANCODE_K, SDL_SCANCODE_M,   /* triangle, rond, croix (M en QWERTY = « , » en AZERTY) */
    SDL_SCANCODE_SPACE,
};
static const Button ACTION_BUTTON[KEY_ACTION_COUNT] = { BTN_UP, BTN_LEFT, BTN_DOWN, BTN_TRIANGLE, BTN_CIRCLE, BTN_CROSS, BTN_R };

int input_default_key(KeyAction a) { return DEFAULT_KEYS[a]; }

bool input_key_reserved(int sc) {
    return sc == SDL_SCANCODE_ESCAPE || sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER
           || sc == SDL_SCANCODE_BACKSPACE;
}

void input_key_label(int sc, char *out, int cap) {
    const char *name = SDL_GetKeyName(SDL_GetKeyFromScancode((SDL_Scancode)sc));
    if (!name || !name[0]) name = SDL_GetScancodeName((SDL_Scancode)sc);
    snprintf(out, (size_t)cap, "%s", name && name[0] ? name : "?");
    for (char *p = out; *p; p++) if (!(*p & 0x80)) *p = (char)toupper((unsigned char)*p);
}

static void keyboard_buttons(const Input *in, const Uint8 *k, bool *held) {
    if (in->mode == INPUT_PLAY) {
        for (int a = 0; a < KEY_ACTION_COUNT; a++) {
            const int sc = in->keys[a] ? in->keys[a] : DEFAULT_KEYS[a];
            if (k[sc]) held[ACTION_BUTTON[a]] = true;
        }
        if (k[SDL_SCANCODE_ESCAPE]) held[BTN_START] = true;
        if (k[SDL_SCANCODE_BACKSPACE]) held[BTN_SELECT] = true;
        return;
    }
    if (k[SDL_SCANCODE_RETURN] || k[SDL_SCANCODE_KP_ENTER] || k[SDL_SCANCODE_SPACE]) held[BTN_CROSS] = true;
    if (k[SDL_SCANCODE_ESCAPE]) held[in->mode == INPUT_PAUSE ? BTN_START : BTN_CIRCLE] = true;
    if (k[SDL_SCANCODE_UP])        held[BTN_UP] = true;
    if (k[SDL_SCANCODE_DOWN])      held[BTN_DOWN] = true;
    if (k[SDL_SCANCODE_LEFT])      held[BTN_LEFT] = true;
    if (k[SDL_SCANCODE_RIGHT])     held[BTN_RIGHT] = true;
    if (k[SDL_SCANCODE_U])         held[BTN_SQUARE] = true;
    if (k[SDL_SCANCODE_I])         held[BTN_TRIANGLE] = true;
    if (k[SDL_SCANCODE_Q])         held[BTN_L] = true;
    if (k[SDL_SCANCODE_E])         held[BTN_R] = true;
    if (k[SDL_SCANCODE_F])         held[BTN_START] = true;
    if (k[SDL_SCANCODE_BACKSPACE]) held[BTN_SELECT] = true;
}

static bool pad_is_xbox(void) {
#ifdef __vita__
    return false;
#else
    if (!pad) return false;
    switch (SDL_GameControllerGetType(pad)) {
    case SDL_CONTROLLER_TYPE_PS3:
    case SDL_CONTROLLER_TYPE_PS4:
#if SDL_VERSION_ATLEAST(2, 0, 14)
    case SDL_CONTROLLER_TYPE_PS5:
#endif
        return false;
    default:
        return true;   /* Xbox et compatibles : la disposition la plus répandue sur PC */
    }
#endif
}

static void open_first_pad(void) {
    if (pad) return;
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (SDL_IsGameController(i)) {
            pad = SDL_GameControllerOpen(i);
            if (pad) return;
        }
    }
}

void input_init(void) { open_first_pad(); }

bool input_starts_on_keyboard(void) {
#ifdef __vita__
    return false;
#else
    return pad == NULL;
#endif
}

void input_shutdown(void) {
    if (pad) SDL_GameControllerClose(pad);
    pad = NULL;
}

/* Valeur brute du stick, [-1, 1], sans zone morte (détection du scratch) */
static float raw_axis(SDL_GameControllerAxis a) {
    if (!pad) return 0.0f;
    float v = SDL_GameControllerGetAxis(pad, a) / 32767.0f;
    return v < -1.0f ? -1.0f : v;
}

static float axis(SDL_GameControllerAxis a) {
    if (!pad) return 0.0f;
    float v = SDL_GameControllerGetAxis(pad, a) / 32767.0f;
    if (v < -1.0f) v = -1.0f;
    if (fabsf(v) < DEADZONE) return 0.0f;
    /* Remise à l'échelle après zone morte pour garder une réponse progressive */
    return (v > 0 ? v - DEADZONE : v + DEADZONE) / (1.0f - DEADZONE);
}

static bool btn(SDL_GameControllerButton b) {
    return pad && SDL_GameControllerGetButton(pad, b);
}

static void detect_kick(KickState *ks, float x, float y, bool *cw, bool *ccw) {
    float m = sqrtf(x * x + y * y);
    if (m < SCRATCH_REARM) { ks->fired = false; ks->dir = 0; return; }
    if (m < SCRATCH_TRIGGER) return;
    /* direction dominante : bas/gauche = horaire, haut/droite = antihoraire */
    bool horiz = fabsf(x) > fabsf(y) * SCRATCH_DIR_MARGIN, vert = fabsf(y) > fabsf(x) * SCRATCH_DIR_MARGIN;
    if (!horiz && !vert) {
        if (ks->fired) return;            /* diagonale franche : on garde la direction du coup déjà parti */
        horiz = fabsf(x) > fabsf(y);
    }
    int dir = horiz ? (x > 0.0f ? -1 : 1) : (y > 0.0f ? 1 : -1);
    if (ks->fired && ks->dir == dir) return;
    ks->fired = true;
    ks->dir = dir;
    if (dir > 0) *cw = true; else *ccw = true;
}

void input_poll(Input *in, float dt) {
    in->key = 0;
    in->pad_xbox = pad_is_xbox();

    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_QUIT: in->quit_requested = true; break;
#ifndef __vita__
        case SDL_KEYDOWN:
            in->keyboard = true;
            if (!e.key.repeat && !in->key) in->key = e.key.keysym.scancode;
            break;
        case SDL_CONTROLLERBUTTONDOWN: in->keyboard = false; break;
        case SDL_CONTROLLERAXISMOTION:
            if (e.caxis.value > 16000 || e.caxis.value < -16000) in->keyboard = false;
            break;
#endif
        case SDL_CONTROLLERDEVICEADDED: open_first_pad(); break;
        case SDL_CONTROLLERDEVICEREMOVED:
            if (pad && e.cdevice.which ==
                SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))) {
                SDL_GameControllerClose(pad);
                pad = NULL;
                open_first_pad();
            }
            break;
        /* TODO tactile : SDL_FINGERDOWN / SDL_FINGERMOTION (x, y normalisés 0..1).
           Sur Vita, touchId 0 = écran avant, 1 = pavé arrière. */
        default: break;
        }
    }

    static const struct { Button b; SDL_GameControllerButton pad; } PAD[] = {
        { BTN_CROSS, SDL_CONTROLLER_BUTTON_A }, { BTN_CIRCLE, SDL_CONTROLLER_BUTTON_B },
        { BTN_SQUARE, SDL_CONTROLLER_BUTTON_X }, { BTN_TRIANGLE, SDL_CONTROLLER_BUTTON_Y },
        { BTN_UP, SDL_CONTROLLER_BUTTON_DPAD_UP }, { BTN_DOWN, SDL_CONTROLLER_BUTTON_DPAD_DOWN },
        { BTN_LEFT, SDL_CONTROLLER_BUTTON_DPAD_LEFT }, { BTN_RIGHT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT },
        { BTN_L, SDL_CONTROLLER_BUTTON_LEFTSHOULDER }, { BTN_R, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER },
        { BTN_START, SDL_CONTROLLER_BUTTON_START }, { BTN_SELECT, SDL_CONTROLLER_BUTTON_BACK },
    };
    int nk = 0;
    const Uint8 *k = SDL_GetKeyboardState(&nk);
    bool prev[BTN_COUNT], now_pad[BTN_COUNT];
    for (int i = 0; i < BTN_COUNT; i++) { now_pad[PAD[i].b] = btn(PAD[i].pad); prev[i] = last_pad[i]; in->held[i] = false; }
    keyboard_buttons(in, last_keys, prev);
    keyboard_buttons(in, k, in->held);
    for (int i = 0; i < BTN_COUNT; i++) {
        if (now_pad[i]) in->held[i] = true;
        in->pressed[i] = in->held[i] && !prev[i];
    }
    memcpy(last_pad, now_pad, sizeof last_pad);
    memcpy(last_keys, k, (size_t)(nk < SDL_NUM_SCANCODES ? nk : SDL_NUM_SCANCODES));

    in->lx = axis(SDL_CONTROLLER_AXIS_LEFTX);
    in->ly = axis(SDL_CONTROLLER_AXIS_LEFTY);
    in->rx = axis(SDL_CONTROLLER_AXIS_RIGHTX);
    in->ry = axis(SDL_CONTROLLER_AXIS_RIGHTY);

    /* Détection du kick sur les axes bruts (avant le report de la croix directionnelle ci-dessous,
       sinon un appui sur Haut/Gauche/Bas déclencherait un scratch au passage). Stick gauche OU droit,
       équivalents (le joueur utilise le pouce disponible). */
    in->scratch_cw = in->scratch_ccw = false;
    (void)dt;
    detect_kick(&kick_l, raw_axis(SDL_CONTROLLER_AXIS_LEFTX), raw_axis(SDL_CONTROLLER_AXIS_LEFTY),
                &in->scratch_cw, &in->scratch_ccw);
    detect_kick(&kick_r, raw_axis(SDL_CONTROLLER_AXIS_RIGHTX), raw_axis(SDL_CONTROLLER_AXIS_RIGHTY),
                &in->scratch_cw, &in->scratch_ccw);

    /* La croix directionnelle / le clavier alimentent aussi le stick gauche */
    if (in->held[BTN_LEFT])  in->lx = -1.0f;
    if (in->held[BTN_RIGHT]) in->lx =  1.0f;
    if (in->held[BTN_UP])    in->ly = -1.0f;
    if (in->held[BTN_DOWN])  in->ly =  1.0f;
}
