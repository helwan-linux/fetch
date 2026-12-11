# helfetch - Helwan Linux system information tool
CC      ?= gcc
AS      := nasm
CFLAGS  ?= -O2
CFLAGS  += -Wall -Wextra -Wno-format-truncation -std=gnu11 -D_FORTIFY_SOURCE=2 -fstack-protector-strong -MMD -MP
ASFLAGS := -f elf64
LDFLAGS += -Wl,-z,relro,-z,now,-z,noexecstack

PREFIX  ?= /usr
DESTDIR ?=
TARGET  := helfetch

C_SRC   := $(wildcard *.c)
ASM_SRC := $(wildcard *.asm)

OBJ     := $(C_SRC:.c=.o) $(ASM_SRC:.asm=.asm.o)

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(OBJ) $(LDFLAGS) -o $@

%.o: %.c helfetch.h
	$(CC) $(CFLAGS) -c $< -o $@

%.asm.o: %.asm
	@command -v $(AS) >/dev/null || { echo "error: nasm not found - install it (pacman -S nasm)"; exit 1; }
	$(AS) $(ASFLAGS) $< -o $@

run: $(TARGET)
	./$(TARGET) --full

install: $(TARGET)
	install -Dm755 $(TARGET) $(DESTDIR)$(PREFIX)/bin/$(TARGET)

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/$(TARGET)

clean:
	rm -f *.o *.d $(TARGET)

rebuild: clean all

-include $(C_SRC:.c=.d)
.PHONY: all run install uninstall clean rebuild
