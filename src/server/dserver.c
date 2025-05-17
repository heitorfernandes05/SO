#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <glib.h>
#include <errno.h>
#include <sys/stat.h>
#include "server/server_handlers.h"
#include "server/document.h"
#include "server/metadata.h"
#include "common/utils.h"
#include "config.h"

#define SERVER "fifo_server"

GQueue *lru_queue;
GHashTable *document_table;
int next_document_id    = 1;
int MAX_DOCS_IN_CACHE   = 100;    // default, overridden by CLI
char *DOCUMENT_FOLDER   = NULL;   // base folder for documents

void updateLRU(int id) {
    gpointer ip = GINT_TO_POINTER(id);
    g_queue_remove(lru_queue, ip);
    g_queue_push_tail(lru_queue, ip);
}

void evictLRU(void) {
    if (g_queue_is_empty(lru_queue)) return;

    int id = GPOINTER_TO_INT(g_queue_pop_head(lru_queue));
    struct document *doc = g_hash_table_lookup(document_table, &id);
    if (!doc) return;

    // Check if already saved in metadata
    FILE *meta_check = fopen("data/metadata.txt", "r");
    int already_present = 0;
    if (meta_check) {
        char *line = NULL;
        size_t len = 0;
        while (getline(&line, &len, meta_check) != -1) {
            int mid;
            if (sscanf(line, "%d", &mid) == 1 && mid == id) {
                already_present = 1;
                break;
            }
        }
        free(line);
        fclose(meta_check);
    }

    // Append metadata only if not already present
    if (!already_present) {
        FILE *fa = fopen("data/metadata.txt", "a");
        if (fa) {
            const char *path = getDocumentPath(doc);
            const char *fname = strrchr(path, '/');
            fname = fname ? fname + 1 : path;
            fprintf(fa, "%d\t%s\t%s\t%d\t%s\n",
                    getDocumentId(doc),
                    getDocumentTitle(doc),
                    getDocumentAuthors(doc),
                    getDocumentYear(doc),
                    fname);
            fclose(fa);
        }
    }

    g_hash_table_remove(document_table, &id);
    printf("Evicted and %s metadata for doc %d\n",
        already_present ? "did not save" : "saved", id);
}


void processClientRequest() {
    char raw[1048576], response[1048576];
    int fd = open(SERVER, O_RDONLY);
    if (fd == -1) { perror("open server FIFO"); exit(EXIT_FAILURE); }

    while (1) {
        ssize_t n = read(fd, raw, sizeof(raw)-1);
        if (n <= 0) continue;
        raw[n] = '\0';

        // split "<client_fifo>|<cmd>"
        char *sep = strchr(raw, '|');
        if (!sep) continue;
        *sep = '\0';
        char *client_fifo = raw;
        char *cmd         = sep+1;

        printf("→ %s  %s\n", client_fifo, cmd);
        handleRequest(cmd, response);

        int w = open(client_fifo, O_WRONLY);
        if (w != -1) {
            write(w, response, strlen(response)+1);
            close(w);
        }

        if (strncmp(cmd, "STOP", 4)==0) {
            saveMetadataToDisk();
            break;
        }
    }
    close(fd);
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <document_folder> <cache_size>\n", argv[0]);
        return 1;
    }
    DOCUMENT_FOLDER   = strdup(argv[1]);
    MAX_DOCS_IN_CACHE = atoi(argv[2]);
    if (MAX_DOCS_IN_CACHE <= 0) {
        fprintf(stderr, "Invalid cache size '%s'\n", argv[2]);
        return 1;
    }
    printf("Base folder: '%s', cache_size=%d\n", DOCUMENT_FOLDER, MAX_DOCS_IN_CACHE);

    document_table = g_hash_table_new_full(g_int_hash, g_int_equal, free, (GDestroyNotify)destroyDocument);
    lru_queue      = g_queue_new();

    loadMetadataFromDisk();  // honors MAX_DOCS_IN_CACHE & DOCUMENT_FOLDER

    if (mkfifo(SERVER, 0666)==-1 && errno!=EEXIST) {
        perror("mkfifo server"); return 1;
    }
    printf("Server listening on '%s'...\n", SERVER);
    processClientRequest();

    unlink(SERVER);
    g_queue_free(lru_queue);
    g_hash_table_destroy(document_table);
    free(DOCUMENT_FOLDER);
    return 0;
}
