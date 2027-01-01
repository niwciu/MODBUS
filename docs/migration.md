# Migration and release gates

**Publication requires maintainer approval. Physical HIL is a future, non-blocking step.**

## Migrate driver selection to CMake

1. Keep the public API, data and application callbacks. Remove the previous driver implementations and manually enumerated library sources from the target.
2. [Copy the port](port.md) and transfer board settings into `modbus_driver_config.h`. Replace `MASTER_USE_DMA` and `SLAVE_USE_DMA` with IRQ/DMA selection and `*_USART_DE_HW_CONTROLL` with SW/HW. The old macros no longer select sources.
3. Remove the direct include of `modbus.cmake`. Use `add_subdirectory` and `target_link_libraries` with `modbus_lib`. [Link the library](link.md) with CMake 3.20+. On G474 check DMAMUX TX requests for USART1–3 and UART4–5 (25, 27, 29, 31, 33). Check the [mode-specific DE pins](targets.md) before wiring. The G070 bridge slave uses DMA1 Channel1 when DMA is selected.

## Migrate an existing application

1. Replace library references to `src` with `lib/modbus` in build files,
   IDE include paths and analysis tools. Keep `examples/src` for application code.
   Clean the build tree and link [modbus_lib](link.md).
2. Update prototypes, wrappers and mocks for both initialization functions.
   They return `e_modbus_init_t` instead of `void`. Continue only on
   `MODBUS_INIT_OK`. Report `MODBUS_INIT_INVALID_ARG_ERR` and
   `MODBUS_INIT_DRIVER_INIT_ERR` separately. Avoid reinitializing an active role.
3. Replace field access `fun_conde` with `fun_code` in response and error
   handlers. Check designated initializers against `modbus_public_type.h`.
4. Match the driver send signature with `volatile const modbus_buf_t *tx_msg`.
   In `modbus_req_resp_t`, `data` points to volatile bytes and `len` is volatile.
   Update callback signatures directly. Avoid casts that discard qualifiers.
   Review synchronization between ISR and foreground code separately.
5. Recalculate timeout and RAM budgets. At 9600 baud, a 25-byte response
   with 11 bits per character occupies about 28.6 ms on the wire alone.
   Check when the timer starts and stops when sizing the 1000 ms timeout.
   On AVR, inspect the link map and measure peak stack including nested interrupts.

## Changes in b78f143

Rejected initialization preserves the running configuration. Validate lengths before writes and check response function, byte count and echoed values. FC05/06 error reports use quantity 1. The timeout changed from 20 to 1000 ms and covers the whole response and RTU silence. Call `update_modbus_master_timout_timer()` every millisecond. Both bridge ports use ID 1 on independent buses. Both bridges enable SysTick. Check TIM7_LPTIM2_IRQHandler on G070RB.

AVR slave overrides `Core/Inc/modbus_config.h` with 22 coils and 20 entries per remaining table. The Release build report gives 1390 B static / 658 B free for slave and 1676 B static / 372 B free for master. Measure stack depth including interrupts.

For future hardware validation run [the bench checklist](testing.md), measure RX gaps, DE and DMA, confirm clocks and pins and exercise the bridge after disconnects.

Drivers clearing callbacks in `init` work unchanged. If you rely on earlier subscription, opt in per role using the [driver contract](driver.md). Check the [idle reinitialization rules](api.md).
