# Modbus RTU library for embedded C

> **Release blocked.** Read the [review findings and migration guide](docs/migration.md) before integrating this development snapshot.
![GitHub License](https://img.shields.io/github/license/niwciu/MODBUS)  
![GitHub top language](https://img.shields.io/github/languages/top/niwciu/MODBUS)
![GitHub Release](https://img.shields.io/github/v/release/niwciu/MODBUS)  


# Features
- Contains Modbus RTU Master and Slave implementation
- Support the following functions:
  - Read Coils (0x01)
  - Read Discrete Inputs (0x02)
  - Read Holding Registers (0x03)
  - Read Input Registers (0x04)
  - Write Single Coil (0x05)
  - Write Single Register (0x06)
  - Write Multiple Coils (0x0F)
  - Write Multiple registers (0x10)
- Possible to run master and slave functionality on one hardware platform
- Contains examples of:
  - Modbus Master RTU implementation
  - Modbus Slave RTU implementation
  - Modbus Master & Slave implementation on one hardware platform
- Unity host tests and hardware test projects

## Start here

[Start](docs/index.md) · [Example](docs/run.md) · [Port](docs/port.md) · [Link](docs/link.md) · [Roles](docs/roles.md) · [API](docs/api.md) · [RTU driver](docs/driver.md) ·
[Build and test](docs/testing.md) · [Po polsku](docs/index.pl.md)

## Documentation preview

From the repository root with Python 3.11 and a POSIX shell run

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements-docs.txt
python snippets/check.py --integration
mkdocs build --strict
python snippets/check_links.py
mkdocs serve
```

Open http://127.0.0.1:8000/ and stop with Ctrl+C.

[Contributing](docs/contributing.md) · [Changelog](docs/changelog.md) ·
[Release procedure](docs/release.md) · [MIT license](LICENSE) ·
[Legacy wiki](https://github.com/niwciu/MODBUS/wiki)

## Building and testing

Run from the repository root. The host suite requires a C compiler, CMake and Ninja.
For coverage, formatting and static analysis, install the packages in
`test/__embedded_target_manager/requirements.txt`, clang-format 18 and Cppcheck.

```sh
cmake -S test/modbus -B test/modbus/out -GNinja
cmake --build test/modbus/out --target run
cmake --build test/modbus/out --target ccc
cmake -S test/modbus -B build-sanitized -GNinja -DMODBUS_SANITIZERS=ON
cmake --build build-sanitized
ctest --test-dir build-sanitized --output-on-failure
```

For a separate Make build, run `python3 target_manager.py -c CI.yaml` from
`test/__embedded_target_manager`. Use `-r` when switching generators. It recreates
the module's `out` directory.

Run `python3 test/driver/check_firmware.py` with GCC, avr-gcc, avr-libc,
arm-none-eabi-gcc and newlib installed. It links the driver templates, exercises
STM32 receive interrupts and the bridge application on the host, then builds
Debug and Release firmware and checks interrupt symbols and the AVR SRAM reserve.
Hardware measurements still require a board and an RS-485 transceiver.

## Integration notes

- The library is under `lib/modbus`. Put the application's configuration include
  directory first when overriding `modbus_config.h`. See the ATmega328P examples.
- Check `modbus_master_init()` and `modbus_slave_init()` for `MODBUS_INIT_OK`.
  Rejected initialization leaves the current configuration unchanged. Use
  `fun_code` in error reports and the driver signatures in `modbus_driver_interface.h`.
- The default response timeout is 1000 ms. Allow time for the complete response
  and the RTU silence interval. Keep the master 1 ms tick running.
- Examples use ID 1, 8N2, 9600 baud on AVR and 115200 baud on STM32.
  The bridge uses separate upstream and downstream buses. The same ID can be
  used on both. Assign distinct IRQ handlers when combining driver templates.
- For a standalone STM32 template select the port-specific configuration in
  `examples/modbus driver templates`, name it `modbus_master_driver_config.h` or
  `modbus_slave_driver_config.h`, and compile the matching driver interface.
  DMA handlers are included in the driver. No separate DMA header is required.
- Run `mkdir -p reports/doxygen && (cd doc && doxygen Doxyfile)` with Graphviz
  installed. Open `reports/doxygen/html/index.html` for the current API.
  The checked-in HTML and CHM are historical snapshots.

***
![myEmbeddedWayBanerWhiteSmaller](https://github.com/user-attachments/assets/f4825882-e285-4e02-a75c-68fc86ff5716)
***
