#ifndef METADATA_H
#define METADATA_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <glib.h>
#include "server/dserver.h"
#include "server/document.h"
#include "common/utils.h"
#include "config.h"
#include <sys/stat.h>

struct document; 

// Declaração de funções
void appendMetadata(const struct document *d);
void reorderMetadataFile(); 
void saveMetadataToDisk();
void loadMetadataFromDisk();
int removeMetadataEntry(int id);


#endif // METADATA_H