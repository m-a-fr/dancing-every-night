#include "menu.h"
#include "config.h"
#include "chart.h"
#include "ui.h"
#include "files.h"
#include <ctype.h>
#include <math.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/* Records : scores_v2.txt depuis le score pondéré par le combo (2026-10-12). L'ancien scores.txt (points plats, autre
   échelle) n'est ni lu ni effacé : ses valeurs ne seraient pas comparables. */
#define SCORES_FILE SAVE_DIR "scores_v2.txt"
#define CARD_IN_S   0.38f   /* entrée de la fiche */
#define THUMB_W       80.0f    /* vignettes 16:9 : lignes de la liste et pochettes de la fiche d'un pack (= taille de décodage) */
#define THUMB_H       45.0f

/* Liste « After Hours » */
#define AH_ROW_H   64.0f
#define AH_LIST_X  32.0f
#define AH_LIST_Y 116.0f
#define AH_LIST_W 500.0f
#define AH_VIS      5      /* lignes pleines ; la suivante dépasse de 18 px pour montrer que la liste défile */
#define THUMB_COUNT    4
#define MENU_PILLS_MAX 32       /* difficultés affichées sur la fiche d'une chanson */

/* Ordre des difficultés d'un morceau : ORDER s'il est donné (l'éditeur le pose sur toutes), sinon les noms
   connus dans cet ordre (« EASY 2 » avec EASY), puis les noms libres ; à égalité, par nombre de notes */
static int difficulty_rank(const char *d) {
    static const char *ORDER[] = {"EASY", "NORMAL", "HARD", "EXPERT"};
    int n = (int)(sizeof ORDER / sizeof ORDER[0]);
    for (int i = 0; i < n; i++) {   /* « EASY 2 » se range avec EASY */
        size_t len = strlen(ORDER[i]);
        if (SDL_strncasecmp(d, ORDER[i], len) == 0 && (d[len] == '\0' || d[len] == ' ')) return i;
    }
    return n;
}

/* Deux cartes du même morceau : même map (ID), ou même titre pour les cartes sans ID (format 0) */
static bool same_song(const MenuEntry *x, const MenuEntry *y) {
    if (x->id[0] && y->id[0]) return strcmp(x->id, y->id) == 0;
    return !x->id[0] && !y->id[0] && strcmp(x->title, y->title) == 0;
}

static int cmp_entries(const void *a, const void *b) {
    const MenuEntry *x = a, *y = b;
    int c = strcmp(x->title, y->title);
    if (c) return c;
    c = strcmp(x->id, y->id);   /* deux maps de même titre restent deux morceaux */
    if (c) return c;
    int ox = x->order > 0 ? x->order : INT_MAX, oy = y->order > 0 ? y->order : INT_MAX;
    if (ox != oy) return ox < oy ? -1 : 1;
    c = difficulty_rank(x->difficulty) - difficulty_rank(y->difficulty);
    return c ? c : x->notes - y->notes;
}

/* Tri d'une liste de chansons : clés copiées à côté de chaque chanson (qsort n'a pas de contexte) */
typedef struct { const MenuEntry *e; long long added; MenuSong song; } SortRow;

static int cmp_row_title(const void *a, const void *b) {
    const SortRow *x = a, *y = b;
    int c = SDL_strcasecmp(x->e->title, y->e->title);
    return c ? c : x->song.first - y->song.first;
}
static int cmp_row_artist(const void *a, const void *b) {
    const SortRow *x = a, *y = b;
    int c = SDL_strcasecmp(x->e->artist, y->e->artist);
    return c ? c : cmp_row_title(a, b);
}
/* Les chansons installées par le joueur d'abord (les officielles changent de date à chaque mise à jour du jeu) */
static int cmp_row_recent(const void *a, const void *b) {
    const SortRow *x = a, *y = b;
    if (x->e->imported != y->e->imported) return x->e->imported ? -1 : 1;
    if (x->added != y->added) return x->added > y->added ? -1 : 1;
    return cmp_row_title(a, b);
}

/* Les dernières jouées d'abord, les jamais jouées ensuite par titre */
static int cmp_row_played(const void *a, const void *b) {
    const SortRow *x = a, *y = b;
    if (x->e->played != y->e->played) return x->e->played > y->e->played ? -1 : 1;
    return cmp_row_title(a, b);
}

static void sort_songs(Menu *m) {
    SortRow *rows = m->song_count > 1 ? malloc(sizeof *rows * (size_t)m->song_count) : NULL;
    if (!rows) return;
    for (int i = 0; i < m->song_count; i++) {
        const MenuSong s = m->songs[i];
        rows[i] = (SortRow){ &m->entries[s.first], 0, s };
        for (int k = 0; k < s.count; k++)   /* date d'installation : la carte écrite le plus récemment */
            if (m->entries[s.first + k].file_mtime > rows[i].added) rows[i].added = m->entries[s.first + k].file_mtime;
    }
    qsort(rows, (size_t)m->song_count, sizeof *rows,
          m->sort == MENU_SORT_ARTIST ? cmp_row_artist : m->sort == MENU_SORT_RECENT ? cmp_row_recent
          : m->sort == MENU_SORT_PLAYED ? cmp_row_played : cmp_row_title);
    for (int i = 0; i < m->song_count; i++) m->songs[i] = rows[i].song;
    free(rows);
}

/* Remplit m->songs avec les chansons (cartes consécutives du même morceau) du pack `pack`
   (chaîne vide = SINGLES), ou toutes si pack == NULL. */
static void list_songs(Menu *m, const char *pack) {
    m->song_count = 0;
    for (int i = 0; i < m->entry_count; ) {
        int j = i + 1;
        while (j < m->entry_count && same_song(&m->entries[j], &m->entries[i])) j++;
        if (!pack || strcmp(m->entries[i].pack, pack) == 0)
            m->songs[m->song_count++] = (MenuSong){ i, j - i };
        i = j;
    }
    sort_songs(m);
}

/* Remplit m->songs avec les chansons favorites */
static void list_favorites(Menu *m) {
    list_songs(m, NULL);
    int n = 0;
    for (int s = 0; s < m->song_count; s++)
        if (m->entries[m->songs[s].first].favorite) m->songs[n++] = m->songs[s];
    m->song_count = n;
}

/* Clé d'une chanson dans les records : « @<ID> » (ou son titre sans ID), un seul mot */
static void song_key(const MenuEntry *e, char *out, size_t size) {
    snprintf(out, size, "@%s", e->id[0] ? e->id : e->title);
    for (char *k = out; *k; k++) if (*k == ' ' || *k == '\t') *k = '_';
}

/* Reporte les records sur les cartes */
static void apply_records(Menu *m) {
    m->has_favorites = false;
    for (int i = 0; i < m->entry_count; i++) {
        MenuEntry *e = &m->entries[i];
        const Record *chart = records_find(&m->records, e->score_key);
        e->rank = chart ? chart->rank : RECORD_NO_RANK;
        e->medals = chart ? chart->medals : 0;
        char key[96];
        song_key(e, key, sizeof key);
        const Record *song = records_find(&m->records, key);
        e->favorite = song && song->favorite;
        e->played = song ? song->played : 0;
        if (e->favorite) m->has_favorites = true;
    }
}

/* Packs nommés par ordre alphabétique, SINGLES (sans nom) en dernier */
static int cmp_packs(const void *a, const void *b) {
    const MenuPack *x = a, *y = b;
    if ((x->name[0] == '\0') != (y->name[0] == '\0')) return x->name[0] ? -1 : 1;
    return SDL_strcasecmp(x->name, y->name);
}

/* Construit la liste des packs depuis la liste de TOUTES les chansons (m->songs doit être complète) */
static void build_packs(Menu *m) {
    m->pack_count = 0;
    m->has_packs = false;
    for (int s = 0; s < m->song_count; s++) {
        const MenuEntry *e = &m->entries[m->songs[s].first];
        int p = 0;
        while (p < m->pack_count && strcmp(m->packs[p].name, e->pack) != 0) p++;
        if (p == m->pack_count) {
            m->packs[m->pack_count] = (MenuPack){0};
            snprintf(m->packs[m->pack_count].name, sizeof m->packs[0].name, "%s", e->pack);
            m->packs[m->pack_count].first_entry = m->songs[s].first;
            m->pack_count++;
        }
        m->packs[p].song_count++;
        if (e->pack[0]) m->has_packs = true;
    }
    qsort(m->packs, (size_t)m->pack_count, sizeof m->packs[0], cmp_packs);
}

/* Clé d'avant le format de map 1 (cartes à plat dans assets/charts/) : « <ID>_<difficulté>.chart » */
static bool legacy_key_matches(const MenuEntry *e, const char *key) {
    char legacy[96], diff[24];
    size_t n = 0;
    for (; e->difficulty[n] && n + 1 < sizeof diff; n++)
        diff[n] = (char)((e->difficulty[n] >= 'A' && e->difficulty[n] <= 'Z') ? e->difficulty[n] + 32 : e->difficulty[n]);
    diff[n] = '\0';
    snprintf(legacy, sizeof legacy, "%s_%s.chart", e->id, diff);
    return e->id[0] && strcmp(legacy, key) == 0;
}

/* Records : une ligne « clé score ». Les clés d'avant le format 1 sont reprises au passage ; celles sans carte
   installée sont gardées (une map supprimée puis réimportée retrouve son record). */
static void load_scores(Menu *m) {
    FILE *f = fopen(SCORES_FILE, "r");
    if (!f) return;
    char key[96];
    int score, capacity = 0;
    while (fscanf(f, "%95s %d", key, &score) == 2) {
        bool used = false;
        for (int i = 0; i < m->entry_count; i++) {
            MenuEntry *e = &m->entries[i];
            if (strcmp(e->score_key, key) == 0 || legacy_key_matches(e, key)) {
                if (score > e->best_score) e->best_score = score;
                used = true;
            }
        }
        if (used) continue;
        if (m->other_score_count == capacity) {
            int grown_cap = capacity ? capacity * 2 : 32;
            MenuScore *grown = realloc(m->other_scores, sizeof *grown * (size_t)grown_cap);
            if (!grown) break;
            m->other_scores = grown;
            capacity = grown_cap;
        }
        MenuScore *o = &m->other_scores[m->other_score_count++];
        snprintf(o->key, sizeof o->key, "%s", key);
        o->score = score;
    }
    fclose(f);
}

static void save_scores(const Menu *m) {
    files_mkdir(SAVE_DIR);
    FILE *f = fopen(SCORES_FILE, "w");
    if (!f) { fprintf(stderr, "menu: impossible d'écrire %s\n", SCORES_FILE); return; }
    for (int i = 0; i < m->entry_count; i++)
        if (m->entries[i].best_score > 0)
            fprintf(f, "%s %d\n", m->entries[i].score_key, m->entries[i].best_score);
    for (int i = 0; i < m->other_score_count; i++)
        fprintf(f, "%s %d\n", m->other_scores[i].key, m->other_scores[i].score);
    fclose(f);
}

/* Ajoute une carte à m->entries (tableau agrandi au besoin) ; false si elle est illisible ou la mémoire manque */
/* Index des cartes (SAVE_DIR "index.txt") : les champs du menu de chaque carte, pour ne pas relire des centaines de
   .chart à chaque lancement. Une ligne par carte, champs séparés par des tabulations ; une ligne ne sert que si la
   taille et la date du fichier n'ont pas changé. L'index est réécrit dès qu'une carte a dû être relue. */
#define INDEX_FILE    SAVE_DIR "index.txt"
#define INDEX_HEADER  "DNE-INDEX 3"   /* 3 : durée et niveau (champs 17 et 18) */

static int cmp_entry_path(const void *a, const void *b) {
    return strcmp(((const MenuEntry *)a)->path, ((const MenuEntry *)b)->path);
}

/* Coupe `line` sur les tabulations (champs vides gardés) ; retourne le nombre de champs */
static int split_tabs(char *line, char **fields, int max) {
    int n = 0;
    fields[n++] = line;
    for (char *c = line; *c && n < max; c++)
        if (*c == '\t') { *c = '\0'; fields[n++] = c + 1; }
    return n;
}

static void index_load(Menu *m) {
    FILE *f = fopen(INDEX_FILE, "r");
    if (!f) return;
    char line[1024];
    if (!fgets(line, sizeof line, f) || strncmp(line, INDEX_HEADER, strlen(INDEX_HEADER)) != 0) { fclose(f); return; }
    int capacity = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = '\0';
        char *v[18];
        if (split_tabs(line, v, 18) != 18) continue;
        if (m->index_count == capacity) {
            int grown_cap = capacity ? capacity * 2 : 128;
            MenuEntry *grown = realloc(m->index, sizeof *grown * (size_t)grown_cap);
            if (!grown) break;
            m->index = grown;
            capacity = grown_cap;
        }
        MenuEntry *e = &m->index[m->index_count++];
        *e = (MenuEntry){0};
        snprintf(e->path, sizeof e->path, "%s", v[0]);
        e->file_size = strtoll(v[1], NULL, 10);
        e->file_mtime = strtoll(v[2], NULL, 10);
        snprintf(e->id, sizeof e->id, "%s", v[3]);
        snprintf(e->title, sizeof e->title, "%s", v[4]);
        snprintf(e->artist, sizeof e->artist, "%s", v[5]);
        snprintf(e->pack, sizeof e->pack, "%s", v[6]);
        snprintf(e->difficulty, sizeof e->difficulty, "%s", v[7]);
        e->bpm = strtof(v[8], NULL);
        e->offset_ms = atoi(v[9]);
        e->notes = atoi(v[10]);
        snprintf(e->background, sizeof e->background, "%s", v[11]);
        e->background_dim = atoi(v[12]);
        snprintf(e->audio, sizeof e->audio, "%s", v[13]);
        e->preview_ms = atoi(v[14]);
        e->order = atoi(v[15]);
        e->length_ms = atoi(v[16]);
        e->level = atoi(v[17]);
    }
    fclose(f);
    qsort(m->index, (size_t)m->index_count, sizeof *m->index, cmp_entry_path);
}

static void index_save(const Menu *m) {
    files_mkdir(SAVE_DIR);
    FILE *f = fopen(INDEX_FILE, "w");
    if (!f) return;
    fprintf(f, "%s\n", INDEX_HEADER);
    for (int i = 0; i < m->entry_count; i++) {
        const MenuEntry *e = &m->entries[i];
        fprintf(f, "%s\t%lld\t%lld\t%s\t%s\t%s\t%s\t%s\t%.4f\t%d\t%d\t%s\t%d\t%s\t%d\t%d\t%d\t%d\n", e->path, e->file_size,
                e->file_mtime, e->id, e->title, e->artist, e->pack, e->difficulty, e->bpm, e->offset_ms, e->notes,
                e->background, e->background_dim, e->audio, e->preview_ms, e->order,
                e->length_ms, e->level);
    }
    fclose(f);
}

/* Durée (fin de la dernière note, ou END) et niveau d'une carte : moyenne entre la densité globale et celle des
   10 s les plus chargées, en notes par seconde (une double en compte deux), fois 3. Sur les chansons du jeu : EASY 3 à 4,
   NORMAL 5 à 6, HARD 6 à 10, EXPERT 8 à 11. */
static void chart_level(const Chart *c, int *length_ms, int *level) {
    int first = 0, last = 0, total = 0, window = 0, peak = 0, tail = 0;
    for (int i = 0; i < c->note_count; i++) {
        const Note *n = &c->notes[i];
        const int weight = n->type == NOTE_DOUBLE ? 2 : 1;
        if (i == 0) first = n->time_ms;
        if (n->time_ms + n->duration_ms > last) last = n->time_ms + n->duration_ms;
        total += weight;
        window += weight;
        while (n->time_ms - c->notes[tail].time_ms >= 10000) window -= c->notes[tail++].type == NOTE_DOUBLE ? 2 : 1;
        if (window > peak) peak = window;
    }
    *length_ms = c->end_ms > 0 ? c->end_ms : last;
    float span = (float)(last - first) / 1000.0f;
    if (span < 10.0f) span = 10.0f;
    const int v = (int)lroundf(((float)total / span + (float)peak / 10.0f) * 0.5f * 3.0f);
    *level = v < 1 ? 1 : v > 15 ? 15 : v;
}

/* Champs de la carte `path` : depuis l'index s'il est à jour, sinon en lisant le .chart. false si illisible. */
static bool entry_fields(Menu *m, MenuEntry *en, const char *path, const char *file) {
    long long size = -1, mtime = -1;
    files_stat(path, &size, &mtime);
    MenuEntry key;
    snprintf(key.path, sizeof key.path, "%s", path);
    const MenuEntry *hit = m->index_count ? bsearch(&key, m->index, (size_t)m->index_count, sizeof *m->index, cmp_entry_path) : NULL;
    if (hit && hit->file_size == size && hit->file_mtime == mtime && size >= 0) {
        *en = *hit;
        return true;
    }
    Chart c;
    if (!chart_load(&c, path)) return false;
    *en = (MenuEntry){0};
    snprintf(en->path, sizeof en->path, "%s", path);
    en->file_size = size;
    en->file_mtime = mtime;
    snprintf(en->id, sizeof en->id, "%s", c.id);
    if (snprintf(en->title, sizeof en->title, "%s", c.title[0] ? c.title : file) >= (int)sizeof en->title)
        en->title[sizeof en->title - 1] = '\0';   /* titre tronqué : sans conséquence */
    snprintf(en->artist, sizeof en->artist, "%s", c.artist);
    snprintf(en->pack, sizeof en->pack, "%s", c.pack);
    snprintf(en->difficulty, sizeof en->difficulty, "%s", c.difficulty[0] ? c.difficulty : "-");
    en->bpm = c.bpm;
    en->offset_ms = c.offset_ms;
    en->notes = c.note_count;
    snprintf(en->background, sizeof en->background, "%s", c.background_path);
    en->background_dim = c.background_dim;
    snprintf(en->audio, sizeof en->audio, "%s", c.audio_path);
    en->preview_ms = c.preview_ms;
    en->order = c.order;
    chart_level(&c, &en->length_ms, &en->level);
    chart_free(&c);
    m->index_dirty = true;
    return true;
}

/* Ajoute une carte à m->entries (tableau agrandi au besoin) ; false si elle est illisible ou la mémoire manque */
static bool add_entry(Menu *m, const char *path, const char *folder, const char *file, bool imported, int *capacity) {
    if (m->entry_count == *capacity) {
        int grown_cap = *capacity ? *capacity * 2 : 128;
        MenuEntry *grown = realloc(m->entries, sizeof *grown * (size_t)grown_cap);
        if (!grown) { fprintf(stderr, "menu: mémoire insuffisante, liste tronquée\n"); return false; }
        m->entries = grown;
        *capacity = grown_cap;
    }
    MenuEntry *en = &m->entries[m->entry_count];
    if (!entry_fields(m, en, path, file)) return false;
    if (imported && en->id[0])   /* une map importée ne remplace pas une map officielle de même ID */
        for (int i = 0; i < m->entry_count; i++)
            if (!m->entries[i].imported && strcmp(m->entries[i].id, en->id) == 0) {
                fprintf(stderr, "menu: %s ignorée (ID '%s' déjà pris par une map officielle)\n", path, en->id);
                return false;
            }
    snprintf(en->folder, sizeof en->folder, "%s", folder);
    if (en->id[0]) {   /* « <ID>:<DIFFICULTÉ> », espaces remplacés (une clé = un mot dans le fichier des records) */
        snprintf(en->score_key, sizeof en->score_key, "%s:%s", en->id, en->difficulty);
        for (char *k = en->score_key; *k; k++) if (*k == ' ') *k = '_';
    } else {
        snprintf(en->score_key, sizeof en->score_key, "%s", file);
    }
    en->imported = imported;
    m->entry_count++;
    return true;
}

static bool is_chart_name(const char *name) {
    size_t n = strlen(name);
    return n >= 7 && name[0] != '.' && strcmp(name + n - 6, ".chart") == 0;
}

/* Parcourt root/<ID>/<fichier>.chart : une map = un dossier (voir chart.h). Dossier absent = aucune map. */
static void scan_root(Menu *m, const char *root, bool imported, int *capacity) {
    DIR *d = opendir(root);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char folder[CHART_PATH];
        if (snprintf(folder, sizeof folder, "%s%s/", root, e->d_name) >= (int)sizeof folder) continue;
        DIR *md = opendir(folder);
        if (!md) continue;   /* pas un dossier */
        struct dirent *f;
        while ((f = readdir(md))) {
            if (!is_chart_name(f->d_name)) continue;
            char path[CHART_PATH], file[96];
            if (snprintf(path, sizeof path, "%s%s", folder, f->d_name) >= (int)sizeof path) continue;
            if (snprintf(file, sizeof file, "%s/%s", e->d_name, f->d_name) >= (int)sizeof file) continue;
            add_entry(m, path, folder, file, imported, capacity);
        }
        closedir(md);
    }
    closedir(d);
}

static void load_entries(Menu *m);
static void select_song(Menu *m, int s);
static void restore_view(Menu *m, MenuTab tab, bool in_pack, const char *pack, int old_pack, const char *id,
                         const char *title, int old_song);

void menu_init(Menu *m, SDL_Renderer *r) {
    *m = (Menu){0};
    m->renderer = r;
    bgcache_init(&m->bgc, r);
    bgcache_init(&m->thumbs, r);
    m->thumbs.thumb_w = (int)THUMB_W;
    m->thumbs.thumb_h = (int)THUMB_H;
    m->thumbs.slot_count = BGCACHE_SLOTS_MAX;   /* 16 vignettes : le pack survolé et ses voisins (~12 Ko chacune) */
    preview_init(&m->preview);
    m->info_song = -1;
    m->info_t = 1.0f;
    records_load(&m->records);
    load_entries(m);
}

/* Liste des cartes (maps officielles puis importées), morceaux, packs et records */
static void load_entries(Menu *m) {
    int capacity = 0;
    Uint32 scan_start = SDL_GetTicks();
    index_load(m);
    scan_root(m, ASSET_DIR "songs/", false, &capacity);   /* maps officielles, dans le jeu */
    scan_root(m, USER_SONGS_DIR, true, &capacity);         /* maps importées par le joueur */
    if (m->index_dirty || m->entry_count != m->index_count) index_save(m);   /* carte relue, ajoutée ou retirée */
    free(m->index);
    m->index = NULL;
    m->index_count = 0;

    /* au plus une chanson par carte (une par pack au pire) : tableaux dimensionnés une fois pour toutes */
    size_t slots = (size_t)(m->entry_count > 0 ? m->entry_count : 1);
    m->songs = calloc(slots, sizeof *m->songs);
    m->packs = calloc(slots, sizeof *m->packs);
    if (!m->songs || !m->packs) {
        fprintf(stderr, "menu: mémoire insuffisante\n");
        free(m->entries); free(m->songs); free(m->packs);
        m->entries = NULL; m->songs = NULL; m->packs = NULL;
        m->entry_count = m->song_count = m->pack_count = 0;
        return;
    }

    qsort(m->entries, (size_t)m->entry_count, sizeof m->entries[0], cmp_entries);
    apply_records(m);
    list_songs(m, NULL);
    build_packs(m);
    load_scores(m);
    fprintf(stderr, "menu: %d cartes, %d chansons, %d packs (%u ms)\n", m->entry_count, m->song_count,
            m->has_packs ? m->pack_count : 0, (unsigned)(SDL_GetTicks() - scan_start));
}

void menu_shutdown(Menu *m) {
    menu_suspend(m);
    bgcache_shutdown(&m->bgc);
    bgcache_shutdown(&m->thumbs);
    preview_shutdown(&m->preview);
    records_free(&m->records);
    free(m->entries); free(m->songs); free(m->packs); free(m->other_scores);
    m->entries = NULL; m->songs = NULL; m->packs = NULL; m->other_scores = NULL;
    m->entry_count = m->song_count = m->pack_count = m->other_score_count = 0;
}

void menu_suspend(Menu *m) {
    preview_close(&m->preview);
    bgcache_clear(&m->bgc);
    bgcache_clear(&m->thumbs);
    m->bg_shown[0] = '\0';
    m->bg = NULL;
}

/* Onglet PACKS, niveau 1 : la liste affichée est celle des packs, pas des chansons */
static bool packs_level(const Menu *m) { return m->tab == MENU_TAB_PACKS && !m->in_pack; }
static int  list_count(const Menu *m) { return packs_level(m) ? m->pack_count : m->song_count; }
static int  list_sel(const Menu *m)   { return packs_level(m) ? m->pack : m->song; }

/* Carte dont dépend le fond d'écran : la sélection, ou la première chanson du pack survolé */
static const MenuEntry *background_entry(const Menu *m) {
    if (packs_level(m)) return &m->entries[m->packs[m->pack].first_entry];
    return &m->entries[m->songs[m->song].first + m->diff];
}

/* Carte affichée à la position `idx` de la liste courante (packs ou chansons) */
static const MenuEntry *entry_at(const Menu *m, int idx) {
    if (packs_level(m)) return &m->entries[m->packs[idx].first_entry];
    return &m->entries[m->songs[idx].first + (idx == m->song ? m->diff : 0)];
}

/* Nom de pack « Catégorie - Saison » : la liste montre la saison. Sans « - », le nom
   entier est la saison et la catégorie est vide. */
static const char *pack_season(const char *name) {
    const char *dash = strstr(name, " - ");
    return dash ? dash + 3 : name;
}

/* Morceaux du pack p (première carte de chacun, dans l'ordre des titres) : les `max` premiers dans out, écart de
   tempo et nombre de cartes du pack ; retourne le nombre de morceaux */
static int pack_songs(const Menu *m, int p, int *out, int max, float *bmin, float *bmax, int *charts) {
    const char *name = m->packs[p].name;
    int n = 0;
    *charts = 0;
    for (int i = 0; i < m->entry_count; i++) {
        const MenuEntry *e = &m->entries[i];
        if (strcmp(e->pack, name) != 0) continue;
        if (*charts == 0 || e->bpm < *bmin) *bmin = e->bpm;
        if (*charts == 0 || e->bpm > *bmax) *bmax = e->bpm;
        (*charts)++;
        if (i > 0 && same_song(e, &m->entries[i - 1])) continue;   /* autre difficulté du même morceau */
        if (n < max) out[n] = i;
        n++;
    }
    return n;
}

/* ---- Liste « After Hours » ---- */
/* Défilement de la liste (en lignes, flottant, suit le curseur animé) : la sélection reste à la 2e ligne, sauf aux extrémités
   (la liste ne boucle pas : en haut la sélection monte jusqu'à la 1re ligne, en bas jusqu'à la dernière) */
static float ah_scroll(const Menu *m) {
    const float max = (float)(list_count(m) > AH_VIS ? list_count(m) - AH_VIS : 0), s = m->cursor - 1.0f;
    return s < 0.0f ? 0.0f : s > max ? max : s;
}
/* Première ligne (au moins en partie) visible et nombre de lignes à dessiner */
static int ah_first_row(const Menu *m) { return (int)floorf(ah_scroll(m)); }
static int ah_slots(const Menu *m) {
    const int c = list_count(m), first = ah_first_row(m), n = AH_VIS + 2;
    return first + n > c ? c - first : n;
}
static const MenuEntry *ah_row_entry(const Menu *m, int idx) {
    return packs_level(m) ? &m->entries[m->packs[idx].first_entry] : &m->entries[m->songs[idx].first];
}

/* Vignettes des pochettes (liste des packs) : le pack survolé puis ses voisins */
static void update_thumbs(Menu *m) {
    char paths[BGCACHE_QUEUE][BGCACHE_PATH];
    const char *ptrs[BGCACHE_QUEUE] = {0};
    int dims[BGCACHE_QUEUE] = {0}, n = 0;
    if (list_count(m) > 0) {   /* vignettes des lignes visibles de la liste (celle de la sélection d'abord) */
        const int base = ah_first_row(m);
        for (int k = 0; k < ah_slots(m) && n < BGCACHE_QUEUE; k++) {
            const MenuEntry *e = ah_row_entry(m, base + k);
            if (!e->background[0]) continue;
            snprintf(paths[n], BGCACHE_PATH, "%s", e->background);
            ptrs[n] = paths[n];
            n++;
        }
    }
    if (packs_level(m) && m->pack_count > 0) {
        const int order[3] = { 0, 1, -1 };
        for (int k = 0; k < 3; k++) {
            int p = (m->pack + order[k] + m->pack_count) % m->pack_count, songs[THUMB_COUNT], charts;
            float lo, hi;
            int c = pack_songs(m, p, songs, THUMB_COUNT, &lo, &hi, &charts);
            for (int s = 0; s < c && s < THUMB_COUNT && n < BGCACHE_QUEUE; s++) {
                if (!m->entries[songs[s]].background[0]) continue;
                snprintf(paths[n], BGCACHE_PATH, "%s", m->entries[songs[s]].background);
                ptrs[n] = paths[n];
                n++;
            }
        }
    }
    bgcache_want(&m->thumbs, ptrs, dims, n);
    bgcache_update(&m->thumbs);
    for (int k = 0; k < n; k++) bgcache_get(&m->thumbs, ptrs[k]);   /* récemment utilisées : gardées en priorité */
}

/* Image de fond : demande l'image de la sélection puis celles de ses voisines (décodées en arrière-plan), et
   affiche celle de la sélection dès qu'elle est prête. Les difficultés d'une même chanson partagent l'image. */
static void update_background(Menu *m) {
    if (m->entry_count == 0 || list_count(m) == 0) return;
    const MenuEntry *e = background_entry(m);
    char paths[5][BGCACHE_PATH];
    const char *ptrs[5];
    int dims[5], n = 0, sel = list_sel(m), count = list_count(m);
    const int order[5] = { 0, 1, -1, 2, -2 };
    for (int k = 0; k < 5; k++) {
        int idx = sel + order[k];
        if (idx < 0 || idx >= count) continue;
        const MenuEntry *x = k == 0 ? e : entry_at(m, idx);
        if (!x->background[0]) continue;
        snprintf(paths[n], BGCACHE_PATH, "%s", x->background);
        ptrs[n] = paths[n];
        dims[n++] = 0;   /* pas d'assombrissement : la bichromie et le voile d'encre (menu_draw) s'en chargent */
    }
    bgcache_want(&m->bgc, ptrs, dims, n);
    bgcache_update(&m->bgc);

    if (!e->background[0]) m->bg_shown[0] = '\0';
    else if (n > 0 && bgcache_get(&m->bgc, paths[0])) snprintf(m->bg_shown, sizeof m->bg_shown, "%s", paths[0]);
    m->bg = bgcache_get(&m->bgc, m->bg_shown);   /* sinon l'image précédente reste jusqu'à ce que la nouvelle soit prête */
}

/* Aperçu musical : la chanson de la sélection (la première du pack survolé), à partir de son refrain.
   Les difficultés d'une même chanson partagent la piste : changer de difficulté ne relance pas l'extrait. */
static void update_preview(Menu *m, float dt) {
    char path[PREVIEW_PATH] = "";
    int start_ms = 0;
    if (m->entry_count > 0 && list_count(m) > 0) {
        const MenuEntry *e = background_entry(m);
        snprintf(path, sizeof path, "%s", e->audio);
        start_ms = e->preview_ms;
    }
    preview_want(&m->preview, path, start_ms);
    preview_update(&m->preview, dt);
}

/* La liste saute à sa nouvelle position (au lieu de glisser d'une liste à l'autre) et la fiche se renouvelle */
static void snap_list(Menu *m) {
    m->cursor = (float)list_sel(m);
    m->info_song = -1;
    m->info_t = 1.0f;
}

/* Revient à la liste de tous les morceaux, en gardant le morceau de la carte `keep` s'il y est */
static void show_all_songs(Menu *m, const MenuEntry *keep) {
    if (m->tab == MENU_TAB_FAVORITES) list_favorites(m);
    else list_songs(m, NULL);
    m->in_pack = false;
    if (keep)
        for (int s = 0; s < m->song_count; s++)
            if (same_song(&m->entries[m->songs[s].first], keep)) { m->song = s; break; }
    select_song(m, m->song < m->song_count ? m->song : 0);
}

static bool tab_available(const Menu *m, MenuTab t) {
    return t == MENU_TAB_ALL || (t == MENU_TAB_PACKS && m->has_packs) || (t == MENU_TAB_FAVORITES && m->has_favorites);
}
static bool tabs_shown(const Menu *m) { return m->has_packs || m->has_favorites; }

/* Onglet suivant (dir = 1, R) ou précédent (dir = -1, L) parmi ceux qui existent */
static void switch_tab(Menu *m, int dir) {
    const MenuEntry *keep = m->song_count > 0 ? &m->entries[m->songs[m->song].first] : NULL;   /* entries ne bouge pas */
    int t = (int)m->tab;
    do t = (t + dir + MENU_TAB_COUNT) % MENU_TAB_COUNT; while (!tab_available(m, (MenuTab)t));
    m->tab = (MenuTab)t;
    show_all_songs(m, keep);   /* PACKS s'ouvre toujours sur la liste des packs */
    snap_list(m);
}

/* Supprime le dossier de la map sélectionnée (importée seulement), puis relit la liste. Les records restent dans le
   fichier : la map les retrouve si elle est réimportée. */
/* Place la sélection sur la chanson `s` et y reprend la difficulté choisie par le joueur : même nom, sinon la plus
   proche par rang, sinon la même position */
static void select_song(Menu *m, int s) {
    m->song = s;
    if (s < 0 || s >= m->song_count) { m->song = m->diff = 0; return; }
    const MenuSong *sg = &m->songs[s];
    if (m->diff >= sg->count) m->diff = sg->count - 1;
    if (!m->want_diff[0]) { m->diff = 0; return; }
    const int want = difficulty_rank(m->want_diff);
    int best = -1, gap = INT_MAX;
    for (int i = 0; i < sg->count; i++) {
        const char *d = m->entries[sg->first + i].difficulty;
        if (SDL_strcasecmp(d, m->want_diff) == 0) { m->diff = i; return; }
        const int rank = difficulty_rank(d), g = abs(rank - want);
        if (want < 4 && rank < 4 && g < gap) { gap = g; best = i; }   /* 4 = nom libre, sans rang */
    }
    if (best >= 0) m->diff = best;
}

/* Rang dans m->songs de la chanson d'ID `id` (ou de titre `title` pour une carte sans ID), -1 si absente */
static int find_song(const Menu *m, const char *id, const char *title) {
    for (int s = 0; s < m->song_count; s++) {
        const MenuEntry *e = &m->entries[m->songs[s].first];
        if (id[0] ? strcmp(e->id, id) == 0 : title[0] && !e->id[0] && strcmp(e->title, title) == 0) return s;
    }
    return -1;
}

static void restore_view(Menu *m, MenuTab tab, bool in_pack, const char *pack, int old_pack, const char *id,
                         const char *title, int old_song) {
    if (m->entry_count == 0) return;
    m->tab = tab_available(m, tab) ? tab : MENU_TAB_ALL;
    m->pack = old_pack < m->pack_count ? old_pack : 0;
    if (m->tab == MENU_TAB_PACKS)
        for (int p = 0; p < m->pack_count; p++)
            if (strcmp(m->packs[p].name, pack) == 0) {
                m->pack = p;
                if (in_pack) { m->in_pack = true; list_songs(m, pack); }
                break;
            }
    if (m->tab == MENU_TAB_FAVORITES) list_favorites(m);
    int s = find_song(m, id, title);
    if (s < 0) s = old_song < m->song_count ? old_song : m->song_count - 1;
    select_song(m, s);
    snap_list(m);
}

void menu_set_sort(Menu *m, MenuSort sort) {
    char id[CHART_ID_MAX] = "", title[64] = "";
    if (m->song < m->song_count) {
        const MenuEntry *e = &m->entries[m->songs[m->song].first];
        snprintf(id, sizeof id, "%s", e->id);
        snprintf(title, sizeof title, "%s", e->title);
    }
    m->sort = sort;
    sort_songs(m);
    const int s = find_song(m, id, title);
    select_song(m, s < 0 ? 0 : s);
    snap_list(m);
}

bool menu_show_song(Menu *m, const char *id, const char *alt_id) {
    if (m->entry_count == 0) return false;
    list_songs(m, NULL);
    int s = id[0] ? find_song(m, id, "") : -1;
    if (s < 0 && alt_id[0]) s = find_song(m, alt_id, "");
    m->tab = MENU_TAB_ALL;
    m->in_pack = false;
    m->confirm_delete = false;
    select_song(m, s < 0 ? 0 : s);
    snap_list(m);
    return s >= 0;
}

static void delete_selected_map(Menu *m) {
    const MenuEntry *e = &m->entries[m->songs[m->song].first];
    if (!e->imported) return;
    char folder[CHART_PATH];
    snprintf(folder, sizeof folder, "%s", e->folder);
    int song = m->song;
    menu_suspend(m);   /* l'extrait musical et les images de cette map ne doivent plus être ouverts */
    if (!files_remove_tree(folder)) fprintf(stderr, "menu: suppression incomplète de %s\n", folder);
    free(m->entries); free(m->songs); free(m->packs); free(m->other_scores);
    m->entries = NULL; m->songs = NULL; m->packs = NULL; m->other_scores = NULL;
    m->entry_count = m->song_count = m->pack_count = m->other_score_count = 0;
    load_entries(m);
    if (!tab_available(m, m->tab)) m->tab = MENU_TAB_ALL;
    if (m->pack >= m->pack_count) m->pack = 0;
    m->in_pack = false;
    show_all_songs(m, NULL);
    select_song(m, song < m->song_count ? song : m->song_count - 1);
    snap_list(m);
    preview_open(&m->preview);
    m->just_deleted = true;
}

void menu_reload(Menu *m) {
    /* la vue à retrouver : onglet, pack ouvert, chanson sélectionnée */
    const MenuTab tab = m->tab;
    const bool in_pack = m->in_pack;
    const int old_song = m->song, old_pack = m->pack;
    char pack[64] = "", id[CHART_ID_MAX] = "", title[64] = "";
    if (m->pack < m->pack_count) snprintf(pack, sizeof pack, "%s", m->packs[m->pack].name);
    if (m->song < m->song_count) {
        const MenuEntry *e = &m->entries[m->songs[m->song].first];
        snprintf(id, sizeof id, "%s", e->id);
        snprintf(title, sizeof title, "%s", e->title);
    }
    bgcache_clear(&m->bgc);
    bgcache_clear(&m->thumbs);
    m->bg_shown[0] = '\0';
    m->bg = NULL;
    free(m->entries); free(m->songs); free(m->packs); free(m->other_scores);
    m->entries = NULL; m->songs = NULL; m->packs = NULL; m->other_scores = NULL;
    m->entry_count = m->song_count = m->pack_count = m->other_score_count = 0;
    m->has_packs = false;
    m->tab = MENU_TAB_ALL;
    m->in_pack = false;
    m->pack = m->song = m->diff = 0;
    m->confirm_delete = false;
    m->cursor = 0.0f;
    m->info_song = -1;
    m->info_t = 1.0f;
    load_entries(m);
    restore_view(m, tab, in_pack, pack, old_pack, id, title, old_song);
}

/* Start : ajoute ou retire la chanson sélectionnée des favorites */
static void toggle_favorite(Menu *m) {
    const MenuSong sg = m->songs[m->song];
    char key[96];
    song_key(&m->entries[sg.first], key, sizeof key);
    Record *rec = records_get(&m->records, key);
    if (!rec) return;
    rec->favorite = !rec->favorite;
    records_save(&m->records);
    apply_records(m);
    m->just_marked = true;
    if (m->tab != MENU_TAB_FAVORITES) return;
    const int old = m->song;   /* retirée de la vue des favorites */
    if (!m->has_favorites) m->tab = MENU_TAB_ALL;
    show_all_songs(m, &m->entries[sg.first]);
    if (m->tab == MENU_TAB_FAVORITES) select_song(m, old < m->song_count ? old : m->song_count - 1);
    snap_list(m);
}

/* Répétition d'un appui maintenu (mêmes réglages que la bibliothèque) */
static int hold_steps(float t) { return t < 0.35f ? 0 : 1 + (int)floorf((t - 0.35f) / 0.045f); }

/* L / R sautent de lettre en lettre quand la liste est rangée par titre ou par artiste, d'une page sinon */
static bool letter_jumps(const Menu *m) {
    return !packs_level(m) && (m->sort == MENU_SORT_TITLE || m->sort == MENU_SORT_ARTIST);
}

/* Groupe d'une chanson : son initiale, « # » pour tout ce qui n'est pas une lettre */
static char song_letter(const Menu *m, int s) {
    const MenuEntry *e = &m->entries[m->songs[s].first];
    const unsigned char c = (unsigned char)(m->sort == MENU_SORT_ARTIST ? e->artist[0] : e->title[0]);
    return c < 128 && isalpha(c) ? (char)toupper(c) : '#';
}

/* dir > 0 : première chanson du groupe suivant ; dir < 0 : début du groupe courant, ou du précédent si on y est */
static void jump_letter(Menu *m, int dir) {
    int s = m->song;
    if (dir > 0) {
        while (s < m->song_count - 1 && song_letter(m, s) == song_letter(m, m->song)) s++;
    } else if (s > 0) {
        s--;
        while (s > 0 && song_letter(m, s - 1) == song_letter(m, s)) s--;
    }
    if (s != m->song) select_song(m, s);
    m->letter = song_letter(m, m->song);
    m->letter_t = 0.8f;
}

bool menu_selection(const Menu *m, char *id, int id_cap, char *diff, int diff_cap) {
    if (m->song < 0 || m->song >= m->song_count) return false;
    const MenuEntry *e = &m->entries[m->songs[m->song].first];
    if (!e->id[0]) return false;
    snprintf(id, (size_t)id_cap, "%s", e->id);
    snprintf(diff, (size_t)diff_cap, "%s", m->want_diff);
    return true;
}

void menu_update(Menu *m, const Input *in, float dt) {
    m->time += dt;
    if (m->entry_count == 0 || m->song_count == 0) {   /* aucune chanson : seul le retour reste */
        if (in->pressed[BTN_CIRCLE]) m->back_requested = true;
        return;
    }

    if (m->confirm_delete) {   /* fenêtre de confirmation : rien d'autre ne bouge */
        if (in->pressed[BTN_CROSS]) { m->confirm_delete = false; delete_selected_map(m); }
        else if (in->pressed[BTN_CIRCLE]) m->confirm_delete = false;
        return;
    }
    /* Haut / Bas : une ligne, puis de plus en plus vite en maintenant ; L / R : une page */
    int step = (in->pressed[BTN_DOWN] ? 1 : 0) - (in->pressed[BTN_UP] ? 1 : 0);
    if (in->held[BTN_DOWN] != in->held[BTN_UP]) {
        const float prev = m->hold;
        m->hold += dt;
        step += (in->held[BTN_DOWN] ? 1 : -1) * (hold_steps(m->hold) - hold_steps(prev));
    } else m->hold = 0.0f;
    const int side = (in->pressed[BTN_R] ? 1 : 0) - (in->pressed[BTN_L] ? 1 : 0);
    m->letter_t = m->letter_t > dt ? m->letter_t - dt : 0.0f;
    if (letter_jumps(m)) { if (side) jump_letter(m, side); }
    else step += side * AH_VIS;
    if (step) {   /* la liste ne boucle pas */
        const int n = list_count(m);
        int to = list_sel(m) + step;
        to = to < 0 ? 0 : to > n - 1 ? n - 1 : to;
        if (packs_level(m)) m->pack = to;
        else if (to != m->song) select_song(m, to);
    }

    if (tabs_shown(m) && in->pressed[BTN_SQUARE]) switch_tab(m, 1);   /* ALL SONGS / PACKS / FAVORITES */
    else if (packs_level(m)) {
        if (in->pressed[BTN_CIRCLE]) m->back_requested = true;   /* retour au menu principal */
        if (in->pressed[BTN_CROSS]) {   /* ouvre le pack : ses morceaux deviennent la liste */
            list_songs(m, m->packs[m->pack].name);
            m->in_pack = true;
            select_song(m, 0);
            snap_list(m);
        }
    } else {
        const int max_diff = m->songs[m->song].count - 1;
        const int dd = (in->pressed[BTN_RIGHT] && m->diff < max_diff ? 1 : 0) - (in->pressed[BTN_LEFT] && m->diff > 0 ? 1 : 0);
        if (dd) {
            m->diff += dd;
            snprintf(m->want_diff, sizeof m->want_diff, "%s", m->entries[m->songs[m->song].first + m->diff].difficulty);
        }
        if (in->pressed[BTN_TRIANGLE]) menu_set_sort(m, (MenuSort)((m->sort + 1) % MENU_SORT_COUNT));
        if (in->pressed[BTN_CROSS]) m->start_requested = true;
        else if (in->pressed[BTN_START]) { toggle_favorite(m); return; }   /* la liste a pu changer */
        if (in->pressed[BTN_SELECT] && m->entries[m->songs[m->song].first].imported) m->confirm_delete = true;
        if (!m->in_pack && in->pressed[BTN_CIRCLE]) m->back_requested = true;   /* retour au menu principal */
        if (m->in_pack && in->pressed[BTN_CIRCLE]) {   /* retour à la liste des packs */
            const MenuEntry *keep = &m->entries[m->songs[m->song].first];
            show_all_songs(m, keep);   /* hors d'un pack, m->songs redevient la liste de TOUS les morceaux */
            snap_list(m);
        }
    }

    /* animations : la liste défile vers la sélection, la fiche se renouvelle */
    const int sel = list_sel(m);
    ui_approach(&m->cursor, (float)sel, 14.0f, dt);
    if (m->info_song != sel) {   /* nouvel élément (pas au changement de liste) */
        if (m->info_song >= 0) m->info_t = 0.0f;
        m->info_song = sel;
    }
    m->info_t = m->info_t + dt / CARD_IN_S > 1.0f ? 1.0f : m->info_t + dt / CARD_IN_S;
    update_thumbs(m);
    update_background(m);   /* après la lecture des boutons : la nouvelle sélection s'affiche dès cette image */
    update_preview(m, dt);
}

const MenuEntry *menu_take_selection(Menu *m) {
    if (!m->start_requested || m->song_count == 0) { m->start_requested = false; return NULL; }
    m->start_requested = false;
    return &m->entries[m->songs[m->song].first + m->diff];
}

/* Rang dans m->songs de la chanson qui contient la carte `entry`, -1 sinon */
static int song_of(const Menu *m, int entry) {
    for (int s = 0; s < m->song_count; s++)
        if (entry >= m->songs[s].first && entry < m->songs[s].first + m->songs[s].count) return s;
    return -1;
}

int menu_next_entry(const Menu *m, int entry) {
    const int s = entry >= 0 ? song_of(m, entry) : -1;
    if (s < 0 || s + 1 >= m->song_count) return -1;
    const MenuSong *sg = &m->songs[s + 1];
    for (int i = 0; i < sg->count; i++)
        if (SDL_strcasecmp(m->entries[sg->first + i].difficulty, m->entries[entry].difficulty) == 0) return sg->first + i;
    const int d = entry - m->songs[s].first;
    return sg->first + (d < sg->count ? d : sg->count - 1);
}

void menu_select_entry(Menu *m, int entry) {
    const int s = song_of(m, entry);
    if (s < 0) return;
    m->song = s;
    m->diff = entry - m->songs[s].first;
    snap_list(m);
}

int menu_find_entry(const Menu *m, const char *path) {
    for (int i = 0; i < m->entry_count; i++)
        if (strcmp(m->entries[i].path, path) == 0) return i;
    return -1;
}

bool menu_record_result(Menu *m, int entry, int score, int rank, int medals) {
    if (entry < 0 || entry >= m->entry_count) return false;
    MenuEntry *e = &m->entries[entry];
    Record *rec = records_get(&m->records, e->score_key);
    if (rec) {
        if (rec->rank == RECORD_NO_RANK || rank < rec->rank) rec->rank = rank;
        rec->medals |= medals;
        e->rank = rec->rank;
        e->medals = rec->medals;
        records_save(&m->records);
    }
    if (score <= e->best_score) return false;
    e->best_score = score;
    save_scores(m);
    return true;
}

void menu_mark_played(Menu *m, int entry) {
    if (entry < 0 || entry >= m->entry_count) return;
    char key[96];
    song_key(&m->entries[entry], key, sizeof key);
    Record *rec = records_get(&m->records, key);
    if (!rec) return;
    rec->played = records_next_played(&m->records);
    records_save(&m->records);
    apply_records(m);
    if (m->sort == MENU_SORT_PLAYED) menu_set_sort(m, m->sort);
}

/* ---------------------------------------------------------------- Dessin */

static void ah_rect(SDL_Renderer *r, float x, float y, float w, float h, SDL_Color c);

/* Fenêtre « DELETE THIS SONG? » par-dessus le menu assombri ; la suppression est signalée en couleur d'erreur */
static void draw_delete_confirm(const Menu *m, SDL_Renderer *r, const Font *font, const Sprites *sprites) {
    ah_rect(r, 0.0f, 0.0f, SCREEN_W, SCREEN_H, ui_alpha(AH_NIGHT, 200));
    const SDL_FRect box = { SCREEN_W * 0.5f - 240.0f, SCREEN_H * 0.5f - 112.0f, 480.0f, 224.0f };
    ui_panel(r, box, 4.0f, AH_PANEL, ui_alpha(AH_ERR, 200), 0.0f);
    const MenuEntry *e = &m->entries[m->songs[m->song].first];
    font_draw(font, r, FONT_AH_TITLE, SCREEN_W * 0.5f, box.y + 22.0f, ALIGN_CENTER, AH_ERR, "DELETE THIS SONG?");
    char title[160];
    ui_fit_text(font, FONT_AH_ROW, e->title, (int)box.w - 40, title, sizeof title);
    font_draw(font, r, FONT_AH_ROW, SCREEN_W * 0.5f, box.y + 86.0f, ALIGN_CENTER, AH_IVORY, title);
    font_draw(font, r, FONT_CARD, SCREEN_W * 0.5f, box.y + 120.0f, ALIGN_CENTER, AH_MUTED,
              "The song and all its difficulties will be removed.");
    const float hy = box.y + box.h - 36.0f, pad = 14.0f, gap = 28.0f;
    const float dw = ui_button_hint_pop_width(font, sprites, (const Button[]){BTN_CROSS}, 1, "DELETE");
    const float cw = ui_button_hint_pop_width(font, sprites, (const Button[]){BTN_CIRCLE}, 1, "CANCEL");
    const float x = SCREEN_W * 0.5f - (dw + 2.0f * pad + gap + cw) * 0.5f;
    ui_panel(r, (SDL_FRect){x, hy - 19.0f, dw + 2.0f * pad, 38.0f}, 4.0f, ui_alpha(AH_ERR, 70), AH_ERR, 0.0f);
    ui_button_hint_pop(r, font, sprites, x + pad, hy, (const Button[]){BTN_CROSS}, 1, "DELETE");
    ui_button_hint_pop(r, font, sprites, x + dw + 2.0f * pad + gap, hy, (const Button[]){BTN_CIRCLE}, 1, "CANCEL");
}

static void ah_rect(SDL_Renderer *r, float x, float y, float w, float h, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_FRect f = { x, y, w, h };
    SDL_RenderFillRectF(r, &f);
}

/* Vignette 16:9 d'une chanson (cache des vignettes) ; gris-bleu tant qu'elle n'est pas décodée */
static void ah_thumb(const Menu *m, SDL_Renderer *r, const MenuEntry *e, SDL_FRect rc) {
    const Background *th = e->background[0] ? bgcache_peek(&m->thumbs, e->background) : NULL;
    if (th && th->tex) { SDL_SetTextureAlphaMod(th->tex, 255); SDL_RenderCopyF(r, th->tex, NULL, &rc); }
    else ah_rect(r, rc.x, rc.y, rc.w, rc.h, ui_alpha(AH_MUTED, 40));
}

/* Texte à (x, haut des majuscules), coupé avec « … » pour tenir dans max_w */
static void ah_text(const Font *font, SDL_Renderer *r, FontFace face, float x, float y, TextAlign align, SDL_Color c,
                    int max_w, const char *text) {
    char buf[200];
    ui_fit_text(font, face, text, max_w, buf, sizeof buf);
    font_draw(font, r, face, x, y, align, c, buf);
}

/* « Titre feat. X » : le titre seul dans `main`, l'invité dans `feat` (vide s'il n'y en a pas) */
static void ah_split_feat(const char *title, char *main, size_t msize, char *feat, size_t fsize) {
    const char *p = strstr(title, " feat. ");
    size_t n = p ? (size_t)(p - title) : strlen(title);
    if (n >= msize) n = msize - 1;
    memcpy(main, title, n);
    main[n] = '\0';
    snprintf(feat, fsize, "%s", p ? p + 1 : "");
}

/* Étoile des favorites, centrée en (cx, cy) */
static void ah_star(SDL_Renderer *r, float cx, float cy, float radius, SDL_Color c) {
    SDL_FPoint p[10];
    for (int i = 0; i < 10; i++) {
        const float a = (float)i * 0.62831853f - 1.57079633f, d = i % 2 ? radius * 0.45f : radius;
        p[i] = (SDL_FPoint){ cx + cosf(a) * d, cy + sinf(a) * d };
    }
    for (int i = 1; i < 10; i += 2)   /* cinq branches, puis le cœur : ui_poly ne remplit que du convexe */
        ui_poly(r, (const SDL_FPoint[]){ p[i], p[(i + 1) % 10], p[(i + 2) % 10] }, 3, c);
    ui_poly(r, (const SDL_FPoint[]){ p[1], p[3], p[5], p[7], p[9] }, 5, c);
}

static const char *const RANK_NAMES[5] = { "S", "A", "B", "C", "D" };

/* Rang de la difficulté que la sélection prendrait sur cette chanson (la difficulté du joueur, comme select_song) */
static int row_rank(const Menu *m, int idx) {
    if (idx == m->song) return m->entries[m->songs[idx].first + m->diff].rank;
    const MenuSong *sg = &m->songs[idx];
    for (int i = 0; i < sg->count; i++)
        if (SDL_strcasecmp(m->entries[sg->first + i].difficulty, m->want_diff) == 0) return m->entries[sg->first + i].rank;
    return m->entries[sg->first].rank;
}

static void ah_row(const Menu *m, SDL_Renderer *r, const Font *font, int idx, float y, bool sel) {
    const bool packs = packs_level(m);
    const MenuEntry *e = ah_row_entry(m, idx);
    char title[160], sub[200], tag[32];
    if (packs) {
        snprintf(title, sizeof title, "%s", m->packs[idx].name[0] ? pack_season(m->packs[idx].name) : "SINGLES");
        snprintf(sub, sizeof sub, m->packs[idx].song_count == 1 ? "%d song" : "%d songs", m->packs[idx].song_count);
        tag[0] = '\0';
    } else {
        char feat[96];
        ah_split_feat(e->title, title, sizeof title, feat, sizeof feat);
        snprintf(sub, sizeof sub, "%s%s%s", e->artist[0] ? e->artist : "Unknown artist", feat[0] ? "  \xC2\xB7  " : "", feat);
        snprintf(tag, sizeof tag, "%.0f BPM", e->bpm);
    }
    ui_panel(r, (SDL_FRect){AH_LIST_X, y, AH_LIST_W, AH_ROW_H - 6.0f}, 4.0f, sel ? AH_MINT : ui_alpha(AH_PANEL, 220), UI_NONE, 0.0f);
    ah_thumb(m, r, e, (SDL_FRect){AH_LIST_X + 8.0f, y + 7.0f, THUMB_W, THUMB_H});
    const float tx = AH_LIST_X + 102.0f, tw = packs ? 90.0f : 134.0f;
    const int max_w = (int)(AH_LIST_W - 102.0f - tw - 12.0f);
    ah_text(font, r, FONT_AH_ROW, tx, y + 11.0f, ALIGN_LEFT, sel ? AH_NIGHT : AH_IVORY, max_w, title);
    ah_text(font, r, FONT_CARD, tx, y + 36.0f, ALIGN_LEFT, sel ? ui_alpha(AH_NIGHT, 220) : AH_MUTED, max_w, sub);
    if (tag[0])
        font_draw(font, r, FONT_CARD_BOLD, AH_LIST_X + AH_LIST_W - 14.0f, y + (AH_ROW_H - 6.0f - font_cap_height(font, FONT_CARD_BOLD)) * 0.5f,
                  ALIGN_RIGHT, sel ? AH_NIGHT : AH_MUTED, tag);
    if (packs) return;
    const float cy = y + (AH_ROW_H - 6.0f) * 0.5f, right = AH_LIST_X + AH_LIST_W;
    const int rank = row_rank(m, idx);
    if (rank != RECORD_NO_RANK)
        font_draw(font, r, FONT_AH_ROW, right - 100.0f, cy - font_cap_height(font, FONT_AH_ROW) * 0.5f, ALIGN_CENTER,
                  sel ? AH_NIGHT : rank <= 1 ? AH_MINT : AH_LILAC, RANK_NAMES[rank]);
    if (e->favorite) ah_star(r, right - 128.0f, cy, 8.0f, sel ? AH_NIGHT : AH_LILAC);
}

/* Fiche de droite : visuel 16:9 (le fond de la chanson, au format de l'écran), titre, artiste, chiffres, difficultés */
static void ah_detail(const Menu *m, SDL_Renderer *r, const Font *font) {
    const float px = 576.0f, py = 112.0f, pw = 352.0f, ph = 364.0f, ix = px + 8.0f, iw = pw - 16.0f;
    float ih = 189.0f;
    ui_panel(r, (SDL_FRect){px, py, pw, ph}, 4.0f, ui_alpha(AH_PANEL, 224), UI_NONE, 0.0f);
    if (packs_level(m)) ih = 120.0f;   /* l'image d'un pack est plus basse (recadrée au centre) : sa liste de chansons prend la place */
    if (m->bg && m->bg->tex) {
        SDL_Rect src = { 0, 0, m->bg->tex_w, m->bg->tex_h };
        if (src.w > 0 && src.h * iw > src.w * ih) { src.h = (int)((float)src.w * ih / iw); src.y = (m->bg->tex_h - src.h) / 2; }
        SDL_SetTextureAlphaMod(m->bg->tex, 255);
        SDL_RenderCopyF(r, m->bg->tex, &src, &(SDL_FRect){ix, py + 8.0f, iw, ih});
    } else ah_rect(r, ix, py + 8.0f, iw, ih, ui_alpha(AH_MUTED, 40));
    char line[220], up[96];
    const float tx = px + 16.0f;
    if (packs_level(m)) {
        const MenuPack *pk = &m->packs[m->pack];
        ah_text(font, r, FONT_BODY_BOLD, tx, py + 140.0f, ALIGN_LEFT, AH_IVORY, 320, pk->name[0] ? pack_season(pk->name) : "SINGLES");
        int songs[THUMB_COUNT], charts = 0;
        float lo = 0.0f, hi = 0.0f;
        int nights = pack_songs(m, m->pack, songs, THUMB_COUNT, &lo, &hi, &charts);
        const char *songs_word = nights == 1 ? "song" : "songs", *diff_word = charts == 1 ? "difficulty" : "difficulties";
        if (lo == hi) snprintf(line, sizeof line, "%d %s  \xC2\xB7  %.0f BPM  \xC2\xB7  %d %s", nights, songs_word, lo, charts, diff_word);
        else          snprintf(line, sizeof line, "%d %s  \xC2\xB7  %.0f\xE2\x80\x93%.0f BPM  \xC2\xB7  %d %s", nights, songs_word, lo, hi, charts, diff_word);
        ah_text(font, r, FONT_CARD, tx, py + 176.0f, ALIGN_LEFT, AH_MUTED, 320, line);
        /* les premières chansons du pack ; la quatrième ligne devient « + N more » quand il y en a davantage */
        const int shown = nights > THUMB_COUNT ? THUMB_COUNT - 1 : nights;
        for (int k = 0; k < shown; k++) {
            const float ry = py + 210.0f + (float)k * 36.0f;
            ah_thumb(m, r, &m->entries[songs[k]], (SDL_FRect){tx, ry, 56.0f, 31.5f});
            ah_text(font, r, FONT_CARD, tx + 68.0f, ry + 7.0f, ALIGN_LEFT, AH_IVORY, 236, m->entries[songs[k]].title);
        }
        if (nights > shown) {
            snprintf(line, sizeof line, "+ %d more", nights - shown);
            ah_text(font, r, FONT_CARD_BOLD, tx + 68.0f, py + 210.0f + (float)shown * 36.0f + 7.0f, ALIGN_LEFT, AH_MUTED, 236, line);
        }
        return;
    }
    const MenuSong *sg = &m->songs[m->song];
    const MenuEntry *en = &m->entries[sg->first + m->diff];
    /* meilleur rang et médailles, sur le visuel */
    if (en->rank != RECORD_NO_RANK) {
        const char *medal = en->medals & MEDAL_ALL_PERFECT ? "ALL PERFECT" : en->medals & MEDAL_FULL_COMBO ? "FULL COMBO" : NULL;
        snprintf(line, sizeof line, "RANK %s", RANK_NAMES[en->rank]);
        float bx = ix + 8.0f;
        for (int k = 0; k < 2; k++) {
            const char *text = k == 0 ? line : medal;
            if (!text) continue;
            const float w = (float)font_width(font, FONT_CARD_BOLD, text) + 22.0f;
            ui_panel(r, (SDL_FRect){bx, py + 16.0f, w, 24.0f}, 12.0f,
                     k == 0 ? ui_alpha(AH_NIGHT, 225) : en->medals & MEDAL_ALL_PERFECT ? AH_LILAC : AH_MINT, UI_NONE, 0.0f);
            font_draw(font, r, FONT_CARD_BOLD, bx + w * 0.5f, py + 28.0f - font_cap_height(font, FONT_CARD_BOLD) * 0.5f,
                      ALIGN_CENTER, k == 0 ? AH_IVORY : AH_NIGHT, text);
            bx += w + 6.0f;
        }
    }
    char main_title[96], feat[96];
    ah_split_feat(en->title, main_title, sizeof main_title, feat, sizeof feat);
    ah_text(font, r, FONT_BODY_BOLD, tx, py + 220.0f, ALIGN_LEFT, AH_IVORY, 320, main_title);
    snprintf(line, sizeof line, "%s%s%s", en->artist[0] ? en->artist : "Unknown artist", feat[0] ? "  \xC2\xB7  " : "", feat);
    ah_text(font, r, FONT_CARD, tx, py + 254.0f, ALIGN_LEFT, AH_MUTED, 320, line);
    char best[32] = "\xE2\x80\x94";
    if (en->best_score > 0) ui_format_score(en->best_score, best, sizeof best);
    static const char *const labels[5] = { "BPM", "NOTES", "TIME", "LEVEL", "BEST" };
    static const float cols[5] = { 0.0f, 50.0f, 118.0f, 178.0f, 252.0f };
    char vals[5][32];
    snprintf(vals[0], sizeof vals[0], "%.0f", en->bpm);
    snprintf(vals[1], sizeof vals[1], "%d", en->notes);
    snprintf(vals[2], sizeof vals[2], "%d:%02d", en->length_ms / 60000, en->length_ms / 1000 % 60);
    snprintf(vals[3], sizeof vals[3], "%d", en->level);
    snprintf(vals[4], sizeof vals[4], "%s", best);
    for (int k = 0; k < 5; k++) {
        font_draw(font, r, FONT_CARD_BOLD, tx + cols[k], py + 282.0f, ALIGN_LEFT, AH_MUTED, labels[k]);
        font_draw(font, r, FONT_AH_ROW, tx + cols[k], py + 300.0f, ALIGN_LEFT, AH_IVORY, vals[k]);
    }
    /* difficultés : la sélection pleine menthe, les autres en contour. La marge des pastilles se resserre pour que les
       quatre habituelles tiennent ; au-delà, une fenêtre qui suit la sélection, avec une flèche du côté qui continue */
    const float cy = py + 340.0f, chip_h = 28.0f, room = pw - 32.0f, arrow_w = 14.0f;
    const int count = sg->count < MENU_PILLS_MAX ? sg->count : MENU_PILLS_MAX;
    float widths[MENU_PILLS_MAX], text_w = 0.0f;
    for (int i = 0; i < count; i++) {
        ui_upper(m->entries[sg->first + i].difficulty, up, sizeof up);
        widths[i] = (float)font_width(font, FONT_CARD_BOLD, up);
        text_w += widths[i];
    }
    float gap = 6.0f, pad = 26.0f;   /* pad : marges gauche et droite réunies */
    if (text_w + count * pad + (count - 1) * gap > room) {
        gap = 4.0f;
        pad = floorf((room - text_w - (count - 1) * gap) / (float)count);
        pad = pad > 26.0f ? 26.0f : pad < 14.0f ? 14.0f : pad;
    }
    float total = (count - 1) * gap;
    for (int i = 0; i < count; i++) { widths[i] += pad; total += widths[i]; }
    int first = 0, last = count - 1;
    float x = tx;
    if (total > room) {
        const float inner = room - 2.0f * arrow_w;
        const int sel = m->diff < count ? m->diff : count - 1;
        float used = widths[sel];
        first = last = sel;
        for (bool grew = true; grew; ) {   /* élargit autour de la sélection, à droite d'abord */
            grew = false;
            if (last + 1 < count && used + gap + widths[last + 1] <= inner) { used += gap + widths[++last]; grew = true; }
            if (first > 0 && used + gap + widths[first - 1] <= inner) { used += gap + widths[--first]; grew = true; }
        }
        if (first > 0)
            ui_poly(r, (const SDL_FPoint[]){{x, cy}, {x + 8.0f, cy - 7.0f}, {x + 8.0f, cy + 7.0f}}, 3, AH_MINT);
        if (last < count - 1) {
            const float ax = tx + room;
            ui_poly(r, (const SDL_FPoint[]){{ax, cy}, {ax - 8.0f, cy - 7.0f}, {ax - 8.0f, cy + 7.0f}}, 3, AH_MINT);
        }
        x += arrow_w;
    }
    for (int i = first; i <= last; i++) {
        ui_upper(m->entries[sg->first + i].difficulty, up, sizeof up);
        const bool sel = i == m->diff;
        ui_panel(r, (SDL_FRect){x, cy - chip_h * 0.5f, widths[i], chip_h}, chip_h * 0.5f, sel ? AH_MINT : UI_NONE,
                 sel ? UI_NONE : ui_alpha(AH_IVORY, 200), 0.0f);
        font_draw(font, r, FONT_CARD_BOLD, x + widths[i] * 0.5f, cy - font_cap_height(font, FONT_CARD_BOLD) * 0.5f, ALIGN_CENTER,
                  sel ? AH_NIGHT : AH_IVORY, up);
        const int medals = m->entries[sg->first + i].medals;
        if (medals) {   /* pastille médaillée : point au coin (lilas = all perfect, menthe = full combo) */
            const float dx = x + widths[i] - 12.0f, dy = cy - chip_h * 0.5f - 4.0f;
            ui_panel(r, (SDL_FRect){dx - 1.0f, dy - 1.0f, 11.0f, 11.0f}, 5.5f, AH_NIGHT, UI_NONE, 0.0f);
            ui_panel(r, (SDL_FRect){dx + 1.0f, dy + 1.0f, 7.0f, 7.0f}, 3.5f, medals & MEDAL_ALL_PERFECT ? AH_LILAC : AH_MINT,
                     UI_NONE, 0.0f);
        }
        x += widths[i] + gap;
    }
}

static void draw_ah(const Menu *m, SDL_Renderer *r, const Font *font) {
    const int count = list_count(m), sel = list_sel(m);
    char buf[64], up[64];
    /* titre, onglets et compteur */
    font_draw(font, r, FONT_AH_TITLE, 32.0f, 20.0f, ALIGN_LEFT, AH_IVORY, packs_level(m) ? "PACKS" : "SONGS");
    float x = 34.0f;
    static const char *LABELS[MENU_TAB_COUNT] = { "ALL SONGS", "PACKS", "FAVORITES" };
    for (int i = 0; i < MENU_TAB_COUNT; i++) {
        if (!tab_available(m, (MenuTab)i)) continue;
        const bool on = (int)m->tab == i;
        font_draw(font, r, FONT_CARD_BOLD, x, 78.0f, ALIGN_LEFT, on ? AH_IVORY : ui_alpha(AH_MUTED, 150), LABELS[i]);
        x += (float)font_width(font, FONT_CARD_BOLD, LABELS[i]) + 22.0f;
    }
    if (m->in_pack) {
        ui_upper(m->packs[m->pack].name[0] ? m->packs[m->pack].name : "SINGLES", up, sizeof up);
        font_draw(font, r, FONT_CARD_BOLD, x, 78.0f, ALIGN_LEFT, AH_MINT, up);
    }
    if (!packs_level(m)) {
        static const char *SORTS[MENU_SORT_COUNT] = { "TITLE", "ARTIST", "ADDED", "PLAYED" };
        snprintf(buf, sizeof buf, "SORT: %s", SORTS[m->sort]);
        font_draw(font, r, FONT_CARD, AH_LIST_X + AH_LIST_W - 90.0f, 78.0f, ALIGN_RIGHT, AH_MUTED, buf);
    }
    snprintf(buf, sizeof buf, "%d / %d", sel + 1, count);
    font_draw(font, r, FONT_CARD, AH_LIST_X + AH_LIST_W, 78.0f, ALIGN_RIGHT, AH_MUTED, buf);
    ah_rect(r, 32.0f, 100.0f, 896.0f, 1.0f, ui_alpha(AH_IVORY, 46));

    /* liste défilante, rognée : AH_VIS lignes pleines + le haut de la suivante */
    const SDL_Rect clip = { (int)AH_LIST_X, (int)AH_LIST_Y, (int)AH_LIST_W, (int)(AH_VIS * AH_ROW_H + 18.0f) };
    SDL_RenderSetClipRect(r, &clip);
    const int base = ah_first_row(m), slots = ah_slots(m);
    const float scroll = ah_scroll(m);
    for (int k = 0; k < slots; k++) {
        const int idx = base + k;
        ah_row(m, r, font, idx, AH_LIST_Y + ((float)idx - scroll) * AH_ROW_H, idx == sel);
    }
    SDL_RenderSetClipRect(r, NULL);
    ui_fade_down(r, (SDL_FRect){AH_LIST_X, AH_LIST_Y + AH_VIS * AH_ROW_H - 24.0f, AH_LIST_W, 42.0f}, ui_alpha(AH_NIGHT, 225));

    /* ascenseur */
    const float th_h = AH_VIS * AH_ROW_H;
    ah_rect(r, AH_LIST_X + AH_LIST_W + 12.0f, AH_LIST_Y, 4.0f, th_h, ui_alpha(AH_IVORY, 38));
    if (count > 0) {
        float len = th_h * (float)AH_VIS / (float)count;
        len = len < 28.0f ? 28.0f : len > th_h ? th_h : len;
        const float t = count > 1 ? (float)sel / (float)(count - 1) : 0.0f;
        ah_rect(r, AH_LIST_X + AH_LIST_W + 12.0f, AH_LIST_Y + (th_h - len) * t, 4.0f, len, AH_MINT);
    }
    ah_detail(m, r, font);
    ah_rect(r, 32.0f, 488.0f, 896.0f, 1.0f, ui_alpha(AH_IVORY, 46));
}

/* Vue que Carré ouvre ensuite */
static const char *next_tab_label(const Menu *m) {
    static const char *const SHORT[MENU_TAB_COUNT] = { "ALL", "PACKS", "FAVS" };
    int t = (int)m->tab;
    do t = (t + 1) % MENU_TAB_COUNT; while (!tab_available(m, (MenuTab)t));
    return SHORT[t];
}

void menu_draw(const Menu *m, SDL_Renderer *r, const Font *font, const Sprites *sprites) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, AH_NIGHT.r, AH_NIGHT.g, AH_NIGHT.b, 255);
    SDL_RenderClear(r);
    if (m->bg) background_draw(m->bg, r);   /* image du morceau en couleurs d'origine, sous un voile de nuit */
    ah_rect(r, 0.0f, 0.0f, SCREEN_W, SCREEN_H, ui_alpha(AH_NIGHT, 196));
    ah_rect(r, 0.0f, 0.0f, 560.0f, SCREEN_H, ui_alpha(AH_NIGHT, 100));

    if (m->entry_count == 0) {   /* aucune chanson : dire comment en obtenir */
        font_draw(font, r, FONT_AH_TITLE, 32.0f, 20.0f, ALIGN_LEFT, AH_IVORY, "SONGS");
        font_draw(font, r, FONT_AH_TITLE, SCREEN_W * 0.5f, 190.0f, ALIGN_CENTER, AH_IVORY, "NO SONGS YET");
        font_draw(font, r, FONT_AH_ROW, SCREEN_W * 0.5f, 262.0f, ALIGN_CENTER, AH_MUTED,
                  "Get songs from LIBRARY in the main menu,");
        font_draw(font, r, FONT_AH_ROW, SCREEN_W * 0.5f, 292.0f, ALIGN_CENTER, AH_MUTED,
                  "or copy a song zip into the import folder and restart.");
        ui_button_hint_pop(r, font, sprites, 34.0f, SCREEN_H - 26.0f, (const Button[]){BTN_CIRCLE}, 1, "BACK");
        return;
    }
    draw_ah(m, r, font);

    const float hy = SCREEN_H - 26.0f, gap = 8.0f;
    float x = 34.0f;
    /* l'essentiel (choisir, lancer, revenir) en clair, le reste en retrait ; la suppression en couleur d'erreur */
    if (packs_level(m)) {
        x = ui_button_hint_pop(r, font, sprites, x, hy, (const Button[]){BTN_CROSS}, 1, "OPEN") + gap;
        x = ui_button_hint_pop(r, font, sprites, x, hy, (const Button[]){BTN_CIRCLE}, 1, "BACK") + gap;
        x = ui_button_hint_pop_c(r, font, sprites, x, hy, (const Button[]){BTN_L, BTN_R}, 2, "PAGE", AH_MUTED) + gap;
        ui_button_hint_pop_c(r, font, sprites, x, hy, (const Button[]){BTN_SQUARE}, 1, next_tab_label(m), AH_MUTED);
    } else {
        x = ui_button_hint_pop(r, font, sprites, x, hy, (const Button[]){BTN_LEFT, BTN_RIGHT}, 2, "DIFFICULTY") + gap;
        x = ui_button_hint_pop(r, font, sprites, x, hy, (const Button[]){BTN_CROSS}, 1, "PLAY") + gap;
        x = ui_button_hint_pop(r, font, sprites, x, hy, (const Button[]){BTN_CIRCLE}, 1, "BACK") + gap;
        x = ui_button_hint_pop_c(r, font, sprites, x, hy, (const Button[]){BTN_L, BTN_R}, 2, letter_jumps(m) ? "LETTER" : "PAGE", AH_MUTED) + gap;
        x = ui_button_hint_pop_c(r, font, sprites, x, hy, (const Button[]){BTN_TRIANGLE}, 1, "SORT", AH_MUTED) + gap;
        if (tabs_shown(m))
            x = ui_button_hint_pop_c(r, font, sprites, x, hy, (const Button[]){BTN_SQUARE}, 1, next_tab_label(m), AH_MUTED) + gap;
        x = ui_button_hint_pop_c(r, font, sprites, x, hy, (const Button[]){BTN_START}, 1, "FAV", AH_MUTED) + gap;
        if (m->song_count && m->entries[m->songs[m->song].first].imported)
            ui_button_hint_pop_c(r, font, sprites, x, hy, (const Button[]){BTN_SELECT}, 1, "DELETE", AH_ERR);
    }
    if (m->letter_t > 0.0f) {   /* la lettre atteinte, en grand au milieu de la liste */
        const char text[2] = { m->letter, '\0' };
        const SDL_FRect box = { 232.0f, 214.0f, 116.0f, 116.0f };
        ui_panel(r, box, 14.0f, ui_alpha(AH_NIGHT, 235), AH_MINT, 0.0f);
        font_draw_centered(font, r, FONT_AH_TITLE, box.x + box.w * 0.5f, box.y + box.h * 0.5f, 1.8f, AH_IVORY, text);
    }
    if (m->confirm_delete) draw_delete_confirm(m, r, font, sprites);
}
