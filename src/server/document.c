#include "server/document.h"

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

// Getter para o ID do documento
int getDocumentId(const struct document *doc) {
    return doc->id;
}

// Setter para o ID do documento
void setDocumentId(struct document *doc, int id) {
    doc->id = id;
}

// Getter para o título do documento
const char *getDocumentTitle(const struct document *doc) {
    return doc->title;
}

// Setter para o título do documento
void setDocumentTitle(struct document *doc, const char *title) {
    strncpy(doc->title, title, sizeof(doc->title) - 1);
    doc->title[sizeof(doc->title) - 1] = '\0'; // Garantir terminação nula
}

// Getter para os autores do documento
const char *getDocumentAuthors(const struct document *doc) {
    return doc->authors;
}

// Setter para os autores do documento
void setDocumentAuthors(struct document *doc, const char *authors) {
    strncpy(doc->authors, authors, sizeof(doc->authors) - 1);
    doc->authors[sizeof(doc->authors) - 1] = '\0'; // Garantir terminação nula
}

// Getter para o ano do documento
int getDocumentYear(const struct document *doc) {
    return doc->year;
}

// Setter para o ano do documento
void setDocumentYear(struct document *doc, int year) {
    doc->year = year;
}

// Getter para o caminho do documento
const char *getDocumentPath(const struct document *doc) {
    return doc->path;
}

// Setter para o caminho do documento
void setDocumentPath(struct document *doc, const char *path) {
    strncpy(doc->path, path, sizeof(doc->path) - 1);
    doc->path[sizeof(doc->path) - 1] = '\0'; // Garantir terminação nula
}


void indexDocument(const char *title, const char *authors, int year, const char *path) {
    if (g_hash_table_size(document_table) >= MAX_CACHE_SIZE) {
        printf("Cache size limit reached. Evicting an entry...\n");
        evictLRU(); // Evict the least recently used document
    }

    struct document *doc = createDocument(title, authors, year, path);
    int *key = malloc(sizeof(int));
    *key = doc->id;
    g_hash_table_insert(document_table, key, doc);

    updateLRU(doc->id); // Update the LRU queue

    printf("Document indexed: ID=%d, Title=%s, Authors=%s, Year=%d, Path=%s\n",
           doc->id, doc->title, doc->authors, doc->year, doc->path);

    printf("Current cache size: %d\n", g_hash_table_size(document_table));
}

void removeDocument(int id) {
    struct document *doc = g_hash_table_lookup(document_table, &id);
    if (doc) {
        // Persist the metadata to disk before removing it from the cache
        int fd = open("data/metadata.txt", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (fd != -1) {
            char buffer[512];
            int len = snprintf(buffer, sizeof(buffer), "%d;%s;%s;%d;%s\n",
                               doc->id, doc->title, doc->authors, doc->year, doc->path);
            write(fd, buffer, len);
            close(fd);
        }

        // Remove the document from the hash table
        g_hash_table_remove(document_table, &id);
        printf("Document with ID=%d removed successfully.\n", id);
        printf("Current cache size: %d\n", g_hash_table_size(document_table));
    } else {
        printf("Error: Document with ID=%d not found.\n", id);
    }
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
