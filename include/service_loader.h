#ifndef SERVICE_LOADER_H
#define SERVICE_LOADER_H

#include "ecomos_types.h"

int service_load_image(uint64_t source, uint64_t size, uint64_t image_base,
                       uint64_t stack_base, uint64_t stack_top);
int service_start(uint64_t entry, uint64_t stack_top, uint32_t io_capabilities);

#endif
