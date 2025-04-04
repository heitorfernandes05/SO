#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include "server/dserver.h"
#include "common/utils.h"

#define PIPE_NAME "document_pipe"

void indexDocument(const char *document) {
    // Implementation for indexing a document
    printf("Indexing document: %s\n", document);
    // Add indexing logic here
}

void removeDocument(const char *document) {
    // Implementation for removing a document
    printf("Removing document: %s\n", document);
    // Add removal logic here
}

void processClientRequest() {
    char buffer[256];
    int fd;

    // Open the named pipe for reading
    fd = open(PIPE_NAME, O_RDONLY);
    if (fd == -1) {
        perror("Failed to open pipe");
        exit(EXIT_FAILURE);
    }

    while (1) {
        // Read request from the client
        ssize_t bytesRead = read(fd, buffer, sizeof(buffer) - 1);
        if (bytesRead > 0) {
            buffer[bytesRead] = '\0'; // Null-terminate the string
            printf("Received request: %s\n", buffer);

            // Process the request (e.g., index, remove, etc.)
            if (strncmp(buffer, "ADD", 3) == 0) {
                indexDocument(buffer + 4); // Assuming format "ADD <document>"
            } else if (strncmp(buffer, "REMOVE", 6) == 0) {
                removeDocument(buffer + 7); // Assuming format "REMOVE <document>"
            }
            // Add more request handling as needed
        }
    }

    close(fd);
}

/*int main() {
    // Create the named pipe if it doesn't exist
    mkfifo(PIPE_NAME, 0666);

    printf("Document indexing server started. Waiting for client requests...\n");
    processClientRequest();

    return 0;
} */