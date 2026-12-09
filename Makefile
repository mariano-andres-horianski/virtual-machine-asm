CC     := gcc
CFLAGS := -Wall -Wextra -Werror -fno-common -std=c11 -O2
SRCS   := main.c maquina.c instrucciones.c disassembler.c disassemblerMV2.c
OBJS   := $(SRCS:.c=.o)

ifeq ($(OS),Windows_NT)
	TARGET := vmx.exe
else
	TARGET := vmx
endif

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c maquina.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)
