#ifndef SERVER_HANDLERS_H
#define SERVER_HANDLERS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <glib.h>
#include "server/dserver.h"
#include "server/document.h"
#include "server/metadata.h"
#include "common/utils.h"
#include "config.h"

void handleRequest( const char *request, char *response);
void processClientRequest();

#endif // SERVER_HANDLERS_H

