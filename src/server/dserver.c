#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <glib.h>
#include "server/dserver.h"
#include "common/utils.h"
#include "config.h"
#include <sys/stat.h>

#define MAX_CACHE_SIZE 100 // Example cache size limit

//#define PIPE_NAME "document_pipe"
#define RESPONSE_PIPE "response_pipe"


GQueue *lru_queue; // Queue to track the order of access (Least Recently Used)

struct document {
    int id;
    char title[200];
    char authors[200];
    int year;
    char path[64];
};

GHashTable *document_table;
int next_document_id = 1;

struct document *createDocument(const char *title, const char *authors, int year, const char *path) {
    struct document *doc = malloc(sizeof(struct document));
    if (!doc) {
        perror("Failed to allocate memory for document");
        exit(EXIT_FAILURE);
    }
    doc->id = next_document_id++;
    strncpy(doc->title, title, sizeof(doc->title) - 1);
    doc->title[sizeof(doc->title) - 1] = '\0';
    strncpy(doc->authors, authors, sizeof(doc->authors) - 1);
    doc->authors[sizeof(doc->authors) - 1] = '\0';
    doc->year = year;
    strncpy(doc->path, path, sizeof(doc->path) - 1);
    doc->path[sizeof(doc->path) - 1] = '\0';
    return doc;
}

void destroyDocument(struct document *doc) {
    if (doc) {
        free(doc);
    }
}

void freeDocumentEntry(gpointer key, gpointer value, gpointer user_data) {
    destroyDocument((struct document *)value);
    free(key);
}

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
    int fd = open("metadata.txt", O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd != -1) {
        char buffer[512];
        int len = snprintf(buffer, sizeof(buffer), "%d;%s;%s;%d;%s\n",
                           doc->id, doc->title, doc->authors, doc->year, doc->path);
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

void saveMetadataToDisk() {
    int fd = open("metadata.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd == -1) {
        perror("Failed to open metadata file for writing");
        return;
    }

    GHashTableIter iter;
    gpointer key, value;
    g_hash_table_iter_init(&iter, document_table);

    char buffer[512];
    while (g_hash_table_iter_next(&iter, &key, &value)) {
        struct document *doc = (struct document *)value;

        // Format the metadata as a string
        int len = snprintf(buffer, sizeof(buffer), "%d;%s;%s;%d;%s\n",
                           doc->id, doc->title, doc->authors, doc->year, doc->path);

        // Write the metadata to the file
        if (write(fd, buffer, len) == -1) {
            perror("Failed to write to metadata file");
            close(fd);
            return;
        }
    }

    close(fd);
}

void loadMetadataFromDisk() {
    int fd = open("metadata.txt", O_RDONLY);
    if (fd == -1) {
        perror("Failed to open metadata file for reading");
        return;
    }

    char buffer[1024];
    ssize_t bytesRead;
    char *line, *saveptr;

    while ((bytesRead = read(fd, buffer, sizeof(buffer) - 1)) > 0) {
        buffer[bytesRead] = '\0'; // Null-terminate the buffer

        line = strtok_r(buffer, "\n", &saveptr);
        while (line != NULL) {
            int id, year;
            char title[200], authors[200], path[64];

            sscanf(line, "%d;%199[^;];%199[^;];%d;%63[^\n]", &id, title, authors, &year, path);

            struct document *doc = createDocument(title, authors, year, path);
            doc->id = id; // Preserve the original ID
            int *key = malloc(sizeof(int));
            *key = doc->id;
            g_hash_table_insert(document_table, key, doc);

            // Add the document to the LRU queue
            updateLRU(doc->id);

            line = strtok_r(NULL, "\n", &saveptr);
        }
    }

    if (bytesRead == -1) {
        perror("Failed to read from metadata file");
    }

    close(fd);

    printf("Current cache size after loading from disk: %d\n", g_hash_table_size(document_table));
}


void indexDocument(const char *title, const char *authors, int year, const char *path) {
    if (g_hash_table_size(document_table) >= MAX_CACHE_SIZE) {
        printf("Cache size limit reached. Evicting an entry...\n");
        evictLRU(); // Evict the least recently used document
    }

    struct document *doc = createDocument(title, authors, year, path);
    int *key = malloc(sizeof(int));
    *key = doc->id;
    g_hash_table_insert(document_table, key, doc);

    updateLRU(doc->id); // Update the LRU queue

    printf("Document indexed: ID=%d, Title=%s, Authors=%s, Year=%d, Path=%s\n",
           doc->id, doc->title, doc->authors, doc->year, doc->path);

    printf("Current cache size: %d\n", g_hash_table_size(document_table));
}

void removeDocument(int id) {
    struct document *doc = g_hash_table_lookup(document_table, &id);
    if (doc) {
        // Persist the metadata to disk before removing it from the cache
        int fd = open("metadata.txt", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (fd != -1) {
            char buffer[512];
            int len = snprintf(buffer, sizeof(buffer), "%d;%s;%s;%d;%s\n",
                               doc->id, doc->title, doc->authors, doc->year, doc->path);
            write(fd, buffer, len);
            close(fd);
        }

        // Remove the document from the hash table
        g_hash_table_remove(document_table, &id);
        printf("Document with ID=%d removed successfully.\n", id);
        printf("Current cache size: %d\n", g_hash_table_size(document_table));
    } else {
        printf("Error: Document with ID=%d not found.\n", id);
    }
}

void queryDocument(int id) {
    struct document *doc = g_hash_table_lookup(document_table, &id);
    if (doc) {
        printf("Document found: ID=%d, Title=%s, Authors=%s, Year=%d, Path=%s\n",
               doc->id, doc->title, doc->authors, doc->year, doc->path);
    } else {
        printf("Error: Document with ID=%d not found.\n", id);
    }
}

void processLinesCommand(int id, const char *keyword) {
    struct document *doc = g_hash_table_lookup(document_table, &id);
    if (!doc) {
        printf("Error: Document with ID=%d not found.\n", id);
        return;
    }

    int fd = open(doc->path, O_RDONLY);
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
        snprintf(command, sizeof(command), "grep -iq \"%s\" %s", keyword, doc->path);

        if (system(command) == 0) {
            printf("Document ID: %d\n", doc->id);
        }
    }
}  //meter mysystem a mao

void handleRequest(const char *request, char *response) {
    if (strncmp(request, "ADD ", 4) == 0) {
        char *data = strdup(request + 4);
        char *title = strtok(data, ";");
        char *authors = strtok(NULL, ";");
        char *yearStr = strtok(NULL, ";");
        char *path = strtok(NULL, ";");

        if (title && authors && yearStr && path) {
            int year = atoi(yearStr);
            indexDocument(title, authors, year, path);
            snprintf(response, 512, "Document %d indexed", next_document_id - 1);
        } else {
            snprintf(response, 512, "Error: Invalid ADD command format.");
        }
        free(data);
    } else if (strncmp(request, "REMOVE ", 7) == 0) {
        int id = atoi(request + 7);
        removeDocument(id);
        snprintf(response, 512, "Index entry %d deleted", id);
    } else if (strncmp(request, "QUERY ", 6) == 0) {
        int id = atoi(request + 6);
        struct document *doc = g_hash_table_lookup(document_table, &id);
        if (doc) {
            snprintf(response, 512, "Title: %s\nAuthors: %s\nYear: %d\nPath: %s",
                     doc->title, doc->authors, doc->year, doc->path);
        } else {
            snprintf(response, 512, "Error: Document with ID=%d not found.", id);
        }
    } else if (strncmp(request, "LINES ", 6) == 0) {
        char *data = strdup(request + 6);
        char *idStr = strtok(data, ";");
        char *keyword = strtok(NULL, ";");

        if (idStr && keyword) {
            int id = atoi(idStr);
            struct document *doc = g_hash_table_lookup(document_table, &id);
            if (doc) {
                int lineCount = 0;
                int fd = open(doc->path, O_RDONLY);
                if (fd != -1) {
                    char buffer[1024];
                    ssize_t bytesRead;
                    while ((bytesRead = read(fd, buffer, sizeof(buffer))) > 0) {
                        buffer[bytesRead] = '\0';
                        char *line = strtok(buffer, "\n");
                        while (line != NULL) {
                            if (strstr(line, keyword) != NULL) {
                                lineCount++;
                            }
                            line = strtok(NULL, "\n");
                        }
                    }
                    close(fd);
                }
                snprintf(response, 512, "%d", lineCount);
            } else {
                snprintf(response, 512, "Error: Document with ID=%d not found.", id);
            }
        } else {
            snprintf(response, 512, "Error: Invalid LINES command format.");
        }
        free(data);
    } else if (strncmp(request, "SEARCH ", 7) == 0) {
        char *keyword = strdup(request + 7);
        GHashTableIter iter;
        gpointer key, value;
        g_hash_table_iter_init(&iter, document_table);

        char ids[512] = "[";
        int first = 1;

        while (g_hash_table_iter_next(&iter, &key, &value)) {
            struct document *doc = (struct document *)value;
            int fd = open(doc->path, O_RDONLY);
            if (fd != -1) {
                char buffer[1024];
                ssize_t bytesRead;
                int found = 0;
                while ((bytesRead = read(fd, buffer, sizeof(buffer) - 1)) > 0) {
                    buffer[bytesRead] = '\0';
                    if (strstr(buffer, keyword) != NULL) {
                        found = 1;
                        break;
                    }
                }
                close(fd);
                if (found) {
                    if (!first) {
                        strncat(ids, ", ", sizeof(ids) - strlen(ids) - 1);
                    }
                    char idStr[16];
                    snprintf(idStr, sizeof(idStr), "%d", *(int *)key);
                    strncat(ids, idStr, sizeof(ids) - strlen(ids) - 1);
                    first = 0;
                }
            }
        }
        strncat(ids, "]", sizeof(ids) - strlen(ids) - 1);
        snprintf(response, 512, "%s", ids);
        free(keyword);
    } else {
        snprintf(response, 512, "Unknown command: %s", request);
    }
}

void processClientRequest() {
    char buffer[512];
    char response[512];
    int fd = open(PIPE_NAME, O_RDONLY);
    if (fd == -1) {
        perror("Failed to open pipe");
        exit(EXIT_FAILURE);
    }

    int responseFd = open(RESPONSE_PIPE, O_WRONLY);
    if (responseFd == -1) {
        perror("Failed to open response pipe");
        close(fd);
        exit(EXIT_FAILURE);
    }

    while (1) {
        ssize_t bytesRead = read(fd, buffer, sizeof(buffer) - 1);
        if (bytesRead > 0) {
            buffer[bytesRead] = '\0';
            printf("Received request: %s\n", buffer);

            // Process the request and generate a response
            handleRequest(buffer, response);

            // Send the response back to the client
            write(responseFd, response, strlen(response) + 1);

            // Stop the server if the command is STOP
            if (strncmp(buffer, "STOP", 4) == 0) {
                printf("Stopping server...\n");
                saveMetadataToDisk();
                break;
            }
        }
    }

    close(fd);
    close(responseFd);
}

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