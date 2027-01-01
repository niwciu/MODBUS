# API i konfiguracja

Przed startem sprawdź [migrację](migration.md). Obie funkcje inicjalizacji zwracają `e_modbus_init_t`. Rozpocznij obsługę tylko po `MODBUS_INIT_OK`. [Przykłady użycia](roles.md) pokazują pętlę i przerwanie zegarowe.

Ponowną inicjalizację wykonuj tylko przy pustej kolejce, bez trwającej transmisji, odbioru, oczekiwania na odpowiedź ani odmierzania przerwy po ramce lub błędzie. Na czas zmiany zatrzymaj obsługę roli i jej przerwania. Aplikacja odpowiada za spełnienie tych warunków. Błędne parametry nie zmieniają konfiguracji.

## Master

Nazwy w tabeli poprzedź `modbus_master_`. Adres dotyczy obiektu, ID identyfikuje urządzenie.

| FC | Funkcja | Argumenty w kolejności |
|---|---|---|
| 01, 02 | `read_coils`, `read_discrete_inputs` | adres, liczba, ID |
| 03, 04 | `read_holding_reg`, `read_input_reg` | adres, liczba, ID |
| 05, 06 | `write_single_coil`, `write_single_reg` | adres, ID, wartość |
| 0F, 10 | `write_multiple_coils`, `write_multiple_reg` | adres, liczba, ID, wskaźnik danych |

FC0F/FC10 kopiują wartości do bufora żądania synchronicznie, przed umieszczeniem w kolejce. Tablica wywołującego musi być ważna w czasie wywołania, ale w odróżnieniu od danych slave’a nie musi istnieć po jego zakończeniu. Przykłady wymagają zapisywalnej mapy obejmującej oba adresy.

```c
--8<-- "snippets/write.inc"
```

Potwierdzenie zapisu odbierz przez `modbus_master_coil_write` lub `modbus_master_hreg_write`. Sprawdź wynik dodania do kolejki. Odczyty przekazują poszczególne wartości do funkcji aplikacji. Dla zapisu sprawdź potwierdzony zakres. Wyjątek protokołu ma osobny callback dla danej grupy danych. Błędy CRC i ramki raportuj oddzielnie od timeoutu.

Od potwierdzenia TX (USART TC) licz 1000 wywołań `update_modbus_master_timout_timer()` co 1 ms przy ustawieniu domyślnym. Zakończenie 3,5T musi poprzedzić ostatni tick. Jeśli oba przerwania oczekują jednocześnie, rozstrzyga kolejność obsługi. Ostatni tick obsłużony pierwszy oznacza timeout. Późniejsze wywołanie managera nie przesuwa terminu. Dokładność zależy od fazy i regularności zegara.

W callbacku mastera możesz dodać żądanie do kolejki. Rekurencyjne wywołanie `update_modbus_master_manager()` wraca bez ponownej obsługi ramki. Uruchamiaj manager z jednej pętli lub jednego zadania. Zabezpieczenie przed rekurencją nie synchronizuje wątków.

## Slave

Wywołuj `check_modbus_request()` z jednej pętli lub jednego zadania. Rekurencyjne wywołanie z callbacku slave od razu wraca. Każde żądanie wywołuje jedno powiadomienie. Zabezpieczenie nie synchronizuje wątków.

Funkcje `register_app_data_to_modbus_slave_*_table` przyjmują adres oraz wskaźnik do trwałej zmiennej. Użyj `modbus_coil_disin_t` dla coils i din, a `modbus_reg_t` dla inreg i hreg. Zabezpiecz dostęp współbieżny z przerwań. Rejestruj każdą pozycję osobno.

## Mapa adresów

| Obiekt | FC odczyt | FC zapis | Typ C | Surowy adres / typowy zapis |
|---|---|---|---|---|
| Cewka | 01 | 05, 0F | `modbus_coil_disin_t` | 21 / 00022 |
| Wejście dyskretne | 02 | — | `modbus_coil_disin_t` | 0 / 10001 |
| Rejestr wejściowy | 04 | — | `modbus_reg_t` | 0 / 30001 |
| Rejestr holding | 03 | 06, 10 | `modbus_reg_t` | 0 / 40001 |

Wysyłaj surowy adres PDU liczony od zera, nie numer rejestru wyświetlany jako 4xxxx. Mapy są niezależne; adres niezarejestrowany/poza zakresem zwraca wyjątek 02. Wyjątek 01 oznacza niedozwoloną funkcję, a wyjątek 03 niedozwoloną wartość danych. Sprawdź mapę konkretnego urządzenia i prawa dostępu; nie zakładaj, że adres jest zapisywalny.

## Konfiguracja

W `lib/modbus/modbus_config.h` ustaw pojemność kolejki (10), timeout w ms (1000), liczbę ponowień (1) oraz rozmiary czterech tablic (po 100 poza UNIT_TEST). To wartości zastane. Przelicz czas transmisji, ryzyko ponowienia zapisu i szczytowe zużycie SRAM. Przebuduj wszystkie moduły.

[Sygnatury, typy i ustawienia](inventory.md)
