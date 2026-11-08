#include "../include/driver_loader.h"

static pcb_t driver_pcb;

static void* memcpy_local(void* dst, const void* src, uint64_t n) {
    uint8_t* d = (uint8_t*)dst;
    const uint8_t* s = (const uint8_t*)src;
    while (n--) *d++ = *s++;
    return dst;
}

int driver_load(uint64_t src_addr, uint64_t size) {
    if (!src_addr || !size || size > 0x100000) return -1;

    for (uint64_t offset = 0; offset < size; offset += DRIVER_PAGE_SIZE) {
        if (address_map(DRIVER_BASE + offset, DRIVER_BASE + offset,
                        DRIVER_PAGE_FLAGS) != 0)
            return -1;
    }

    uint64_t copied = 0;
    while (copied < size) {
        uint64_t current_src = src_addr + copied;
        uint64_t source_page = current_src & ~((uint64_t)DRIVER_PAGE_SIZE - 1);
        uint64_t source_offset = current_src - source_page;
        uint64_t chunk_size = DRIVER_PAGE_SIZE - source_offset;
        if (chunk_size > size - copied)
            chunk_size = size - copied;

        if (address_map(DRIVER_SOURCE_WINDOW, source_page,
                        DRIVER_SOURCE_FLAGS) != 0)
            return -1;
        memcpy_local((void*)(DRIVER_BASE + copied),
                     (const void*)(DRIVER_SOURCE_WINDOW + source_offset),
                     chunk_size);
        copied += chunk_size;
    }
    return 0;
}

pcb_t* driver_prepare_pcb(service_id_t id, const char* name, uint64_t entry_point) {
    driver_pcb.pid         = id;
    driver_pcb.state       = PROC_READY;
    driver_pcb.entry       = entry_point;
    driver_pcb.stack_top   = DRIVER_STACK_TOP;

    uint8_t* p = (uint8_t*)&driver_pcb.ctx;
    for (uint64_t i = 0; i < sizeof(cpu_context_t); i++) p[i] = 0;

    driver_pcb.ctx.rip    = entry_point;
    driver_pcb.ctx.rsp    = DRIVER_STACK_TOP;
    driver_pcb.ctx.rflags = 0x202; 

    int i = 0;
    while (name[i] && i < 31) {
        driver_pcb.name[i] = name[i];
        i++;
    }
    driver_pcb.name[i] = '\0';

    return &driver_pcb;
}

int driver_launch(pcb_t* pcb) {
    if (!pcb)
        return -1;
    pcb->state = PROC_RUNNING;
    long result;
    __asm__ volatile (
        "syscall\n\t"
        : "=a" (result)
        : "0" ((long)SYS_THREAD_CREATE),
          "D" (pcb->ctx.rip),
                    "S" (pcb->ctx.rsp),
          "d" (0)
        : "rcx", "r11", "memory"
    );
    return (int)result;
}
