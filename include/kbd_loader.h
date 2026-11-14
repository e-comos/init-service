#ifndef KBD_LOADER_H
#define KBD_LOADER_H

#include "ecomos_types.h"
#include "syscalls.h"

/* Keyboard driver is a separate module from the display driver. */
#define KBD_BASE            0x800000ULL
#define KBD_PAGE_SIZE       0x1000ULL
#define KBD_PAGE_FLAGS      0x7
#define KBD_SOURCE_WINDOW   0x8F0000ULL
#define KBD_SOURCE_FLAGS    0x5
#define KBD_STACK_TOP       0x8FF000ULL
#define KBD_STACK_BASE      0x8F8000ULL  /* 7 pages: 28 KB */

int kbd_load(uint64_t src_addr, uint64_t size);
pcb_t* kbd_prepare_pcb(void);
int kbd_launch(pcb_t* pcb);

#endif
