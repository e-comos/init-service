#include "../include/boot_animation.h"
#include "../include/driver_loader.h"
#include "../include/ebts_loader.h"
#include "../include/ecomos_types.h"
#include "../include/kbd_loader.h"
#include "../include/service_loader.h"
#include "../include/syscalls.h"
#include <eclib/io_caps.h>
#include <eclib/service_protocol.h>
#include <eclib/ula.h>
#include <syscontrol_protocol.h>

#define SERVICE_LIMIT 16
#define PROFILE_LIMIT 64
#define SYSCONTROL_BASE 0xB00000ULL
#define SYSCONTROL_STACK_TOP 0xBF0000ULL
#define SYSCONTROL_STACK_BASE (SYSCONTROL_STACK_TOP - ECOMOS_SERVICE_STACK_SIZE)
#define MSG_VGA_FAILED MSG_SERVICE_FAILED

typedef struct {
	uint32_t thread_id;
	uint32_t level;
	uint32_t io_flags;
	uint32_t service_id;
} thread_profile_t;

static service_t services[SERVICE_LIMIT];
static thread_profile_t profiles[PROFILE_LIMIT];
static ipc_message_t ipc_receive_buffer;
static int service_count;
static int display_ready;
static uint32_t syscontrol_thread;
static uint32_t syscontrol_sequence;
static const char* pending_syscontrol_message;
static uint8_t pending_syscontrol_color;

static void copy_bytes(void* destination, const void* source, uint32_t size) {
	uint8_t* out = destination;
	const uint8_t* in = source;
	while (size--)
		*out++ = *in++;
}

static int find_service(service_id_t id) {
	for (int i = 0; i < service_count; i++)
		if (services[i].id == id)
			return i;
	return -1;
}

static void set_profile(uint32_t thread_id, uint32_t level, uint32_t io_flags,
                        uint32_t service_id) {
	int free_slot = -1;
	for (int i = 0; i < PROFILE_LIMIT; i++) {
		if (profiles[i].thread_id == thread_id) {
			profiles[i].level = level;
			profiles[i].io_flags = io_flags;
			profiles[i].service_id = service_id;
			return;
		}
		if (!profiles[i].thread_id && free_slot < 0)
			free_slot = i;
	}
	if (free_slot >= 0) {
		profiles[free_slot].thread_id = thread_id;
		profiles[free_slot].level = level;
		profiles[free_slot].io_flags = io_flags;
		profiles[free_slot].service_id = service_id;
	}
}

static void report_syscontrol_status(const char* message, uint8_t color) {
	pending_syscontrol_message = message;
	pending_syscontrol_color = color;
	if (!display_ready)
		return;

	print_centered(pending_syscontrol_message, 23, pending_syscontrol_color);
	pending_syscontrol_message = 0;
}

static void flush_syscontrol_status(void) {
	if (!display_ready || !pending_syscontrol_message)
		return;

	print_centered(pending_syscontrol_message, 23, pending_syscontrol_color);
	pending_syscontrol_message = 0;
}

static thread_profile_t get_profile(uint32_t thread_id) {
	for (int i = 0; i < PROFILE_LIMIT; i++)
		if (profiles[i].thread_id == thread_id)
			return profiles[i];
	thread_profile_t unknown = {
	    .thread_id = thread_id,
	    .level = LV_GETTING,
	    .io_flags = 0,
	    .service_id = 0,
	};
	return unknown;
}

static uint32_t service_io_flags(service_id_t id) {
	switch (id) {
	case SERVICE_VGA_DISPLAY:
		return ECOMOS_IO_CAP_VGA;
	case SERVICE_KEYBOARD_INPUT:
		return ECOMOS_IO_CAP_KEYBOARD;
	case SERVICE_ATA_BLOCK:
		return ECOMOS_IO_CAP_ATA;
	default:
		return 0;
	}
}

static int register_service(service_id_t id, process_id_t pid,
                            const char* name) {
	int index = find_service(id);
	if (index < 0) {
		if (service_count >= SERVICE_LIMIT)
			return -1;
		index = service_count++;
	}

	service_t* service = &services[index];
	service->id = id;
	service->provider_pid = pid;
	service->capabilities = service_io_flags(id);
	int i = 0;
	while (name[i] && i < 31) {
		service->name[i] = name[i];
		i++;
	}
	service->name[i] = '\0';

	uint32_t level = id == SERVICE_SHELL ? LV_GENERAL : LV_HIGHEST;
	set_profile((uint32_t)pid, level, service->capabilities, (uint32_t)id);
	return 0;
}

static void send_lookup_reply(const ipc_message_t* request) {
	service_lookup_request_t lookup;
	service_lookup_reply_t reply = {.result = -2, .thread_id = 0};
	if (request->size < sizeof(lookup))
		return;
	copy_bytes(&lookup, request->data, sizeof(lookup));
	int index = find_service(lookup.service_id);
	if (index >= 0) {
		reply.result = 0;
		reply.thread_id = (uint32_t)services[index].provider_pid;
	}
	ipc_send_msg_msg(MSG_SERVICE_LOOKUP, request->sequence, request->source,
	                 sizeof(reply), &reply);
}

static void handle_auth_query(const ipc_message_t* request) {
	ula_query_request_t query;
	ula_query_reply_t reply = {
	    .result = 0, .level = LV_GETTING, .io_flags = 0, .service_id = 0};
	if (request->size < sizeof(query))
		return;
	copy_bytes(&query, request->data, sizeof(query));
	thread_profile_t profile = get_profile(query.thread_id);
	reply.level = profile.level;
	reply.io_flags = profile.io_flags;
	reply.service_id = profile.service_id;
	ipc_send_msg_msg(MSG_AUTH_REPLY, request->sequence, request->source,
	                 sizeof(reply), &reply);
}

static void handle_auth_set(const ipc_message_t* request) {

	ula_set_level_request_t level;
	struct {
		int32_t result;
		uint32_t level;
	} reply = {.result = -1, .level = LV_GETTING};
	if (request->source != INIT_SERVICE_THREAD_ID ||
	    request->size < sizeof(level))
		return;
	copy_bytes(&level, request->data, sizeof(level));
	reply.level = level.level;
	if (level.level <= LV_GETTING) {
		set_profile(INIT_SERVICE_THREAD_ID, level.level, 0, 0);
		reply.result = 0;
	}
	ipc_send_msg_msg(MSG_AUTH_SET_REPLY, request->sequence, request->source,
	                 sizeof(reply), &reply);
}

static void handle_service_message(ipc_message_t* msg) {
	switch (msg->type) {
	case MSG_SERVICE_LOOKUP:
		send_lookup_reply(msg);
		break;
	case MSG_SERVICE_REGISTER: {
		if (msg->size < sizeof(uint32_t) + 1)
			break;
		uint32_t id;
		copy_bytes(&id, msg->data, sizeof(id));
		char name[32] = {0};
		uint32_t name_size = msg->size - sizeof(id);
		if (name_size > sizeof(name) - 1)
			name_size = sizeof(name) - 1;
		for (uint32_t i = 0; i < name_size && msg->data[sizeof(id) + i]; i++)
			name[i] = (char)msg->data[sizeof(id) + i];
		register_service(id, msg->source, name);
		break;
	}
	case MSG_AUTH_QUERY:
		handle_auth_query(msg);
		break;
	case MSG_AUTH_SET_LEVEL:
		handle_auth_set(msg);
		break;
	default:
		break;
	}
}

static int syscontrol_call(uint32_t type, const void* request,
                           uint32_t request_size) {
	if (!syscontrol_thread || request_size > IPC_MAX_DATA_SIZE ||
	    (request_size && !request))
		return -1;

	uint32_t sequence = ++syscontrol_sequence;
	if (!sequence)
		sequence = ++syscontrol_sequence;
	if (ipc_send_msg_msg(type, sequence, syscontrol_thread, request_size,
	                     request) != 0)
		return -1;

	for (;;) {
		if (ipc_receive_msg(&ipc_receive_buffer, -1) != 0)
			return -1;
		if (ipc_receive_buffer.type == MSG_SYS_REPLY &&
		    ipc_receive_buffer.source == syscontrol_thread &&
		    ipc_receive_buffer.sequence == sequence) {
			if (ipc_receive_buffer.size != sizeof(syscontrol_reply_t))
				return -1;
			syscontrol_reply_t reply;
			copy_bytes(&reply, ipc_receive_buffer.data, sizeof(reply));
			return reply.status;
		}
		handle_service_message(&ipc_receive_buffer);
	}
}

static int register_process_with_syscontrol(uint32_t tid,
                                            uint32_t privilege_level) {
	if (!syscontrol_thread)
		return 0;
	syscontrol_register_request_t request = {
	    .tid = tid,
	    .ptid = INIT_SERVICE_THREAD_ID,
	    .credit = 100,
	    .cpu_time = 0,
	    .child_cont = 0,
	    .privilege_level = privilege_level,
	};
	return syscontrol_call(MSG_SYS_REGISTER, &request, sizeof(request));
}

static int wait_service_ready(uint32_t thread_id, uint32_t service_id,
                              int allow_empty_payload) {
	for (;;) {
		if (ipc_receive_msg(&ipc_receive_buffer, -1) != 0)
			return -1;
		if (ipc_receive_buffer.type == MSG_SERVICE_READY &&
		    ipc_receive_buffer.source == thread_id) {
			if (ipc_receive_buffer.size >= sizeof(uint32_t)) {
				uint32_t ready_id;
				copy_bytes(&ready_id, ipc_receive_buffer.data,
				           sizeof(ready_id));
				if (ready_id == service_id)
					return 0;
			} else if (allow_empty_payload && ipc_receive_buffer.size == 0) {
				return 0;
			}
			continue;
		}
		if (ipc_receive_buffer.type == MSG_SERVICE_FAILED &&
		    ipc_receive_buffer.source == thread_id)
			return -1;
		handle_service_message(&ipc_receive_buffer);
	}
}

static int start_vga_driver(const ecomos_boot_info_t* boot,
                            uint32_t* vga_thread) {
	if (!boot->vga_src || !boot->vga_size ||
	    driver_load(boot->vga_src, boot->vga_size) != 0)
		return -1;

	pcb_t* pcb =
	    driver_prepare_pcb(SERVICE_VGA_DISPLAY, "vga_display", DRIVER_BASE);
	if (!pcb)
		return -1;
	int tid = driver_launch(pcb, ECOMOS_IO_CAP_VGA);
	if (tid < 0 || wait_service_ready((uint32_t)tid, SERVICE_VGA_DISPLAY, 1))
		return -1;
	if (register_service(SERVICE_VGA_DISPLAY, (uint32_t)tid, "vga_display") !=
	    0)
		return -1;
	if (register_process_with_syscontrol((uint32_t)tid, LV_HIGHEST) != 0)
		return -1;
	*vga_thread = (uint32_t)tid;
	return 0;
}

static int start_kbd_driver(const ecomos_boot_info_t* boot) {
	if (!boot->kbd_src || !boot->kbd_size)
		return 0;
	if (kbd_load(boot->kbd_src, boot->kbd_size) != 0)
		return -1;
	pcb_t* pcb = kbd_prepare_pcb();
	int tid = kbd_launch(pcb);
	if (tid < 0 || wait_service_ready((uint32_t)tid, SERVICE_KEYBOARD_INPUT, 0))
		return -1;
	if (register_service(SERVICE_KEYBOARD_INPUT, (uint32_t)tid,
	                     "keyboard_input") != 0)
		return -1;
	return register_process_with_syscontrol((uint32_t)tid, LV_HIGHEST);
}

static int start_module_service(uint64_t source, uint64_t size,
                                uint64_t image_base, uint64_t stack_base,
                                uint64_t stack_top, uint32_t service_id,
                                uint32_t io_capabilities, const char* name) {
	if (!source || !size ||
	    service_load_image(source, size, image_base, stack_base, stack_top) !=
	        0)
		return -1;
	int tid = service_start(image_base, stack_top, io_capabilities);
	if (tid < 0)
		return -1;
	if (wait_service_ready((uint32_t)tid, service_id, 0) != 0)
		return -1;
	if (register_service(service_id, (uint32_t)tid, name) != 0)
		return -1;
	return register_process_with_syscontrol((uint32_t)tid, LV_HIGHEST);
}

void launch_syscontrol(uint64_t src_addr, uint64_t size) {
	if (!src_addr || !size || size > ECOMOS_SERVICE_IMAGE_MAX ||
	    src_addr > (~(uint64_t)0) - size) {
		report_syscontrol_status("[INIT] syscontrol invalid module",
		                         COLOR_LIGHT_RED);
		return;
	}

	if (service_load_image(src_addr, size, SYSCONTROL_BASE,
	                       SYSCONTROL_STACK_BASE, SYSCONTROL_STACK_TOP) != 0) {
		report_syscontrol_status("[INIT] syscontrol image load failed",
		                         COLOR_LIGHT_RED);
		return;
	}

	int tid = service_start(SYSCONTROL_BASE, SYSCONTROL_STACK_TOP, 0);
	if (tid < 0) {
		report_syscontrol_status("[INIT] syscontrol thread start failed",
		                         COLOR_LIGHT_RED);
		return;
	}

	/* Wait for SysControl to signal readiness via MSG_SERVICE_READY.
	 * This eliminates the race where init-service sends registration
	 * before SysControl enters its receive loop. */
	if (wait_service_ready((uint32_t)tid, SERVICE_PROCESS_MANAGER, 0) != 0) {
		report_syscontrol_status("[INIT] syscontrol failed to signal ready",
		                         COLOR_LIGHT_RED);
		return;
	}

	syscontrol_thread = (uint32_t)tid;
	if (register_process_with_syscontrol(syscontrol_thread, LV_HIGHEST) != 0) {
		syscontrol_thread = 0;
		report_syscontrol_status("[INIT] syscontrol registration failed",
		                         COLOR_LIGHT_RED);
		return;
	}
	syscontrol_service_register_request_t service_request = {
	    .service_id = SERVICE_PROCESS_MANAGER,
	    .provider_tid = syscontrol_thread,
	};
	if (syscontrol_call(MSG_SYS_SERVICE_REGISTER, &service_request,
	                    sizeof(service_request)) != 0 ||
	    register_service(SERVICE_PROCESS_MANAGER, syscontrol_thread,
	                     "syscontrol") != 0) {
		syscontrol_thread = 0;
		report_syscontrol_status("[INIT] syscontrol registration failed",
		                         COLOR_LIGHT_RED);
		return;
	}

	report_syscontrol_status("[INIT] syscontrol launched successfully",
	                         COLOR_LIGHT_GREEN);
}

int main(void) {
	const ecomos_boot_info_t* boot =
	    (const ecomos_boot_info_t*)ECOMOS_BOOT_INFO_ADDR;
	uint32_t vga_thread;
	set_profile(INIT_SERVICE_THREAD_ID, LV_HIGHEST, 0, 0);

	launch_syscontrol(boot->syscontrol_src, boot->syscontrol_size);

	if (start_vga_driver(boot, &vga_thread) != 0)
		return -1;
	if (show_boot_animation(vga_thread) != 0)
		return -1;
	display_ready = 1;
	flush_syscontrol_status();

	if (start_kbd_driver(boot) != 0)
		return -1;
	if (start_module_service(boot->ata_src, boot->ata_size, ECOMOS_ATA_BASE,
	                         ECOMOS_ATA_STACK_BASE, ECOMOS_ATA_STACK_TOP,
	                         SERVICE_ATA_BLOCK, ECOMOS_IO_CAP_ATA,
	                         "ata_block") != 0)
		return -1;
	if (start_module_service(boot->fs_src, boot->fs_size, ECOMOS_FS_BASE,
	                         ECOMOS_FS_STACK_BASE, ECOMOS_FS_STACK_TOP,
	                         SERVICE_FILE_SYSTEM, 0, "file_system") != 0)
		return -1;
	if (boot->ebts_src && boot->ebts_size &&
	    ebts_load(boot->ebts_src, boot->ebts_size) == 0) {
		pcb_t* pcb = ebts_prepare_pcb();
		int tid = ebts_launch(pcb);
		if (tid > 0 &&
		    register_service(SERVICE_SHELL, (uint32_t)tid, "ebts_shell") == 0)
			register_process_with_syscontrol((uint32_t)tid, LV_GENERAL);
	}

	for (;;) {
		if (ipc_receive_msg(&ipc_receive_buffer, -1) == 0)
			handle_service_message(&ipc_receive_buffer);
	}
	return 0;
}
