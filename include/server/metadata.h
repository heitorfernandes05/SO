#ifndef SERVER_METADATA_H
#define SERVER_METADATA_H

#include "server/document.h"

struct document;

// Save and load metadata for cached documents
void saveMetadataToDisk();
void loadMetadataFromDisk();

// Append a document's metadata to disk (used on eviction/remove)
void appendMetadata(const struct document *d);

// Load a document from metadata file
int loadDocumentFromMetadata(int id);

#endif // SERVER_METADATA_H