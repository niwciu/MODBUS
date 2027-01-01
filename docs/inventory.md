# File checklist · Lista plików

> Reference generated from the current checkout. Verify with `python snippets/check.py --integration` before using the guide. Odniesienia generowane z bieżącego checkoutu. Przed użyciem sprawdź powyższym poleceniem.

**R** required for the selected example / wymagane dla przykładu · **P** port or replace / dostosuj lub zastąp · **O** optional / opcjonalne · **G** generated / wynik kompilacji.

## [01](run.md) · [Przykład](run.md)

| File under examples/ · Plik | Action · Zadanie | Check · Kontrola |
|---|---|---|
| R `<board>_MODBUS_<role>/CMakeLists.txt` | MCU, C_SRCS, INCLUDE_DIRS, ASM_SRCS (STM32), MMCU (AVR) | `target_link_libraries` |
| G `<build>/modbus/modbus_lib.a` | selected roles and drivers / wybrane role i sterowniki | ELF, map |
| R `config/STM32/Toolchain-arm-gcc.cmake`, `compiler_flags.cmake` | compiler, Cortex and ELF / kompilator i rdzeń | CPU, ABI |
| R `config/AVR/Toolchain-AVR-gcc.cmake`, `AVR_compiler_flags.cmake` | compiler, clock / kompilator, zegar | avr-size, SRAM |
| P `Core/Src/main.c`, `Core/Inc/main.h` | startup, baud, addresses / start, prędkość, adresy | main_app_* |
| G `out/` | regenerate after toolchain changes / odtwórz po zmianie narzędzi | ELF |

## [02](port.md) · [Płytka](port.md)

| File · Plik | Action · Zadanie | Check · Kontrola |
|---|---|---|
| P `Core/Startup/*.s`, `Drivers/CMSIS/`, `linker.ld` | STM32 vectors and memory / wektory i pamięć | IRQ, map |
| P `Core/Inc/core_init.h`, `Core/Src/core_init.c` | STM32 clocks, SysTick / zegary | 1 ms |
| R `syscalls.c`, `sysmem.c` where linked / jeśli linkowane | G474RE slave borrows G070RB slave sources / zależność od G070RB | linker |
| P `Drivers/modbus_<role>/driver.cmake`, `modbus_driver_config.h` | resources and wiring / zasoby i piny | RX, TX, DE |
| P `modbus_driver_interface.c`, `modbus_driver_private.h` (STM32), `stm32.cmake` | separate instance per role / osobna instancja na rolę | independent IRQ |
| P `LED_driver.h`, `LED_driver.c` | slave demo only / tylko demo slave | coil 21 |

## [03](link.md) · [Projekt](link.md)

| File under lib/modbus · Plik | Action · Zadanie | Check · Kontrola |
|---|---|---|
| R `CMakeLists.txt`, `modbus.cmake`, `common/`, `master_internall/`, `slave_internall/` | keep library tree / zachowaj strukturę | modbus_lib |
| P `modbus_config.h` | one effective configuration / jedna konfiguracja | inspect include order, especially AVR master and slave Core/Inc/modbus_config.h |
| R `modbus_public_type.h`, `modbus_driver_interface.h` | shared types and contract / typy i kontrakt | compiler warnings |
| R `modbus_slave.c/.h`, `modbus_master.c/.h` | selected role / wybrana rola | init status |

## [04](roles.md) · [Aplikacja](roles.md)

| File · Plik | Action · Zadanie | Check · Kontrola |
|---|---|---|
| P `examples/src/main_app_slave.c/.h` | register_modbus_data, update_LED | FC03, FC05 |
| P `examples/src/main_app_master.c/.h` | update_modbus_data, main_app_master_1ms_tick | queue, timeout |
| P `examples/src/main_app_bridge.c/.h` | register_bridge_slave_data, update_bridge_requests | FC01, FC03 |
| P `Core/Src/modbus_master_data_interface.c` | implement callbacks from `modbus_master_data_interface.h` / zaimplementuj callbacki | linker map vs `master_internall/modbus_master_data_interface_weak.c` |
| O `modbus_slave.h` event hooks | register_slave_req_recived_event_cb, register_slave_resp_send_event_cb | event counts / liczba zdarzeń |

## Source locations · Pliki źródłowe

Read exact declarations in these headers or generate Doxygen using [Testing](testing.md). Sygnatury odczytaj w nagłówkach lub wygeneruj Doxygen wg instrukcji testów.

@@inventory@@
