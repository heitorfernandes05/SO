CC       = gcc
CFLAGS   = -Wall -Iinclude -Iinclude/client -Iinclude/server -Iinclude/common \
          -I/usr/include/glib-2.0 \
          -I/usr/lib/x86_64-linux-gnu/glib-2.0/include \
          -I/usr/lib64/glib-2.0/include
LDFLAGS  = -lglib-2.0

CLIENT_SRC   = src/client/dclient.c src/common/utils.c
SERVER_SRC   = src/server/dserver.c \
              src/server/server_handlers.c \
              src/server/document.c \
              src/server/metadata.c \
              src/common/utils.c

CLIENT_OBJ   = $(CLIENT_SRC:.c=.o)
SERVER_OBJ   = $(SERVER_SRC:.c=.o)

CLIENT_EXEC  = dclient
SERVER_EXEC  = dserver

.PHONY: all clean

all: $(CLIENT_EXEC) $(SERVER_EXEC)

$(CLIENT_EXEC): $(CLIENT_OBJ)
	$(CC) -o $@ $^ $(LDFLAGS)

$(SERVER_EXEC): $(SERVER_OBJ)
	$(CC) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	@echo "Cleaning objects, executables, and FIFOs…"
	rm -f $(CLIENT_OBJ) $(SERVER_OBJ) $(CLIENT_EXEC) $(SERVER_EXEC)
	rm -f fifo_server fifo_client_*
