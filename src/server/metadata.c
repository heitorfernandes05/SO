#include "server/metadata.h"


void saveMetadataToDisk() {
    int fd = open("data/metadata.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd == -1) {
        perror("Failed to open metadata file for writing");
        return;
    }

    GHashTableIter iter;
    gpointer key, value;
    g_hash_table_iter_init(&iter, document_table);

    char buffer[512];
    while (g_hash_table_iter_next(&iter, &key, &value)) {
        struct document *doc = (struct document *)value;

        // Format the metadata as a string using getters
        int len = snprintf(buffer, sizeof(buffer), "%d;%s;%s;%d;%s\n",
                           getDocumentId(doc), getDocumentTitle(doc), getDocumentAuthors(doc),
                           getDocumentYear(doc), getDocumentPath(doc));

        // Write the metadata to the file
        if (write(fd, buffer, len) == -1) {
            perror("Failed to write to metadata file");
            close(fd);
            return;
        }
    }

    close(fd);
}

void loadMetadataFromDisk() {
    int fd = open("data/metadata.txt", O_RDONLY);
    if (fd == -1) {
        perror("Failed to open metadata file for reading");
        return;
    }

    char buffer[1024];
    ssize_t bytesRead;
    char *line, *saveptr;

    while ((bytesRead = read(fd, buffer, sizeof(buffer) - 1)) > 0) {
        buffer[bytesRead] = '\0'; // Null-terminate the buffer

        line = strtok_r(buffer, "\n", &saveptr);
        while (line != NULL) {
            int id, year;
            char title[200], authors[200], path[64];

            sscanf(line, "%d;%199[^;];%199[^;];%d;%63[^\n]", &id, title, authors, &year, path);

            struct document *doc = createDocument(title, authors, year, path);
            setDocumentId(doc, id); // Preserve the original ID
            int *key = malloc(sizeof(int));
            *key = getDocumentId(doc); // Use getter to retrieve the ID
            g_hash_table_insert(document_table, key, doc);

            // Add the document to the LRU queue using the getter
            updateLRU(getDocumentId(doc));

            line = strtok_r(NULL, "\n", &saveptr);
        }
    }

    if (bytesRead == -1) {
        perror("Failed to read from metadata file");
    }

    close(fd);

    printf("Current cache size after loading from disk: %d\n", g_hash_table_size(document_table));
}