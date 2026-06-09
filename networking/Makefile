# Makefile for the Networking Project

# Compiler and standard flags
CC = gcc
CFLAGS = -std=c99 -D_GNU_SOURCE -Wall -Wextra -Werror

# OpenSSL library for MD5 checksum
LIBS = -lcrypto

# Executable names
CLIENT = client
SERVER = server

# Default target: build both client and server
all: $(CLIENT) $(SERVER)

# Rule to build the client executable
$(CLIENT): client.c logger.c
	$(CC) $(CFLAGS) client.c logger.c -o $(CLIENT) $(LIBS)

# Rule to build the server executable
$(SERVER): server.c logger.c
	$(CC) $(CFLAGS) server.c logger.c -o $(SERVER) $(LIBS)

# Rule to clean up generated files
clean:
	rm -f $(CLIENT) $(SERVER) *.o *_log.txt

# Tells 'make' that 'all' and 'clean' are not actual files
.PHONY: all clean