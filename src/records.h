#ifndef RECORDS_H
#define RECORDS_H
#include <stdbool.h>

/* Ce que le joueur a accompli ou marqué, hors score (le score reste dans scores_v2.txt) : SAVE_DIR "records.txt",
   une ligne « clé rang médailles favori joué ». Deux sortes de clés : une difficulté (la clé de son record : rang et
   médailles) et une chanson (« @<ID> » : favori et ordre de la dernière partie). Les lignes des chansons non
   installées sont gardées. */

#define RECORD_NO_RANK    -1
#define MEDAL_FULL_COMBO   1
#define MEDAL_ALL_PERFECT  2

typedef struct {
    char key[96];
    int  rank;      /* meilleur rang : 0 = S ... 4 = D, RECORD_NO_RANK */
    int  medals;    /* MEDAL_* obtenues au moins une fois */
    int  favorite;
    int  played;    /* numéro d'ordre de la dernière partie (plus grand = plus récent), 0 = jamais */
} Record;

typedef struct {
    Record *items;
    int     count, capacity;
} Records;

void records_load(Records *rs);
void records_save(const Records *rs);
void records_free(Records *rs);
/* Ligne de la clé `key`, NULL si absente */
const Record *records_find(const Records *rs, const char *key);
/* Ligne de la clé `key`, créée au besoin ; NULL si la mémoire manque */
Record *records_get(Records *rs, const char *key);
/* Prochain numéro d'ordre pour `played` (indépendant de l'horloge de la console) */
int records_next_played(const Records *rs);

#endif
