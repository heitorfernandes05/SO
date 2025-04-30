#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include "client/dclient.h"
#include "common/utils.h"
#include "config.h"

#define RESPONSE_PIPE "response_pipe"


void sendRequest(const char *request) {
    // Abrir o pipe para enviar o comando
    int fd = open(PIPE_NAME, O_WRONLY);
    if (fd == -1) {
        perror("Failed to open pipe for writing");
        exit(EXIT_FAILURE);
    }
    write(fd, request, strlen(request) + 1);
    close(fd);

    // Abrir o pipe para ler a resposta
    int responseFd = open(RESPONSE_PIPE, O_RDONLY);
    if (responseFd == -1) {
        perror("Failed to open response pipe for reading");
        exit(EXIT_FAILURE);
    }

    char response[512];
    ssize_t bytesRead = read(responseFd, response, sizeof(response) - 1);
    if (bytesRead > 0) {
        response[bytesRead] = '\0'; // Null-terminate the response
        printf("%s\n", response);
    } else {
        printf("No response from server.\n");
    }

    close(responseFd);
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage:\n");
        fprintf(stderr, "  %s -a \"title\" \"authors\" \"year\" \"path\"\n", argv[0]);
        fprintf(stderr, "  %s -c <key>\n", argv[0]);
        fprintf(stderr, "  %s -d <key>\n", argv[0]);
        fprintf(stderr, "  %s -l <key> <keyword>\n", argv[0]);
        fprintf(stderr, "  %s -s <keyword>\n", argv[0]);
        fprintf(stderr, "  %s -f\n", argv[0]); // Adicionado para o comando STOP
        return 1;
    }

    char buffer[512];

    if (strcmp(argv[1], "-a") == 0) {
        if (argc != 6) {
            fprintf(stderr, "Usage: %s -a \"title\" \"authors\" \"year\" \"path\"\n", argv[0]);
            return 1;
        }
        snprintf(buffer, sizeof(buffer), "ADD %s;%s;%s;%s", argv[2], argv[3], argv[4], argv[5]);
        sendRequest(buffer);
    } else if (strcmp(argv[1], "-c") == 0) {
        if (argc != 3) {
            fprintf(stderr, "Usage: %s -c <key>\n", argv[0]);
            return 1;
        }
        snprintf(buffer, sizeof(buffer), "QUERY %s", argv[2]);
        sendRequest(buffer);
    } else if (strcmp(argv[1], "-d") == 0) {
        if (argc != 3) {
            fprintf(stderr, "Usage: %s -d <key>\n", argv[0]);
            return 1;
        }
        snprintf(buffer, sizeof(buffer), "REMOVE %s", argv[2]);
        sendRequest(buffer);
    } else if (strcmp(argv[1], "-l") == 0) {
        if (argc != 4) {
            fprintf(stderr, "Usage: %s -l <key> <keyword>\n", argv[0]);
            return 1;
        }
        snprintf(buffer, sizeof(buffer), "LINES %s;%s", argv[2], argv[3]);
        sendRequest(buffer);
    } else if (strcmp(argv[1], "-s") == 0) {
        if (argc != 3) {
            fprintf(stderr, "Usage: %s -s <keyword>\n", argv[0]);
            return 1;
        }
        snprintf(buffer, sizeof(buffer), "SEARCH %s", argv[2]);
        sendRequest(buffer);
    } else if (strcmp(argv[1], "-f") == 0) { // Novo comando para encerrar o servidor
        snprintf(buffer, sizeof(buffer), "STOP");
        sendRequest(buffer);
    } else {
        fprintf(stderr, "Unknown operation: %s\n", argv[1]);
        return 1;
    }

    return 0;
}