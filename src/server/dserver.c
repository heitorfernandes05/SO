#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <glib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>
#include "server/dserver.h"
#include "server/document.h"
#include "server/metadata.h"
#include "server/server_handlers.h"

#define SERVER_FIFO "fifo_server"

int MAX_DOCS_IN_CACHE;
char *DOCUMENT_FOLDER = NULL;
int next_document_id = 1;
GHashTable *document_table;
GQueue *lru_queue;
GHashTable *persisted_ids;

void updateLRU(int id) {
    gpointer id_ptr = GINT_TO_POINTER(id);
    g_queue_remove(lru_queue, id_ptr);
    g_queue_push_tail(lru_queue, id_ptr);
}

void evictLRU(void) {
    if (g_queue_is_empty(lru_queue)) {
        printf("LRU queue is empty. Nothing to evict.\n");
        return;
    }
    int id = GPOINTER_TO_INT(g_queue_pop_head(lru_queue));
    struct document *doc = g_hash_table_lookup(document_table, &id);
    if (!doc) {
        printf("Error: Document with ID=%d not found in cache.\n", id);
        return;
    }
    appendMetadata(doc);
    int *persist_key = malloc(sizeof(int));
    *persist_key = id;
    g_hash_table_insert(persisted_ids, persist_key, NULL);
    // Keep metadata sorted by ID after eviction
    reorderMetadataFile();
    g_hash_table_remove(document_table, &id);
    printf("Evicted document ID=%d\n", id);
}

void processClientRequests(void) {
    char buffer[512], response[1024];
    int fd = open(SERVER_FIFO, O_RDONLY);
    if (fd == -1) {
        perror("Failed to open server FIFO");
        exit(EXIT_FAILURE);
    }
    while (1) {
        ssize_t bytes = read(fd, buffer, sizeof(buffer) - 1);
        if (bytes <= 0) continue;
        buffer[bytes] = '\0';
        char *sep = strchr(buffer, '|');
        if (!sep) {
            fprintf(stderr, "Malformed request (no pipe): %s\n", buffer);
            continue;
        }
        *sep = '\0';
        char *client_fifo = buffer;
        char *request = sep + 1;
        printf("→ %s  %s\n", client_fifo, request);
        handleRequest(request, response);
        int resp_fd = open(client_fifo, O_WRONLY);
        if (resp_fd != -1) {
            write(resp_fd, response, strlen(response) + 1);
            close(resp_fd);
        }
        if (strncmp(request, "STOP", 4) == 0) {
            printf("Stopping server...\n");
            saveMetadataToDisk();
            break;
        }
    }
    close(fd);
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <document_folder> <cache_size>\n", argv[0]);
        return EXIT_FAILURE;
    }
    DOCUMENT_FOLDER = realpath(argv[1], NULL);
    if (!DOCUMENT_FOLDER) {
        perror("Invalid folder path");
        return EXIT_FAILURE;
    }
    MAX_DOCS_IN_CACHE = atoi(argv[2]);
    if (MAX_DOCS_IN_CACHE <= 0) {
        fprintf(stderr, "Invalid cache size.\n");
        return EXIT_FAILURE;
    }
    document_table = g_hash_table_new_full(g_int_hash, g_int_equal, free, (GDestroyNotify)destroyDocument);
    lru_queue = g_queue_new();
    persisted_ids = g_hash_table_new_full(g_int_hash, g_int_equal, free, NULL);
    printf("Base folder: '%s', cache_size=%d\n", DOCUMENT_FOLDER, MAX_DOCS_IN_CACHE);
    loadMetadataFromDisk();
    if (mkfifo(SERVER_FIFO, 0666) == -1 && errno != EEXIST) {
        perror("Failed to create server FIFO");
        return EXIT_FAILURE;
    }
    printf("Server listening on '%s'...\n", SERVER_FIFO);
    processClientRequests();
    g_hash_table_destroy(document_table);
    g_queue_free(lru_queue);
    g_hash_table_destroy(persisted_ids);
    unlink(SERVER_FIFO);
    free(DOCUMENT_FOLDER);
    return 0;
}
