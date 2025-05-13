#include "server/document.h"
#include "server/metadata.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <glib.h>
#include <stdbool.h>

extern GHashTable *document_table;
extern GQueue *lru_queue;
extern GHashTable *persisted_ids;
extern int next_document_id;
extern void updateLRU(int id);
extern void evictLRU(void);

struct document {
    int id;
    char title[200];
    char authors[200];
    int year;
    char path[64];
};

struct document *createDocument(const char *title, const char *authors, int year, const char *path) {
    struct document *doc = malloc(sizeof(struct document));
    if (!doc) {
        perror("Failed to allocate memory for document");
        exit(EXIT_FAILURE);
    }
    doc->id = next_document_id++;
    strncpy(doc->title, title, sizeof(doc->title) - 1);
    doc->title[sizeof(doc->title) - 1] = '\0';
    strncpy(doc->authors, authors, sizeof(doc->authors) - 1);
    doc->authors[sizeof(doc->authors) - 1] = '\0';
    doc->year = year;
    strncpy(doc->path, path, sizeof(doc->path) - 1);
    doc->path[sizeof(doc->path) - 1] = '\0';
    return doc;
}

void destroyDocument(struct document *doc) {
    if (doc) {
        free(doc);
    }
}

void freeDocumentEntry(gpointer key, gpointer value, gpointer user_data) {
    destroyDocument((struct document *)value);
    free(key);
}

// Getter for document ID
int getDocumentId(const struct document *doc) {
    return doc->id;
}

// Setter for document ID
void setDocumentId(struct document *doc, int id) {
    doc->id = id;
    if (id >= next_document_id) {
        next_document_id = id + 1;
    }
}

// Getter for document title
const char *getDocumentTitle(const struct document *doc) {
    return doc->title;
}

// Setter for document title
void setDocumentTitle(struct document *doc, const char *title) {
    strncpy(doc->title, title, sizeof(doc->title) - 1);
    doc->title[sizeof(doc->title) - 1] = '\0';
}

// Getter for document authors
const char *getDocumentAuthors(const struct document *doc) {
    return doc->authors;
}

// Setter for document authors
void setDocumentAuthors(struct document *doc, const char *authors) {
    strncpy(doc->authors, authors, sizeof(doc->authors) - 1);
    doc->authors[sizeof(doc->authors) - 1] = '\0';
}

// Getter for document year
int getDocumentYear(const struct document *doc) {
    return doc->year;
}

// Setter for document year
void setDocumentYear(struct document *doc, int year) {
    doc->year = year;
}

// Getter for document path
const char *getDocumentPath(const struct document *doc) {
    return doc->path;
}

// Setter for document path
void setDocumentPath(struct document *doc, const char *path) {
    strncpy(doc->path, path, sizeof(doc->path) - 1);
    doc->path[sizeof(doc->path) - 1] = '\0';
}

void indexDocument(const char *title, const char *authors, int year, const char *path) {
    if (g_hash_table_size(document_table) >= MAX_CACHE_SIZE) {
        printf("Cache size limit reached. Evicting an entry...\n");
        evictLRU();
    }
    struct document *doc = createDocument(title, authors, year, path);
    int *key = malloc(sizeof(int));
    *key = doc->id;
    g_hash_table_insert(document_table, key, doc);
    updateLRU(doc->id);
    printf("Document indexed: ID=%d, Title=%s, Authors=%s, Year=%d, Path=%s\n",
           doc->id, doc->title, doc->authors, doc->year, doc->path);
    printf("Current cache size: %d\n", g_hash_table_size(document_table));
}

int removeDocument(int id) {
    // Check if document is in memory
    struct document *doc = g_hash_table_lookup(document_table, &id);
    bool doc_found_in_mem = (doc != NULL);
    // Check if document exists in metadata file if not in memory
    bool doc_found_in_file = false;
    if (!doc_found_in_mem) {
        // Search metadata file for an entry with the given id
        int fd = open("data/metadata.txt", O_RDONLY);
        if (fd != -1) {
            char buf[256];
            ssize_t bytes;
            char *line, *saveptr;
            while ((bytes = read(fd, buf, sizeof(buf) - 1)) > 0) {
                buf[bytes] = '\0';
                line = strtok_r(buf, "\n", &saveptr);
                while (line) {
                    int line_id = atoi(line);
                    if (line_id == id) {
                        doc_found_in_file = true;
                        break;
                    }
                    line = strtok_r(NULL, "\n", &saveptr);
                }
                if (doc_found_in_file) break;
            }
            close(fd);
        }
        if (!doc_found_in_file) {
            // Document not found anywhere
            printf("Error: Document with ID=%d not found.\n", id);
            return 0;
        }
    }
    // If document is in memory, remove it from memory structures
    if (doc_found_in_mem) {
        g_queue_remove(lru_queue, GINT_TO_POINTER(id));          // remove from LRU queue
        g_hash_table_remove(document_table, &id);                // remove from hash table (frees doc)
    }
    // Remove from persisted_ids if present
    if (g_hash_table_contains(persisted_ids, &id)) {
        g_hash_table_remove(persisted_ids, &id);
    }
    // Persist all current documents (except the removed one) and sort metadata
    saveMetadataToDisk();
    // Rewrite metadata file sorted by ID and compact IDs after removal
    int new_total = removeMetadataEntry(id);
    // Update in-memory documents' IDs and keys for those with ID > removed_id
    GHashTableIter iter;
    gpointer key, value;
    GPtrArray *to_update = g_ptr_array_new();
    g_hash_table_iter_init(&iter, document_table);
    while (g_hash_table_iter_next(&iter, &key, &value)) {
        int doc_id = *(int *)key;
        if (doc_id > id) {
            struct document *d = value;
            int old_id = doc_id;
            int new_id = doc_id - 1;
            // Store info for later update
            int *old_key_ptr = key;
            struct {
                int *old_key;
                struct document *doc;
                int old_id;
                int new_id;
            } *info = malloc(sizeof(*info));
            info->old_key = old_key_ptr;
            info->doc = d;
            info->old_id = old_id;
            info->new_id = new_id;
            g_ptr_array_add(to_update, info);
        }
    }
    // Apply updates to each collected document
    for (guint i = 0; i < to_update->len; ++i) {
        struct {
            int *old_key;
            struct document *doc;
            int old_id;
            int new_id;
        } *info = g_ptr_array_index(to_update, i);
        // Remove old entry without freeing the document
        g_hash_table_steal(document_table, info->old_key);
        free(info->old_key);
        // Update document's ID and reinsert with new key
        setDocumentId(info->doc, info->new_id);
        int *new_key_ptr = malloc(sizeof(int));
        *new_key_ptr = info->new_id;
        g_hash_table_insert(document_table, new_key_ptr, info->doc);
        // Update LRU queue entry
        GList *node = g_queue_find(lru_queue, GINT_TO_POINTER(info->old_id));
        if (node) {
            node->data = GINT_TO_POINTER(info->new_id);
        }
        free(info);
    }
    g_ptr_array_free(to_update, TRUE);
    // Rebuild persisted_ids for all current documents (all are now persisted)
    g_hash_table_remove_all(persisted_ids);
    GHashTableIter it2;
    gpointer k2, v2;
    g_hash_table_iter_init(&it2, document_table);
    while (g_hash_table_iter_next(&it2, &k2, &v2)) {
        int current_id = *(int *)k2;
        int *persist_key = malloc(sizeof(int));
        *persist_key = current_id;
        g_hash_table_insert(persisted_ids, persist_key, NULL);
    }
    // Update next_document_id to the next available ID
    if (new_total > 0) {
        next_document_id = new_total + 1;
    } else {
        next_document_id = 1;
    }
    printf("Document with ID=%d removed successfully.\n", id);
    return 1;
}

void queryDocument(int id) {
    struct document *doc = g_hash_table_lookup(document_table, &id);
    if (doc) {
        printf("Document found: ID=%d, Title=%s, Authors=%s, Year=%d, Path=%s\n",
               doc->id, doc->title, doc->authors, doc->year, doc->path);
    } else {
        printf("Error: Document with ID=%d not found.\n", id);
    }
}
