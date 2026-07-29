#ifndef FIRMWARE_PLATFORM_H
#define FIRMWARE_PLATFORM_H

#include <stdint.h>

void platform_init(void);
uint32_t timing_instrumentation_begin(void);
uint32_t timing_instrumentation_elapsed_cycles(uint32_t start_cycle);

#endif
