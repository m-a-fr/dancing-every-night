#include "records.h"
#include "config.h"
#include "files.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RECORDS_FILE SAVE_DIR "records.txt"

const Record *records_find(const Records *rs, const char *key) {
    for (int i = 0; i < rs->count; i++)
        if (strcmp(rs->items[i].key, key) == 0) return &rs->items[i];
    return NULL;
}

Record *records_get(Records *rs, const char *key) {
    for (int i = 0; i < rs->count; i++)
        if (strcmp(rs->items[i].key, key) == 0) return &rs->items[i];
    if (rs->count == rs->capacity) {
        const int cap = rs->capacity ? rs->capacity * 2 : 64;
        Record *grown = realloc(rs->items, sizeof *grown * (size_t)cap);
        if (!grown) return NULL;
        rs->items = grown;
        rs->capacity = cap;
    }
    Record *rec = &rs->items[rs->count++];
    *rec = (Record){ .rank = RECORD_NO_RANK };
    snprintf(rec->key, sizeof rec->key, "%s", key);
    return rec;
}

int records_next_played(const Records *rs) {
    int last = 0;
    for (int i = 0; i < rs->count; i++)
        if (rs->items[i].played > last) last = rs->items[i].played;
    return last + 1;
}

void records_load(Records *rs) {
    *rs = (Records){0};
    FILE *f = fopen(RECORDS_FILE, "r");
    if (!f) return;
    char key[96];
    int rank, medals, favorite, played;
    while (fscanf(f, "%95s %d %d %d %d", key, &rank, &medals, &favorite, &played) == 5) {
        Record *rec = records_get(rs, key);
        if (!rec) break;
        rec->rank = rank < 0 || rank > 4 ? RECORD_NO_RANK : rank;
        rec->medals = medals & (MEDAL_FULL_COMBO | MEDAL_ALL_PERFECT);
        rec->favorite = favorite != 0;
        rec->played = played > 0 ? played : 0;
    }
    fclose(f);
}

void records_save(const Records *rs) {
    files_mkdir(SAVE_DIR);
    FILE *f = fopen(RECORDS_FILE, "w");
    if (!f) { fprintf(stderr, "records: impossible d'écrire %s\n", RECORDS_FILE); return; }
    for (int i = 0; i < rs->count; i++) {
        const Record *r = &rs->items[i];
        if (r->rank == RECORD_NO_RANK && !r->medals && !r->favorite && !r->played) continue;
        fprintf(f, "%s %d %d %d %d\n", r->key, r->rank, r->medals, r->favorite, r->played);
    }
    fclose(f);
}

void records_free(Records *rs) {
    free(rs->items);
    *rs = (Records){0};
}
