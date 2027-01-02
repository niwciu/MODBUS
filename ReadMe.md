![MODBUS embedded C library for Master, Slave and Bridge](docs/assets/modbus_banner.png)

# 🧩 MODBUS

**MODBUS** is a portable C library for embedded systems. Use Modbus RTU to read a sensor, expose registers to a controller or connect two RS-485 buses on one MCU.

![GitHub License](https://img.shields.io/github/license/niwciu/MODBUS)
![GitHub top language](https://img.shields.io/github/languages/top/niwciu/MODBUS)
![GitHub Release](https://img.shields.io/github/v/release/niwciu/MODBUS)
![GitHub branch check runs](https://img.shields.io/github/check-runs/niwciu/MODBUS/develop)
![CI Pipeline](https://github.com/niwciu/MODBUS/actions/workflows/CI_pipeline.yml/badge.svg?branch=develop)

This snapshot was prepared for **v0.1.0**. For published versions, check [GitHub Releases](https://github.com/niwciu/MODBUS/releases). Physical hardware-in-the-loop testing is pending.

## 🚀 Features

- Read coils, discrete inputs, holding registers and input registers (FC01–04).
- Write single or multiple coils and holding registers (FC05, FC06, FC0F, FC10).
- Queue master requests and handle CRC failures, exceptions, retries and timeouts.
- Build only the selected roles and drivers into **`modbus_lib.a`**. The library uses fixed buffers without heap allocation.

## 🔌 Roles and examples

| CMake role | Application | STM32G070RB | STM32G474RE | ATmega328P |
| --- | --- | --- | --- | --- |
| `MASTER` | Initiate requests | [Master](examples/STM32G070RB_MODBUS_MASTER/) | [Master](examples/STM32G474RE_MODBUS_MASTER/) | [Master](examples/ATmega328P_MODBUS_MASTER/) |
| `SLAVE` | Serve local data | [Slave](examples/STM32G070RB_MODBUS_SLAVE/) | [Slave](examples/STM32G474RE_MODBUS_SLAVE/) | [Slave](examples/ATmega328P_MODBUS_SLAVE/) |
| `BRIDGE` | Run both roles | [Bridge](examples/STM32G070RB_MODBUS_BRIDGE/) | [Bridge](examples/STM32G474RE_MODBUS_BRIDGE/) | — |

STM32 ports support IRQ or DMA transmission and software or hardware driver enable (DE). In a bridge, choose each port independently. Your application decides which data crosses the buses. AVR uses IRQ transmission and software DE.

## ⚙️ Quick start

Run the host tests from the repository root on `develop` with GCC, CMake 3.20+ and Ninja. No board is required.

```sh
cmake -S test/modbus -B test/modbus/out -G Ninja
cmake --build test/modbus/out
ctest --test-dir test/modbus/out --output-on-failure
```

**First hardware read.** [Build and flash the STM32G474RE slave](docs/run.md) using the [example commands](snippets/build.inc). Connect an RS-485 adapter at **115200 8N2**. Read one holding register from device **1**, raw address **0** (FC03). Before any writes, expect **2001** (`0x07D1`).

## 📘 Integration guide

Set `MODBUS_ROLE` and the driver directories before calling `add_subdirectory(lib/modbus)`. Link the library once with `target_link_libraries(firmware PRIVATE modbus_lib)`. See the [complete CMake example](snippets/link.inc).

| Step | English | Polski |
| --- | --- | --- |
| 01 | [Run an example](docs/run.md) | [Uruchom przykład](docs/run.pl.md) |
| 02 | [Port the driver](docs/port.md) | [Przenieś sterownik](docs/port.pl.md) |
| 03 | [Link your project](docs/link.md) | [Dołącz bibliotekę](docs/link.pl.md) |
| 04 | [Connect the application](docs/roles.md) | [Połącz aplikację](docs/roles.pl.md) |

These links follow the checked-out revision. [Preview the bilingual site locally](docs/contributing.md) to see the expanded code snippets.

[API](docs/api.md) · [Driver contract](docs/driver.md) · [Migration](docs/migration.md)

## 🧪 Tests and API reference

The Unity suite covers individual functions and complete RTU transactions with simulated interrupts. See [testing and Doxygen](docs/testing.md) for integration tests, firmware checks and API generation.

## 📄 License

[MIT](LICENSE) · [Third-party materials](THIRD_PARTY.md) · [Contributing](docs/contributing.md) · [Changelog](docs/changelog.md)

Modbus is a trademark of Schneider Electric. This independent project is not affiliated with Schneider Electric.

***
![myEmbeddedWayBanerWhiteSmaller](https://github.com/user-attachments/assets/f4825882-e285-4e02-a75c-68fc86ff5716)
***
