# QSPI_PSRAM

`QSPI_PSRAM` is a reusable, thread-safe memory module for RP2350/RP2354
programs built with the Pico SDK. It wraps the SDK `hardware_psram` driver for
memory mapped through QMI/XIP CS1 and does not depend on LuaMCU board pins,
Lua, SD storage, Studio, logging, or application code.

The supported hardware is QSPI PSRAM, such as the 2 MiB APS1604M used by
LuaMCU. It is not a controller for conventional parallel SDRAM.

## Hardware configuration

Pico SDK initializes PSRAM before `main()`. The chip-select pin, configured
size, and optional size detection therefore must be supplied at compile time;
they cannot be changed through a runtime configuration structure.

The preferred method for a custom board is its Pico SDK board header:

```c
#define PICO_PSRAM_CS_PIN 47
#define PICO_PSRAM_SIZE_BYTES (2 * 1024 * 1024)
#define PICO_AUTO_DETECT_PSRAM_SIZE 1
```

Alternatively, reserve the maximum PSRAM region before `pico_sdk_init()`,
then configure the application target:

```cmake
set(PICO_PSRAM_SIZE_BYTES 2097152 CACHE STRING "PSRAM capacity")
pico_sdk_init()

add_subdirectory(path/to/QSPI_PSRAM)
qspi_psram_configure_target(
    my_program
    CS_PIN 47
    SIZE_BYTES 2097152
)
```

`PICO_PSRAM_SIZE_BYTES` must be set before `pico_sdk_init()` because Pico SDK
uses it while generating the linker memory map. `SIZE_BYTES` passed to the
helper must match that reserved capacity.

Automatic detection can additionally limit the usable capacity to the size
reported by the connected chip:

```cmake
qspi_psram_configure_target(
    my_program
    CS_PIN 47
    SIZE_BYTES 2097152
    AUTO_DETECT_SIZE
)
```

When the board header already defines PSRAM, only link the module:

```cmake
add_subdirectory(path/to/QSPI_PSRAM)
target_link_libraries(my_program PRIVATE QSPI_PSRAM)
```

It can also be fetched directly from GitHub:

```cmake
include(FetchContent)
FetchContent_Declare(
    QSPI_PSRAM
    GIT_REPOSITORY https://github.com/WlodekPID/QSPI_PSRAM.git
    GIT_TAG v0.1.0
)
FetchContent_MakeAvailable(QSPI_PSRAM)
target_link_libraries(my_program PRIVATE QSPI_PSRAM)
```

## Static buffers

Use the public section macros for objects allocated by the linker:

```c
#include "qspi_psram.h"

static uint8_t QSPI_PSRAM_UNINITIALIZED("capture")
    capture_buffer[256 * 1024];

static uint32_t QSPI_PSRAM_INITIALIZED("lookup")
    lookup_table[] = {1, 2, 3, 4};
```

`QSPI_PSRAM_UNINITIALIZED` does not copy initial values from flash and is
appropriate for large workspaces.

## Runtime API

- `qspi_psram_initialize`, `qspi_psram_is_available`, `qspi_psram_size`, and
  `qspi_psram_info` report memory status and capacity.
- `qspi_psram_base` and `qspi_psram_contains` expose and validate the mapped
  address range.
- `qspi_psram_allocate` and `qspi_psram_allocate_zeroed` provide a monotonic
  allocator for memory after all linker-allocated PSRAM objects. Allocations
  remain valid for the lifetime of the program and are not individually freed.
- `qspi_psram_read`, `qspi_psram_write`, and `qspi_psram_fill` access memory
  by an offset from the PSRAM base.
- `qspi_psram_test_free` destructively tests only the currently unallocated
  range with two address-dependent patterns, verifies every word, and clears
  the tested range afterward.
- `qspi_psram_last_result` and `qspi_psram_result_string` report failures
  without application-specific logging.

Public operations that mutate module state or memory are serialized by a Pico
SDK mutex and may be called from either RP2354 core. Direct access through a
returned pointer remains the caller's synchronization responsibility.

Do not run reconfiguration or QMI/XIP detection while another core executes
from flash or accesses PSRAM. This module deliberately does not expose Pico
SDK reinitialization functions because safely stopping those users is an
application-level responsibility.
