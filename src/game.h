#ifndef GAME_H
#define GAME_H
#include <stdbool.h>
#include "input.h"
#include "sdl.h"
#include "rhythm.h"
#include "audio.h"
#include "font.h"
#include "sprites.h"
#include "background.h"
#include "menu.h"
#include "title.h"
#include "hostess.h"
#include "sfx.h"
#include "settings.h"
#include "update.h"
#include "calib.h"
#include "library.h"
#include "keys.h"
#include "howto.h"

/* Titre -> menu principal (SONGS / LIBRARY / OPTIONS / QUIT) -> sélection de chanson (SCREEN_MENU) -> jeu ;
   OPTIONS -> calibration */
typedef enum { SCREEN_TITLE, SCREEN_MAIN, SCREEN_MENU, SCREEN_LIBRARY, SCREEN_OPTIONS, SCREEN_CALIB, SCREEN_HOWTO, SCREEN_KEYS, SCREEN_PLAY } Screen;

/* Tout l'état du jeu vit ici. Pas de variables globales dans la logique de jeu. */
typedef struct {
    SDL_Renderer *renderer;       /* appartient à main.c ; sert à charger les textures d'une chanson */
    Screen      screen;
    Menu        menu;
    Title       title;            /* écran d'accueil */
    SDL_Texture *city_title;      /* « After Hours » : la ville mauve (accueil), statique */
    SDL_Texture *city_menu;       /* la ville sombre (menus) */
    Hostess     host;             /* images de l'hôtesse (résultats, chargement, pause) */
    Sfx         sfx;              /* bruitages et musique des menus (périphérique fermé pendant une chanson) */
    Font        font;
    Sprites     sprites;
    /* Chanson en cours (valide si song_loaded) */
    RhythmState rhythm;
    Audio       audio;
    Background  background;
    bool        song_loaded;
    int         loading;          /* > 0 : chargement en cours (une étape par image, voir start_song) */
    char        load_path[CHART_PATH];   /* carte à charger */
    int         load_done, load_total;   /* étapes terminées / à faire (la vidéo ajoute une étape) */
    bool        audio_started;
    int         entry;            /* index dans menu.entries, -1 si carte hors menu */
    bool        result_recorded;  /* score de fin déjà enregistré */
    bool        results_voice;    /* voix du rang déjà jouée */
    bool        title_voice;      /* voix de l'écran d'accueil déjà jouée */
    bool        new_best;
    bool        paused;
    int         pause_sel;        /* option du menu pause : PAUSE_RESUME / RESTART / MENU */
    float       countdown_ms;     /* > 0 : compte à rebours avant reprise (jeu figé) */
    int         countdown_n;      /* chiffre affiché du compte à rebours (bruitage à chaque changement) */
    bool        wants_quit;
    float       restart_hold;     /* durée de Select maintenu en jeu : relance au bout de HOLD_CONFIRM_S */
    float       quit_hold;        /* durée de Select + Start maintenus : quitte au bout de HOLD_CONFIRM_S */
    int         import_failed;    /* imports refusés au démarrage, et raison du dernier (menu principal) */
    char        import_error[200];
    float       time;             /* secondes depuis le lancement : animations d'UI (clignotements, pulsations) */
    bool        fixed_clock;      /* outil d'enregistrement : l'horloge de jeu ne suit pas l'audio (images rendues hors temps réel) */
    float       pause_cursor;     /* position affichée de la sélection du menu pause (suit pause_sel) */
    Settings    settings;         /* réglages du joueur (décalage audio, vérification des mises à jour), sauvegardés */
    Update      *update;          /* annonce d'une nouvelle version (update.h) ; NULL si désactivée */
    Library     *library;         /* bibliothèque en ligne (library.h) ; créée à la première ouverture */
    int         main_sel;         /* menu principal : MAIN_BEATMAPS / LIBRARY / OPTIONS / QUIT */
    float       main_cursor;
    int         opt_sel;          /* options : OPT_OFFSET / OPT_CALIBRATE */
    float       opt_cursor;
    int         howto_page;       /* HOW TO PLAY (howto.h) */
    Screen      howto_return, calib_return;   /* écran retrouvé en sortant */
    bool        howto_calib;      /* finir par l'offre de calibration : seulement au premier tutoriel (ensuite, elle est dans OPTIONS) */
    Tutorial    tuto;             /* HOW TO PLAY : étape jouable en cours (howto_page < HOWTO_CALIB) */
    char         next_path[CHART_PATH];   /* chanson suivante de la liste (résultats), vide = aucune */
    bool         songs_dirty;     /* chanson installée en arrière-plan : liste à relire dès que possible */
    KeyConfig   keyconfig;        /* écran OPTIONS > KEYBOARD (desktop) */
    bool        keyboard;         /* dernier appui au clavier : affiche le rappel des touches */
    Calib       calib;            /* écran de calibration (périphérique audio ouvert seulement sur cet écran) */
} Game;

/* chart_path : NULL = ouvre le menu ; sinon lance directement cette carte (desktop : ./vitagame carte.chart) */
void game_init(Game *g, SDL_Renderer *r, const char *chart_path);
void game_shutdown(Game *g);
/* Avant chaque lecture : contexte (menu, pause, jeu) et touches choisies */
void game_input_config(const Game *g, Input *in);
void game_update(Game *g, const Input *in, float dt);
void game_draw(const Game *g, SDL_Renderer *r);

#endif
