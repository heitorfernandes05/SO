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
// Declaração de funções
void saveMetadataToDisk();
void loadMetadataFromDisk();

#endif // METADATA_H