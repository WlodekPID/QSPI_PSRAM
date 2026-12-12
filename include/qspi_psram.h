#ifndef QSPI_PSRAM_H
#define QSPI_PSRAM_H

#include "pico/platform/sections.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define QSPI_PSRAM_INITIALIZED(group) __in_psram(group)
#define QSPI_PSRAM_UNINITIALIZED(group) __uninitialized_psram(group)

typedef enum {
    QSPI_PSRAM_OK = 0,
    QSPI_PSRAM_UNAVAILABLE,
    QSPI_PSRAM_INVALID_ARGUMENT,
    QSPI_PSRAM_OUT_OF_MEMORY,
    QSPI_PSRAM_VERIFY_FAILED,
} qspi_psram_result_t;

typedef struct {
    bool available;
    size_t size;
    size_t static_usage;
    size_t allocated;
    size_t free;
    uintptr_t base_address;
    uintptr_t allocation_address;
} qspi_psram_info_t;

typedef struct {
    qspi_psram_result_t result;
    size_t tested;
    uintptr_t failed_address;
    uint32_t expected;
    uint32_t actual;
} qspi_psram_test_result_t;

bool qspi_psram_initialize(void);
bool qspi_psram_is_available(void);
size_t qspi_psram_size(void);
void *qspi_psram_base(void);
bool qspi_psram_contains(const void *address, size_t size);
qspi_psram_info_t qspi_psram_info(void);
qspi_psram_result_t qspi_psram_last_result(void);

void *qspi_psram_allocate(size_t size, size_t alignment);
void *qspi_psram_allocate_zeroed(size_t count, size_t size);

bool qspi_psram_read(
    size_t offset,
    void *output,
    size_t size);
bool qspi_psram_write(
    size_t offset,
    const void *input,
    size_t size);
bool qspi_psram_fill(
    size_t offset,
    uint8_t value,
    size_t size);

qspi_psram_test_result_t qspi_psram_test_free(void);

const char *qspi_psram_result_string(qspi_psram_result_t result);

#endif
