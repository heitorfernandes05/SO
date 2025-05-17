#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <errno.h>
#include "client/dclient.h"
#include "common/utils.h"
#include "config.h"

#define SERVER "fifo_server"
#define CLIENT "fifo_client"

void sendRequest(const char *request, const char *response_fifo) {
    // Open server FIFO for writing
    int fd = open(SERVER, O_WRONLY);
    if (fd == -1) {
        perror("Failed to open server FIFO for writing");
        exit(EXIT_FAILURE);
    }

    // Send request to server
    write(fd, request, strlen(request) + 1);
    close(fd);

    // Open private response FIFO
    int responseFd = open(response_fifo, O_RDONLY);
    if (responseFd == -1) {
        perror("Failed to open response FIFO for reading");
        exit(EXIT_FAILURE);
    }

    // Read and print response
    char response[1048576];
    ssize_t bytesRead = read(responseFd, response, sizeof(response) - 1);
    if (bytesRead > 0) {
        response[bytesRead] = '\0';
        printf("%s\n", response);
    } else {
        printf("No response from server.\n");
    }

    close(responseFd);
    unlink(response_fifo);  // Clean up FIFO
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage:\n");
        fprintf(stderr, "  %s -a \"title\" \"authors\" \"year\" \"path\"\n", argv[0]);
        fprintf(stderr, "  %s -c <key>\n", argv[0]);
        fprintf(stderr, "  %s -d <key>\n", argv[0]);
        fprintf(stderr, "  %s -l <key> <keyword>\n", argv[0]);
        fprintf(stderr, "  %s -s <keyword> [num_procs]\n", argv[0]);
        fprintf(stderr, "  %s -f\n", argv[0]);
        return 1;
    }

    char request[1024];
    char payload[512];
    char response_fifo[128];

    // Create a unique response FIFO using the PID
    pid_t pid = getpid();
    snprintf(response_fifo, sizeof(response_fifo), "%s_%d", CLIENT, pid);

    if (mkfifo(response_fifo, 0666) == -1) {
        if (errno != EEXIST) {
            perror("Failed to create client FIFO");
            return 1;
        }
    }

    // Parse commands and prepare payload
    if (strcmp(argv[1], "-a") == 0) {
        if (argc != 6) {
            fprintf(stderr, "Usage: %s -a \"title\" \"authors\" \"year\" \"path\"\n", argv[0]);
            return 1;
        }
        snprintf(payload, sizeof(payload), "ADD \"%s\" \"%s\" \"%s\" \"%s\"", argv[2], argv[3], argv[4], argv[5]);
    } else if (strcmp(argv[1], "-c") == 0) {
        if (argc != 3) {
            fprintf(stderr, "Usage: %s -c <key>\n", argv[0]);
            return 1;
        }
        snprintf(payload, sizeof(payload), "QUERY %s", argv[2]);
    } else if (strcmp(argv[1], "-d") == 0) {
        if (argc != 3) {
            fprintf(stderr, "Usage: %s -d <key>\n", argv[0]);
            return 1;
        }
        snprintf(payload, sizeof(payload), "REMOVE %s", argv[2]);
    } else if (strcmp(argv[1], "-l") == 0) {
        if (argc != 4) {
            fprintf(stderr, "Usage: %s -l <key> <keyword>\n", argv[0]);
            return 1;
        }
        snprintf(payload, sizeof(payload), "LINES %s;%s", argv[2], argv[3]);
    } else if (strcmp(argv[1], "-s") == 0) {
        if (argc == 3) {
            snprintf(payload, sizeof(payload), "SEARCH %s 1", argv[2]);  // Default to 1 process
        } else if (argc == 4) {
            snprintf(payload, sizeof(payload), "SEARCH %s %s", argv[2], argv[3]);
        } else {
            fprintf(stderr, "Usage: %s -s <keyword> [num_procs]\n", argv[0]);
            return 1;
        }
    } else if (strcmp(argv[1], "-f") == 0) {
        snprintf(payload, sizeof(payload), "STOP");
    } else {
        fprintf(stderr, "Unknown operation: %s\n", argv[1]);
        return 1;
    }

    // Combine response FIFO name and payload into final request
    if (snprintf(request, sizeof(request), "%s|%s", response_fifo, payload) >= sizeof(request)) {
        fprintf(stderr, "Error: request message too long.\n");
        return 1;
    }
    
    sendRequest(request, response_fifo);

    return 0;
}
