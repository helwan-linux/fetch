# helfetch - Helwan Linux system information tool
CC      ?= gcc
AS      := nasm
CFLAGS  ?= -O2
CFLAGS  += -Wall -Wextra -Wno-format-truncation -std=gnu11 -MMD -MP
ASFLAGS := -f elf64
LDFLAGS += -Wl,-z,relro,-z,now,-z,noexecstack

PREFIX  ?= /usr
DESTDIR ?=
TARGET  := helfetch

# Explicit lists: stray old files in the repo can never get linked in by accident.
C_SRC   := main.c render.c util.c os_info.c pkg_info.c cpu_info.c gpu_info.c \
           mem_info.c disk_info.c power_info.c
ASM_SRC := cpu_id.asm cpu_features.asm bus_info.asm

OBJ     := $(C_SRC:.c=.o) $(ASM_SRC:.asm=.asm.o)

MAKEFLAGS += -r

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
