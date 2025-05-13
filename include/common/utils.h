#ifndef UTILS_H
#define UTILS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <glib.h>

char* trimWhitespace(char* str);
char** splitString(const char* str, const char* delimiter, int* tokenCount);
void freeTokens(char** tokens, int tokenCount);
gint int_compare(gconstpointer a, gconstpointer b);

#endif // UTILS_H