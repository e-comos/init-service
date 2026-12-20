# ============================================================================
# init-service Makefile
# init-service: freestanding 64-bit flat binary loaded at 0x400000
# ============================================================================

CC      = x86_64-elf-gcc
AS      = nasm
LD      = x86_64-elf-ld
OBJCOPY = x86_64-elf-objcopy

ARCH = x86_64
BITS = 64

TARGET       = init.bin
TARGET_ELF   = init.elf

SRCDIR  = src
INCDIR  = include
TESTDIR = tests
OBJDIR  = build
ECLIB_INCLUDE ?= ../ECLib/include
SYSCONTROL_INCLUDE ?= ../Documents/syscontrol/include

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
    -I$(ECLIB_INCLUDE) \
    -I$(SYSCONTROL_INCLUDE) \
    -g \
    -O2 \
    -Wall \
    -Wextra

ASFLAGS  = -f elf64
LDFLAGS  = -m elf_$(ARCH) -nostdlib -T link.ld

# ============================================================================
# Build targets
# ============================================================================
.PHONY: all clean tests

all: $(OBJDIR) $(TARGET)

# ---- init-service flat binary ----
$(TARGET): $(TARGET_ELF)
	@echo "[OBJCOPY] Creating flat binary: $@"
	@$(OBJCOPY) -O binary $< $@
	@echo "[INFO] Binary size:" `wc -c < $@` "bytes"

$(TARGET_ELF): $(INIT_OBJS) link.ld
	@echo "[LD] Linking: $@"
	@$(LD) $(LDFLAGS) -o $@ $(INIT_OBJS)

# ---- Compile rules ----
$(OBJDIR):
	@mkdir -p $(OBJDIR)

$(OBJDIR)/%.o: $(SRCDIR)/%.c
	@echo "[CC] $<"
	@$(CC) $(INIT_CFLAGS) -c $< -o $@

$(OBJDIR)/%.o: $(SRCDIR)/%.asm
	@echo "[AS] $<"
	@$(AS) $(ASFLAGS) $< -o $@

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
	@rm -rf $(OBJDIR) $(TARGET) $(TARGET_ELF) \
		$(TESTDIR)/simple_test $(TESTDIR)/test_animation $(TESTDIR)/whistler_test
