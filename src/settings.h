#ifndef SETTINGS_H
#define SETTINGS_H

/* Réglages du joueur, gardés d'une session à l'autre dans SAVE_DIR "settings.txt" (une ligne « CLÉ valeur » par
   réglage ; les clés inconnues sont ignorées, les absentes gardent leur valeur par défaut). */

#include "input.h"
#include "chart.h"

#define SETTINGS_OFFSET_MIN  -300
#define SETTINGS_OFFSET_MAX   300

typedef struct {
    int audio_offset_ms;   /* calibration de latence (Audio.calib_ms) : < 0 = compense un son entendu en retard */
    int update_check;      /* 1 = vérifier au démarrage s'il existe une nouvelle version (Vita, réseau) ; 0 = jamais */
    int note_style;        /* style des notes : 0 = disque sombre à symbole, 1 = orbe, 2 = orbe à symbole, 3 = verre (essai « After Hours ») */
    int song_sort;         /* ordre de la liste des chansons (MenuSort) */
    int tutorial_seen;     /* HOW TO PLAY déjà montré (ou passé) */
    int music_vol, sfx_vol, voice_vol;   /* 0 (coupé) .. 10 */
    char last_song[CHART_ID_MAX];   /* ID de la chanson choisie en dernier : retrouvée au lancement */
    char last_diff[24];    /* et la difficulté choisie */
    int button_style;      /* symboles (desktop) : 0 = automatique, 1 = PlayStation, 2 = Xbox, 3 = clavier */
    int keys[KEY_ACTION_COUNT];   /* touches de jeu au clavier (SDL_Scancode) */
} Settings;

/* Vita : au premier lancement d'une version qui a changé de dossier de sauvegarde, recopie les réglages et
   les scores de l'ancien dossier (LEGACY_SAVE_DIR). Sans effet ailleurs ou si le nouveau dossier est déjà rempli. */
void settings_migrate_legacy(void);
/* Valeurs par défaut, puis celles du fichier s'il existe */
void settings_load(Settings *s);
void settings_save(const Settings *s);
/* Borne un décalage dans [SETTINGS_OFFSET_MIN, SETTINGS_OFFSET_MAX] */
int  settings_clamp_offset(int ms);

#endif
