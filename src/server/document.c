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
    int fd = open("data/metadata.txt", O_WRONLY|O_CREAT|O_APPEND, 0644);
    if (fd != -1) {
        char buf[512];
        int len = snprintf(buf, sizeof(buf),
            "%d\t%s\t%s\t%d\t%s\n",
            d->id,
            d->title,
            d->authors,
            d->year,
            g_path_get_basename(d->path)
        );
        write(fd, buf, len);
        close(fd);
    }
    g_hash_table_remove(document_table, &id);
    printf("Removed document %d\n", id);
    return 0;
}