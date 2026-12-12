/*
 * Loads the PS/2 keyboard driver module into 0x800000 and starts it as a
 * separate user-space service (SERVICE_KEYBOARD_INPUT).  Same shape as
 * driver_loader.c, but its own address window so the two drivers are
 * independent binaries.
 */
#include "../include/kbd_loader.h"
#include "../include/service_loader.h"
#include <eclib/io_caps.h>

static pcb_t kbd_pcb;

int kbd_load(uint64_t src_addr, uint64_t size) {
    return service_load_image(src_addr, size, KBD_BASE, KBD_STACK_BASE,
                              KBD_STACK_TOP);
}

pcb_t* kbd_prepare_pcb(void) {
    kbd_pcb.pid       = SERVICE_KEYBOARD_INPUT;
    kbd_pcb.state     = PROC_READY;
    kbd_pcb.entry     = KBD_BASE;
    kbd_pcb.stack_top = KBD_STACK_TOP;

    uint8_t* p = (uint8_t*)&kbd_pcb.ctx;
    for (uint64_t i = 0; i < sizeof(cpu_context_t); i++) p[i] = 0;

    kbd_pcb.ctx.rip    = KBD_BASE;
    kbd_pcb.ctx.rsp    = KBD_STACK_TOP;
    kbd_pcb.ctx.rflags = 0x202;

    const char* name = "kbd";
    int i = 0;
    while (name[i] && i < 31) { kbd_pcb.name[i] = name[i]; i++; }
    kbd_pcb.name[i] = '\0';

    return &kbd_pcb;
}

int kbd_launch(pcb_t* pcb) {
    if (!pcb) return -1;
    pcb->state = PROC_RUNNING;
    return service_start(pcb->ctx.rip, pcb->ctx.rsp,
                         ECOMOS_IO_CAP_KEYBOARD);
}
