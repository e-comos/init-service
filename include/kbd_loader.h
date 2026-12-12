#ifndef KBD_LOADER_H
#define KBD_LOADER_H

#include "ecomos_types.h"
#include "syscalls.h"

/* Keyboard driver is a separate module from the display driver. */
#define KBD_BASE            ECOMOS_KBD_BASE
#define KBD_PAGE_SIZE       0x1000ULL
#define KBD_PAGE_FLAGS      0x7
#define KBD_SOURCE_WINDOW   ECOMOS_SERVICE_SOURCE_WINDOW
#define KBD_SOURCE_FLAGS    0x5
#define KBD_STACK_TOP       ECOMOS_KBD_STACK_TOP
#define KBD_STACK_BASE      ECOMOS_KBD_STACK_BASE

int kbd_load(uint64_t src_addr, uint64_t size);
pcb_t* kbd_prepare_pcb(void);
int kbd_launch(pcb_t* pcb);

#endif
