#include "server/document.h"
#include "server/dserver.h"      // extern next_document_id & evictLRU
#include <stdlib.h>
#include <string.h>
#include <glib.h>
#include <stdio.h>

extern int next_document_id;       // defined in dserver.c
extern int MAX_DOCS_IN_CACHE;
extern void evictLRU(void);

struct document {
    int   id;
    char  title[200];
    char  authors[200];
    int   year;
    char  path[256];
};

struct document *createDocument(const char *t, const char *a, int y, const char *p) {
    struct document *d = malloc(sizeof(*d));
    if (!d) { perror("malloc document"); exit(EXIT_FAILURE); }
    d->id = next_document_id++;
    strncpy(d->title,   t, sizeof(d->title)-1);
    d->title[sizeof(d->title)-1] = '\0';
    strncpy(d->authors, a, sizeof(d->authors)-1);
    d->authors[sizeof(d->authors)-1] = '\0';
    d->year = y;
    strncpy(d->path,    p, sizeof(d->path)-1);
    d->path[sizeof(d->path)-1] = '\0';
    return d;
}

void destroyDocument(struct document *d) {
    free(d);
}

int getDocumentId(const struct document *d)       { return d->id; }
const char *getDocumentTitle(const struct document *d)  { return d->title; }
const char *getDocumentAuthors(const struct document *d){ return d->authors; }
int getDocumentYear(const struct document *d)     { return d->year; }
const char *getDocumentPath(const struct document *d)   { return d->path; }
void setDocumentId(struct document *d, int id)    { d->id = id; }

void indexDocument(const char *t, const char *a, int y, const char *p) {
    extern GHashTable *document_table;
    extern GQueue     *lru_queue;

    if (g_hash_table_size(document_table) >= MAX_DOCS_IN_CACHE) {
        printf("Cache full → evicting one document\n");
        evictLRU();
    }
    struct document *d = createDocument(t, a, y, p);
    int *key = malloc(sizeof(int));
    *key = d->id;
    g_hash_table_insert(document_table, key, d);
    g_queue_push_tail(lru_queue, GINT_TO_POINTER(d->id));
    printf("Indexed document ID=%d\n", d->id);
}

int removeDocument(int id) {
    extern GHashTable *document_table;
    struct document *d = g_hash_table_lookup(document_table, &id);
    if (!d) {
        printf("No doc %d to remove\n", id);
        return -1;
    }

    // Remove the document's metadata from the metadata file
    FILE *f = fopen("data/metadata.txt", "r");
    if (!f) {
        perror("open metadata.txt for read");
        return -1;
    }

    FILE *temp = fopen("data/metadata.tmp", "w");
    if (!temp) {
        perror("open metadata.tmp for write");
        fclose(f);
        return -1;
    }

    char *line = NULL;
    size_t len = 0;
    while (getline(&line, &len, f) != -1) {
        int mid;
        sscanf(line, "%d", &mid);
        if (mid != id) {
            fputs(line, temp); // Copy lines that don't match the ID
        }
    }
    free(line);
    fclose(f);
    fclose(temp);

    // Replace the original metadata file with the updated one
    if (rename("data/metadata.tmp", "data/metadata.txt") != 0) {
        perror("rename metadata.tmp to metadata.txt");
        return -1;
    }

    // Remove the document from the cache
    g_hash_table_remove(document_table, &id);
    printf("Removed document %d\n", id);

    return 0;
}