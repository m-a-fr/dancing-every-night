#include "game.h"
#include "third_party/stb_image.h"
#include "config.h"
#include "ui.h"
#include "shapes.h"
#include "splash.h"
#include "howto.h"
#include "mapimport.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define MUSIC_FADE_MS 1500   /* fondu de la musique à la fin du morceau */

#define COUNTDOWN_MS 3000.0f
#define HOLD_CONFIRM_S   1.0f      /* relancer en jeu (Select) et quitter (Select + Start) : appui maintenu */
#define RESULTS_LOCK_MS  1500.0f   /* résultats : Rond et Select ignorés le temps que le joueur arrête de frapper */

enum { PAUSE_RESUME, PAUSE_RESTART, PAUSE_MENU, PAUSE_OPTIONS };
static const char *PAUSE_LABELS[PAUSE_OPTIONS] = { "RESUME", "RESTART", "SONG SELECT" };
enum { MAIN_BEATMAPS, MAIN_LIBRARY, MAIN_OPTIONS, MAIN_QUIT, MAIN_COUNT };
static const char *MAIN_LABELS[MAIN_COUNT] = { "SONGS", "LIBRARY", "OPTIONS", "QUIT" };
enum { OPT_OFFSET, OPT_CALIBRATE, OPT_MUSIC, OPT_EFFECTS, OPT_VOICE, OPT_UPDATES, OPT_NOTES,
#ifndef __vita__
       OPT_BUTTONS, OPT_KEYBOARD,
#endif
       OPT_HOWTO, OPT_COUNT };
static const char *OPT_LABELS[OPT_COUNT] = { "AUDIO OFFSET", "CALIBRATE", "MUSIC", "EFFECTS", "HOSTESS VOICE", "UPDATE CHECK", "NOTE STYLE",
#ifndef __vita__
    "BUTTON STYLE", "KEYBOARD",
#endif
    "HOW TO PLAY" };
#ifdef __vita__
#define OPT_STEP 38.0f
#define OPT_Y0  122.0f
#else
#define OPT_STEP 32.0f   /* deux rangées de plus */
#define OPT_Y0  116.0f
static const char *BUTTON_STYLE_NAMES[4] = { "AUTO", "PLAYSTATION", "XBOX", "KEYBOARD" };
#endif
static const char *NOTE_STYLE_NAMES[4] = { "CLASSIC", "ORB", "ORB + SYMBOL", "GLASS" };


/* Fond statique « After Hours » (images 960x544 de assets/ui/) : texture, ou NULL si le fichier manque */
static SDL_Texture *load_city(SDL_Renderer *r, const char *path) {
    int w, h, n;
    unsigned char *px = stbi_load(path, &w, &h, &n, 4);
    if (!px) return NULL;
    SDL_Texture *t = NULL;
    SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormatFrom(px, w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32);
    if (surf) {
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
        t = SDL_CreateTextureFromSurface(r, surf);
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
        SDL_FreeSurface(surf);
    }
    stbi_image_free(px);
    return t;
}

static void stop_song(Game *g) {
    if (!g->song_loaded) return;
    if (g->audio.dev || g->audio.music) audio_shutdown(&g->audio);
    background_free(&g->background);
    rhythm_shutdown(&g->rhythm);
    g->song_loaded = false;
}

/* Retour au menu : le périphérique des bruitages et de la musique de fond se rouvre */
static void go_menu(Game *g) {
    g->screen = SCREEN_MENU;
    preview_open(&g->menu.preview);   /* porte aussi les bruitages et la musique de fond du menu */
}

/* La chanson et la difficulté choisies, pour les retrouver au prochain lancement */
static void remember_selection(Game *g) {
    char id[CHART_ID_MAX], diff[sizeof g->settings.last_diff];
    if (!menu_selection(&g->menu, id, sizeof id, diff, sizeof diff)) return;
    if (!strcmp(id, g->settings.last_song) && !strcmp(diff, g->settings.last_diff)) return;
    snprintf(g->settings.last_song, sizeof g->settings.last_song, "%s", id);
    snprintf(g->settings.last_diff, sizeof g->settings.last_diff, "%s", diff);
    settings_save(&g->settings);
}

/* Chargement par étapes : la fiche de chargement s'affiche dès l'appui, puis chaque image fait une étape bloquante —
   1. carte et image de fond, 2. piste audio, 3. index de la vidéo (si la chanson en a une). La barre montre les étapes
   réellement terminées ; l'étape en cours (celle qui bloque l'affichage) est nommée sous la barre. La vidéo prend ensuite
   le relais de l'image en fondu, dès que sa première image est décodée. */
static void start_song(Game *g, const char *path, int entry) {
    stop_song(g);
    snprintf(g->load_path, sizeof g->load_path, "%s", path);
    g->entry = entry;
    const int next = menu_next_entry(&g->menu, entry);   /* retenue avant que le tri « récemment jouées » ne bouge */
    snprintf(g->next_path, sizeof g->next_path, "%s", next >= 0 ? g->menu.entries[next].path : "");
    menu_mark_played(&g->menu, entry);
    g->load_done = 0;
    g->load_total = 2;
    g->loading = 1;
    g->audio_started = false;
    g->result_recorded = false;
    g->results_voice = false;
    g->new_best = false;
    g->paused = false;
    g->countdown_ms = 0.0f;
    g->screen = SCREEN_PLAY;
    sfx_bgm_target(&g->sfx, 0.0f);   /* pas de musique de fond en partie */
}

static void load_step(Game *g) {
    const Uint32 t0 = SDL_GetTicks();
    if (g->load_done == 0) {
        rhythm_init(&g->rhythm, g->load_path);
        background_load(&g->background, g->renderer, g->rhythm.chart.background_path, g->rhythm.chart.background_dim);
        g->background.image_fade = 1.0f; /* visible tout de suite pendant le chargement (pas de fondu depuis le noir) */
        g->song_loaded = true;
        menu_suspend(&g->menu);          /* ferme le périphérique du menu ; l'audio de jeu prend le relais */
        if (g->rhythm.chart.video_path[0]) g->load_total = 3;
    } else if (g->load_done == 1) {
        audio_init(&g->audio, g->rhythm.chart.audio_path);
        audio_attach_sfx(&g->audio, &g->sfx);   /* sons de frappe et de pause dans le périphérique de jeu */
        audio_set_calibration(&g->audio, g->settings.audio_offset_ms);
    } else {
        background_load_video(&g->background, g->renderer, g->rhythm.chart.video_path, g->rhythm.chart.video_offset_ms);
        background_seek(&g->background, 0.0f); /* première image dès le départ */
    }
    fprintf(stderr, "loading: étape %d/%d en %u ms\n", g->load_done + 1, g->load_total, (unsigned)(SDL_GetTicks() - t0));
    if (++g->load_done >= g->load_total) g->loading = 0;
}

void game_init(Game *g, SDL_Renderer *r, const char *chart_path) {
    *g = (Game){0};
    g->renderer = r;
    settings_migrate_legacy();   /* avant tout chargement : les scores (menu_init) en profitent aussi */
    settings_load(&g->settings);
    rhythm_set_note_style(g->settings.note_style);
    /* Écran de démarrage tout de suite, puis la barre avance entre les chargements (parts mesurées sur desktop) */
    Splash splash;
    splash_init(&splash, r);
    splash_show(&splash, r, 0.0f);
    font_init(&g->font, r);
    splash.font = &g->font;   /* à partir de là l'écran de démarrage affiche le logo et « LOADING » */
    splash_show(&splash, r, 0.20f);
    sprites_init(&g->sprites, r);
    {
        float lcx, rcx, cy, rx, ry;
        rhythm_arc_geometry(&lcx, &rcx, &cy, &rx, &ry);
        /* « After Hours » : le cercle d'approche à l'échelle 1 passe par les six cibles (voir rhythm.c) */
        sprites_build_big_arcs(&g->sprites, r, SCREEN_W / 2.0f, cy, rcx + rx - SCREEN_W / 2.0f);
        (void)lcx; (void)ry;
    }
    splash_show(&splash, r, 0.32f);
    /* Maps déposées dans import/ : décompressées avant de lister les chansons (voir mapimport.h) */
    MapImport imp;
    int pending = mapimport_scan(&imp);
    for (int i = 0; i < pending; i++) {
        char label[48];
        snprintf(label, sizeof label, "IMPORTING SONGS %d / %d", i + 1, pending);
        splash_show_label(&splash, r, 0.32f + 0.14f * (float)i / (float)pending, &g->font, label);
        mapimport_run(&imp, i);
    }
    if (pending) {
        g->import_failed = imp.failed;
        snprintf(g->import_error, sizeof g->import_error, "%s", imp.error);
    }
    splash_show(&splash, r, 0.46f);
    menu_init(&g->menu, r);
    menu_set_sort(&g->menu, (MenuSort)g->settings.song_sort);
    if (g->settings.last_song[0]) {   /* la liste s'ouvre là où le joueur l'avait laissée */
        snprintf(g->menu.want_diff, sizeof g->menu.want_diff, "%s", g->settings.last_diff);
        menu_show_song(&g->menu, g->settings.last_song, "");
    }
    splash_show(&splash, r, 0.56f);
    title_init(&g->title, r);
    g->city_title = load_city(r, ASSET_PATH("ui/city_title.jpg"));
    g->city_menu = load_city(r, ASSET_PATH("ui/city_menu.jpg"));
    hostess_init(&g->host, r);
    splash_show(&splash, r, 0.75f);
    sfx_init(&g->sfx);
    sfx_set_volumes(&g->sfx, g->settings.music_vol, g->settings.sfx_vol, g->settings.voice_vol);
    g->entry = -1;
    g->menu.preview.sfx = &g->sfx;
    if (chart_path) {
        start_song(g, chart_path, menu_find_entry(&g->menu, chart_path));
    } else {
        g->screen = SCREEN_TITLE;
        sfx_bgm_load(&g->sfx, ASSET_PATH("audio/bgm/menu.ogg"));
        preview_open(&g->menu.preview);
        sfx_play(&g->sfx, SFX_VOICE_TITLE);   /* premier son du jeu */
        g->title_voice = true;
    }
    splash_show(&splash, r, 1.0f);
    splash_shutdown(&splash);
    if (!chart_path && g->settings.update_check) { g->update = update_create(); update_start(g->update, GAME_VERSION); }
}

void game_shutdown(Game *g) {
    remember_selection(g);
    stop_song(g);
    if (g->screen == SCREEN_CALIB) calib_stop(&g->calib);
    howto_stop(&g->tuto);
    library_destroy(g->library);
    menu_shutdown(&g->menu);   /* ferme le périphérique qui mixe les bruitages : ils peuvent ensuite être libérés */
    sfx_shutdown(&g->sfx);
    title_shutdown(&g->title);
    if (g->city_title) SDL_DestroyTexture(g->city_title);
    if (g->city_menu) SDL_DestroyTexture(g->city_menu);
    hostess_shutdown(&g->host);
    sprites_shutdown(&g->sprites);
    font_shutdown(&g->font);
}

static void restart_song(Game *g) {
    rhythm_restart(&g->rhythm);
    g->audio_started = false; /* la musique redémarre à la fin du compte à rebours */
    g->result_recorded = false;
    g->results_voice = false;
    g->new_best = false;
}

static void update_pause_menu(Game *g, const Input *in, float dt) {
    if (in->pressed[BTN_DOWN]) g->pause_sel = (g->pause_sel + 1) % PAUSE_OPTIONS;
    if (in->pressed[BTN_UP])   g->pause_sel = (g->pause_sel + PAUSE_OPTIONS - 1) % PAUSE_OPTIONS;

    ui_approach(&g->pause_cursor, (float)g->pause_sel, 18.0f, dt);

    /* Décalage audio (L = -10 ms, R = +10 ms) : en pause, car en jeu L et R valident les scratches ; sauvegardé */
    if (in->pressed[BTN_L] || in->pressed[BTN_R]) {
        g->settings.audio_offset_ms = settings_clamp_offset(g->settings.audio_offset_ms + (in->pressed[BTN_R] ? 10 : -10));
        audio_set_calibration(&g->audio, g->settings.audio_offset_ms);
        settings_save(&g->settings);
    }

    int choice = -1;
    if (in->pressed[BTN_START]) choice = PAUSE_RESUME;
    if (in->pressed[BTN_CROSS]) choice = g->pause_sel;

    if (choice == PAUSE_RESUME || choice == PAUSE_RESTART) {
        if (choice == PAUSE_RESTART) restart_song(g);
        g->paused = false;
        g->countdown_ms = COUNTDOWN_MS;
        g->countdown_n = 0;
        sfx_play(&g->sfx, SFX_PAUSE_CLOSE);
    } else if (choice == PAUSE_MENU) {
        stop_song(g);
        go_menu(g);
    }
}

/* Un bruitage par type d'évènement de l'image (pas d'empilement si plusieurs notes tombent ensemble) */
static void play_hit_sounds(Game *g, RhythmState *rh) {
    if (rh->snd_judgment[JUDGE_PERFECT]) sfx_play(&g->sfx, SFX_PERFECT);
    else if (rh->snd_judgment[JUDGE_GOOD]) sfx_play(&g->sfx, SFX_GOOD);
    if (rh->snd_scratch) sfx_play(&g->sfx, SFX_SCRATCH);
    if (rh->snd_judgment[JUDGE_MISS]) sfx_play(&g->sfx, SFX_MISS);
    memset(rh->snd_judgment, 0, sizeof rh->snd_judgment);
    rh->snd_scratch = 0;
}

static void update_play(Game *g, const Input *in, float dt) {
    if (g->loading > 0) {
        background_update(&g->background, dt);
        load_step(g);   /* la fiche de cette étape a été affichée à l'image précédente */
        return;
    }

    bool finished = g->rhythm.finished;

    /* Select : en jeu il faut le maintenir (un appui accidentel effacerait la partie) ; sur les résultats un appui
       suffit, mais Select et Rond (une cible de jeu) sont d'abord ignorés */
    Input held_in = *in;
    const bool restart_held = !finished && !g->paused && g->countdown_ms <= 0.0f && in->held[BTN_SELECT] && !in->held[BTN_START];
    const float before = g->restart_hold;
    g->restart_hold = restart_held ? before + dt : 0.0f;
    if (!finished) held_in.pressed[BTN_SELECT] = before < HOLD_CONFIRM_S && g->restart_hold >= HOLD_CONFIRM_S;
    else {   /* résultats : Croix = rejouer, Triangle = chanson suivante, Rond = liste */
        const bool open = g->rhythm.results_ms >= RESULTS_LOCK_MS;
        held_in.pressed[BTN_SELECT] = open && in->pressed[BTN_CROSS];   /* même chemin que la relance en jeu */
        if (!open) held_in.pressed[BTN_CIRCLE] = held_in.pressed[BTN_TRIANGLE] = false;
    }
    in = &held_in;

    background_update(&g->background, dt); /* fondus + téléversement de l'image vidéo, même en pause */

    /* Retour au menu depuis l'écran de résultats (Rond est une lane en jeu) */
    if (finished && in->pressed[BTN_CIRCLE]) {
        stop_song(g);
        go_menu(g);
        return;
    }

    if (finished && in->pressed[BTN_TRIANGLE] && g->next_path[0]) {
        char path[CHART_PATH];
        snprintf(path, sizeof path, "%s", g->next_path);
        const int next = menu_find_entry(&g->menu, path);
        if (next >= 0) {
            menu_select_entry(&g->menu, next);   /* la liste suit, pour le retour */
            sfx_play(&g->sfx, SFX_START);
            start_song(g, path, next);
            return;
        }
    }

    if (g->paused) { update_pause_menu(g, in, dt); return; }

    /* Start : pause (ou annule le compte à rebours de reprise et repasse en pause) */
    if (in->pressed[BTN_START] && !finished) {
        g->paused = true;
        g->pause_sel = PAUSE_RESUME;
        g->pause_cursor = PAUSE_RESUME;
        g->countdown_ms = 0.0f;
        audio_set_paused(&g->audio, true);
        sfx_play(&g->sfx, SFX_PAUSE_OPEN);
        return;
    }

    if (g->countdown_ms > 0.0f) {
        g->countdown_ms -= dt * 1000.0f;
        int n = (int)((g->countdown_ms + 999.0f) / 1000.0f);
        if (g->countdown_ms <= 0.0f) sfx_play(&g->sfx, SFX_TICK_GO);
        else if (n != g->countdown_n) sfx_play(&g->sfx, SFX_TICK);
        g->countdown_n = n;
        if (g->countdown_ms <= 0.0f) {
            g->countdown_ms = 0.0f;
            if (g->audio_started) audio_set_paused(&g->audio, false);
        }
        return;
    }

    /* La musique (ou le métronome) démarre avec la carte, et se relance avec elle (Select) */
    if (!g->audio_started || in->pressed[BTN_SELECT]) {
        audio_start(&g->audio, g->rhythm.chart.bpm, g->rhythm.chart.offset_ms, SONG_LEAD_IN_MS);
        g->audio_started = true;
        g->result_recorded = false;
    g->results_voice = false;
        g->new_best = false;
    }

    rhythm_update(&g->rhythm, in, dt);
    play_hit_sounds(g, &g->rhythm);
    if (audio_has_music(&g->audio) && !g->fixed_clock) rhythm_sync_time(&g->rhythm, audio_song_time_ms(&g->audio));
    background_seek(&g->background, g->rhythm.song_time_ms);

    /* voix de l'hôtesse : celle du rang, dès qu'elle entre (le rang passe devant elle à sa seconde phrase) */
    if (g->rhythm.finished && !g->results_voice && g->rhythm.results_ms >= RESULTS_HOST_MS) {
        static const SfxId RANK_VOICE[5] = { SFX_VOICE_RANK_S, SFX_VOICE_RANK_A, SFX_VOICE_RANK_B, SFX_VOICE_RANK_CD,
                                             SFX_VOICE_RANK_CD };
        sfx_play(&g->sfx, RANK_VOICE[rhythm_rank(&g->rhythm)]);
        g->results_voice = true;
    }

    if (g->rhythm.finished && !g->result_recorded) {
        g->result_recorded = true;
        audio_fade_out(&g->audio, MUSIC_FADE_MS);   /* fin du morceau : la musique s'éteint sous les résultats */
        const int medals = (g->rhythm.combo_breaks == 0 ? MEDAL_FULL_COMBO : 0)
                         | (g->rhythm.judgment_count[JUDGE_GOOD] == 0 && g->rhythm.judgment_count[JUDGE_MISS] == 0 ? MEDAL_ALL_PERFECT : 0);
        g->rhythm.has_next = g->next_path[0] != '\0';
        g->new_best = menu_record_result(&g->menu, g->entry, g->rhythm.score, rhythm_rank(&g->rhythm), medals);
    }
}

/* Bruitages du menu, déduits du changement de sélection (le menu ne connaît pas le son) et musique de fond
   baissée tant qu'un extrait de chanson est voulu */
typedef struct { MenuTab tab; bool in_pack; int pack, song, diff; bool confirm_delete; MenuSort sort; } MenuSel;
static void menu_sfx(Game *g, const MenuSel *b) {
    Menu *m = &g->menu;
    if (m->just_deleted)                 { sfx_play(&g->sfx, SFX_QUIT); m->just_deleted = false; }
    else if (m->just_marked)             { sfx_play(&g->sfx, SFX_CONFIRM); m->just_marked = false; }
    else if (m->confirm_delete != b->confirm_delete) sfx_play(&g->sfx, m->confirm_delete ? SFX_CONFIRM : SFX_CANCEL);
    else if (m->tab != b->tab || m->sort != b->sort) sfx_play(&g->sfx, SFX_TAB);
    else if (m->in_pack != b->in_pack)   sfx_play(&g->sfx, m->in_pack ? SFX_CONFIRM : SFX_CANCEL);
    else if (m->pack != b->pack || m->song != b->song) sfx_play(&g->sfx, SFX_CURSOR);
    else if (m->diff != b->diff)         sfx_play(&g->sfx, SFX_DIFFICULTY);
    sfx_bgm_target(&g->sfx, m->preview.want_path[0] ? 0.0f : 1.0f);
}

/* Menu principal et options : scène du titre qui défile, musique de fond, aucun extrait de chanson */
static void menu_ambient(Game *g, float dt) {
    title_update(&g->title, dt);
    preview_want(&g->menu.preview, "", 0);
    preview_update(&g->menu.preview, dt);
    sfx_bgm_target(&g->sfx, 1.0f);
}

/* Haut / bas dans une liste en cascade (boucle), avec le bruitage du curseur */
static void list_nav(Game *g, const Input *in, int *sel, float *cursor, int n, float dt) {
    int before = *sel;
    if (in->pressed[BTN_DOWN]) *sel = (*sel + 1) % n;
    if (in->pressed[BTN_UP])   *sel = (*sel + n - 1) % n;
    if (*sel != before) sfx_play(&g->sfx, SFX_CURSOR);
    ui_approach(cursor, (float)*sel, 18.0f, dt);
}

static void update_main(Game *g, const Input *in, float dt) {
    menu_ambient(g, dt);
    list_nav(g, in, &g->main_sel, &g->main_cursor, MAIN_COUNT, dt);
    if (in->pressed[BTN_CIRCLE]) { g->screen = SCREEN_TITLE; sfx_play(&g->sfx, SFX_CANCEL); return; }
    if (!in->pressed[BTN_CROSS]) return;
    if (g->main_sel == MAIN_BEATMAPS) {
        g->screen = SCREEN_MENU;
        sfx_play(&g->sfx, SFX_CONFIRM);
    } else if (g->main_sel == MAIN_LIBRARY) {
        if (!g->library) g->library = library_create(g->renderer);
        library_open(g->library);
        g->screen = SCREEN_LIBRARY;
        sfx_play(&g->sfx, SFX_CONFIRM);
    } else if (g->main_sel == MAIN_OPTIONS) {
        g->screen = SCREEN_OPTIONS;
        g->opt_sel = 0;
        g->opt_cursor = 0.0f;
        sfx_play(&g->sfx, SFX_CONFIRM);
    } else {
        sfx_play(&g->sfx, SFX_QUIT);
        g->wants_quit = true;
    }
}

static void update_library(Game *g, const Input *in, float dt) {
    menu_ambient(g, dt);
    int ev = library_update(g->library, in, dt);
    if (ev & LIB_EV_BACK) { g->screen = SCREEN_MAIN; sfx_play(&g->sfx, SFX_CANCEL); }
    else if (ev & LIB_EV_PLAY) {   /* la chanson installée, prête à être lancée dans SONGS */
        if (menu_show_song(&g->menu, g->library->play_id, g->library->play_alt)) {
            g->screen = SCREEN_MENU;
            sfx_play(&g->sfx, SFX_CONFIRM);
        }
    }
    else if (ev & LIB_EV_CONFIRM) sfx_play(&g->sfx, SFX_CONFIRM);
    else if (ev & LIB_EV_CHANGE) sfx_play(&g->sfx, SFX_DIFFICULTY);
    else if (ev & LIB_EV_CURSOR) sfx_play(&g->sfx, SFX_CURSOR);
}

static void start_calib(Game *g, Screen back) {
    g->calib_return = back;
    menu_suspend(&g->menu);    /* ferme le périphérique du menu : la calibration ouvre le sien (un seul sur Vita) */
    g->sfx.bgm_target = g->sfx.bgm_gain = 0.0f;   /* pas de musique de fond sous le métronome */
    calib_start(&g->calib, &g->sfx);
    g->screen = SCREEN_CALIB;
    sfx_play(&g->sfx, SFX_CONFIRM);
}

static void open_howto(Game *g, Screen back) {
    g->howto_page = 0;
    g->howto_return = back;
    g->howto_calib = !g->settings.tutorial_seen;
    g->screen = SCREEN_HOWTO;
    sfx_play(&g->sfx, SFX_CONFIRM);
}

/* Vu ou passé : ne revient plus tout seul */
static void close_howto(Game *g) {
    howto_stop(&g->tuto);
    if (!g->settings.tutorial_seen) {
        g->settings.tutorial_seen = 1;
        settings_save(&g->settings);
    }
}

static void update_howto(Game *g, const Input *in, float dt) {
    menu_ambient(g, dt);
    if (g->howto_page < HOWTO_CALIB) {   /* étape jouable : Start passe tout le tutoriel */
        if (in->pressed[BTN_START]) {
            close_howto(g);
            g->screen = g->howto_return;
            sfx_play(&g->sfx, SFX_CANCEL);
            return;
        }
        if (!g->tuto.loaded || g->tuto.step != g->howto_page) howto_start(&g->tuto, g->howto_page);
        Input play = *in;
        play.pressed[BTN_SELECT] = false;   /* pas de « relancer la carte » ici */
        const bool passed = howto_update(&g->tuto, &play, dt);
        play_hit_sounds(g, &g->tuto.rh);
        if (passed) {
            g->howto_page++;
            sfx_play(&g->sfx, SFX_CONFIRM);
            if (g->howto_page == HOWTO_CALIB) {
                howto_stop(&g->tuto);
                if (!g->howto_calib) { close_howto(g); g->screen = g->howto_return; }   /* tutoriel rejoué : fini */
            }
        }
        return;
    }
    if (in->pressed[BTN_CROSS]) {   /* offre de calibration */
        close_howto(g);
        start_calib(g, g->howto_return);
    } else if (in->pressed[BTN_TRIANGLE]) {
        close_howto(g);
        g->screen = g->howto_return;
        sfx_play(&g->sfx, SFX_CANCEL);
    } else if (in->pressed[BTN_CIRCLE]) {   /* retour à la dernière étape */
        g->howto_page = HOWTO_CALIB - 1;
        sfx_play(&g->sfx, SFX_CURSOR);
    }
}

static void update_options(Game *g, const Input *in, float dt) {
    menu_ambient(g, dt);
    list_nav(g, in, &g->opt_sel, &g->opt_cursor, OPT_COUNT, dt);
    if (g->opt_sel == OPT_OFFSET) {   /* ← → : 1 ms, L / R : 10 ms */
        int d = (in->pressed[BTN_RIGHT] ? 1 : 0) - (in->pressed[BTN_LEFT] ? 1 : 0) + (in->pressed[BTN_R] ? 10 : 0)
              - (in->pressed[BTN_L] ? 10 : 0);
        if (d) {
            g->settings.audio_offset_ms = settings_clamp_offset(g->settings.audio_offset_ms + d);
            settings_save(&g->settings);
            sfx_play(&g->sfx, SFX_DIFFICULTY);
        }
    }
    if (g->opt_sel >= OPT_MUSIC && g->opt_sel <= OPT_VOICE) {   /* ← → : volume, 0 = coupé */
        int *vol = g->opt_sel == OPT_MUSIC ? &g->settings.music_vol : g->opt_sel == OPT_EFFECTS ? &g->settings.sfx_vol
                                                                                             : &g->settings.voice_vol;
        const int to = *vol + (in->pressed[BTN_RIGHT] ? 1 : 0) - (in->pressed[BTN_LEFT] ? 1 : 0);
        if (to != *vol && to >= 0 && to <= 10) {
            *vol = to;
            sfx_set_volumes(&g->sfx, g->settings.music_vol, g->settings.sfx_vol, g->settings.voice_vol);
            settings_save(&g->settings);
            sfx_play(&g->sfx, g->opt_sel == OPT_VOICE ? SFX_VOICE_TITLE : SFX_DIFFICULTY);   /* on entend le réglage */
        }
    }
    if (g->opt_sel == OPT_UPDATES && (in->pressed[BTN_CROSS] || in->pressed[BTN_LEFT] || in->pressed[BTN_RIGHT])) {
        g->settings.update_check = !g->settings.update_check;
        settings_save(&g->settings);
        if (g->settings.update_check && !g->update) { g->update = update_create(); update_start(g->update, GAME_VERSION); }
        sfx_play(&g->sfx, SFX_DIFFICULTY);
    }
    if (g->opt_sel == OPT_NOTES && (in->pressed[BTN_CROSS] || in->pressed[BTN_LEFT] || in->pressed[BTN_RIGHT])) {
        const int d = in->pressed[BTN_LEFT] ? 3 : 1;   /* ← : précédent, → et Croix : suivant (4 styles) */
        g->settings.note_style = (g->settings.note_style + d) % 4;
        rhythm_set_note_style(g->settings.note_style);
        settings_save(&g->settings);
        sfx_play(&g->sfx, SFX_DIFFICULTY);
    }
#ifndef __vita__
    if (g->opt_sel == OPT_BUTTONS && (in->pressed[BTN_CROSS] || in->pressed[BTN_LEFT] || in->pressed[BTN_RIGHT])) {
        g->settings.button_style = (g->settings.button_style + (in->pressed[BTN_LEFT] ? 3 : 1)) % 4;
        settings_save(&g->settings);
        sfx_play(&g->sfx, SFX_DIFFICULTY);
    }
#endif
    if (in->pressed[BTN_CIRCLE]) { g->screen = SCREEN_MAIN; sfx_play(&g->sfx, SFX_CANCEL); return; }
    if (in->pressed[BTN_CROSS] && g->opt_sel == OPT_CALIBRATE) start_calib(g, SCREEN_OPTIONS);
    else if (in->pressed[BTN_CROSS] && g->opt_sel == OPT_HOWTO) open_howto(g, SCREEN_OPTIONS);
#ifndef __vita__
    else if (in->pressed[BTN_CROSS] && g->opt_sel == OPT_KEYBOARD) {
        g->keyconfig = (KeyConfig){0};
        g->screen = SCREEN_KEYS;
        sfx_play(&g->sfx, SFX_CONFIRM);
    }
#endif
}

static void leave_calib(Game *g) {
    calib_stop(&g->calib);
    preview_open(&g->menu.preview);   /* rouvre le périphérique du menu (bruitages, musique de fond) */
    g->screen = g->calib_return;
}

static void update_calib(Game *g, const Input *in, float dt) {
    calib_update(&g->calib, in, dt);
    if (in->pressed[BTN_CIRCLE]) { leave_calib(g); sfx_play(&g->sfx, SFX_CANCEL); return; }
    if (g->calib.phase == CALIB_RUNNING) return;
    if (in->pressed[BTN_TRIANGLE]) {
        calib_restart(&g->calib);
        sfx_play(&g->sfx, SFX_CONFIRM);
    } else if (in->pressed[BTN_CROSS] && g->calib.phase == CALIB_RESULT) {
        g->settings.audio_offset_ms = g->calib.result_ms;
        settings_save(&g->settings);
        leave_calib(g);
        sfx_play(&g->sfx, SFX_CONFIRM);
    }
}

/* File de téléchargement : avance quel que soit l'écran. La liste des chansons n'est relue qu'hors partie (la partie
   désigne sa carte par son rang dans la liste) et hors confirmation de suppression. */
static void update_downloads(Game *g) {
    const bool playing = g->screen == SCREEN_PLAY || g->screen == SCREEN_CALIB;
    const int ev = library_tick(g->library, playing, g->screen == SCREEN_MENU);
    if (ev & LIB_EV_INSTALLED) g->songs_dirty = true;
    if (!g->songs_dirty || playing || (g->screen == SCREEN_MENU && g->menu.confirm_delete)) return;
    g->songs_dirty = false;
    menu_reload(&g->menu);
    sfx_play(&g->sfx, SFX_START);
}

void game_input_config(const Game *g, Input *in) {
    const bool tuto = g->screen == SCREEN_HOWTO && g->howto_page < HOWTO_CALIB;   /* tutoriel : touches de jeu */
    in->mode = tuto ? INPUT_PLAY
               : g->screen != SCREEN_PLAY || (g->song_loaded && !g->loading && g->rhythm.finished) ? INPUT_MENU
               : g->paused ? INPUT_PAUSE : INPUT_PLAY;
    memcpy(in->keys, g->settings.keys, sizeof in->keys);
}

static void update_keys(Game *g, const Input *in, float dt) {
    menu_ambient(g, dt);
    switch (keys_update(&g->keyconfig, &g->settings, in)) {
    case KEYS_BACK:    g->screen = SCREEN_OPTIONS; sfx_play(&g->sfx, SFX_CANCEL); break;
    case KEYS_MOVED:   sfx_play(&g->sfx, SFX_CURSOR); break;
    case KEYS_CONFIRM: sfx_play(&g->sfx, SFX_CONFIRM); break;
    case KEYS_CHANGED: settings_save(&g->settings); sfx_play(&g->sfx, SFX_DIFFICULTY); break;
    case KEYS_CANCEL:  sfx_play(&g->sfx, SFX_CANCEL); break;
    case KEYS_NONE:    break;
    }
}

void game_update(Game *g, const Input *in, float dt) {
    g->time += dt;
    g->keyboard = in->keyboard;
    {
        const int pick = g->settings.button_style;
#ifdef __vita__
        const GlyphStyle style = GLYPH_PS;
        (void)pick;
#else
        const GlyphStyle style = pick == 1 ? GLYPH_PS : pick == 2 ? GLYPH_XBOX : pick == 3 ? GLYPH_KEYS
                                 : in->keyboard ? GLYPH_KEYS : in->pad_xbox ? GLYPH_XBOX : GLYPH_PS;
#endif
        sprites_set_glyphs(&g->sprites, style, &g->font, g->settings.keys,   /* en jeu, Start est Échap au clavier */
                           g->paused || (g->screen == SCREEN_HOWTO && g->howto_page < HOWTO_CALIB));
    }
    /* Select + Start maintenus : quitter. Start avec Select enfoncé ne fait rien d'autre (ni pause ni reprise). */
    Input all = *in;
    g->quit_hold = in->held[BTN_SELECT] && in->held[BTN_START] ? g->quit_hold + dt : 0.0f;
    if (g->quit_hold >= HOLD_CONFIRM_S) { g->wants_quit = true; return; }
    if (all.held[BTN_SELECT]) all.pressed[BTN_START] = false;
    in = &all;
    update_downloads(g);
    g->rhythm.hide_title = g->paused;
    g->rhythm.hide_popups = g->paused || g->countdown_ms > 0.0f;

    if (g->screen == SCREEN_TITLE) {
        title_update(&g->title, dt);
        if (in->pressed[BTN_CROSS] || in->pressed[BTN_START]) {
            g->screen = SCREEN_MAIN;
            g->main_sel = MAIN_BEATMAPS;
            g->main_cursor = 0.0f;
            sfx_play(&g->sfx, SFX_CONFIRM);
            if (!g->settings.tutorial_seen) open_howto(g, SCREEN_MAIN);
        }
        return;
    }
    if (g->screen == SCREEN_MAIN)    { update_main(g, in, dt); return; }
    if (g->screen == SCREEN_LIBRARY) { update_library(g, in, dt); return; }
    if (g->screen == SCREEN_OPTIONS) { update_options(g, in, dt); return; }
    if (g->screen == SCREEN_CALIB)   { update_calib(g, in, dt); return; }
    if (g->screen == SCREEN_HOWTO)   { update_howto(g, in, dt); return; }
    if (g->screen == SCREEN_KEYS)    { update_keys(g, in, dt); return; }

    if (g->screen == SCREEN_MENU) {
        const MenuSel before = { g->menu.tab, g->menu.in_pack, g->menu.pack, g->menu.song, g->menu.diff,
                                 g->menu.confirm_delete, g->menu.sort };
        menu_update(&g->menu, in, dt);
        menu_sfx(g, &before);
        if ((int)g->menu.sort != g->settings.song_sort) {
            g->settings.song_sort = (int)g->menu.sort;
            settings_save(&g->settings);
        }
        if (g->menu.back_requested) {
            g->menu.back_requested = false;
            remember_selection(g);
            g->screen = SCREEN_MAIN;
            sfx_play(&g->sfx, SFX_CANCEL);
            return;
        }
        const MenuEntry *e = menu_take_selection(&g->menu);
        if (e) {
            sfx_play(&g->sfx, SFX_START);
            remember_selection(g);
            start_song(g, e->path, (int)(e - g->menu.entries));
        }
        return;
    }
    update_play(g, in, dt);
}


/* Numéro du morceau joué dans la liste du menu (bandeaux « NIGHT nn »), 0 = carte lancée hors menu */
static int game_night(const Game *g) {
    return g->entry >= 0 && g->menu.song_count > 0 ? g->menu.song + 1 : 0;
}

static void ah_fill(SDL_Renderer *r, float x, float y, float w, float h, SDL_Color c) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_FRect f = { x, y, w, h };
    SDL_RenderFillRectF(r, &f);
}

/* Effets du fond (additifs, peu coûteux : une trentaine de petits rectangles par image) : étoiles qui scintillent, fenêtres
   de la ville qui s'allument et s'éteignent, éclats qui glissent sur l'eau ; sur l'accueil (title), la lune respire. */
static float fx_hash(int i, int salt) {
    unsigned h = (unsigned)i * 374761393u + (unsigned)salt * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
}

static void draw_city_fx(const Game *g, SDL_Renderer *r, bool title) {
    const float t = g->time;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
    for (int i = 0; i < 20; i++) {   /* étoiles */
        const float x = 12.0f + fx_hash(i, 1) * 930.0f, y = 8.0f + fx_hash(i, 2) * 200.0f;
        if (title && x < 380.0f && y < 200.0f) continue;   /* pas sous le titre */
        const float k = 0.5f + 0.5f * sinf(t * (1.1f + fx_hash(i, 3) * 1.7f) + fx_hash(i, 4) * 6.2832f);
        const Uint8 a = (Uint8)((title ? 40.0f : 24.0f) + (title ? 215.0f : 150.0f) * k * k);
        const float sz = fx_hash(i, 5) > 0.75f ? 3.0f : 2.0f;
        ah_fill(r, x, y, sz, sz, ui_alpha(fx_hash(i, 6) > 0.5f ? AH_IVORY : AH_LILAC, a));
    }
    if (title) {   /* fenêtres : elles s'allument par vagues d'une demi-seconde */
        for (int i = 0; i < 26; i++) {
            const float x = 440.0f + fx_hash(i, 7) * 500.0f, y = 130.0f + fx_hash(i, 8) * 150.0f;
            const int slot = (int)(t * 1.6f + fx_hash(i, 9) * 8.0f);
            if (fx_hash(i * 31 + slot, 10) < 0.45f) continue;
            const float edge = fmodf(t * 1.6f + fx_hash(i, 9) * 8.0f, 1.0f), on = edge < 0.15f ? edge / 0.15f : edge > 0.85f ? (1.0f - edge) / 0.15f : 1.0f;
            ah_fill(r, x, y, 3.0f, 5.0f, ui_alpha(fx_hash(i, 11) > 0.5f ? (SDL_Color){255, 170, 215, 255} : (SDL_Color){255, 236, 190, 255}, (Uint8)(230.0f * on)));
        }
        const float breathe = 0.65f + 0.35f * sinf(t * 0.9f);   /* la lune respire */
        for (int k = 0; k < 9; k++) {   /* halo en cercles fins : le bord de chacun se fond dans le suivant */
            const SDL_Color c = ui_alpha(AH_LILAC, (Uint8)((8 - k * 0.8f) * breathe));
            shapes_filled_circle(r, 867.0f, 97.0f, 30.0f + 8.0f * (float)k, c);
        }
    }
    /* éclats sur l'eau : de courts traits verticaux qui descendent en s'éteignant */
    const float top = title ? 318.0f : 332.0f;
    for (int i = 0; i < 22; i++) {
        const float x = 30.0f + fx_hash(i, 12) * 900.0f, speed = 6.0f + fx_hash(i, 13) * 10.0f;
        const float d = fmodf(t * speed + fx_hash(i, 14) * 200.0f, 190.0f);   /* 0 -> 190 px sous l'horizon */
        const float fade = 1.0f - d / 190.0f, h = 4.0f + 10.0f * (d / 190.0f);
        const SDL_Color c = fx_hash(i, 15) > 0.6f ? AH_MINT : fx_hash(i, 15) > 0.3f ? AH_LILAC : (SDL_Color){255, 120, 200, 255};
        ah_fill(r, x, top + d, 3.0f, h, ui_alpha(c, (Uint8)((title ? 150.0f : 70.0f) * fade)));
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
}

/* Fond des menus « After Hours » : la scène de l'accueil (sans son bandeau-titre) sous un voile de nuit */
static void draw_menu_backdrop(const Game *g, SDL_Renderer *r) {
    SDL_SetRenderDrawColor(r, AH_NIGHT.r, AH_NIGHT.g, AH_NIGHT.b, 255);
    SDL_RenderClear(r);
    if (g->city_menu) SDL_RenderCopy(r, g->city_menu, NULL, NULL);   /* la ville sombre, statique */
    draw_city_fx(g, r, false);
    static const float VX[3] = { 0.0f, 0.4f, 0.75f }, VA[3] = { 0.45f, 0.3f, 0.0f };
    ui_veil_gradient(r, VX, VA, 3);
}

/* En-tête : nom du jeu en petit, titre de l'écran en grand ; filet sous l'en-tête et au-dessus de l'aide */
static void draw_header(const Game *g, SDL_Renderer *r, const char *text) {
    font_draw(&g->font, r, FONT_AH_TITLE, 32.0f, 20.0f, ALIGN_LEFT, AH_IVORY, text);   /* même place que SONGS, LIBRARY, RESULTS */
    ah_fill(r, 32.0f, 488.0f, 896.0f, 1.0f, ui_alpha(AH_IVORY, 46));
}

/* Chargement (écran fixe : le chargement bloque l'affichage) : numéro dans la liste, titre, artiste et difficulté, barre
   indicative. Image du morceau en couleurs d'origine sous un voile de nuit à gauche, l'hôtesse à droite. */
static void draw_loading(const Game *g, SDL_Renderer *r) {
    SDL_SetRenderDrawColor(r, AH_NIGHT.r, AH_NIGHT.g, AH_NIGHT.b, 255);
    SDL_RenderClear(r);
    background_draw_ex(&g->background, r, false);
    ah_fill(r, 0.0f, 0.0f, SCREEN_W, SCREEN_H, ui_alpha(AH_NIGHT, 110));
    static const float LVX[3] = { 0.0f, 0.45f, 0.75f }, LVA[3] = { 0.7f, 0.55f, 0.0f };
    ui_veil_gradient(r, LVX, LVA, 3);
    hostess_draw(&g->host, r, HOST_LOADING, 790.0f, 500.0f, 1.0f);

    /* avant la première étape la carte n'est pas lue : titre, artiste et difficulté viennent de la liste du menu */
    const MenuEntry *me = g->entry >= 0 && g->entry < g->menu.entry_count ? &g->menu.entries[g->entry] : NULL;
    const Chart *ch = &g->rhythm.chart;
    const char *song_title = g->song_loaded ? ch->title : me ? me->title : "";
    const char *song_artist = g->song_loaded ? ch->artist : me ? me->artist : "";
    const char *song_diff = g->song_loaded ? ch->difficulty : me ? me->difficulty : "";
    char up[96], fit[96], line[64];
    const int night = game_night(g);
    if (night > 0) {
        snprintf(line, sizeof line, "SONG %d / %d", night, g->menu.song_count);
        font_draw(&g->font, r, FONT_CARD_BOLD, 50.0f, 110.0f, ALIGN_LEFT, AH_MUTED, line);
    }
    ui_upper(song_title, up, sizeof up);
    ui_fit_text(&g->font, FONT_AH_TITLE, up, 560, fit, sizeof fit);
    font_draw_ex(&g->font, r, FONT_AH_TITLE, 50.0f, 150.0f, ALIGN_LEFT, 1.4f, AH_IVORY, UI_NONE, fit);

    float mx = 52.0f;
    const float my = 250.0f;
    if (song_artist[0]) {
        ui_fit_text(&g->font, FONT_CARD_NAME, song_artist, 420, fit, sizeof fit);
        font_draw_ex(&g->font, r, FONT_CARD_NAME, mx, my, ALIGN_LEFT, 0.8f, AH_MUTED, UI_NONE, fit);
        mx += (float)font_width(&g->font, FONT_CARD_NAME, fit) * 0.8f + 14.0f;
    }
    if (song_diff[0]) {
        ui_upper(song_diff, up, sizeof up);
        const float pw = (float)font_width(&g->font, FONT_CARD_BOLD, up) + 26.0f;
        ui_panel(r, (SDL_FRect){mx, my - 2.0f, pw, 26.0f}, 13.0f, AH_MINT, UI_NONE, 0.0f);
        font_draw(&g->font, r, FONT_CARD_BOLD, mx + pw * 0.5f, my - 2.0f + (26.0f - (float)font_cap_height(&g->font, FONT_CARD_BOLD)) * 0.5f,
                  ALIGN_CENTER, AH_NIGHT, up);
    }

    if (g->keyboard) keys_draw_map(&g->settings, r, &g->font, &g->sprites, 58.0f, 300.0f);

    /* barre : les étapes réellement terminées ; sous la barre, celle qui est en cours (elle bloque l'affichage) */
    const float bx = 50.0f, bw = 380.0f, bh = 8.0f, by = SCREEN_H - 70.0f;
    const float p = (float)g->load_done / (float)g->load_total;
    ui_panel(r, (SDL_FRect){bx, by, bw, bh}, bh * 0.5f, ui_alpha(AH_NIGHT, 178), UI_NONE, 0.0f);
    if (p > 0.0f) ui_panel(r, (SDL_FRect){bx, by, fmaxf(bh, bw * p), bh}, bh * 0.5f, AH_MINT, UI_NONE, 0.0f);
    font_draw(&g->font, r, FONT_CARD_BOLD, bx, by - 24.0f, ALIGN_LEFT, AH_IVORY, "LOADING");
    const char *step = g->load_done == 0 ? "Reading the song" : g->load_done == 1 ? "Loading the music" : "Loading the video";
    font_draw(&g->font, r, FONT_CARD, bx, by + bh + 12.0f, ALIGN_LEFT, AH_MUTED, step);
}

/* Choix (pause, menu principal, options) : une rangée de nuit par choix, la sélection en menthe (elle glisse d'une rangée à
   l'autre, `cursor` fractionnaire), chevron à droite. Rangées de 48 px tous les `step` px, la première centrée en y0. */
/* open_mask : bit i = la rangée i ouvre un autre écran (chevron) ; les autres agissent sur place */
static void draw_cascade(const Game *g, SDL_Renderer *r, const char *const *labels, int n, float cursor, float y0, float step,
                         float width, unsigned open_mask) {
    const float rh = step - 6.0f > 48.0f ? 48.0f : step - 6.0f;   /* hauteur d'une rangée */
    const float x = 40.0f;
    for (int i = 0; i < n; i++)
        ui_panel(r, (SDL_FRect){x, y0 - rh * 0.5f + (float)i * step, width, rh}, 4.0f, ui_alpha(AH_PANEL, 220), UI_NONE, 0.0f);
    ui_panel(r, (SDL_FRect){x, y0 - rh * 0.5f + cursor * step, width, rh}, 4.0f, AH_MINT, UI_NONE, 0.0f);
    for (int i = 0; i < n; i++) {
        const float k = 1.0f - fabsf((float)i - cursor), cy = y0 + (float)i * step;
        const SDL_Color tc = k > 0.5f ? AH_NIGHT : AH_IVORY, cc = k > 0.5f ? AH_NIGHT : AH_MUTED;
        font_draw_centered_v(&g->font, r, FONT_AH_MENU, x + 16.0f, cy, tc, labels[i]);
        if (open_mask & (1u << i)) {
            const float ax = x + width - 22.0f;
            ui_poly(r, (const SDL_FPoint[]){{ax - 4.0f, cy - 6.0f}, {ax + 4.0f, cy}, {ax - 4.0f, cy + 6.0f}, {ax - 1.0f, cy}}, 4, cc);
        }
    }
}

/* Pause, par-dessus le jeu figé et assombri : « PAUSE » citron, choix en cascade (le choix courant en citron sur
   une éclaboussure rose, les autres en contour), calibration audio (L / R, ±10 ms), aides */
static void draw_pause(const Game *g, SDL_Renderer *r) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, AH_NIGHT.r, AH_NIGHT.g, AH_NIGHT.b, 224);
    SDL_RenderFillRect(r, NULL);
    hostess_draw(&g->host, r, HOST_PAUSE, 790.0f, 500.0f, 1.0f);

    draw_header(g, r, "PAUSE");
    const Chart *c = &g->rhythm.chart;
    char line[128], fit[128];
    if (c->difficulty[0]) snprintf(line, sizeof line, "%s  \xC2\xB7  %s", c->title, c->difficulty);
    else                  snprintf(line, sizeof line, "%s", c->title);
    ui_fit_text(&g->font, FONT_CARD, line, 520, fit, sizeof fit);
    font_draw(&g->font, r, FONT_CARD, 34.0f, 78.0f, ALIGN_LEFT, AH_MUTED, fit);

    draw_cascade(g, r, PAUSE_LABELS, PAUSE_OPTIONS, g->pause_cursor, 212.0f, 64.0f, 300.0f, 0);

    if (g->keyboard) keys_draw_map(&g->settings, r, &g->font, &g->sprites, 372.0f, 182.0f);

    /* calibration audio : L −10 MS | valeur | +10 MS R */
    font_draw(&g->font, r, FONT_CARD_BOLD, 40.0f, 382.0f, ALIGN_LEFT, AH_MUTED, "AUDIO OFFSET");
    ui_panel(r, (SDL_FRect){40.0f, 404.0f, 300.0f, 44.0f}, 4.0f, ui_alpha(AH_PANEL, 220), UI_NONE, 0.0f);
    const float ky = 404.0f + 22.0f;
    ui_button_hint_pop(r, &g->font, &g->sprites, 50.0f, ky, (const Button[]){BTN_L}, 1, "");
    font_draw(&g->font, r, FONT_CARD, 84.0f, ky - (float)font_cap_height(&g->font, FONT_CARD) * 0.5f, ALIGN_LEFT, AH_MUTED, "-10");
    char calib[24];
    snprintf(calib, sizeof calib, "%+d MS", g->audio.calib_ms);
    font_draw(&g->font, r, FONT_AH_ROW, 190.0f, ky - (float)font_cap_height(&g->font, FONT_AH_ROW) * 0.5f, ALIGN_CENTER, AH_MINT, calib);
    font_draw(&g->font, r, FONT_CARD, 270.0f, ky - (float)font_cap_height(&g->font, FONT_CARD) * 0.5f, ALIGN_RIGHT, AH_MUTED, "+10");
    ui_button_hint_pop(r, &g->font, &g->sprites, 300.0f, ky, (const Button[]){BTN_R}, 1, "");

    const float hy = SCREEN_H - 26.0f;
    float hx = ui_button_hint_pop(r, &g->font, &g->sprites, 34.0f, hy, (const Button[]){BTN_UP, BTN_DOWN}, 2, "CHOOSE") + 18.0f;
    hx = ui_button_hint_pop(r, &g->font, &g->sprites, hx, hy, (const Button[]){BTN_CROSS}, 1, "OK") + 18.0f;
    hx = ui_button_hint_pop(r, &g->font, &g->sprites, hx, hy, (const Button[]){BTN_START}, 1, "RESUME") + 18.0f;
    ui_button_hint_pop_c(r, &g->font, &g->sprites, hx, hy, (const Button[]){BTN_SELECT, BTN_START}, 2, "HOLD TO QUIT", AH_MUTED);
}

/* Fond du menu principal et des options : la scène du titre (sans l'invitation) sous un voile de nuit, plus dense à
   gauche, où se pose la cascade */
/* Copie `text` dans `out`, coupée par « ... » pour tenir dans maxw px (sans casser un caractère UTF-8) */
static void fit_text(const Font *f, FontFace face, const char *text, int maxw, char *out, size_t cap) {
    snprintf(out, cap, "%s", text);
    size_t n = strlen(out);
    while (n > 4 && font_width(f, face, out) > maxw) {
        n--;
        while (n > 0 && ((unsigned char)out[n] & 0xC0) == 0x80) n--;
        out[n] = '\0';
        if (n > 3) out[n - 1] = out[n - 2] = out[n - 3] = '.';
    }
}

/* Coupe `text` en deux lignes de maxw px au plus, entre deux mots ; la seconde finit par « ... » si besoin */
static void wrap_two(const Font *f, FontFace face, const char *text, int maxw, char *a, char *b, size_t cap) {
    snprintf(a, cap, "%s", text);
    b[0] = '\0';
    if (font_width(f, face, a) <= maxw) return;
    for (char *sp = strrchr(a, ' '); sp; sp = strrchr(a, ' ')) {
        *sp = '\0';
        if (font_width(f, face, a) <= maxw) break;
    }
    size_t n = strlen(a);
    fit_text(f, face, text[n] == ' ' ? text + n + 1 : text + n, maxw, b, cap);
}

/* Cartouche « nouvelle version » du menu principal (annonce seulement : la mise à jour se fait par VitaDB ou la page de
   téléchargement). Les nouveautés sont tronquées pour tenir sur une ligne. */
static void draw_update_banner(const Game *g, SDL_Renderer *r) {
    if (!g->settings.update_check || update_state(g->update) != UPDATE_AVAILABLE) return;
    const SDL_FRect box = { SCREEN_W - 452.0f, 348.0f, 412.0f, 130.0f };
    ui_panel(r, box, 4.0f, ui_alpha(AH_PANEL, 236), ui_alpha(AH_LILAC, 200), 0.0f);
    char head[64];
    snprintf(head, sizeof head, "NEW VERSION  %s", g->update->version);
    font_draw(&g->font, r, FONT_AH_ROW, box.x + 18.0f, box.y + 14.0f, ALIGN_LEFT, AH_LILAC, head);
    char first[sizeof g->update->notes], second[sizeof g->update->notes];
    wrap_two(&g->font, FONT_CARD, g->update->notes, (int)box.w - 36, first, second, sizeof first);
    font_draw(&g->font, r, FONT_CARD, box.x + 18.0f, box.y + 46.0f, ALIGN_LEFT, AH_IVORY, first);
    font_draw(&g->font, r, FONT_CARD, box.x + 18.0f, box.y + 68.0f, ALIGN_LEFT, AH_IVORY, second);
    /* l'adresse du site, courte et à recopier : celle de la fiche (page de release) est trop longue */
    font_draw(&g->font, r, FONT_CARD, box.x + 18.0f, box.y + 100.0f, ALIGN_LEFT, AH_MUTED, "Get it at");
    font_draw(&g->font, r, FONT_CARD_BOLD, box.x + 18.0f + (float)font_width(&g->font, FONT_CARD, "Get it at") + 10.0f, box.y + 101.0f, ALIGN_LEFT, AH_MINT, "dancing-every-night.pages.dev");
}

/* Chansons déposées dans import/ et refusées au démarrage : combien, et pourquoi pour la dernière */
static void draw_import_banner(const Game *g, SDL_Renderer *r) {
    if (g->import_failed <= 0) return;
    const SDL_FRect box = { SCREEN_W - 452.0f, 236.0f, 412.0f, 104.0f };
    ui_panel(r, box, 4.0f, ui_alpha(AH_PANEL, 236), ui_alpha(AH_ERR, 200), 0.0f);
    char head[64], line[sizeof g->import_error];
    snprintf(head, sizeof head, g->import_failed == 1 ? "%d SONG NOT INSTALLED" : "%d SONGS NOT INSTALLED", g->import_failed);
    font_draw(&g->font, r, FONT_AH_ROW, box.x + 18.0f, box.y + 14.0f, ALIGN_LEFT, AH_ERR, head);
    fit_text(&g->font, FONT_CARD, g->import_error, (int)box.w - 36, line, sizeof line);
    font_draw(&g->font, r, FONT_CARD, box.x + 18.0f, box.y + 48.0f, ALIGN_LEFT, AH_IVORY, line);
    font_draw(&g->font, r, FONT_CARD, box.x + 18.0f, box.y + 74.0f, ALIGN_LEFT, AH_MUTED, "Details in the import/failed folder");
}

/* Jauge d'un appui maintenu (relancer, quitter) */
static void draw_hold(const Game *g, SDL_Renderer *r) {
    const float t = g->quit_hold > 0.0f ? g->quit_hold : g->restart_hold;
    if (t <= 0.15f || t >= HOLD_CONFIRM_S) return;
    const char *label = g->quit_hold > 0.0f ? "HOLD TO QUIT THE GAME" : "HOLD TO RESTART";
    const SDL_FRect box = { SCREEN_W * 0.5f - 150.0f, 440.0f, 300.0f, 48.0f };
    ui_panel(r, box, 4.0f, ui_alpha(AH_NIGHT, 235), UI_NONE, 0.0f);
    font_draw(&g->font, r, FONT_CARD_BOLD, SCREEN_W * 0.5f, box.y + 10.0f, ALIGN_CENTER, AH_IVORY, label);
    ah_fill(r, box.x + 20.0f, box.y + 34.0f, (box.w - 40.0f) * t / HOLD_CONFIRM_S, 5.0f, AH_MINT);
}

static void draw_main(const Game *g, SDL_Renderer *r) {
    draw_menu_backdrop(g, r);
    draw_header(g, r, "MAIN MENU");
    draw_cascade(g, r, MAIN_LABELS, MAIN_COUNT, g->main_cursor, 200.0f, 64.0f, 300.0f, (1u << MAIN_BEATMAPS) | (1u << MAIN_LIBRARY) | (1u << MAIN_OPTIONS));
    draw_update_banner(g, r);
    draw_import_banner(g, r);
    const float hy = SCREEN_H - 26.0f;
    float hx = ui_button_hint_pop(r, &g->font, &g->sprites, 34.0f, hy, (const Button[]){BTN_UP, BTN_DOWN}, 2, "CHOOSE") + 18.0f;
    hx = ui_button_hint_pop(r, &g->font, &g->sprites, hx, hy, (const Button[]){BTN_CROSS}, 1, "OK") + 18.0f;
    ui_button_hint_pop(r, &g->font, &g->sprites, hx, hy, (const Button[]){BTN_CIRCLE}, 1, "BACK");
}

static void draw_library(const Game *g, SDL_Renderer *r) {
    draw_menu_backdrop(g, r);
    SDL_SetRenderDrawColor(r, AH_NIGHT.r, AH_NIGHT.g, AH_NIGHT.b, 150);
    SDL_RenderFillRect(r, NULL);
    library_draw(g->library, r, &g->font, &g->sprites);
}

static void draw_options(const Game *g, SDL_Renderer *r) {
    draw_menu_backdrop(g, r);
    draw_header(g, r, "OPTIONS");
    const float y0 = OPT_Y0, step = OPT_STEP;   /* toutes les rangées au-dessus de l'aide */
    unsigned opens = (1u << OPT_CALIBRATE) | (1u << OPT_HOWTO);
#ifndef __vita__
    opens |= 1u << OPT_KEYBOARD;
#endif
    draw_cascade(g, r, OPT_LABELS, OPT_COUNT, g->opt_cursor, y0, step, 520.0f, opens);

    /* valeurs, à droite de leur rangée (en encre sur la rangée menthe, en ivoire sinon) */
    {
        const float vx = 40.0f + 520.0f - 20.0f;   /* bord droit des valeurs : plus de chevron sur ces rangées */
        char val[40];
        snprintf(val, sizeof val, g->opt_sel == OPT_OFFSET ? "<  %+d MS  >" : "%+d MS", g->settings.audio_offset_ms);
        font_draw(&g->font, r, FONT_AH_ROW, vx, y0 - (float)font_cap_height(&g->font, FONT_AH_ROW) * 0.5f, ALIGN_RIGHT,
                  g->opt_sel == OPT_OFFSET ? AH_NIGHT : AH_IVORY, val);
        font_draw(&g->font, r, FONT_AH_ROW, vx, y0 + (float)OPT_UPDATES * step - (float)font_cap_height(&g->font, FONT_AH_ROW) * 0.5f,
                  ALIGN_RIGHT, g->opt_sel == OPT_UPDATES ? AH_NIGHT : g->settings.update_check ? AH_MINT : AH_MUTED,
                  g->settings.update_check ? "ON" : "OFF");
    }
    font_draw(&g->font, r, FONT_AH_ROW, 40.0f + 520.0f - 20.0f, y0 + (float)OPT_NOTES * step - (float)font_cap_height(&g->font, FONT_AH_ROW) * 0.5f,
              ALIGN_RIGHT, g->opt_sel == OPT_NOTES ? AH_NIGHT : AH_MINT, NOTE_STYLE_NAMES[g->settings.note_style]);
    for (int i = OPT_MUSIC; i <= OPT_VOICE; i++) {
        const int vol = i == OPT_MUSIC ? g->settings.music_vol : i == OPT_EFFECTS ? g->settings.sfx_vol : g->settings.voice_vol;
        char val[24];
        if (g->opt_sel == i) snprintf(val, sizeof val, "<  %d  >", vol);
        else if (vol == 0) snprintf(val, sizeof val, "OFF");
        else snprintf(val, sizeof val, "%d", vol);
        font_draw(&g->font, r, FONT_AH_ROW, 40.0f + 520.0f - 20.0f, y0 + (float)i * step - (float)font_cap_height(&g->font, FONT_AH_ROW) * 0.5f,
                  ALIGN_RIGHT, g->opt_sel == i ? AH_NIGHT : vol ? AH_IVORY : AH_MUTED, val);
    }
#ifndef __vita__
    font_draw(&g->font, r, FONT_AH_ROW, 40.0f + 520.0f - 20.0f, y0 + (float)OPT_BUTTONS * step - (float)font_cap_height(&g->font, FONT_AH_ROW) * 0.5f,
              ALIGN_RIGHT, g->opt_sel == OPT_BUTTONS ? AH_NIGHT : AH_MINT, BUTTON_STYLE_NAMES[g->settings.button_style]);
#endif
    {   /* aperçu : les six notes dans le style choisi, dans un cadre légendé */
        static const Button LANES6[6] = { BTN_UP, BTN_LEFT, BTN_DOWN, BTN_TRIANGLE, BTN_CIRCLE, BTN_CROSS };
        ui_panel(r, (SDL_FRect){ 592.0f, 112.0f, 280.0f, 232.0f }, 4.0f, ui_alpha(AH_PANEL, 200), UI_NONE, 0.0f);
        font_draw(&g->font, r, FONT_CARD_BOLD, 610.0f, 128.0f, ALIGN_LEFT, AH_MUTED, "NOTE PREVIEW");
        for (int k = 0; k < 6; k++)
            rhythm_draw_note_sample(r, &g->sprites, LANES6[k], 642.0f + 76.0f * (float)(k % 3), 210.0f + 78.0f * (float)(k / 3), 0.8f);
    }
    const char *help = g->opt_sel >= OPT_MUSIC && g->opt_sel <= OPT_VOICE ? "Left / Right to change. 0 turns it off."
                     : g->opt_sel == OPT_OFFSET ? "Hits judged late? Lower it.  \xC2\xB7  Judged early? Raise it."
                     : g->opt_sel == OPT_UPDATES ? "On: asks the website at start if a new version exists. Nothing else is sent."
                     : g->opt_sel == OPT_NOTES ? "All four looks play the same. Left / Right to change."
                                                 : g->opt_sel == OPT_HOWTO ? "A short tutorial to play: tap, hold, double, scratch."
#ifndef __vita__
                     : g->opt_sel == OPT_BUTTONS ? "Auto follows the last device used. Left / Right to change."
                     : g->opt_sel == OPT_KEYBOARD ? "See and change the keys used in game."
#endif
                                                 : "Tap along a click to measure your offset.";
    font_draw(&g->font, r, FONT_CARD, 42.0f, 440.0f, ALIGN_LEFT, AH_MUTED, help);

    const float hy = SCREEN_H - 26.0f;
    float hx = ui_button_hint_pop(r, &g->font, &g->sprites, 34.0f, hy, (const Button[]){BTN_UP, BTN_DOWN}, 2, "CHOOSE") + 18.0f;
    if (g->opt_sel == OPT_OFFSET) {
        hx = ui_button_hint_pop(r, &g->font, &g->sprites, hx, hy, (const Button[]){BTN_LEFT, BTN_RIGHT}, 2, "1 MS") + 18.0f;
        hx = ui_button_hint_pop(r, &g->font, &g->sprites, hx, hy, (const Button[]){BTN_L, BTN_R}, 2, "10 MS") + 18.0f;
    } else if (g->opt_sel >= OPT_MUSIC && g->opt_sel <= OPT_VOICE) {
        hx = ui_button_hint_pop(r, &g->font, &g->sprites, hx, hy, (const Button[]){BTN_LEFT, BTN_RIGHT}, 2, "VOLUME") + 18.0f;
    } else {
        hx = ui_button_hint_pop(r, &g->font, &g->sprites, hx, hy, (const Button[]){BTN_CROSS}, 1,
                                g->opt_sel == OPT_UPDATES ? "SWITCH" : g->opt_sel == OPT_NOTES ? "NEXT" : g->opt_sel == OPT_HOWTO ? "OPEN"
#ifndef __vita__
                                : g->opt_sel == OPT_KEYBOARD ? "OPEN"
                                : g->opt_sel == OPT_BUTTONS ? "NEXT"
#endif
                                : "START") + 18.0f;
    }
    ui_button_hint_pop(r, &g->font, &g->sprites, hx, hy, (const Button[]){BTN_CIRCLE}, 1, "BACK");
}

/* Compte à rebours de reprise : chiffre citron en relief qui tombe à chaque seconde dans un anneau qui se vide ;
   le jeu reste visible derrière */
static void draw_countdown(const Game *g, SDL_Renderer *r) {
    const float cx = SCREEN_W / 2.0f, cy = SCREEN_H / 2.0f;
    int n = (int)((g->countdown_ms + 999.0f) / 1000.0f);
    float frac = fmodf(g->countdown_ms, 1000.0f) / 1000.0f;   /* 1 -> 0 pendant chaque seconde */
    if (frac <= 0.0f) frac = 1.0f;
    float since = 1.0f - frac;
    float pop = since < 0.18f ? 1.0f - since / 0.18f : 0.0f;

    shapes_circle_outline(r, cx, cy, 122.0f, 8.0f, ui_alpha(AH_NIGHT, 190));
    shapes_arc_outline(r, cx, cy, 122.0f, 122.0f, 5.0f, 0.0f, 360.0f * frac, AH_MINT);
    char buf[8];
    snprintf(buf, sizeof buf, "%d", n);
    const float sc = 2.6f * (1.0f + 0.4f * pop * pop);
    font_draw_ex(&g->font, r, FONT_AH_COMBO, cx, cy - (float)font_cap_height(&g->font, FONT_AH_COMBO) * sc * 0.5f, ALIGN_CENTER, sc,
                 AH_IVORY, UI_NONE, buf);
    const float lw = (float)font_width(&g->font, FONT_CARD_BOLD, "GET READY");
    ui_panel(r, (SDL_FRect){cx - lw * 0.5f - 16.0f, 410.0f, lw + 32.0f, 30.0f}, 4.0f, ui_alpha(AH_NIGHT, 217), UI_NONE, 0.0f);
    font_draw(&g->font, r, FONT_CARD_BOLD, cx, 410.0f + (30.0f - (float)font_cap_height(&g->font, FONT_CARD_BOLD)) * 0.5f, ALIGN_CENTER,
              AH_IVORY, "GET READY");
}

/* Accueil « After Hours » : la scène animée sans son bandeau-titre, le nom du jeu en grand à gauche, l'invitation à démarrer qui bat à 60 BPM et la version */
static void draw_title_ah(const Game *g, SDL_Renderer *r) {
    SDL_SetRenderDrawColor(r, AH_NIGHT.r, AH_NIGHT.g, AH_NIGHT.b, 255);
    SDL_RenderClear(r);
    if (g->city_title) SDL_RenderCopy(r, g->city_title, NULL, NULL);   /* la ville mauve, statique */
    draw_city_fx(g, r, true);
    font_draw(&g->font, r, FONT_AH_LOGO1, 40.0f, 56.0f, ALIGN_LEFT, AH_IVORY, "DANCING");
    font_draw(&g->font, r, FONT_AH_LOGO2, 40.0f, 134.0f, ALIGN_LEFT, AH_IVORY, "EVERY NIGHT");
    /* « Press to start » bat à 60 BPM : la croix gonfle à chaque temps et le texte respire */
    const float beat = fmodf(g->time, 1.0f), pop = (1.0f - beat) * (1.0f - beat);
    const float isz = 28.0f * (1.0f + 0.22f * pop);
    const float cw = g->sprites.glyphs == GLYPH_KEYS ? 22.0f : 0.0f;   /* « ENTER » est plus large */
    ui_menu_button(r, &g->font, &g->sprites, 54.0f + cw * 0.6f, 276.0f, BTN_CROSS, isz);
    font_draw(&g->font, r, FONT_AH_ROW, 76.0f + cw * 1.6f, 276.0f - (float)font_cap_height(&g->font, FONT_AH_ROW) * 0.5f, ALIGN_LEFT,
              ui_alpha(AH_IVORY, (Uint8)(165.0f + 90.0f * pop)), "Press to start");
    font_draw(&g->font, r, FONT_CARD, SCREEN_W - 14.0f, SCREEN_H - 14.0f - (float)font_cap_height(&g->font, FONT_CARD), ALIGN_RIGHT,
              ui_alpha(AH_MUTED, 160), "v" GAME_VERSION);
}

static void draw_screen(const Game *g, SDL_Renderer *r) {
    if (g->screen == SCREEN_TITLE) {
        draw_title_ah(g, r);
        return;
    }
    if (g->screen == SCREEN_MAIN)    { draw_main(g, r); return; }
    if (g->screen == SCREEN_LIBRARY) { draw_library(g, r); return; }
    if (g->screen == SCREEN_OPTIONS) { draw_options(g, r); return; }
    if (g->screen == SCREEN_HOWTO) {
        draw_menu_backdrop(g, r);
        if (g->howto_page < HOWTO_CALIB) { howto_draw(&g->tuto, r, &g->font, &g->sprites, g->time); return; }
        draw_header(g, r, "HOW TO PLAY");
        howto_draw_calib(r, &g->font, &g->sprites, g->time);
        return;
    }
    if (g->screen == SCREEN_KEYS) {
        draw_menu_backdrop(g, r);
        draw_header(g, r, "KEYBOARD");
        keys_draw(&g->keyconfig, &g->settings, r, &g->font, &g->sprites);
        return;
    }
    if (g->screen == SCREEN_CALIB) {
        draw_menu_backdrop(g, r);
        draw_header(g, r, "CALIBRATION");
        calib_draw(&g->calib, r, &g->font, &g->sprites, g->settings.audio_offset_ms);
        return;
    }
    if (g->screen == SCREEN_PLAY && g->loading > 0) {
        draw_loading(g, r);
        return;
    }
    if (g->screen == SCREEN_MENU) {
        menu_draw(&g->menu, r, &g->font, &g->sprites);
        return;
    }

    rhythm_draw(&g->rhythm, r, &g->font, &g->sprites, &g->background, &g->host,
                g->entry >= 0 ? g->menu.entries[g->entry].best_score : -1, g->new_best, game_night(g));
    if (g->paused) draw_pause(g, r);
    else if (g->countdown_ms > 0.0f) draw_countdown(g, r);
}

/* Avancement des téléchargements, en haut à droite des menus */
static void draw_downloads(const Game *g, SDL_Renderer *r) {
    if (g->screen != SCREEN_MAIN && g->screen != SCREEN_OPTIONS && !(g->screen == SCREEN_MENU && !g->menu.confirm_delete)) return;
    char line[160], fit[160];
    bool failed;
    if (!library_summary(g->library, line, sizeof line, &failed)) return;
    ui_fit_text(&g->font, FONT_CARD_BOLD, line, 340, fit, sizeof fit);
    const float w = (float)font_width(&g->font, FONT_CARD_BOLD, fit) + 24.0f, x = SCREEN_W - 32.0f - w, y = 28.0f;
    ui_panel(r, (SDL_FRect){x, y, w, 28.0f}, 4.0f, ui_alpha(AH_NIGHT, 225), UI_NONE, 0.0f);
    font_draw(&g->font, r, FONT_CARD_BOLD, x + 12.0f, y + 14.0f - (float)font_cap_height(&g->font, FONT_CARD_BOLD) * 0.5f,
              ALIGN_LEFT, failed ? AH_ERR : AH_MINT, fit);
}

void game_draw(const Game *g, SDL_Renderer *r) {
    draw_screen(g, r);
    draw_downloads(g, r);
    draw_hold(g, r);
}
