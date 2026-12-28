# Sterownik RTU

Zacznij od [portowania](port.md). Porównaj pliki `Core/Src/modbus_driver_interface.c` przykładów master i slave G070RB z `lib/modbus/modbus_driver_interface.h`.

- Zwracaj trwałą strukturę `modbus_RTU_driver_struct_t` przez `get_master_RTU_driver_interface()` lub `get_slave_RTU_driver_interface()`. W mostku rozdziel stan RX, timery i callbacki.
- Zaimplementuj `init`, `send`, `enable_rcev`, `disable_rcev`. Ogranicz zapis do pojemności bufora.
- Zachowaj callbacki błędów ramki, zakończenia TX i upływu czasu. Dla RS-485 sprawdź kierunek przy ostatnim bicie stopu. Koniec DMA może nastąpić wcześniej.

## Podstawa czasu

Według `doc/Modbus_over_serial_line_V1_02.pdf` przy 9600 baud i 11 bitach znak trwa 11/9600 s. Sprawdź przerwę 1,5 znaku (około 1,72 ms) i rozdzielenie ramek 3,5 znaku (około 4,01 ms). Powyżej 19200 baud przyjmij odniesienia 750 i 1750 µs. Uwzględnij czas wykrycia bezczynności UART przed startem timera. Na STM32 po RTO odmierz pozostałą część 3,5T. Sprawdź zaokrąglenia na przewodzie.

Zarejestruj RX, TX i DE analizatorem. Wymuś przerwy po obu stronach każdego progu i sprawdź następną poprawną ramkę. Osobno zmierz milisekundowy timeout mastera.

Przy odbiorze użyj `modbus_RTU_store_byte()`. Przy false (brak bufora lub odebrano już 255 bajtów) zgłoś błąd ramki i zaczekaj na przerwę.
