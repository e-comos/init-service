#include "../include/ecomos_types.h"
#include "../include/syscalls.h"
#include "../include/ebts_loader.h"
#include "../include/boot_animation.h"
#include "../include/driver_loader.h"
#include "../include/kbd_loader.h"

#define MSG_SERVICE_REGISTER    1
#define MSG_SERVICE_LOOKUP      2
#define MSG_SERVICE_START       3
#define MSG_VGA_READY           4
#define MSG_VGA_FAILED          5

typedef struct {
    uint64_t ebts_src;
    uint64_t ebts_size;
    uint64_t driver_src;
    uint64_t driver_size;
    uint64_t kbd_src;
    uint64_t kbd_size;
    uint32_t flags;
    uint32_t pad;
} __attribute__((packed)) boot_info_t;

static service_t services[16];
static ipc_message_t ipc_receive_buffer;
static int service_count = 0;

static void handle_service_message(ipc_message_t* msg);

static int register_service(service_id_t id, process_id_t pid, const char* name) {
    if (service_count >= 16) return -1;
    service_t* s = &services[service_count++];
    s->id           = id;
    s->provider_pid = pid;
    s->capabilities = 0;
    int i = 0;
    while (name[i] && i < 31) { s->name[i] = name[i]; i++; }
    s->name[i] = '\0';
    return 0;
}

static void start_core_services(void) {
    static const struct { service_id_t id; const char* name; } core[] = {
        { SERVICE_MEMORY_MANAGER,  "memory_manager"  },
        { SERVICE_KEYBOARD_INPUT,  "keyboard_input"  },
        { SERVICE_FILE_SYSTEM,     "file_system"     },
    };

    for (int i = 0; i < 3; i++) {
        uint32_t id32 = (uint32_t)core[i].id;
        ipc_send_msg_msg(MSG_SERVICE_START, 0, (uint32_t)core[i].id,
                         sizeof(id32), &id32);
        register_service(core[i].id, core[i].id, core[i].name);
    }
}

static int start_vga_driver(const boot_info_t* binfo, uint32_t* vga_pid) {
    if (!binfo->driver_src || !binfo->driver_size ||
        driver_load(binfo->driver_src, binfo->driver_size) != 0)
        return -1;

    pcb_t* pcb = driver_prepare_pcb(SERVICE_VGA_DISPLAY, "vga_display",
                                    DRIVER_BASE);
    if (!pcb)
        return -1;
    int vga_tid = driver_launch(pcb);
    if (vga_tid < 0)
        return -1;

    for (;;) {
        if (ipc_receive_msg(&ipc_receive_buffer, -1) != 0)
            return -1;

        if (ipc_receive_buffer.type == MSG_SERVICE_REGISTER) {
            handle_service_message(&ipc_receive_buffer);
            continue;
        }

        if (ipc_receive_buffer.type == MSG_VGA_READY &&
            ipc_receive_buffer.source == (uint32_t)vga_tid) {
            int registered = 0;
            for (int i = 0; i < service_count; i++) {
                if (services[i].id == SERVICE_VGA_DISPLAY &&
                    services[i].provider_pid == ipc_receive_buffer.source) {
                    registered = 1;
                    break;
                }
            }
            if (!registered &&
                register_service(SERVICE_VGA_DISPLAY, vga_tid, "vga_display") != 0)
                return -1;
            *vga_pid = (uint32_t)vga_tid;
            return 0;
        }

        if (ipc_receive_buffer.type == MSG_VGA_FAILED &&
            ipc_receive_buffer.source == (uint32_t)vga_tid)
            return -1;

        handle_service_message(&ipc_receive_buffer);
    }
}

static void handle_service_message(ipc_message_t* msg) {
    switch (msg->type) {
        case MSG_SERVICE_LOOKUP: {
            if (msg->size < sizeof(service_id_t))
                break;
            service_id_t req = *((service_id_t*)msg->data);
            process_id_t resp = 0;
            for (int i = 0; i < service_count; i++) {
                if (services[i].id == req) {
                    resp = services[i].provider_pid;
                    break;
                }
            }
            ipc_send_msg_msg(MSG_SERVICE_LOOKUP, 0, msg->source,
                             sizeof(resp), &resp);
            break;
        }
        case MSG_SERVICE_REGISTER: {
            if (msg->size < sizeof(uint32_t) + 1)
                break;
            service_id_t id = *((uint32_t*)msg->data);
            char* name = (char*)(msg->data + sizeof(uint32_t));
            register_service(id, msg->source, name);
            break;
        }
    }
}

int main(void) {
    boot_info_t* binfo = (boot_info_t*)SHARED_BASE;
    uint32_t vga_pid;
    if (start_vga_driver(binfo, &vga_pid) != 0)
        return -1;

    if (show_boot_animation(vga_pid) != 0)
        return -1;

    if (binfo->kbd_src && binfo->kbd_size &&
        kbd_load(binfo->kbd_src, binfo->kbd_size) == 0) {
        pcb_t* kpcb = kbd_prepare_pcb();
        if (kbd_launch(kpcb) < 0)
            ipc_send_msg_msg(MSG_VGA_FAILED, 0, 1, 0, 0);
    }

    start_core_services();

    if (binfo->ebts_src && binfo->ebts_size) {
        if (ebts_load(binfo->ebts_src, binfo->ebts_size) == 0) {
            register_service(SERVICE_SHELL, SERVICE_SHELL, "ebts_shell");
            pcb_t* pcb = ebts_prepare_pcb();
            ebts_launch(pcb); 
        }
    }

    while (1) {
        if (ipc_receive_msg(&ipc_receive_buffer, -1) == 0)
            handle_service_message(&ipc_receive_buffer);
    }

    return 0;
}
