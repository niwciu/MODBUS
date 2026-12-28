# API i konfiguracja

Przed startem sprawdź [migrację](migration.md). Obie funkcje inicjalizacji zwracają `e_modbus_init_t`. Rozpocznij obsługę tylko po `MODBUS_INIT_OK`. [Przykłady użycia](roles.md) pokazują pętlę i przerwanie zegarowe.

## Master

Nazwy w tabeli poprzedź `modbus_master_`. Adres dotyczy obiektu, ID identyfikuje urządzenie.

| FC | Funkcja | Argumenty w kolejności |
|---|---|---|
| 01, 02 | `read_coils`, `read_discrete_inputs` | adres, liczba, ID |
| 03, 04 | `read_holding_reg`, `read_input_reg` | adres, liczba, ID |
| 05, 06 | `write_single_coil`, `write_single_reg` | adres, ID, wartość |
| 0F, 10 | `write_multiple_coils`, `write_multiple_reg` | adres, liczba, ID, wskaźnik danych |

Do czasu potwierdzenia sposobu kopiowania utrzymuj bufory zapisu do zakończenia operacji. Sprawdź wynik dodania do kolejki. Odczyty przekazują poszczególne wartości do funkcji aplikacji. Dla zapisu sprawdź potwierdzony zakres. Wyjątek protokołu ma osobny callback dla danej grupy danych. Błędy CRC i ramki raportuj oddzielnie od timeoutu.

## Slave

Funkcje `register_app_data_to_modbus_slave_*_table` przyjmują adres oraz wskaźnik do trwałej zmiennej. Użyj `modbus_coil_disin_t` dla coils i din, a `modbus_reg_t` dla inreg i hreg. Zabezpiecz dostęp współbieżny z przerwań. Rejestruj każdą pozycję osobno.

## Konfiguracja

W `lib/modbus/modbus_config.h` ustaw pojemność kolejki (10), timeout w ms (1000), liczbę ponowień (1) oraz rozmiary czterech tablic (po 100 poza UNIT_TEST). To wartości zastane. Przelicz czas transmisji, ryzyko ponowienia zapisu i szczytowe zużycie SRAM. Przebuduj wszystkie moduły.

[Sygnatury, typy i ustawienia](inventory.md)
