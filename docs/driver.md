# Port the RTU driver

Compare the [port configuration](port.md) with `examples/modbus driver templates/STM32/modbus_driver_interface.c`.

- Return a persistent `modbus_RTU_driver_struct_t` through
  `get_master_RTU_driver_interface()` or `get_slave_RTU_driver_interface()`.
  For a bridge keep RX state, timers and callback storage separate per role.
- Implement `init`, `send`, `enable_rcev` and `disable_rcev` from
  `lib/modbus/modbus_driver_interface.h`. Bound RX writes to buffer capacity.
- Store the subscribed callbacks for frame errors, transmission completion and
  the required timing events. On RS-485 check direction at the last stop bit.
  DMA completion alone can precede the end of transmission.

By default a driver can clear callbacks in `init`. The library subscribes once after initialization, before RX or TX. If your driver needs callbacks during `init`, as the STM32 port does, return `true` from the private hook `bool master_subscribe_before_init(void)` or `bool slave_subscribe_before_init(void)` in the interface module. In this case preserve callbacks in `init`. There is no second subscription.

## STM32 RX and timer ownership

| State | RX | Timer |
| --- | --- | --- |
| Master idle | No response buffer | Off |
| Preparing a request | Bind buffer only | Off |
| TX active | Discard echo | Off |
| Waiting for a response | Open at USART TC | Remaining interval after RTOF |
| DMA drain | Ignore echo | Drain TDR and shift register |
| Recovery | Observe traffic | Full 3.5T |
| Retry ready | Traffic invalidates permission to send | Frame timing restored |
| Slave listening | Open at init or after TX | Remaining interval after RTOF |

STM32 uses the private `master_bind_rx_buffer()` hook. Existing drivers keep `enable_rcev`. Clear stale data only after accepting TX. The manager must preserve bytes received after TC. When switching timer use, preserve PRIMASK, stop the old timer and clear UIF before changing state and arming the new interval. Restore PRIMASK last.

On the STM32 master, USART TC opens the response window for bytes, frame errors (FE, NE, PE, ORE) and the 1.5T and 3.5T callbacks together. Before TC the driver still observes traffic for DMA recovery. Events from the previous attempt cannot invalidate the next response. The slave listens from initialization and resumes at TC.

At 3.5T the STM32 master stops RX interrupts for the addressed frame. Its data, length, error status and deadline result remain unchanged until the manager processes it. Later traffic cannot turn an on-time response into a timeout. The library supplies the expected slave ID as the second argument to the private `master_bind_rx_buffer()` hook. For another ID, the driver discards the frame and its errors at 3.5T and keeps listening without a manager call or a new timeout. CRC and PDU validation remain in the library.

On both STM32 roles, BUSY, RXNE or a pending FE, NE, PE or ORE at the 3.5T timer interrupt makes the boundary ambiguous. The driver rejects the frame and waits for fresh silence. Keep interrupt latency short. A delayed handler can reject a valid frame if the next character has already started. Traffic after the master has closed the frame cannot change the result.

On ATmega328P the master also uses `master_bind_rx_buffer()`. Binding records the buffer and expected ID with RX interrupts off. Starting TX disables and flushes the receiver. USART TX complete opens RX. At 3.5T Timer1 freezes an addressed response and reports FE, DOR or UPE before completion. A foreign frame and its errors are discarded without restarting the deadline. Pending RXC0 invalidates the interrupted frame and the receive ISR restarts both intervals separately (1.5T and 2T). AVR has no BUSY flag for a character still shifting in. Verify that boundary and ISR latency on hardware.

## TX and errors

On G474 enable both DMA1 and DMAMUX1 clocks in RCC. After DMA TC wait for USART TC. Release software DE before the success callback. The USART controls hardware DE. TEIF takes priority over TCIF and aborts the attempt without confirming delivery. The master applies the frame error retry limit. The slave resumes reception without a response sent event.

Every driver, including legacy ports, must suppress local echo throughout TX until the final stop bit. For FC06 the echo matches the response. ATmega328P clears RXEN0 and RXCIE0 before asserting DE and restores reception in the TXC interrupt. Preserve the first byte after TXC even if the main loop has not run yet.

On TEIF the STM32 port stops DMA and allows 23 bit periods for TDR and the shift register to drain. If TC is still clear it cycles UE, including when no byte was sent. After DE release it waits a full 3.5T (1750 µs above 19200 baud). It discards echo and restarts the gap on RXNE or BUSY. Only then does it report failure to the library.

After TEIF the master starts a `MODBUS_MASTER_RESP_TIME_OUT_MS` budget when the manager first observes the wait for silence. Expiry reports `MODBUS_MASTER_RESP_TIMEOUT_ERR` for the current request. Queued requests stay blocked until the full quiet interval elapses. The slave waits indefinitely for a free bus and emits no TX success event. Its current interface has no TX error callback. Both ports discard echo during recovery. STM32 derives RTOR and the remaining interval from the actual BRR divisor.

If the gap ends before the last tick, a late manager can still retry. Just before taking over TX, the STM32 master masks interrupts and checks BUSY, RXNE and activity recorded by the USART interrupt. Reading RDR does not erase that record. New traffic starts a full 3.5T wait even if RTOF has started the frame timer. An unsent retry costs no attempt and does not reset a running deadline. The manager clears the response length before the next send. This check cannot arbitrate between independent transmitters starting at the same time.

A custom master that can defer a send reports the result immediately through the private `master_modbus_tx_deferred()` hook. Return true only if TX did not start. Keep `master_modbus_tx_blocked()` true during the gap and let the manager retry. Never schedule a later transmission using the caller's buffer. A timeout may release it. Existing drivers inherit a weak default returning false.

For custom DMA override the weak `master_modbus_tx_failed()` or `slave_modbus_tx_failed()` in an object referenced by initialization. Keep the error latched until the next `send` or `init`. The private `master_baud_rate_is_correct()` and `slave_baud_rate_is_correct()` allow port-specific rate checks. Supplied ports use GCC or Clang weak symbols.

Reconfigure only an idle port with an empty queue. STM32 clears UE and sets parity and stop bits again.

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
