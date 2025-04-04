CC = gcc
CFLAGS = -Wall -Iinclude -Iinclude/client -Iinclude/server -Iinclude/common
CLIENT_SRC = src/client/dclient.c src/common/utils.c
SERVER_SRC = src/server/dserver.c src/common/utils.c src/main.c
CLIENT_OBJ = $(CLIENT_SRC:.c=.o)
SERVER_OBJ = $(SERVER_SRC:.c=.o)
CLIENT_EXEC = dclient
SERVER_EXEC = dserver

all: $(CLIENT_EXEC) $(SERVER_EXEC)

$(CLIENT_EXEC): $(CLIENT_OBJ)
	$(CC) -o $@ $^

$(SERVER_EXEC): $(SERVER_OBJ)
	$(CC) -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(CLIENT_OBJ) $(SERVER_OBJ) $(CLIENT_EXEC) $(SERVER_EXEC)