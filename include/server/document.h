#ifndef DOCUMENT_H
#define DOCUMENT_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <glib.h>
#include "server/dserver.h"
#include "common/utils.h"
#include "config.h"
#include "config.h"
#include <sys/stat.h>

typedef struct document *Document;

struct document *createDocument(const char *title, const char *authors, int year, const char *path);
void destroyDocument(struct document *doc);
void freeDocumentEntry(gpointer key, gpointer value, gpointer user_data);
int getDocumentId(const struct document *doc);
void setDocumentId(struct document *doc, int id);
const char *getDocumentTitle(const struct document *doc);
void setDocumentTitle(struct document *doc, const char *title);
const char *getDocumentAuthors(const struct document *doc);
void setDocumentAuthors(struct document *doc, const char *authors);
int getDocumentYear(const struct document *doc);
void setDocumentYear(struct document *doc, int year);
const char *getDocumentPath(const struct document *doc);
void setDocumentPath(struct document *doc, const char *path);
void indexDocument(const char *title, const char *authors, int year, const char *path);
int removeDocument(int id);
void queryDocument(int id);

#endif // DOCUMENT_H
