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
                updateLRU(id);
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
                    updateLRU(atoi(idStr));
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
        
            GList *doc_list = g_hash_table_get_values(document_table);
            int total_docs = g_list_length(doc_list);
            if (total_docs == 0) {
                snprintf(response, 512, "[]");
                g_list_free(doc_list);
                break;
            }
        
            if (num_procs > total_docs) num_procs = total_docs;
        
            struct document **doc_array = malloc(sizeof(struct document *) * total_docs);
            if (!doc_array) {
                snprintf(response, 512, "Error: Memory allocation failed.");
                g_list_free(doc_list);
                break;
            }
        
            int idx = 0;
            for (GList *l = doc_list; l != NULL; l = l->next)
                doc_array[idx++] = l->data;
            g_list_free(doc_list);
        
            int docs_per_proc = (total_docs + num_procs - 1) / num_procs;
            int (*pipefd)[2] = malloc(sizeof(int[2]) * num_procs);
            pid_t *pids = malloc(sizeof(pid_t) * num_procs);
        
            if (!pipefd || !pids) {
                snprintf(response, 512, "Error: Memory allocation failed.");
                free(doc_array);
                free(pipefd);
                free(pids);
                break;
            }
        
            for (int i = 0; i < num_procs; i++) {
                if (pipe(pipefd[i]) == -1) {
                    perror("pipe");
                    snprintf(response, 512, "Error: Pipe creation failed.");
                    free(doc_array); free(pipefd); free(pids);
                    break;
                }
        
                int start = i * docs_per_proc;
                int end = (start + docs_per_proc > total_docs) ? total_docs : (start + docs_per_proc);
        
                pids[i] = fork();
                if (pids[i] == 0) {
                    close(pipefd[i][0]);
                    dup2(pipefd[i][1], STDOUT_FILENO);
                    close(pipefd[i][1]);
        
                    // Count regular files
                    int count = 0;
                    for (int j = start; j < end; j++) {
                        const char *path = getDocumentPath(doc_array[j]);
                        struct stat st;
                        if (path && stat(path, &st) == 0 && S_ISREG(st.st_mode)) {
                            count++;
                        }
                    }
        
                    char **args = malloc(sizeof(char*) * (count + 4)); // grep -l keyword file1 ... fileN NULL
                    if (!args) _exit(1);
        
                    args[0] = "grep";
                    args[1] = "-l";
                    args[2] = keyword;
                    int arg_idx = 3;
        
                    for (int j = start; j < end; j++) {
                        const char *path = getDocumentPath(doc_array[j]);
                        struct stat st;
                        if (path && stat(path, &st) == 0 && S_ISREG(st.st_mode)) {
                            args[arg_idx++] = (char *)path;
                        }
                    }
                    args[arg_idx] = NULL;
        
                    execvp("grep", args);
                    perror("execvp failed");
                    _exit(1);
                }
        
                close(pipefd[i][1]); // Parent closes write end
            }
        
            GHashTable *seen = g_hash_table_new(g_str_hash, g_str_equal);
            GArray *matches = g_array_new(FALSE, FALSE, sizeof(int));
        
            for (int i = 0; i < num_procs; i++) {
                FILE *fp = fdopen(pipefd[i][0], "r");
                if (!fp) continue;
                char line[1048576];
                while (fgets(line, sizeof(line), fp)) {
                    line[strcspn(line, "\n")] = 0;
                    if (!g_hash_table_contains(seen, line)) {
                        for (int j = 0; j < total_docs; j++) {
                            const char *path = getDocumentPath(doc_array[j]);
                            if (path && strcmp(path, line) == 0) {
                                int id = getDocumentId(doc_array[j]);
                                g_array_append_val(matches, id);
                                g_hash_table_add(seen, g_strdup(line));
                                break;
                            }
                        }
                    }
                }
                fclose(fp);
            }
        
            for (int i = 0; i < num_procs; i++)
                waitpid(pids[i], NULL, 0);
        
            g_array_sort(matches, (GCompareFunc)int_compare);
        
            char merged[1048576] = "[";
            for (guint i = 0; i < matches->len; i++) {
                char idbuf[16];
                snprintf(idbuf, sizeof(idbuf), "%d,", g_array_index(matches, int, i));
                strncat(merged, idbuf, sizeof(merged) - strlen(merged) - 1);
            }
        
            int len = strlen(merged);
            if (len > 1 && merged[len - 1] == ',') merged[len - 1] = '\0';
            strncat(merged, "]", sizeof(merged) - strlen(merged) - 1);
        
            snprintf(response, 1048576, "%s", merged);
        
            free(doc_array);
            free(pipefd);
            free(pids);
            g_hash_table_destroy(seen);
            g_array_free(matches, TRUE);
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
