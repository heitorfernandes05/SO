#include "server/metadata.h"
#include "server/document.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <glib.h>
#include <limits.h>

extern int   MAX_DOCS_IN_CACHE;
extern char *DOCUMENT_FOLDER;
extern GHashTable *document_table;
extern GQueue     *lru_queue;

void saveMetadataToDisk() {
    int fd = open("data/metadata.txt", O_WRONLY|O_CREAT|O_TRUNC, 0644);
    if (fd == -1) { perror("open metadata.txt"); return; }

    GHashTableIter iter;
    gpointer key, val;
    g_hash_table_iter_init(&iter, document_table);
    char buf[512];

    while (g_hash_table_iter_next(&iter, &key, &val)) {
        struct document *d = val;
        // strip to basename
        char *tmp = strdup(getDocumentPath(d));
        const char *fname = g_path_get_basename(tmp);
        int len = snprintf(buf, sizeof(buf),
            "%d\t%s\t%s\t%d\t%s\n",
            getDocumentId(d),
            getDocumentTitle(d),
            getDocumentAuthors(d),
            getDocumentYear(d),
            fname
        );
        free(tmp);
        write(fd, buf, len);
    }
    close(fd);
}

void loadMetadataFromDisk() {
    FILE *f = fopen("data/metadata.txt", "r");
    if (!f) {
        perror("open metadata.txt for read");
        return;
    }

    GPtrArray *lines = g_ptr_array_new_with_free_func(g_free);
    char *line = NULL;
    size_t len = 0;

    // Read all lines from the metadata file
    while (getline(&line, &len, f) != -1) {
        size_t l = strlen(line);
        if (l > 0 && line[l - 1] == '\n') line[l - 1] = '\0';
        g_ptr_array_add(lines, g_strdup(line));
    }
    free(line);
    fclose(f);

    int total = lines->len;
    int start = total > MAX_DOCS_IN_CACHE ? total - MAX_DOCS_IN_CACHE : 0;
    int loaded_count = 0;

    for (int i = start; i < total; i++) {
        char *entry = lines->pdata[i];
        char *token;
        int id, year;
        char title[200] = {0}, authors[200] = {0}, rel[256] = {0};

        // Use strsep to tokenize the metadata line
        char *saveptr = entry;

        token = strsep(&saveptr, "\t");
        if (!token || sscanf(token, "%d", &id) != 1) {
            fprintf(stderr, "Warning: Failed to parse ID in metadata line: %s\n", entry);
            continue;
        }

        token = strsep(&saveptr, "\t");
        if (!token || strlen(token) >= sizeof(title)) {
            fprintf(stderr, "Warning: Failed to parse title in metadata line: %s\n", entry);
            continue;
        }
        strncpy(title, token, sizeof(title) - 1);

        token = strsep(&saveptr, "\t");
        if (!token || strlen(token) >= sizeof(authors)) {
            fprintf(stderr, "Warning: Failed to parse authors in metadata line: %s\n", entry);
            continue;
        }
        strncpy(authors, token, sizeof(authors) - 1);

        token = strsep(&saveptr, "\t");
        if (!token || sscanf(token, "%d", &year) != 1) {
            fprintf(stderr, "Warning: Failed to parse year in metadata line: %s\n", entry);
            continue;
        }

        token = strsep(&saveptr, "\t");
        if (!token || strlen(token) >= sizeof(rel)) {
            fprintf(stderr, "Warning: Failed to parse file path in metadata line: %s\n", entry);
            continue;
        }
        strncpy(rel, token, sizeof(rel) - 1);

        // Build the full file path
        char full[PATH_MAX];
        if (DOCUMENT_FOLDER) {
            snprintf(full, sizeof(full), "%s/%s", DOCUMENT_FOLDER, rel);
        } else {
            strncpy(full, rel, sizeof(full) - 1);
            full[sizeof(full) - 1] = '\0';
        }

        // Check if the file exists
        if (access(full, F_OK) != 0) {
            fprintf(stderr, "Warning: File does not exist: %s\n", full);
            continue;
        }

        // Create and insert the document into the cache
        struct document *d = createDocument(title, authors, year, full);
        setDocumentId(d, id);
        int *key = malloc(sizeof(int));
        if (!key) {
            perror("malloc");
            break;
        }
        *key = id;
        g_hash_table_insert(document_table, key, d);
        g_queue_push_tail(lru_queue, GINT_TO_POINTER(id));
        loaded_count++;
    }

    g_ptr_array_free(lines, TRUE);

    printf("Loaded %d entries from disk\n", loaded_count);
}

int loadDocumentFromMetadata(int id) {
    const char *meta_file = "data/metadata.txt";
    FILE *f = fopen(meta_file, "r");
    if (!f) return -1;

    char *line = NULL;
    size_t len = 0;
    int loaded = 0;

    while (getline(&line, &len, f) != -1) {
        int mid, year;
        char title[200], authors[200], filename[256];
        if (sscanf(line, "%d\t%199[^\t]\t%199[^\t]\t%d\t%255s", &mid, title, authors, &year, filename) != 5) {
            continue;
        }

        if (mid == id) {
            char fullpath[PATH_MAX];
            snprintf(fullpath, sizeof(fullpath), "%s/%s", DOCUMENT_FOLDER, filename);

            if (access(fullpath, F_OK) != 0) break;

            if (g_hash_table_size(document_table) >= MAX_DOCS_IN_CACHE) {
                evictLRU();
            }

            struct document *d = createDocument(title, authors, year, fullpath);
            setDocumentId(d, id);
            if (next_document_id <= id) next_document_id = id + 1;

            int *key = malloc(sizeof(int));
            *key = id;
            g_hash_table_insert(document_table, key, d);
            g_queue_push_tail(lru_queue, GINT_TO_POINTER(id));
            loaded = 1;
            break;
        }
    }

    free(line);
    fclose(f);
    return loaded ? 0 : -1;
}
