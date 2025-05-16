#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include "server/server_handlers.h"
#include "server/metadata.h"
#include "server/document.h"
#include "common/utils.h"

extern char *DOCUMENT_FOLDER;
extern int MAX_DOCS_IN_CACHE;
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
            char title[1024] = {0};
            char authors[1024] = {0};
            char year_str[32] = {0};
            char path[PATH_MAX] = {0};
        
            // Try to parse the quoted format
            sscanf(request + 4,
                    "\"%1023[^\"]\" \"%1023[^\"]\" \"%31[^\"]\" \"%1023[^\"]\"",
                    title, authors, year_str, path);
        
            int year = atoi(year_str);
            printf("Adding document: '%s', '%s', %d, '%s'\n", title, authors, year, path);
            indexDocument(title, authors, year, path);
            snprintf(response, 512, "Document %d indexed", next_document_id - 1);
            
            break;
        }
        
        

        case 2: { // REMOVE
            int id = atoi(request + 7);
            removeDocument(id);
            snprintf(response, 512, "Index entry %d deleted", id);
            break;
        }

        case 3: { // QUERY: load on miss
            int id = atoi(request + 6);
            struct document *doc = g_hash_table_lookup(document_table, &id);
            if (!doc) {
                if (loadDocumentFromMetadata(id) == 0) {
                    doc = g_hash_table_lookup(document_table, &id);
                }
            }
            if (doc) {
                snprintf(response, 512, "Title: %s\nAuthors: %s\nYear: %d\nPath: %s",
                        getDocumentTitle(doc), getDocumentAuthors(doc),
                        getDocumentYear(doc), getDocumentPath(doc));
            } else {
                snprintf(response, 512, "Error: Document with ID=%d not found.", id);
            }
            updateLRU(id);
            break;
        }

        
        case 4: { // LINES
            char *data = strdup(request + 6);
            char *idStr = strtok(data, ";");
            char *keyword = strtok(NULL, ";");

            if (idStr && keyword) {
                int id = atoi(idStr);
                struct document *doc = g_hash_table_lookup(document_table, &id);
                if (!doc) {
                    if (loadDocumentFromMetadata(id) == 0) {
                        doc = g_hash_table_lookup(document_table, &id);
                    }
                }
                if (doc) {
                    int lineCount = 0;
                    int fd = open(getDocumentPath(doc), O_RDONLY);
                    if (fd == -1) {
                        perror("Failed to open document in LINES");
                    } else {
                        char buffer[1024];
                        ssize_t bytesRead;
                        while ((bytesRead = read(fd, buffer, sizeof(buffer)-1)) > 0) {
                            buffer[bytesRead] = '\0';
                            char *line = strtok(buffer, "\n");
                            while (line) {
                                if (strstr(line, keyword)) lineCount++;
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

        case 5: { // SEARCH <keyword> <num_procs>
            char keyword[128];
            int num_procs = 1;
            if (sscanf(request + 7, "%127s %d", keyword, &num_procs) < 1) {
                snprintf(response, 512, "Error: Invalid SEARCH format.");
                break;
            }
            if (num_procs < 1) num_procs = 1;
        
            // Gather all cached documents
            GList *doc_list = g_hash_table_get_values(document_table);
            GList *valid_docs = NULL;
            for (GList *l = doc_list; l; l = l->next) {
                struct document *d = l->data;
                const char *path = getDocumentPath(d);
                if (path && access(path, F_OK) == 0) {
                    valid_docs = g_list_prepend(valid_docs, d);
                }
            }
            g_list_free(doc_list);
            valid_docs = g_list_reverse(valid_docs);
        
            int total_docs = g_list_length(valid_docs);
            if (total_docs == 0) {
                snprintf(response, 512, "[]");
                g_list_free(valid_docs);
                break;
            }
            if (num_procs > total_docs) num_procs = total_docs;
        
            int pipefd[num_procs][2];
            int docs_per_proc = (total_docs + num_procs - 1) / num_procs;
        
            for (int i = 0; i < num_procs; i++) {
                int start = i * docs_per_proc;
                int end = start + docs_per_proc;
                if (end > total_docs) end = total_docs;
        
                if (pipe(pipefd[i]) == -1) {
                    perror("pipe");
                    snprintf(response, 512, "Error: Pipe creation failed.");
                    g_list_free(valid_docs);
                    return;
                }
        
                pid_t pid = fork();
                if (pid == 0) {
                    close(pipefd[i][0]);
                    dup2(pipefd[i][1], STDOUT_FILENO);
                    close(pipefd[i][1]);
        
                    int count = end - start;
                    char **args = malloc(sizeof(char*) * (count + 4));
                    if (!args) {
                        perror("malloc");
                        _exit(EXIT_FAILURE);
                    }
                    args[0] = "grep";
                    args[1] = "-l";
                    args[2] = keyword;
        
                    for (int k = 0; k < count; k++) {
                        struct document *d = g_list_nth_data(valid_docs, start + k);
                        const char *path = getDocumentPath(d);
                        args[3 + k] = (char *)path;
                    }
                    args[3 + count] = NULL;
        
                    execvp("grep", args);
                    perror("exec grep");
                    _exit(EXIT_FAILURE);
                } else {
                    close(pipefd[i][1]);
                }
            }
        
            char merged[16384] = "[";
            for (int i = 0; i < num_procs; i++) {
                FILE *fp = fdopen(pipefd[i][0], "r");
                if (!fp) continue;
        
                char line[1024];
                while (fgets(line, sizeof(line), fp)) {
                    line[strcspn(line, "\n")] = 0; // Strip newline
                    for (GList *l = valid_docs; l; l = l->next) {
                        struct document *d = l->data;
                        if (strcmp(getDocumentPath(d), line) == 0) {
                            char idbuf[16];
                            snprintf(idbuf, sizeof(idbuf), "%d,", getDocumentId(d));
                            if (strlen(merged) + strlen(idbuf) < sizeof(merged) - 1) {
                                strncat(merged, idbuf, sizeof(merged) - strlen(merged) - 1);
                            } else {
                                fprintf(stderr, "Merged string buffer overflow\n");
                                break;
                            }
                        }
                    }
                }
                fclose(fp);
            }
        
            // Wait for all child processes
            for (int i = 0; i < num_procs; i++) {
                wait(NULL);
            }
        
            int len = strlen(merged);
            if (len > 1 && merged[len - 1] == ',') merged[len - 1] = '\0';
            strcat(merged, "]");
            snprintf(response, 512, "%.*s", 511, merged);
            g_list_free(valid_docs);
            break;
        }


        case 6: { // STOP
            snprintf(response, 512, "Server is shutting down");
            break;
        }

        default:
            snprintf(response, 512, "Unknown command: %s", request);
            break;
    }
}
