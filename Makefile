CC=clang
CFLAGS=-Wall -Wextra -pedantic -g -fsanitize=address

TARGET=ghoshell_v2
SRCS=shell.c parser.c executor.c builtins.c 
OBJS=$(SRCS:.c=.o)

.PHONY: clean

$(TARGET):$(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $(TARGET)

%.o:%.c ghoshell_v2.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

