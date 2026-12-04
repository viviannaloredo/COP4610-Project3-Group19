SRC := src
OBJ := obj
BIN := bin
EXEC := $(BIN)/filesys
SRCS := $(wildcard $(SRC)/*.c)
OBJS := $(patsubst $(SRC)/%.c,$(OBJ)/%.o,$(SRCS))
HEADERS := $(wildcard include/*.h)
CC := gcc
CFLAGS := -g -Wall -Wextra -std=c99 -Iinclude
IMAGE ?= fat32.img

all: $(EXEC)

$(EXEC): $(OBJS) | $(BIN)
	$(CC) $(CFLAGS) $(OBJS) -o $@

$(OBJ)/%.o: $(SRC)/%.c $(HEADERS) | $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ) $(BIN):
	mkdir -p $@

run: $(EXEC)
	$(EXEC) "$(IMAGE)"

clean:
	rm -rf $(OBJ) $(BIN)

.PHONY: all run clean
