#ifndef DSERVER_H
#define DSERVER_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <glib.h>
#include "server/server_handlers.h"
#include "server/document.h"
#include "server/metadata.h"
#include "common/utils.h"
#include "config.h"
#include <sys/stat.h>

extern GHashTable *document_table;
extern int next_document_id;
extern GQueue *lru_queue;

void updateLRU(int id);
void evictLRU(void);

#endif // DSERVER_H