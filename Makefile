# Makefile for spc2_pack 

CC = gcc
CFLAGS = -Wall -Wextra -O2 -Wno-format-truncation
LDFLAGS =

SRCS = spc2_pack.c spc_load.c spc2_write.c sha1.c
OBJS = $(SRCS:.c=.o)
TARGET = spc2_pack

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $(OBJS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
