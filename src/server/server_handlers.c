#include "server/server_handlers.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <glib.h>
#include "server/document.h"
#include "server/metadata.h"

extern GHashTable *document_table;
extern int next_document_id;
extern GQueue *lru_queue;

int getCommandType(const char *request) {
    if (strncmp(request, "ADD ", 4) == 0) return 1;
    if (strncmp(request, "REMOVE ", 7) == 0) return 2;
    if (strncmp(request, "QUERY ", 6) == 0) return 3;
    if (strncmp(request, "LINES ", 6) == 0) return 4;
    if (strncmp(request, "SEARCH ", 7) == 0) return 5;
    if (strncmp(request, "STOP", 4) == 0) return 6;
    return 0;
}

void handleRequest(const char *request, char *response) {
    int commandType = getCommandType(request);
    switch (commandType) {
        case 1: { // ADD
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
            break;
        }
        case 2: { // REMOVE
            int id = atoi(request + 7);
            int result = removeDocument(id);
            if (result) {
                snprintf(response, 512, "Index entry %d deleted", id);
            } else {
                snprintf(response, 512, "Error: Document with ID=%d not found.", id);
            }
            break;
        }
        case 3: { // QUERY
            int id = atoi(request + 6);
            struct document *doc = g_hash_table_lookup(document_table, &id);
            if (doc) {
                snprintf(response, 512, "Title: %s\nAuthors: %s\nYear: %d\nPath: %s",
                         getDocumentTitle(doc), getDocumentAuthors(doc),
                         getDocumentYear(doc), getDocumentPath(doc));
            } else {
                snprintf(response, 512, "Error: Document with ID=%d not found.", id);
            }
            break;
        }
        case 4: { // LINES
            char *data = strdup(request + 6);
            char *idStr = strtok(data, ";");
            char *keyword = strtok(NULL, ";");
            if (idStr && keyword) {
                int id = atoi(idStr);
                struct document *doc = g_hash_table_lookup(document_table, &id);
                if (doc) {
                    int lineCount = 0;
                    int fd = open(getDocumentPath(doc), O_RDONLY);
                    if (fd != -1) {
                        char buffer[1024];
                        ssize_t bytesRead;
                        while ((bytesRead = read(fd, buffer, sizeof(buffer) - 1)) > 0) {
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
            break;
        }
        case 5: { // SEARCH
            // (Search command not implemented in this context)
            snprintf(response, 512, "Error: SEARCH command not implemented.");
            break;
        }
        case 6: { // STOP
            snprintf(response, 512, "Server stopping.");
            break;
        }
        default: {
            snprintf(response, 512, "Error: Unknown command.");
            break;
        }
    }
}
