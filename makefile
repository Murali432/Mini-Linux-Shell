# Compiler and flags
CC      = gcc
CFLAGS  = -Wall -Wextra -g

# Target executable
TARGET  = minishell

# Source and object files
SRCS    = main.c scan_input.c
OBJS    = $(SRCS:.c=.o)

# Default rule
all: $(TARGET)

# Link step
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $(TARGET)

# Compile step for each .c file
%.o: %.c main.h
	$(CC) $(CFLAGS) -c $< -o $@

# Clean build artifacts
clean:
	rm -f $(OBJS) $(TARGET)

# Convenience target to rebuild from scratch
rebuild: clean all
