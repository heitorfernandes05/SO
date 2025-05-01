#include "server/server_handlers.h"


extern GHashTable *document_table;
extern int next_document_id;
extern GQueue *lru_queue;

// Helper function to identify the command type
int getCommandType(const char *request) {
    if (strncmp(request, "ADD ", 4) == 0) return 1;
    if (strncmp(request, "REMOVE ", 7) == 0) return 2;
    if (strncmp(request, "QUERY ", 6) == 0) return 3;
    if (strncmp(request, "LINES ", 6) == 0) return 4;
    if (strncmp(request, "SEARCH ", 7) == 0) return 5;
    return 0; // Unknown command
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
            removeDocument(id);
            snprintf(response, 512, "Index entry %d deleted", id);
            break;
        }
        case 3: { // QUERY
            int id = atoi(request + 6);
            struct document *doc = g_hash_table_lookup(document_table, &id);
            if (doc) {
                snprintf(response, 512, "Title: %s\nAuthors: %s\nYear: %d\nPath: %s",
                         getDocumentTitle(doc), getDocumentAuthors(doc), getDocumentYear(doc), getDocumentPath(doc));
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
            break;
        }
        case 5: { // SEARCH
            char *keyword = strdup(request + 7);
            GHashTableIter iter;
            gpointer key, value;
            g_hash_table_iter_init(&iter, document_table);

            char ids[512] = "[";
            int first = 1;

            while (g_hash_table_iter_next(&iter, &key, &value)) {
                struct document *doc = (struct document *)value;
                int fd = open(getDocumentPath(doc), O_RDONLY);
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
                        snprintf(idStr, sizeof(idStr), "%d", getDocumentId(doc));
                        strncat(ids, idStr, sizeof(ids) - strlen(ids) - 1);
                        first = 0;
                    }
                }
            }
            strncat(ids, "]", sizeof(ids) - strlen(ids) - 1);
            snprintf(response, 512, "%s", ids);
            free(keyword);
            break;
        }
        default: // Unknown command
            snprintf(response, 512, "Unknown command: %s", request);
            break;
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