#include "server/metadata.h"
#include "server/document.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <glib.h>

extern int MAX_DOCS_IN_CACHE;
extern char *DOCUMENT_FOLDER;
extern GHashTable *document_table;
extern GQueue *lru_queue;
extern GHashTable *persisted_ids;
extern int next_document_id;

void appendMetadata(const struct document *d) {
    int fd = open("data/metadata.txt", O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) {
        perror("open metadata.txt for append");
        return;
    }
    const char *full = getDocumentPath(d);
    const char *rel = full;
    if (DOCUMENT_FOLDER &&
        strncmp(full, DOCUMENT_FOLDER, strlen(DOCUMENT_FOLDER)) == 0 &&
        full[strlen(DOCUMENT_FOLDER)] == '/') {
        rel = full + strlen(DOCUMENT_FOLDER) + 1;
    }
    char buf[512];
    int len = snprintf(buf, sizeof(buf), "%d;%s;%s;%d;%s\n",
                       getDocumentId(d),
                       getDocumentTitle(d),
                       getDocumentAuthors(d),
                       getDocumentYear(d),
                       rel);
    if (len > 0) write(fd, buf, len);
    close(fd);
}

typedef struct { int id; char *line; } Entry;
static gint entry_compare(gconstpointer a, gconstpointer b) {
    const Entry *ea = a;
    const Entry *eb = b;
    return (ea->id > eb->id) - (ea->id < eb->id);
}

void reorderMetadataFile() {
    struct stat st;
    if (stat("data/metadata.txt", &st) < 0) return;
    char *all = malloc(st.st_size + 1);
    if (!all) return;
    int fd = open("data/metadata.txt", O_RDONLY);
    ssize_t n = read(fd, all, st.st_size);
    all[n] = '\0';
    close(fd);
    GPtrArray *arr = g_ptr_array_new_with_free_func(free);
    char *saveptr;
    for (char *ln = strtok_r(all, "\n", &saveptr); ln; ln = strtok_r(NULL, "\n", &saveptr)) {
        Entry *e = malloc(sizeof *e);
        e->line = strdup(ln);
        sscanf(ln, "%d", &e->id);
        g_ptr_array_add(arr, e);
    }
    free(all);
    g_ptr_array_sort(arr, entry_compare);
    fd = open("data/metadata.txt", O_WRONLY | O_TRUNC | O_CREAT, 0644);
    for (guint i = 0; i < arr->len; i++) {
        Entry *e = g_ptr_array_index(arr, i);
        write(fd, e->line, strlen(e->line));
        write(fd, "\n", 1);
    }
    close(fd);
    g_ptr_array_free(arr, TRUE);
}

void saveMetadataToDisk() {
    GHashTableIter it;
    gpointer key, val;
    g_hash_table_iter_init(&it, document_table);
    while (g_hash_table_iter_next(&it, &key, &val)) {
        struct document *d = val;
        int id = getDocumentId(d);
        if (!g_hash_table_contains(persisted_ids, &id)) {
            appendMetadata(d);
            int *k = malloc(sizeof(int));
            *k = id;
            g_hash_table_insert(persisted_ids, k, NULL);
        }
    }
    reorderMetadataFile();
}

void loadMetadataFromDisk() {
    struct stat st;
    if (stat("data/metadata.txt", &st) < 0 || st.st_size == 0) {
        printf("Loaded 0 entries from disk\n");
        return;
    }
    char *all = malloc(st.st_size + 1);
    if (!all) {
        perror("malloc");
        return;
    }
    int fd = open("data/metadata.txt", O_RDONLY);
    ssize_t n = read(fd, all, st.st_size);
    all[n] = '\0';
    close(fd);
    GPtrArray *lines = g_ptr_array_new_with_free_func(free);
    char *saveptr;
    for (char *ln = strtok_r(all, "\n", &saveptr); ln; ln = strtok_r(NULL, "\n", &saveptr)) {
        g_ptr_array_add(lines, strdup(ln));
    }
    free(all);
    guint total = lines->len;
    if (total == 0) {
        printf("Loaded 0 entries from disk\n");
        g_ptr_array_free(lines, TRUE);
        return;
    }
    guint start = (total > (guint)MAX_DOCS_IN_CACHE) ? total - MAX_DOCS_IN_CACHE : 0;
    int firstID = -1, lastID = -1, count = 0;
    for (guint i = start; i < total; i++) {
        char *e = g_ptr_array_index(lines, i);
        int id, year;
        char title[200], authors[200], rel[64], full[256];
        sscanf(e, "%d;%199[^;];%199[^;];%d;%63[^\n]", &id, title, authors, &year, rel);
        snprintf(full, sizeof(full), "%s/%s", DOCUMENT_FOLDER, rel);
        struct document *d = createDocument(title, authors, year, full);
        setDocumentId(d, id);
        int *k = malloc(sizeof(int));
        *k = getDocumentId(d);
        g_hash_table_insert(document_table, k, d);
        updateLRU(id);
        int *pk = malloc(sizeof(int));
        *pk = id;
        g_hash_table_insert(persisted_ids, pk, NULL);
        if (count == 0) firstID = id;
        lastID = id;
        count++;
    }
    g_ptr_array_free(lines, TRUE);
    printf("Loaded %d entries from disk (IDs %d–%d)\n", count, firstID, lastID);
    if (count > 0) {
        next_document_id = lastID + 1;
    } else {
        next_document_id = 1;
    }
}

int removeMetadataEntry(int remove_id) {
    struct stat st;
    if (stat("data/metadata.txt", &st) < 0) {
        return 0;
    }
    char *all = malloc(st.st_size + 1);
    if (!all) {
        perror("malloc");
        return 0;
    }
    int fd = open("data/metadata.txt", O_RDONLY);
    ssize_t n = read(fd, all, st.st_size);
    all[n] = '\0';
    close(fd);
    GPtrArray *arr = g_ptr_array_new();
    char *saveptr;
    for (char *ln = strtok_r(all, "\n", &saveptr); ln; ln = strtok_r(NULL, "\n", &saveptr)) {
        Entry *e = malloc(sizeof(Entry));
        e->line = strdup(ln);
        sscanf(ln, "%d", &e->id);
        g_ptr_array_add(arr, e);
    }
    free(all);
    fd = open("data/metadata.txt", O_WRONLY | O_TRUNC | O_CREAT, 0644);
    if (fd < 0) {
        perror("open metadata.txt for write");
        for (guint j = 0; j < arr->len; j++) {
            Entry *e = g_ptr_array_index(arr, j);
            free(e->line);
            free(e);
        }
        g_ptr_array_free(arr, FALSE);
        return 0;
    }
    int new_count = 0;
    for (guint i = 0; i < arr->len; i++) {
        Entry *e = g_ptr_array_index(arr, i);
        if (e->id == remove_id) {
            free(e->line);
            free(e);
            continue;
        }
        int current_id = e->id;
        if (e->id > remove_id) {
            current_id = e->id - 1;
        }
        char *rest = strchr(e->line, ';');
        if (rest) {
            char out_line[512];
            int len = snprintf(out_line, sizeof(out_line), "%d%s\n", current_id, rest);
            if (len > 0) {
                write(fd, out_line, len);
            }
        } else {
            char idbuf[32];
            int len = snprintf(idbuf, sizeof(idbuf), "%d\n", current_id);
            if (len > 0) {
                write(fd, idbuf, len);
            }
        }
        new_count++;
        free(e->line);
        free(e);
    }
    close(fd);
    g_ptr_array_free(arr, FALSE);
    return new_count;
}
