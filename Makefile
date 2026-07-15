# Compiler and flags
CC = gcc
CFLAGS = -Wall -Wextra -Iinclude -g -MMD -MP
LDFLAGS =

# Directories
INC_DIR = include
SRC_DIR = src
OBJ_DIR = obj
BIN_DIR = bin

# Component specific source files
CLIENT_SRCS = $(wildcard $(SRC_DIR)/client/*.c)
NS_SRCS = $(wildcard $(SRC_DIR)/nameserver/*.c)
SS_SRCS = $(wildcard $(SRC_DIR)/storage/*.c)

# Object files
CLIENT_OBJS = $(patsubst $(SRC_DIR)/client/%.c, $(OBJ_DIR)/client/%.o, $(CLIENT_SRCS))
NS_OBJS = $(patsubst $(SRC_DIR)/nameserver/%.c, $(OBJ_DIR)/nameserver/%.o, $(NS_SRCS))
SS_OBJS = $(patsubst $(SRC_DIR)/storage/%.c, $(OBJ_DIR)/storage/%.o, $(SS_SRCS))

# Targets
CLIENT_BIN = $(BIN_DIR)/client_app
NS_BIN = $(BIN_DIR)/name_server
SS_BIN = $(BIN_DIR)/storage_server

# All dependencies
DEPS = $(CLIENT_OBJS:.o=.d) $(NS_OBJS:.o=.d) $(SS_OBJS:.o=.d)

.PHONY: all clean client nameserver storage_server dirs

# Default target
all: dirs client nameserver storage_server

# Build directories
dirs:
	@mkdir -p $(OBJ_DIR)/client
	@mkdir -p $(OBJ_DIR)/nameserver
	@mkdir -p $(OBJ_DIR)/storage
	@mkdir -p $(BIN_DIR)

# Client build
client: $(CLIENT_BIN)

$(CLIENT_BIN): $(CLIENT_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(OBJ_DIR)/client/%.o: $(SRC_DIR)/client/%.c
	$(CC) $(CFLAGS) -c -o $@ $<

# Name Server build
nameserver: $(NS_BIN)

$(NS_BIN): $(NS_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(OBJ_DIR)/nameserver/%.o: $(SRC_DIR)/nameserver/%.c
	$(CC) $(CFLAGS) -c -o $@ $<

# Storage Server build
storage_server: $(SS_BIN)

$(SS_BIN): $(SS_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(OBJ_DIR)/storage/%.o: $(SRC_DIR)/storage/%.c
	$(CC) $(CFLAGS) -c -o $@ $<

# Clean
clean:
	rm -rf $(OBJ_DIR) $(BIN_DIR) *.log files/

# Include auto-generated dependencies
-include $(DEPS)
