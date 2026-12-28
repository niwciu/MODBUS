# 04 · Połącz aplikację

Po [linkowaniu](link.md) wybierz jedną aplikację. Przerwij start przy błędzie inicjalizacji.

## Slave

W module aplikacji po przygotowaniu sprzętu wywołaj `start_slave()`. Po sukcesie wykonuj `check_modbus_request()` w każdym obiegu pętli.
```c
--8<-- "snippets/slave.inc"
```
Rozszerz mapę według pętli w `register_modbus_data`. Zmień równocześnie EXAMPLE_DATA_QTY i inicjalizatory. Cewka 21 steruje LED przykładu. Zachowaj miejsce dla tego adresu. Opcjonalne callbacki zdarzeń obserwują żądania i odpowiedzi.
```c
@@register@@
```

## Master

Uruchom `modbus_master_init(RTU, 115200, NONE)`. Po MODBUS_INIT_OK wywołaj raz `request_sample()`. W pętli wykonuj `update_modbus_master_manager()`. W przykładzie użyj wspólnego ticka z SysTick lub TIMER2_COMPA_vect. We własnej aplikacji bez tego ticka wywołuj `update_modbus_master_timout_timer()` raz na ms.
```c
--8<-- "snippets/master.inc"
```
Dołącz funkcję zwrotną do programu. Po odpowiedzi oczekuj sample_ready i 2001. Wyzeruj flagę po odebraniu próbki. Przyjęcie do kolejki dopiero rozpoczyna transakcję. Przy pełnej kolejce odłóż pracę. Przed ponowieniem sprawdź parametry PDU lub awarię sterownika. Oddziel wyjątki, timeout i błędy komunikacji.

Przykład kolejkuje razem odczyt i zapis cewki. Aby zapisać świeżą wartość, zaplanuj zapis dopiero po callbacku odczytu.

## Bridge

<div class="bus"><span>ID 1 ↓ · FC01 / FC03</span><b>→</b><span>bridge_coil_data / bridge_hreg_data</span><b>→</b><span>ID 1</span></div>
Użyj dwóch niezależnych sterowników. Ustaw urządzenie podrzędne na ID 1. W main_app_bridge uruchom slave, zarejestruj tablice, uruchom master, następnie obsługuj obie role i odpytywanie. W aplikacji sprawdź oba wyniki init. SysTick wywołuje main_app_bridge_1ms_tick raz na ms.
```c
@@callbacks@@
```
Zmień rejestr 0 po stronie podrzędnej. Po udanym odświeżeniu odczytaj go od strony nadrzędnej. Przy starych danych sprawdź ID, liczbę elementów i oba UART-y. Dodaj flagę ważności i czas próbki na wypadek utraty połączenia. Zapisy z góry nie są automatycznie przekazywane.
