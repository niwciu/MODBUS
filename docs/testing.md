# Examples and testing

Run commands from the repository root with CMake 3.20+, Ninja and GCC.

## Host baseline

```sh
--8<-- "snippets/unity.inc"
```

Require zero Unity failures and check the ignored count. The mock drivers exercise
RTU state machines on the host. They cannot verify UART wiring or interrupt latency.

## Software integration

After building, run `ctest --test-dir test/modbus/out -L integration -V`. The Unity groups in `test/integration` connect both public APIs to G070 drivers with CMSIS registers in RAM for all 16 combinations of IRQ/DMA and software/hardware DE across both ports. They exercise frame exchange, CRC, exceptions, timeout, DE direction and recovery from DMA errors. A separate test reproduces a legacy driver clearing callbacks. CI also runs these tests in Release and under ASan/UBSan. The simulation invokes interrupts manually. Bus measurements require physical HIL.

## Firmware

Select one project and use its own build directory. Install the matching cross
compiler and target headers first (`avr-gcc` with avr-libc or `arm-none-eabi-gcc`).

For STM32 follow [the first build](run.md).

| Prefix in examples/ | Suffixes after _MODBUS_ |
|---|---|
| ATmega328P | MASTER, SLAVE |
| STM32G070RB, STM32G474RE | MASTER, SLAVE, BRIDGE |

For AVR with Make use

```sh
--8<-- "snippets/avr.inc"
```

 Verify clock and fuse assumptions before flashing.
Build firmware and run host simulations with the checks below.

## Integration and hardware checklist

1. Inspect `examples/src/main_app_master.c` and `main_app_slave.c` alongside the
   board pin definitions. Match baud, parity, device ID and physical interface.
   Use the paired G070RB projects under `test/hw_test/` for the bench.
2. Read a known register, write a test coil and read it back. Disconnect the peer
   to check timeout and recovery. Inject bad CRC and confirm no invalid write.
3. For `main_app_bridge.c`, connect a downstream slave and an upstream master.
   Change a downstream coil and holding register. Poll upstream after a refresh.
   The bridge exposes cached values. Check stale data after disconnect and
   avoid assuming upstream writes propagate downstream.
4. Save commit, board, toolchain, serial settings, expected and actual frames,
   [timing traces](driver.md) and pass/fail for each case.

## Troubleshooting

| Symptom | Check first | Next test |
|---|---|---|
| No response | Port, ID, 115200 8N2, A/B, reference, DE | Run the [known FC03 read](run.md); probe RX and USART TC |
| CRC or frame error | Parity, baud, termination, inter-character gap | Capture RX/TX with ModbusSniffer or analyzer; inject a valid frame after a bad one |
| Timeout/retry | 1 ms tick, response time, final stop bit | Disconnect and reconnect peer; check timeout and next good read |
| Wrong value or exception 02 | Raw address, FC, map entry, pointer lifetime | Read address 0 and inspect registered value |
| AVR reset / corrupted data | Stack margin, table sizes, clock | Inspect map/avr-size and measure high-water stack under interrupts |
| Bridge stale data | Both IDs, UARTs and downstream callback | Change downstream register, disconnect/reconnect, observe upstream cache |

Save the commit, target, toolchain, serial profile, TX/RX bytes and expected/actual value with the failing case.

## Local CI checks

See [workflow triggers and artifacts](release.md). Run these additional local checks with the target manager dependencies installed. It uses Make and recreates the output directory with `-r` when switching from Ninja.

```sh
--8<-- "snippets/verify.inc"
```

Both `test/hw_test/` projects link `modbus_lib.a`. They use USART1 (PB6/PB7), hardware DE (PB3), IRQ TX, TIM7 and 115200 8N2. The test compares ISR addresses in the ELF `.isr_vector` section against CMSIS IRQ numbers. CTest also runs both AVR initializers with simulated registers.

`check_firmware.py` builds eight examples and two bench projects with defaults. Use clean Debug and Release directories. `check_config.py` checks invalid options, collisions and a separate project. `check_matrix.py` builds 124 configurations per build type, including 16 pairs per bridge. `largest_frame` is a single function’s GCC stack report. Account for call depth and interrupts when measuring peak stack.

The current API is generated in `reports/doxygen/html/index.html`. Tracked HTML and CHM are historical snapshots. Simulated interrupts and hardware builds still require physical verification.
