#ifndef DRIVER_LOADER_H
#define DRIVER_LOADER_H

#include "ecomos_types.h"
#include "syscalls.h"

#define DRIVER_BASE       0x700000
#define DRIVER_PAGE_SIZE  0x1000
#define DRIVER_PAGE_FLAGS 0x7
#define DRIVER_SOURCE_WINDOW 0x8FF000
#define DRIVER_SOURCE_FLAGS  0x5
#define DRIVER_STACK_TOP  (DRIVER_BASE + 0x100000)

int driver_load(uint64_t src_addr, uint64_t size);
pcb_t* driver_prepare_pcb(service_id_t id, const char* name, uint64_t entry_point);
int driver_launch(pcb_t* pcb);

#endif
