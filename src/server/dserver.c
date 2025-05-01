#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <glib.h>
#include "server/server_handlers.h"
#include "server/document.h"
#include "server/metadata.h"
#include "common/utils.h"
#include "config.h"
#include <sys/stat.h>
#include "server/dserver.h"

GQueue *lru_queue; // Queue to track the order of access (Least Recently Used)

GHashTable *document_table;
int next_document_id = 1;

void updateLRU(int id) {
    gpointer id_ptr = GINT_TO_POINTER(id);

    // Remove the document ID from the queue if it exists
    g_queue_remove(lru_queue, id_ptr);

    // Add the document ID to the tail of the queue (most recently used)
    g_queue_push_tail(lru_queue, id_ptr);
}

void evictLRU() {
    if (g_queue_is_empty(lru_queue)) {
        printf("LRU queue is empty. Nothing to evict.\n");
        return;
    }

    // Get the least recently used document ID (from the head of the queue)
    int id = GPOINTER_TO_INT(g_queue_pop_head(lru_queue));

    // Retrieve the document from the hash table
    struct document *doc = g_hash_table_lookup(document_table, &id);
    if (!doc) {
        printf("Error: Document with ID=%d not found in cache.\n", id);
        return;
    }

    // Save the document's metadata to disk
    int fd = open("data/metadata.txt", O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd != -1) {
        char buffer[512];
        int len = snprintf(buffer, sizeof(buffer), "%d;%s;%s;%d;%s\n",
        getDocumentId(doc), getDocumentTitle(doc), getDocumentAuthors(doc),
        getDocumentYear(doc), getDocumentPath(doc));
        write(fd, buffer, len);
        close(fd);
    } else {
        perror("Failed to open metadata file for appending");
    }

    // Remove the document from the hash table
    g_hash_table_remove(document_table, &id);

    printf("Evicted document with ID=%d from cache.\n", id);
    printf("Current cache size: %d\n", g_hash_table_size(document_table));
}

void processLinesCommand(int id, const char *keyword) {
    struct document *doc = g_hash_table_lookup(document_table, &id);
    if (!doc) {
        printf("Error: Document with ID=%d not found.\n", id);
        return;
    }

    int fd = open(getDocumentPath(doc), O_RDONLY);
    if (fd == -1) {
        perror("Failed to open file");
        return;
    }

    char buffer[1024];
    ssize_t bytesRead;
    int lineCount = 0;

    while ((bytesRead = read(fd, buffer, sizeof(buffer))) > 0) {
        char *line = strtok(buffer, "\n");
        while (line != NULL) {
            if (strstr(line, keyword) != NULL) {
                lineCount++;
            }
            line = strtok(NULL, "\n");
        }
    }

    close(fd);
    printf("Number of lines containing '%s': %d\n", keyword, lineCount);
}

void processSearchCommand(const char *keyword) {
    GHashTableIter iter;
    gpointer key, value;

    g_hash_table_iter_init(&iter, document_table);
    printf("Documents containing '%s':\n", keyword);

    while (g_hash_table_iter_next(&iter, &key, &value)) {
        struct document *doc = (struct document *)value;
    
        char command[512];
        snprintf(command, sizeof(command), "grep -iq \"%s\" %s", keyword, getDocumentPath(doc));
    
        if (system(command) == 0) {
            printf("Document ID: %d\n", getDocumentId(doc));
        }
    }
}  //meter mysystem a mao

int main() {
    document_table = g_hash_table_new_full(g_int_hash, g_int_equal, free, (GDestroyNotify)destroyDocument);
    lru_queue = g_queue_new();

    loadMetadataFromDisk();

    if (mkfifo(PIPE_NAME, 0666) == -1 && errno != EEXIST) {
        perror("Failed to create named pipe for requests");
        exit(EXIT_FAILURE);
    }

    if (mkfifo(RESPONSE_PIPE, 0666) == -1 && errno != EEXIST) {
        perror("Failed to create named pipe for responses");
        exit(EXIT_FAILURE);
    }

    printf("Document indexing server started. Waiting for client requests...\n");

    processClientRequest();

    g_queue_free(lru_queue);
    g_hash_table_destroy(document_table);

    unlink(PIPE_NAME);
    unlink(RESPONSE_PIPE);

    return 0;
}