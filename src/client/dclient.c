#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include "client/dclient.h"
#include "common/utils.h"

#define PIPE_NAME "document_pipe"

void addDocument(const char *document) {
    int fd = open(PIPE_NAME, O_WRONLY);
    if (fd == -1) {
        perror("Failed to open pipe for writing");
        exit(EXIT_FAILURE);
    }
    write(fd, document, strlen(document) + 1);
    close(fd);
}

void queryDocument(const char *query) {
    int fd = open(PIPE_NAME, O_WRONLY);
    if (fd == -1) {
        perror("Failed to open pipe for writing");
        exit(EXIT_FAILURE);
    }
    write(fd, query, strlen(query) + 1);
    close(fd);
}

void deleteDocument(const char *document) {
    int fd = open(PIPE_NAME, O_WRONLY);
    if (fd == -1) {
        perror("Failed to open pipe for writing");
        exit(EXIT_FAILURE);
    }
    write(fd, document, strlen(document) + 1);
    close(fd);
}

void searchDocuments(const char *searchTerm) {
    int fd = open(PIPE_NAME, O_WRONLY);
    if (fd == -1) {
        perror("Failed to open pipe for writing");
        exit(EXIT_FAILURE);
    }
    write(fd, searchTerm, strlen(searchTerm) + 1);
    close(fd);
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <operation> <document/query>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    if (strcmp(argv[1], "add") == 0) {
        addDocument(argv[2]);
    } else if (strcmp(argv[1], "query") == 0) {
        queryDocument(argv[2]);
    } else if (strcmp(argv[1], "delete") == 0) {
        deleteDocument(argv[2]);
    } else if (strcmp(argv[1], "search") == 0) {
        searchDocuments(argv[2]);
    } else {
        fprintf(stderr, "Unknown operation: %s\n", argv[1]);
        exit(EXIT_FAILURE);
    }

    return 0;
}