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

Poniższy moduł pokazuje cały cykl żądania i odpowiedzi. Jego tick 1 ms podłącz do SysTick lub TIMER2_COMPA_vect.
```c
--8<-- "snippets/master.inc"
```
Kompiluj ten moduł w programie zamiast istniejących callbacków mastera. Po przygotowaniu sprzętu wywołaj `start_master()`; kontynuuj tylko po `MODBUS_INIT_OK`. Wywołuj `request_sample()` raz na okres próbkowania aplikacji, tylko gdy `master_sample_pending()` jest false i odebrano poprzedni wynik. `master_app_poll()` działa w każdym obiegu głównej pętli; `master_app_1ms_tick()` dokładnie raz na ms (nie dubluj ticka z przykładu). Trzy funkcje `master_take_*` wywołuj w pętli z adresami wyjściowymi. Poprawna próbka to 2001; odczyt zdarzenia błędu zeruje jego flagę. Ten przykład obsługuje tylko jedno żądanie FC03 w toku.

| Wynik kolejki | Działanie |
|---|---|
| `MODBUS_MASTER_REQUEST_SENDED_TO_QUEUE` | Czekaj na callback odpowiedzi lub błędu, to jeszcze nie sukces na łączu |
| `MODBUS_MASTER_FREE_QUEUE_EMPTY_ERROR` | Odłóż kolejne żądanie; nadal obsługuj manager |
| `MODBUS_MASTER_LIB_PDU_REQ_ERROR` | Sprawdź argumenty, adres i liczbę danych |
| `MODBUS_MASTER_LIB_RTU_SEND_ERROR` | Zdiagnozuj sterownik/RTU przed ponowieniem |

Callback błędu komunikacji odróżnia CRC/ramkę od timeoutu przez `resp_read_error`; callback wyjątku zgłasza poprawną odpowiedź błędną protokołu ze slave’a. Odłącz peer i obserwuj timeout; oddzielnie z PC wyślij żądanie adresu spoza mapy i obserwuj wyjątek protokołu. Nie ponawiaj zapisu bez sprawdzenia skutków.

Przykład kolejkuje razem odczyt i zapis cewki. Aby zapisać świeżą wartość, zaplanuj zapis dopiero po callbacku odczytu.

## Bridge

<div class="bus"><span>ID 1 ↓ · FC01 / FC03</span><b>→</b><span>bridge_coil_data / bridge_hreg_data</span><b>→</b><span>ID 1</span></div>
Użyj dwóch niezależnych sterowników. Ustaw urządzenie podrzędne na ID 1. W main_app_bridge uruchom slave, zarejestruj tablice, uruchom master, następnie obsługuj obie role i odpytywanie. W aplikacji sprawdź oba wyniki init. SysTick wywołuje main_app_bridge_1ms_tick raz na ms.
```c
@@callbacks@@
```
Zmień rejestr 0 po stronie podrzędnej. Po udanym odświeżeniu odczytaj go od strony nadrzędnej. Przy starych danych sprawdź ID, liczbę elementów i oba UART-y. Dodaj flagę ważności i czas próbki na wypadek utraty połączenia. Zapisy z góry nie są automatycznie przekazywane.
