# 02 · Port the driver

Keep the [first read](run.md) unchanged. Copy the example next to its original so relative paths survive. Rename the CMake project and use a fresh output directory.

## STM32

Keep the board startup, CMSIS, linker script and `core_init.c` together. To create an independent port from the repository root, choose a **new** output directory.

```sh
--8<-- "snippets/copy_port.inc"
```

Copy the resulting folder into your project. The exporter includes all shared sources. An exported STM32 port starts with IRQ/SW. The original examples retain their [board defaults](targets.md).

1. In `modbus_driver_config.h` match the USART, TX/RX pins, alternate functions, DE pins, RCC gates, clocks, timer and vector names to your board. Check the DMA channel and DMAMUX TX request against the reference manual.
2. In `driver.cmake` declare `DRIVER_ROLE`, supported `DRIVER_PAIRS` and one `DRIVER_DEFAULT`. Use unique peripheral, vector and pin names in `DRIVER_RESOURCES`. Add mode-specific claims to `DRIVER_RESOURCES_DMA`, `DRIVER_RESOURCES_HW` and `DRIVER_RESOURCES_SW`. Keep these declarations aligned with the header. The G070RB bridge reserves DMA1 Channel2 for master and Channel1 for slave. Channels 2 and 3 share an IRQ.
3. `stm32.cmake` lists the shared core and private header, one of `modbus_tx_irq.c` / `modbus_tx_dma.c` and one of `modbus_de_sw.c` / `modbus_de_hw.c`. `modbus_driver_private.h` names private functions per port. Keep the getter and `MODBUS_PORT` prefix consistent with the role.
4. For a different register, LL or HAL implementation, replace the include of `stm32.cmake` with your own absolute `DRIVER_CORE` and `DRIVER_HEADERS` lists based on `${CMAKE_CURRENT_LIST_DIR}`. Use `DRIVER_INCLUDES`, `DRIVER_DEFINES` and `DRIVER_LIBRARIES` for dependencies. For a fixed transport declare just its supported pair and omit `DRIVER_SPLIT`. No central registration is needed.

## AVR

Match MMCU and oscillator to the board. Set DDR, PORT and DE pin. Keep Timer1 prescaler consistent with start/stop masks. RX stores a byte, UDRE supplies the next byte, TX signals completion. Reserve Timer2 for master timekeeping.

## Driver contract
<div class="bus"><span>enable_rcev</span><b>→</b><span>RX · timer</span><b>→</b><span>callback</span><b>→</b><span>check_modbus_request()</span></div>
In `modbus_driver_interface.c` implement the [driver table](driver.md). Keep the supplied RX pointer until disabled. Register callbacks before enabling interrupts. Verify this sequence against the slave source.
```c
@@subscriptions@@
```

1. In init configure GPIO, UART and timers. Store one callback per subscription.
2. In enable_rcev retain the buffer, track available capacity and reject overflow. In disable_rcev stop RX before releasing it.
3. In send switch DE, feed TX, wait for final transmission completion, restore direction and dispatch the TX callback.
4. Report frame errors and gap events from the corresponding handlers. Check the following table against your implementation.

```c
@@table@@
```
Repeat step 1. If bytes arrive without a frame, measure both timer events and inspect the IRQ vector.

## Minimal driver skeleton

For a complete working target use the supplied driver template selected above. The skeleton below is a **syntax-checked contract example**, not firmware: implement the board functions and call the event helpers from your board ISR. The board layer owns UART error reporting, RX/DE pins, the RTU timers and timing recovery; reset the RX frame state on a valid new frame. For master use a distinct driver getter and instance.

```c
--8<-- "snippets/driver.inc"
```

| Hardware event | Driver action |
|---|---|
| RX byte | Record via `modbus_RTU_store_byte`, restart appropriate timer, notify on overflow |
| 1.5T, then total 3.5T | Notify each event at the documented boundary |
| UART TXE or DMA service | Feed bytes; do not report TX complete yet |
| USART TC | Restore DE receive state and report completion |

Before replacing a known working driver, build and run the [bench checklist](testing.md).

[Link your project →](link.md)
