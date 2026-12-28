# Migration and release gates

**Publication requires maintainer approval. Physical HIL is a future, non-blocking step.**

## Migrate an existing application

1. Replace library references to `src` with `lib/modbus` in build files,
   IDE include paths and analysis tools. Keep `examples/src` for application code.
   Clean the build tree and link [modbus_lib](index.md).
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

AVR slave overrides `Core/Inc/modbus_config.h` with 22 coils and 20 entries per remaining table. The build report gives 1389 B static / 659 B free for slave and 1671 B static / 377 B free for master. Measure stack depth including interrupts.

For future hardware validation run [the bench checklist](testing.md), measure RX gaps, DE and DMA, confirm clocks and pins and exercise the bridge after disconnects.
