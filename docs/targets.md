# Edit examples · Edycja przykładów

Choose a directory under `examples/`. Change baud in `Core/Src/main.c` at the call below. The bridge arguments are slave first, master second.

Wybierz katalog pod `examples/`. Zmień prędkość w `Core/Src/main.c` przy podanym wywołaniu. W mostku pierwszy argument dotyczy slave’a, drugi mastera.

| Project · Projekt | Entry · Start | UART | Profile · Profil |
|---|---|---|---|
| ATmega328P_MODBUS_MASTER | `main_app_master(9600)` | USART0 | M |
| ATmega328P_MODBUS_SLAVE | `main_app_slave(9600)` | USART0 | S |
| STM32G070RB_MODBUS_MASTER | `main_app_master(115200)` | USART1 | M |
| STM32G070RB_MODBUS_SLAVE | `main_app_slave(115200)` | USART2 | S |
| STM32G070RB_MODBUS_BRIDGE | `main_app_bridge(115200, 115200)` | USART2 / USART1 | B |
| STM32G474RE_MODBUS_MASTER | `main_app_master(115200)` | USART1 | M |
| STM32G474RE_MODBUS_SLAVE | `main_app_slave(115200)` | USART3 | S |
| STM32G474RE_MODBUS_BRIDGE | `main_app_bridge(115200, 115200)` | USART3 / USART1 | B |

## M · Master

Edit `Core/Inc/main.h` for SLAVE_ADDRES_EXAMPLE_NODE, READ_COIL_ADR, WRITE_COIL_ADR and UPDATE_INTERVAL_MS. Change the polling sequence in `examples/src/main_app_master.c`. Defining READ_HREG_ADR alone does not schedule a read. In `Core/Src/modbus_master_data_interface.c` inspect `modbus_master_coil_read` and `modbus_master_hreg_read`. Implement `modbus_master_data_timeout_error` and `modbus_master_communication_error` for diagnostics.

W `Core/Inc/main.h` ustaw ID, adresy cewek i okres odpytywania wymienione powyżej. Kolejność zapytań zmień w `examples/src/main_app_master.c`. Samo ustawienie READ_HREG_ADR nie uruchamia odczytu. W pliku obsługi odpowiedzi sprawdź powyższe funkcje odbioru i dodaj diagnostykę timeoutu i błędów łącza.

## S · Slave

Edit `Slave_ID`, parity and arrays in `examples/src/main_app_slave.c`. Keep `register_modbus_data()` aligned with the array lengths. For a different LED adapt `Core/Src/LED_driver.c` and `Core/Inc/LED_driver.h`. Verify FC03 address 0 before changing coil 21.

W tym samym module ustaw ID, parzystość i tablice. Dopasuj pętlę rejestracji do ich długości. Przy zmianie LED dostosuj źródło i nagłówek sterownika diody. Przed zmianą cewki 21 sprawdź FC03 pod adresem 0.

## B · Bridge

Set BRIDGE_SLAVE_ID, DOWNSTREAM_SLAVE_ID, BRIDGE_DATA_QTY and BRIDGE_UPDATE_INTERVAL_MS in `Core/Inc/main.h`. In `examples/src/main_app_bridge.c` adjust each parity separately. Change both `register_bridge_slave_data` and `update_bridge_requests` when extending the map. Check callback bounds in the same response file as M.

W nagłówku ustaw oba ID, rozmiar mapy i okres odświeżania. W module mostka dopasuj osobno parzystość obu portów. Przy rozbudowie mapy zmień rejestrację i zapytania, a w pliku odpowiedzi jak dla M sprawdź granice tablic.

## Files · Pliki

| MCU | MASTER | SLAVE | BRIDGE master / slave |
|---|---|---|---|
| G070RB | DMA/HW | IRQ/HW | DMA/HW + IRQ/HW |
| G474RE | DMA/HW | IRQ/HW | DMA/HW + DMA/HW |
| ATmega328P | IRQ/SW | IRQ/SW | — |

Each example sets `MODBUS_REQUIRED_ROLE` to match its entry point and links `modbus_lib.a` once. Keep only application and board sources in `C_SRCS`.

Każdy przykład ustawia `MODBUS_REQUIRED_ROLE` zgodnie z punktem wejścia i linkuje `modbus_lib.a` jeden raz. W `C_SRCS` zostaw tylko źródła aplikacji i płytki.

Each STM32 role accepts IRQ/SW, IRQ/HW, DMA/SW and DMA/HW. G070R templates cover USART1–4. G474RE covers USART1–3 and UART4–5. AVR supports IRQ/SW only. The STM32 templates default to IRQ/SW. See [porting](port.md) and [CMake](link.md).

Każda rola STM32 obsługuje IRQ/SW, IRQ/HW, DMA/SW i DMA/HW. Szablony G070R obejmują USART1–4, a G474RE USART1–3 oraz UART4–5. AVR obsługuje tylko IRQ/SW. Szablony STM32 startują z IRQ/SW. Zobacz [portowanie](port.md) i [CMake](link.md).

| Template · Szablon | SW DE | HW DE |
|---|---|---|
| G070 USART4 | PB3 | PA15 AF4 |
| G474 UART4 | PB7 | PA15 AF8 |
| G474 UART5 | PB6 | PB4 AF8 |

For these three ports, rewire DE when switching modes. UART5 TX uses PC12 and RX uses PD2. Check the [ST pin data](https://github.com/STMicroelectronics/STM32_open_pin_data) for your package.

Na tych trzech portach zmiana trybu wymaga przepięcia DE. UART5 używa PC12 dla TX i PD2 dla RX. Sprawdź dane ST dla swojej obudowy.
