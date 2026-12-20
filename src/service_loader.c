#include "../include/service_loader.h"
#include "../include/syscalls.h"

#define PAGE_SIZE 0x1000ULL
#define PAGE_FLAGS_USER_RW 0x7u
#define PAGE_FLAGS_USER_RO 0x5u
#define SERVICE_SOURCE_WINDOW_FALLBACK 0x630000ULL

static void* memcpy_local(void* dst, const void* src, uint64_t size) {
	uint8_t* d = dst;
	const uint8_t* s = src;
	while (size--)
		*d++ = *s++;
	return dst;
}

static void memset_local(void* dst, uint8_t value, uint64_t size) {
	uint8_t* d = dst;
	while (size--)
		*d++ = value;
}

int service_load_image(uint64_t source, uint64_t size, uint64_t image_base,
                       uint64_t stack_base, uint64_t stack_top) {
	if (!source || !size || size > ECOMOS_SERVICE_IMAGE_MAX ||
	    image_base < INIT_BASE || (image_base & (PAGE_SIZE - 1)) ||
	    (stack_base & (PAGE_SIZE - 1)) || (stack_top & (PAGE_SIZE - 1)) ||
	    stack_base >= stack_top || image_base + size > stack_base ||
	    stack_top > 0xC00000ULL ||
	    stack_top - stack_base > ECOMOS_SERVICE_STACK_SIZE)
		return -1;

	uint64_t source_window = ECOMOS_SERVICE_SOURCE_WINDOW;
	if (source_window >= stack_base && source_window < stack_top)
		source_window = SERVICE_SOURCE_WINDOW_FALLBACK;
	if ((source_window >= image_base && source_window < image_base + size) ||
	    (source_window >= stack_base && source_window < stack_top))
		return -1;

	for (uint64_t offset = 0; offset < size; offset += PAGE_SIZE) {
		uint64_t page = mm_alloc_pages(1);
		if (!page ||
		    address_map(image_base + offset, page, PAGE_FLAGS_USER_RW) != 0)
			return -1;
		memset_local((void*)(image_base + offset), 0, PAGE_SIZE);
	}

	for (uint64_t stack = stack_base; stack < stack_top; stack += PAGE_SIZE) {
		uint64_t page = mm_alloc_pages(1);
		if (!page || address_map(stack, page, PAGE_FLAGS_USER_RW) != 0)
			return -1;
		memset_local((void*)stack, 0, PAGE_SIZE);
	}

	uint64_t copied = 0;
	while (copied < size) {
		uint64_t current = source + copied;
		uint64_t source_page = current & ~(PAGE_SIZE - 1);
		uint64_t source_offset = current - source_page;
		uint64_t chunk = PAGE_SIZE - source_offset;
		if (chunk > size - copied)
			chunk = size - copied;
		if (address_map(source_window, source_page, PAGE_FLAGS_USER_RO) != 0)
			return -1;
		memcpy_local((void*)(image_base + copied),
		             (const void*)(source_window + source_offset), chunk);
		copied += chunk;
	}
	return 0;
}

int service_start(uint64_t entry, uint64_t stack_top,
                  uint32_t io_capabilities) {
	long result;
	__asm__ volatile("syscall\n\t"
	                 : "=a"(result)
	                 : "0"((long)SYS_THREAD_CREATE), "D"(entry), "S"(stack_top),
	                   "d"((uint64_t)io_capabilities)
	                 : "rcx", "r11", "memory");
	return (int)result;
}
