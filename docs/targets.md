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

M/S use `Core/Inc/modbus_driver_config.h` and `Core/Src/modbus_driver_interface.c`. B uses separate pairs with `modbus_master_driver_` and `modbus_slave_driver_` prefixes. Edit the supplied sources and CMakeLists.txt. Regenerate out/ after changing MCU or compiler. Keep startup, CMSIS and linker inputs under version control.

M/S mają wspólny schemat nazw sterownika, B osobne pary dla obu ról. Edytuj dostarczone źródła i CMakeLists.txt. Po zmianie MCU lub kompilatora wygeneruj ponownie out/. Zachowaj w repozytorium startup, CMSIS i skrypt linkera.

[Build](testing.md) · [Kompilacja](testing.md) · [Files / Pliki](inventory.md)
