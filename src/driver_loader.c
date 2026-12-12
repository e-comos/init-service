#include "../include/driver_loader.h"
#include "../include/service_loader.h"

static pcb_t driver_pcb;

int driver_load(uint64_t src_addr, uint64_t size) {
    return service_load_image(src_addr, size, DRIVER_BASE, DRIVER_STACK_BASE,
                              DRIVER_STACK_TOP);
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

int driver_launch(pcb_t* pcb, uint32_t io_capabilities) {
    if (!pcb)
        return -1;
    pcb->state = PROC_RUNNING;
    return service_start(pcb->ctx.rip, pcb->ctx.rsp, io_capabilities);
}
