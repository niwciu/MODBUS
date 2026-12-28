# Port the RTU driver

Start with `examples/modbus driver templates/` and compare the relevant
`Core/Src/modbus_driver_interface.c` in the STM32G070RB master and slave examples.

- Return a persistent `modbus_RTU_driver_struct_t` through
  `get_master_RTU_driver_interface()` or `get_slave_RTU_driver_interface()`.
  For a bridge keep RX state, timers and callback storage separate per role.
- Implement `init`, `send`, `enable_rcev` and `disable_rcev` from
  `lib/modbus/modbus_driver_interface.h`. Bound RX writes to buffer capacity.
- Store the subscribed callbacks for frame errors, transmission completion and
  the required timing events. On RS-485 check direction at the last stop bit.
  DMA completion alone can precede the end of transmission.

## Check the time base

Use the serial line guide in `doc/Modbus_over_serial_line_V1_02.pdf`.
At 9600 baud with 11 bits per character, one character takes 11/9600 s.
Check the in-frame gap threshold (1.5 characters, about 1.72 ms) and frame
separation (3.5 characters, about 4.01 ms). Above 19200 baud use 750 µs and
1750 µs as reference intervals. Account for UART idle detection already elapsed
before starting a timer. After RTO, time only the remainder of 3.5T on STM32. Check rounding on the wire.

Capture RX, TX and direction on a logic analyzer. Inject gaps on both sides
of each threshold and confirm recovery with the next valid frame. Measure the
master's millisecond response timeout separately from frame timing.

Use `modbus_RTU_store_byte()` for RX. On false (missing buffer or 255 bytes already received) report a frame error and wait for silence.
