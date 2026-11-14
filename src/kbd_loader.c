/*
 * Loads the PS/2 keyboard driver module into 0x800000 and starts it as a
 * separate user-space service (SERVICE_KEYBOARD_INPUT).  Same shape as
 * driver_loader.c, but its own address window so the two drivers are
 * independent binaries.
 */
#include "../include/kbd_loader.h"

static pcb_t kbd_pcb;

static void* memcpy_local(void* dst, const void* src, uint64_t n) {
    uint8_t* d = (uint8_t*)dst;
    const uint8_t* s = (const uint8_t*)src;
    while (n--) *d++ = *s++;
    return dst;
}

int kbd_load(uint64_t src_addr, uint64_t size) {
    if (!src_addr || !size || size > 0x100000) return -1;

    /* Destination pages: identity-mapped, same convention as driver_load(). */
    for (uint64_t off = 0; off < size; off += KBD_PAGE_SIZE) {
        if (address_map(KBD_BASE + off, KBD_BASE + off, KBD_PAGE_FLAGS) != 0)
            return -1;
    }

    /* Pre-map the driver's stack.  It has to be mapped eagerly: the driver
     * keeps an ipc_message_t (4120 bytes) in its frame, and a kernel-side
     * copy_to_user() that touches an unmapped page is fatal. */
    for (uint64_t va = KBD_STACK_BASE; va < KBD_STACK_TOP; va += KBD_PAGE_SIZE) {
        if (address_map(va, va, KBD_PAGE_FLAGS) != 0)
            return -1;
    }

    uint64_t copied = 0;
    while (copied < size) {
        uint64_t cur = src_addr + copied;
        uint64_t page = cur & ~(KBD_PAGE_SIZE - 1);
        uint64_t off = cur - page;
        uint64_t chunk = KBD_PAGE_SIZE - off;
        if (chunk > size - copied) chunk = size - copied;

        if (address_map(KBD_SOURCE_WINDOW, page, KBD_SOURCE_FLAGS) != 0)
            return -1;
        memcpy_local((void*)(KBD_BASE + copied),
                     (const void*)(KBD_SOURCE_WINDOW + off), chunk);
        copied += chunk;
    }
    return 0;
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
