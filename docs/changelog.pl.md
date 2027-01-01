# Historia zmian

## v0.1.0 · Kandydat przygotowany 2027-01-01

Pierwsze planowane wydanie statycznej biblioteki w C dla ról Modbus RTU Master, Slave i Bridge. Sprawdzono kompilację przykładów STM32G070, STM32G474 i ATmega328P. Testy HIL na sprzęcie pozostają do wykonania. Status publikacji podaje [GitHub Releases](https://github.com/niwciu/MODBUS/releases).

W istniejących aplikacjach sprawdź wynik inicjalizacji, zmień `fun_conde` na `fun_code` i uwzględnij zmianę limitu czasu z 20 na 1000 ms. Zobacz [migrację](migration.md).

- Dodano wybór ról, TX i DE w CMake, osobne manifesty portów i testy wszystkich par.
- Dodano ścieżkę integracji PL/EN, wykaz plików i plan testów sprzętowych.
- Dodano kontrole dokumentacji i osobne próby Pages i Release bez publikacji.
- Zmieniono walidację RTU, odbiór, timeout, adresy przykładów, ustawienia pamięci AVR i kontrole firmware.
