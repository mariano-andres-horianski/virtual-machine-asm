CC       := gcc
CFLAGS   := -Wall -Wextra -Werror -fno-common -std=c11 -O2
CORE_SRC := maquina.c instrucciones.c disassembler.c disassemblerMV2.c
SRCS     := main.c $(CORE_SRC)
OBJS     := $(SRCS:.c=.o)
CORE_OBJ := $(CORE_SRC:.c=.o)

ifeq ($(OS),Windows_NT)
	TARGET      := vmx.exe
	TEST_TARGET := test_vm.exe
	RUN_TEST    := .\$(TEST_TARGET)
else
	TARGET      := vmx
	TEST_TARGET := test_vm
	RUN_TEST    := ./$(TEST_TARGET)
endif

.PHONY: all test clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c maquina.h
	$(CC) $(CFLAGS) -c $< -o $@

$(TEST_TARGET): tests/test_vm.c $(CORE_OBJ)
	$(CC) $(CFLAGS) -o $@ tests/test_vm.c $(CORE_OBJ)

test: $(TEST_TARGET)
	$(RUN_TEST)

clean:
	rm -f $(OBJS) $(TARGET) $(TEST_TARGET)
