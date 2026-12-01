##############################################################################
# Makefile - Software Update Framework
#
# Usage:
#   make          -> build both server and client
#   make server   -> build only the server
#   make client   -> build only the client
#   make clean    -> remove compiled files
#   make debug    -> build with -g flag (for gdb debugging)
#
# Run with:
#   ./server config/server_config.txt
#   ./client config/client_config.txt
##############################################################################

# ---- Compiler and flags ----
CC      = gcc
CFLAGS  = -Wall -Wextra -O2

# -I tells the compiler where to find the .h header files
INCDIR  = -Iinclude

# Debug build: -g includes debug symbols for gdb
# Professor says: "compile using the -g option of the gcc"
DFLAGS  = -Wall -g $(INCDIR)

# Source and include directories
SRCDIR  = src
INCPATH = include

# ---- Libraries ----
# -lpthread : POSIX threads
# -lGL      : OpenGL
# -lGLU     : OpenGL Utility
# -lglut    : GLUT window toolkit
# -lm       : Math library
LIBS    = -lpthread -lGL -lGLU -lglut -lm

# ---- Source files ----
SERVER_SRCS = $(SRCDIR)/server.c    \
              $(SRCDIR)/network.c   \
              $(SRCDIR)/threads.c   \
              $(SRCDIR)/logs.c      \
              $(SRCDIR)/utils.c     \
              $(SRCDIR)/graphics.c

CLIENT_SRCS = $(SRCDIR)/client.c    \
              $(SRCDIR)/network.c   \
              $(SRCDIR)/logs.c      \
              $(SRCDIR)/utils.c

# ---- Default target ----
all: server client
	@echo ""
	@echo "Build complete!"
	@echo "  Run server: ./server config/server_config.txt"
	@echo "  Run client: ./client config/client_config.txt"

# ---- Build server ----
server: $(SERVER_SRCS)
	$(CC) $(CFLAGS) $(INCDIR) -o server $(SERVER_SRCS) $(LIBS)
	@echo "Server built: ./server"

# ---- Build client ----
client: $(CLIENT_SRCS)
	$(CC) $(CFLAGS) $(INCDIR) -o client $(CLIENT_SRCS) $(LIBS)
	@echo "Client built: ./client"

# ---- Debug build (with -g for gdb) ----
debug: $(SERVER_SRCS) $(CLIENT_SRCS)
	$(CC) $(DFLAGS) -o server_dbg $(SERVER_SRCS) $(LIBS)
	$(CC) $(DFLAGS) -o client_dbg $(CLIENT_SRCS) $(LIBS)
	@echo "Debug builds ready: ./server_dbg  ./client_dbg"
	@echo "Debug with: gdb ./server_dbg"

# ---- Clean ----
clean:
	rm -f server client server_dbg client_dbg
	@echo "Cleaned."

# ---- Help ----
help:
	@echo "Targets: all | server | client | debug | clean | help"

.PHONY: all server client debug clean help