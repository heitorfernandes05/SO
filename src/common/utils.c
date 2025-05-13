#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "utils.h"
#include <glib.h>

// Function to trim whitespace from both ends of a string
char* trimWhitespace(char* str) {
    char* end;

    // Trim leading space
    while (isspace((unsigned char)*str)) str++;

    // Trim trailing space
    end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) end--;

    // Null terminate after the last non-space character
    *(end + 1) = '\0';

    return str;
}

// Function to split a string into tokens based on a delimiter
char** splitString(const char* str, const char* delimiter, int* tokenCount) {
    char* tempStr = strdup(str);
    char* token;
    char** tokens = NULL;
    *tokenCount = 0;

    token = strtok(tempStr, delimiter);
    while (token != NULL) {
        tokens = realloc(tokens, sizeof(char*) * (*tokenCount + 1));
        tokens[*tokenCount] = strdup(token);
        (*tokenCount)++;
        token = strtok(NULL, delimiter);
    }

    free(tempStr);
    return tokens;
}

// Function to free the memory allocated for tokens
void freeTokens(char** tokens, int tokenCount) {
    for (int i = 0; i < tokenCount; i++) {
        free(tokens[i]);
    }
    free(tokens);
}

gint int_compare(gconstpointer a, gconstpointer b) {
    int ia = *(const int*)a;
    int ib = *(const int*)b;
    return (ia > ib) - (ia < ib);
}