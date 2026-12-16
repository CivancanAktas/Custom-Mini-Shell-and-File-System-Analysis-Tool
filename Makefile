CC = gcc
CFLAGS = -Wall -Wextra -Wpedantic -std=c11 -D_POSIX_C_SOURCE=200809L -Iinclude

SRCS = src/main.c src/shell.c src/redirection.c src/dir_manager.c src/file_ops.c
OBJS = $(SRCS:.c=.o)
TARGET = minishell

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS)

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

test: $(TARGET)
	sh tests/test_suite.sh

clean:
	rm -f $(OBJS) $(TARGET)