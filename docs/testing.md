# Examples and testing

Run commands from the repository root with CMake 3.20+, Ninja and GCC.

## Host baseline

```sh
--8<-- "snippets/unity.inc"
```

Require zero Unity failures and check the ignored count. The mock drivers exercise
RTU state machines on the host. They cannot verify UART wiring or interrupt latency.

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

## Local CI checks

```sh
--8<-- "snippets/verify.inc"
```

The current API is generated in `reports/doxygen/html/index.html`. Tracked HTML and CHM are historical snapshots. Simulated interrupts and hardware builds still require physical verification.
