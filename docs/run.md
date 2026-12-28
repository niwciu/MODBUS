# 01 · Run an example

[Edit all eight examples · Edycja ośmiu przykładów](targets.md)

Use a bench device isolated from production. [Review the known issues](migration.md) before connecting. Start with G474RE slave and an external RTU master.

## Build and debug

Install CMake 3.20+, Ninja and arm-none-eabi-gcc with newlib. Run at the repository root.
```sh
--8<-- "snippets/build.inc"
```
The default is SLAVE, IRQ TX and hardware DE. Check **Current configuration** before wiring. Open the generated ELF in the debugger. Select STM32G474RE and ST-LINK/SWD. Check the board, program and verify the image, reset and stop in `main_app_slave`. Resume before sending traffic. Breakpoints distort timing.

For ATmega328P select [the AVR build](testing.md). Check 16 MHz, PD2 direction and 9600 baud. Measure stack margin under load before deployment.

## First read

Follow `Drivers/modbus_slave/modbus_driver_config.h`. Connect USART3 PB10 TX, PB11 RX and PB14 DE through a compatible RS-485 transceiver to the test adapter. Use 115200 8N2 for this example (NONE sets USART_CR2_STOP_1).
<div class="bus"><span>115200 · NONE · ID 1</span><b>→</b><span>FC03 · 0 · qty 1</span><b>→</b><span>2001 · 0x07D1</span></div>
Expected value before writes. If silent, probe RX and DE, check the ID and use raw address 0. Change `hreg_data[0]` in the initializer in `examples/src/main_app_slave.c` to 2002, rebuild and repeat.

Change baud at the call in `Core/Src/main.c`, parity at initialization in the shared app. Match its `Slave_ID` (1) to `SLAVE_ADDRES_EXAMPLE_NODE` (1) in the master’s `Core/Inc/main.h`. Shared edits affect all boards.

## Verify from a PC

Use a USB–RS-485 adapter with automatic direction control. Connect bus A/B and signal reference (GND) according to both datasheets; A/B labels are not universal. Use suitable bus termination; do not connect RS-485 directly to MCU pins.

```sh
python3 -m venv .venv-modbus
. .venv-modbus/bin/activate
python -m pip install pyserial==3.5
python snippets/pc_rtu.py --dry-run
python snippets/pc_rtu.py --port /dev/ttyUSB0
```

The first command validates RTU encoding without hardware. The second sends FC03 to ID 1, raw address 0 and prints `FC03 address 0: 2001 (PASS)`. Replace the port name with your adapter (e.g. COM4 on Windows). If you changed the example value, add `--expected 2002`.

On an isolated demo only, add `--write-coil` to toggle coil 21 (FC05), verify it (FC01) and restore the initial state. The LED should follow. The script attempts restoration even on errors; verify the coil after an interrupted run. No coil write occurs by default.

[Wire test and diagnostic checklist](testing.md).

[Port the driver →](port.md)
