#ifndef CONFIG_H
#define CONFIG_H

#define BASE_DIR "/var/documents/" // Base directory for document storage
#define PIPE_NAME "/tmp/document_pipe" // Named pipe for client-server communication
#define RESPONSE_PIPE "/tmp/response_pipe" // Named pipe for server-client responses
#define MAX_CACHE_SIZE 100 // Maximum number of documents in the cache

#endif // CONFIG_H