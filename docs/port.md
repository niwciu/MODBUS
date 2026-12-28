# 02 · Port the driver

Keep the [first read](run.md) unchanged. Copy the example next to its original so relative paths survive. Rename the CMake project and use a fresh output directory.

## STM32

Adapt `core_init.c`, the startup vector, CMSIS device, CPU flags and linker memory together. Use the example’s driver pair. Under `examples/modbus driver templates` choose the MCU, role and port. For STM32 copy `modbus_<role>_driver_config_<port>.h` as `modbus_<role>_driver_config.h`. Build the matching `modbus_<role>_driver_interface.c`. DMA is included. Assign distinct IRQs or share a handler. The G070RB bridge uses DMA on master only.

Start with DMA off. Match RCC gates, bus frequencies, port, mode masks, alternate functions, DE polarity and timer IRQ name to the startup file. Enable DMA only after checking channel, request mapping and interrupt ownership.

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

G474RE templates implement DMA interrupts locally. Do not include `modbus_dma_it.h`. Run `python3 test/driver/check_firmware.py` to link the templates and check the example firmware before bench tests.
