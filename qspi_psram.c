#include "qspi_psram.h"

#include "hardware/psram.h"
#include "pico/mutex.h"

#include <stdatomic.h>
#include <string.h>

extern char __psram_start__;
extern char __psram_end__;

static uintptr_t allocation_cursor;
static bool initialized;
static _Atomic qspi_psram_result_t last_result =
    QSPI_PSRAM_UNAVAILABLE;
auto_init_mutex(psram_mutex);

static uintptr_t align_up(uintptr_t value, size_t alignment)
{
    return (value + alignment - 1U)
        & ~(uintptr_t)(alignment - 1U);
}

static bool valid_alignment(size_t alignment)
{
    return alignment != 0U
        && (alignment & (alignment - 1U)) == 0U;
}

static uintptr_t memory_base(void)
{
    return (uintptr_t)&__psram_start__;
}

static uintptr_t memory_limit(void)
{
    return memory_base() + psram_get_size();
}

static uintptr_t static_end(void)
{
    return align_up(
        (uintptr_t)&__psram_end__,
        sizeof(max_align_t));
}

static bool initialize_locked(void)
{
    uintptr_t end;

    if (initialized) {
        return psram_is_available();
    }
    if (!psram_is_available()) {
        last_result = QSPI_PSRAM_UNAVAILABLE;
        return false;
    }
    end = static_end();
    if (end < memory_base() || end > memory_limit()) {
        last_result = QSPI_PSRAM_OUT_OF_MEMORY;
        return false;
    }
    allocation_cursor = end;
    initialized = true;
    last_result = QSPI_PSRAM_OK;
    return true;
}

bool qspi_psram_initialize(void)
{
    bool available;

    mutex_enter_blocking(&psram_mutex);
    available = initialize_locked();
    mutex_exit(&psram_mutex);
    return available;
}

bool qspi_psram_is_available(void)
{
    return psram_is_available();
}

size_t qspi_psram_size(void)
{
    return psram_get_size();
}

void *qspi_psram_base(void)
{
    return psram_is_available()
        ? (void *)memory_base()
        : NULL;
}

bool qspi_psram_contains(const void *address, size_t size)
{
    uintptr_t start;
    uintptr_t base;
    uintptr_t limit;

    if (!psram_is_available() || address == NULL) {
        return false;
    }
    start = (uintptr_t)address;
    base = memory_base();
    limit = memory_limit();
    return start >= base
        && start <= limit
        && size <= limit - start;
}

qspi_psram_info_t qspi_psram_info(void)
{
    qspi_psram_info_t info = {
        .available = psram_is_available(),
        .size = psram_get_size(),
        .base_address = memory_base(),
    };

    mutex_enter_blocking(&psram_mutex);
    if (initialize_locked()) {
        uintptr_t end = static_end();

        info.static_usage = end - memory_base();
        info.allocated = allocation_cursor - end;
        info.free = memory_limit() - allocation_cursor;
        info.allocation_address = allocation_cursor;
    }
    mutex_exit(&psram_mutex);
    return info;
}

qspi_psram_result_t qspi_psram_last_result(void)
{
    return atomic_load(&last_result);
}

void *qspi_psram_allocate(size_t size, size_t alignment)
{
    uintptr_t start;
    uintptr_t limit;

    if (size == 0U || !valid_alignment(alignment)) {
        last_result = QSPI_PSRAM_INVALID_ARGUMENT;
        return NULL;
    }

    mutex_enter_blocking(&psram_mutex);
    if (!initialize_locked()) {
        mutex_exit(&psram_mutex);
        return NULL;
    }
    if (alignment - 1U > UINTPTR_MAX - allocation_cursor) {
        last_result = QSPI_PSRAM_OUT_OF_MEMORY;
        mutex_exit(&psram_mutex);
        return NULL;
    }
    start = align_up(allocation_cursor, alignment);
    limit = memory_limit();
    if (start > limit || size > limit - start) {
        last_result = QSPI_PSRAM_OUT_OF_MEMORY;
        mutex_exit(&psram_mutex);
        return NULL;
    }
    allocation_cursor = start + size;
    last_result = QSPI_PSRAM_OK;
    mutex_exit(&psram_mutex);
    return (void *)start;
}

void *qspi_psram_allocate_zeroed(size_t count, size_t size)
{
    void *memory;
    size_t total;

    if (count == 0U || size == 0U || count > SIZE_MAX / size) {
        last_result = QSPI_PSRAM_INVALID_ARGUMENT;
        return NULL;
    }
    total = count * size;
    memory = qspi_psram_allocate(total, sizeof(max_align_t));
    if (memory != NULL) {
        memset(memory, 0, total);
    }
    return memory;
}

bool qspi_psram_read(
    size_t offset,
    void *output,
    size_t size)
{
    uintptr_t base = memory_base();

    if (!psram_is_available()
        || output == NULL
        || offset > psram_get_size()
        || size > psram_get_size() - offset) {
        last_result = psram_is_available()
            ? QSPI_PSRAM_INVALID_ARGUMENT
            : QSPI_PSRAM_UNAVAILABLE;
        return false;
    }
    mutex_enter_blocking(&psram_mutex);
    memmove(output, (const void *)(base + offset), size);
    last_result = QSPI_PSRAM_OK;
    mutex_exit(&psram_mutex);
    return true;
}

bool qspi_psram_write(
    size_t offset,
    const void *input,
    size_t size)
{
    uintptr_t base = memory_base();

    if (!psram_is_available()
        || input == NULL
        || offset > psram_get_size()
        || size > psram_get_size() - offset) {
        last_result = psram_is_available()
            ? QSPI_PSRAM_INVALID_ARGUMENT
            : QSPI_PSRAM_UNAVAILABLE;
        return false;
    }
    mutex_enter_blocking(&psram_mutex);
    memmove((void *)(base + offset), input, size);
    last_result = QSPI_PSRAM_OK;
    mutex_exit(&psram_mutex);
    return true;
}

bool qspi_psram_fill(
    size_t offset,
    uint8_t value,
    size_t size)
{
    uintptr_t base = memory_base();

    if (!psram_is_available()
        || offset > psram_get_size()
        || size > psram_get_size() - offset) {
        last_result = psram_is_available()
            ? QSPI_PSRAM_INVALID_ARGUMENT
            : QSPI_PSRAM_UNAVAILABLE;
        return false;
    }
    mutex_enter_blocking(&psram_mutex);
    memset((void *)(base + offset), value, size);
    last_result = QSPI_PSRAM_OK;
    mutex_exit(&psram_mutex);
    return true;
}

qspi_psram_test_result_t qspi_psram_test_free(void)
{
    static const uint32_t patterns[] = {
        0xa5a55a5aU,
        0x5a5aa5a5U,
    };
    qspi_psram_test_result_t result = {
        .result = QSPI_PSRAM_UNAVAILABLE,
    };
    volatile uint32_t *begin;
    volatile uint32_t *end;

    mutex_enter_blocking(&psram_mutex);
    if (!initialize_locked()) {
        mutex_exit(&psram_mutex);
        return result;
    }
    begin = (volatile uint32_t *)align_up(
        allocation_cursor,
        sizeof(uint32_t));
    end = (volatile uint32_t *)memory_limit();
    result.tested = (uintptr_t)end - (uintptr_t)begin;
    result.result = QSPI_PSRAM_OK;

    for (size_t pattern = 0U;
         pattern < sizeof(patterns) / sizeof(patterns[0])
            && result.result == QSPI_PSRAM_OK;
         ++pattern) {
        for (volatile uint32_t *word = begin; word < end; ++word) {
            *word = (uint32_t)(uintptr_t)word ^ patterns[pattern];
        }
        for (volatile uint32_t *word = begin; word < end; ++word) {
            uint32_t expected =
                (uint32_t)(uintptr_t)word ^ patterns[pattern];
            uint32_t actual = *word;

            if (actual != expected) {
                result.result = QSPI_PSRAM_VERIFY_FAILED;
                result.failed_address = (uintptr_t)word;
                result.expected = expected;
                result.actual = actual;
                break;
            }
        }
    }
    for (volatile uint32_t *word = begin; word < end; ++word) {
        *word = 0U;
    }
    last_result = result.result;
    mutex_exit(&psram_mutex);
    return result;
}

const char *qspi_psram_result_string(qspi_psram_result_t result)
{
    switch (result) {
    case QSPI_PSRAM_OK:
        return "ok";
    case QSPI_PSRAM_UNAVAILABLE:
        return "unavailable";
    case QSPI_PSRAM_INVALID_ARGUMENT:
        return "invalid_argument";
    case QSPI_PSRAM_OUT_OF_MEMORY:
        return "out_of_memory";
    case QSPI_PSRAM_VERIFY_FAILED:
        return "verify_failed";
    default:
        return "unknown";
    }
}
