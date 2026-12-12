# ============================================================================
# init-service Makefile
# init-service: freestanding 64-bit flat binary loaded at 0x400000
# ebts:         separate binary loaded at runtime to 0x500000
# drivers:      separate Multiboot modules loaded by init-service
# ============================================================================

CC      = x86_64-elf-gcc
AS      = nasm
LD      = x86_64-elf-ld
OBJCOPY = x86_64-elf-objcopy
AR      = x86_64-elf-ar

ARCH = x86_64
BITS = 64

TARGET       = init.bin
TARGET_ELF   = init.elf
EBTS_BIN     = ebts.bin
EBTS_ELF     = ebts.elf
VGA_BIN      = $(OBJDIR)/vga.bin
KBD_BIN      = $(OBJDIR)/kbd.bin
ATA_BIN      = $(OBJDIR)/ata.bin
FS_BIN       = $(OBJDIR)/fs.bin

SRCDIR  = src
INCDIR  = include
TESTDIR = tests
OBJDIR  = build
EBTS_DIR    = ../ebts
DRIVER_ROOT = ../driver
VGA_DIR     = $(DRIVER_ROOT)/vga
KBD_DIR     = $(DRIVER_ROOT)/kbd
ATA_DIR     = $(DRIVER_ROOT)/ata
FS_DIR      = ../Documents/fs
ECLIB_DIR   = ../ECLib
ISO_BOOT_DIR = ../kernel/iso/boot

# ============================================================================
# init-service sources (freestanding, no stdlib)
# ============================================================================
INIT_C_SRCS = \
    $(SRCDIR)/init.c \
    $(SRCDIR)/init_entry.c \
    $(SRCDIR)/syscalls.c \
    $(SRCDIR)/ebts_loader.c \
    $(SRCDIR)/driver_loader.c \
    $(SRCDIR)/kbd_loader.c \
    $(SRCDIR)/service_loader.c \
    $(SRCDIR)/boot_animation.c \
    $(SRCDIR)/boot_splash.c

INIT_ASM_SRCS = $(SRCDIR)/start.asm

INIT_OBJS = \
    $(OBJDIR)/init.o \
    $(OBJDIR)/init_entry.o \
    $(OBJDIR)/syscalls.o \
    $(OBJDIR)/ebts_loader.o \
    $(OBJDIR)/driver_loader.o \
    $(OBJDIR)/kbd_loader.o \
    $(OBJDIR)/service_loader.o \
    $(OBJDIR)/boot_animation.o \
    $(OBJDIR)/boot_splash.o \
    $(OBJDIR)/start.o

INIT_CFLAGS = \
    -m$(BITS) \
    -nostdlib \
    -nostdinc \
    -ffreestanding \
    -fno-builtin \
    -fno-stack-protector \
    -mcmodel=kernel \
    -mno-red-zone \
    -I$(INCDIR) \
    -I../ECLib/include \
    -g \
    -O2 \
    -Wall \
    -Wextra

ASFLAGS  = -f elf64
LDFLAGS  = -m elf_$(ARCH) -nostdlib -T link.ld

# ============================================================================
# EBTS sources (normal C, builds as separate binary at 0x500000)
# ============================================================================
EBTS_C_SRCS = \
    $(EBTS_DIR)/src/main.c \
    $(EBTS_DIR)/src/shell/shell.c \
    $(EBTS_DIR)/src/shell/command.c \
    $(EBTS_DIR)/src/shell/user.c \
    $(EBTS_DIR)/src/shell/commandbox.c \
    $(EBTS_DIR)/src/shell/console.c \
    $(EBTS_DIR)/src/shell/prompt.c \
    $(EBTS_DIR)/src/utils/memory.c \
    $(EBTS_DIR)/src/utils/string.c \
    $(EBTS_DIR)/src/utils/heap.c

EBTS_OBJS = \
    $(OBJDIR)/ebts_start.o \
    $(OBJDIR)/ebts_main.o \
    $(OBJDIR)/ebts_shell.o \
    $(OBJDIR)/ebts_command.o \
    $(OBJDIR)/ebts_user.o \
    $(OBJDIR)/ebts_commandbox.o \
    $(OBJDIR)/ebts_console.o \
    $(OBJDIR)/ebts_prompt.o \
    $(OBJDIR)/ebts_memory.o \
    $(OBJDIR)/ebts_string.o \
    $(OBJDIR)/ebts_heap.o

EBTS_CFLAGS = \
    -Wall \
    -Wextra \
    -std=c99 \
    -O2 \
    -DECOMOS_BUILD \
    -ffreestanding \
    -fno-builtin \
    -fno-pie \
    -fno-stack-protector \
    -mno-red-zone \
    -I$(INCDIR) \
    -I../ECLib/include \
    -include $(EBTS_DIR)/src/compat.h

EBTS_LDFLAGS = -nostdlib -static -no-pie -Wl,-T,$(EBTS_DIR)/ebts.ld \
    -L$(ECLIB_DIR)/lib

# ============================================================================
# Build targets
# ============================================================================
.PHONY: all clean tests ebts drivers eclib kernel-payload image-modules

all: $(OBJDIR) $(TARGET) $(EBTS_BIN) drivers

ebts: $(OBJDIR) $(EBTS_BIN)

drivers: $(VGA_BIN) $(KBD_BIN) $(ATA_BIN) $(FS_BIN)

kernel-payload: $(TARGET) $(EBTS_BIN)
	cp $(TARGET) ../kernel/payload/init.bin
	cp $(EBTS_BIN) ../kernel/payload/ebts.bin

image-modules: kernel-payload drivers
	mkdir -p $(ISO_BOOT_DIR)
	cp $(VGA_BIN) $(ISO_BOOT_DIR)/drivers.bin
	cp $(KBD_BIN) $(ISO_BOOT_DIR)/kbd.bin
	cp $(ATA_BIN) $(ISO_BOOT_DIR)/ata.bin
	cp $(FS_BIN) $(ISO_BOOT_DIR)/fs.bin

# ---- init-service flat binary ----
$(TARGET): $(TARGET_ELF)
	@echo "[OBJCOPY] Creating flat binary: $@"
	@$(OBJCOPY) -O binary $< $@
	@echo "[INFO] Binary size:" `wc -c < $@` "bytes"

$(TARGET_ELF): $(INIT_OBJS) link.ld
	@echo "[LD] Linking: $@"
	@$(LD) $(LDFLAGS) -o $@ $(INIT_OBJS)

# ---- EBTS standalone binary ----
$(EBTS_BIN): $(EBTS_ELF)
	@echo "[OBJCOPY] Creating EBTS flat binary: $@"
	@$(OBJCOPY) --set-section-flags .bss=alloc,load,contents -O binary $< $@
	@echo "[INFO] EBTS size:" `wc -c < $@` "bytes"

$(EBTS_ELF): $(EBTS_OBJS) $(EBTS_DIR)/ebts.ld
	@echo "[LD] Linking EBTS: $@"
	@$(CC) $(EBTS_LDFLAGS) -o $@ $(EBTS_OBJS) -leclib

# ---- Compile rules ----
$(OBJDIR):
	@mkdir -p $(OBJDIR)

$(OBJDIR)/%.o: $(SRCDIR)/%.c
	@echo "[CC] $<"
	@$(CC) $(INIT_CFLAGS) -c $< -o $@

$(OBJDIR)/%.o: $(SRCDIR)/%.asm
	@echo "[AS] $<"
	@$(AS) $(ASFLAGS) $< -o $@

$(OBJDIR)/ebts_main.o: $(EBTS_DIR)/src/main.c
	@echo "[CC] $<"
	@$(CC) $(EBTS_CFLAGS) -c $< -o $@

$(OBJDIR)/ebts_shell.o: $(EBTS_DIR)/src/shell/shell.c
	@echo "[CC] $<"
	@$(CC) $(EBTS_CFLAGS) -c $< -o $@

$(OBJDIR)/ebts_command.o: $(EBTS_DIR)/src/shell/command.c
	@echo "[CC] $<"
	@$(CC) $(EBTS_CFLAGS) -c $< -o $@

$(OBJDIR)/ebts_user.o: $(EBTS_DIR)/src/shell/user.c
	@echo "[CC] $<"
	@$(CC) $(EBTS_CFLAGS) -c $< -o $@

$(OBJDIR)/ebts_commandbox.o: $(EBTS_DIR)/src/shell/commandbox.c
	@echo "[CC] $<"
	@$(CC) $(EBTS_CFLAGS) -c $< -o $@

$(OBJDIR)/ebts_console.o: $(EBTS_DIR)/src/shell/console.c
	@echo "[CC] $<"
	@$(CC) $(EBTS_CFLAGS) -c $< -o $@

$(OBJDIR)/ebts_prompt.o: $(EBTS_DIR)/src/shell/prompt.c
	@echo "[CC] $<"
	@$(CC) $(EBTS_CFLAGS) -c $< -o $@

$(OBJDIR)/ebts_memory.o: $(EBTS_DIR)/src/utils/memory.c
	@echo "[CC] $<"
	@$(CC) $(EBTS_CFLAGS) -c $< -o $@

$(OBJDIR)/ebts_string.o: $(EBTS_DIR)/src/utils/string.c
	@echo "[CC] $<"
	@$(CC) $(EBTS_CFLAGS) -c $< -o $@

$(OBJDIR)/ebts_heap.o: $(EBTS_DIR)/src/utils/heap.c
	@echo "[CC] $<"
	@$(CC) $(EBTS_CFLAGS) -c $< -o $@

$(OBJDIR)/ebts_start.o: $(EBTS_DIR)/src/start.S
	@echo "[AS] $<"
	@$(CC) -m64 -ffreestanding -fno-pie -mno-red-zone -c $< -o $@

eclib:
	$(MAKE) -C $(ECLIB_DIR) CC=$(CC) AR=$(AR) \
		CFLAGS="-O2 -Wall -Wextra -ffreestanding -fno-builtin -fno-pie -fno-stack-protector -mno-red-zone -Iinclude" static

$(VGA_BIN): eclib | $(OBJDIR)
	$(MAKE) -C $(VGA_DIR) ECLIB_INCLUDE=../../ECLib/include \
		ECLIB_LIB=../../ECLib/lib
	cp $(VGA_DIR)/drivers.bin $@

$(KBD_BIN): eclib | $(OBJDIR)
	$(MAKE) -C $(KBD_DIR) ECLIB_INCLUDE=../../ECLib/include \
		ECLIB_LIB=../../ECLib/lib
	cp $(KBD_DIR)/kbd.bin $@

$(ATA_BIN): eclib | $(OBJDIR)
	$(MAKE) -C $(ATA_DIR) ECLIB_INCLUDE=../../ECLib/include \
		ECLIB_LIB=../../ECLib/lib
	cp $(ATA_DIR)/ata.bin $@

$(FS_BIN): eclib | $(OBJDIR)
	$(MAKE) -C $(FS_DIR) ECLIB_INCLUDE=../../ECLib/include \
		ECLIB_LIB=../../ECLib/lib
	cp $(FS_DIR)/fs_server.bin $@

# ---- Tests ----
tests: $(TESTDIR)/simple_test $(TESTDIR)/test_animation $(TESTDIR)/whistler_test

$(TESTDIR)/simple_test: $(TESTDIR)/simple_test.c
	@gcc $< -o $@

$(TESTDIR)/test_animation: $(TESTDIR)/test_animation.c
	@gcc $< -o $@

$(TESTDIR)/whistler_test: $(TESTDIR)/whistler_test.c
	@gcc $< -o $@

# ---- Clean ----
clean:
	@echo "[CLEAN] Removing build files"
	@rm -rf $(OBJDIR) $(TARGET) $(TARGET_ELF) $(EBTS_BIN) $(EBTS_ELF) \
		$(VGA_BIN) $(KBD_BIN) $(ATA_BIN) $(FS_BIN) \
		$(TESTDIR)/simple_test $(TESTDIR)/test_animation $(TESTDIR)/whistler_test
