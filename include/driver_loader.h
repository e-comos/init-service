#ifndef DRIVER_LOADER_H
#define DRIVER_LOADER_H

#include "ecomos_types.h"
#include "syscalls.h"

#define DRIVER_BASE       ECOMOS_VGA_BASE
#define DRIVER_PAGE_SIZE  0x1000
#define DRIVER_PAGE_FLAGS 0x7
#define DRIVER_SOURCE_WINDOW ECOMOS_SERVICE_SOURCE_WINDOW
#define DRIVER_SOURCE_FLAGS  0x5
#define DRIVER_STACK_BASE ECOMOS_VGA_STACK_BASE
#define DRIVER_STACK_TOP  ECOMOS_VGA_STACK_TOP

int driver_load(uint64_t src_addr, uint64_t size);
pcb_t* driver_prepare_pcb(service_id_t id, const char* name, uint64_t entry_point);
int driver_launch(pcb_t* pcb, uint32_t io_capabilities);

#endif
