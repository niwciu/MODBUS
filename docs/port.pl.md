# 02 · Przenieś sterownik

Zachowaj [pierwszy odczyt](run.md). Skopiuj przykład obok oryginału, aby zachować ścieżki względne. Zmień nazwę projektu CMake i użyj nowego katalogu wynikowego.

## STM32

Zachowaj razem startup płytki, CMSIS, skrypt linkera oraz `core_init.c`. Aby utworzyć samodzielny port, wskaż **nowy** katalog wynikowy i wykonaj w katalogu repozytorium

```sh
--8<-- "snippets/copy_port.inc"
```

Skopiuj wynikowy folder do projektu. Eksport obejmuje wszystkie wspólne źródła. Eksport zachowuje `DRIVER_DEFAULT` z manifestu, także dla portu obsługującego wyłącznie DMA/HW. Gotowe przykłady zachowują [ustawienia płytek](targets.md).

1. W `modbus_driver_config.h` dopasuj USART, piny TX/RX, funkcje alternatywne, piny DE, bramki RCC, zegary, timer i nazwy wektorów. Sprawdź kanał DMA i numer żądania TX w DMAMUX.
2. W `driver.cmake` określ `DRIVER_ROLE`, obsługiwane `DRIVER_PAIRS` oraz jeden `DRIVER_DEFAULT`. W `DRIVER_RESOURCES` wpisz unikalne nazwy peryferiów, wektorów i pinów. Zasoby zależne od trybu umieść w `DRIVER_RESOURCES_DMA`, `DRIVER_RESOURCES_HW` i `DRIVER_RESOURCES_SW`. Uzgodnij je z nagłówkiem. Mostek G070RB używa DMA1 Channel2 dla mastera i Channel1 dla slave’a. Kanały 2 i 3 współdzielą IRQ.
3. `stm32.cmake` określa rdzeń, prywatny nagłówek, jeden plik TX (`modbus_tx_irq.c` lub `modbus_tx_dma.c`) i jeden DE (`modbus_de_sw.c` lub `modbus_de_hw.c`). W `modbus_driver_private.h` nazwy prywatnych funkcji zależą od portu. Dopasuj getter i prefiks `MODBUS_PORT` do roli.
4. Dla własnej implementacji rejestrowej, LL lub HAL zastąp dołączenie `stm32.cmake` listami `DRIVER_CORE` i `DRIVER_HEADERS` ze ścieżkami opartymi na `${CMAKE_CURRENT_LIST_DIR}`. Zależności podaj w `DRIVER_INCLUDES`, `DRIVER_DEFINES` i `DRIVER_LIBRARIES`. Dla stałego transportu zadeklaruj jedną obsługiwaną parę i pomiń `DRIVER_SPLIT`. Nie trzeba zmieniać centralnego CMake. Wymagania HAL dotyczą wyłącznie danego portu. Ponowny eksport samodzielnego katalogu zachowuje lokalne pliki.
5. Wpisz w `DRIVER_MCU` tę samą rodzinę co w `MODBUS_MCU` projektu. Dla sterownika niezależnego od rodziny możesz pominąć `DRIVER_MCU`.
6. Jeśli przenosisz ISR do `irq.c`, przenieś do tego samego pliku również funkcję inicjalizacji NVIC. Dodaj plik do `DRIVER_CORE` i wywołaj tę funkcję z `init`. Sam słaby wektor startupu nie wymusza pobrania obiektu z archiwum. Zobacz `check_export()` w `test/driver/check_config.py`.

## AVR

Dopasuj MMCU i oscylator do płytki. Ustaw DDR, PORT i pin DE. Uzgodnij preskaler Timer1 z maskami start/stop. RX zapisuje bajt, UDRE dostarcza kolejny, TX sygnalizuje koniec transmisji. Zachowaj Timer2 dla zegara mastera.

Dla zegara 16 MHz przy 9600 baud użyj UBRR 103 w trybie normalnym. Przy 115200 baud port wybiera U2X i UBRR 16 (117647 baud, +2,12%). `modbus_avr_baud.h` odrzuca błąd dzielnika powyżej 2,5%, przekroczenie zakresu UBRR i przepełnienie Timer1. Inicjalizacja zwraca wtedy `MODBUS_INIT_INVALID_ARG_ERR` bez zmiany aktywnych ustawień. Sprawdź też tolerancję zegarów obu urządzeń.

Port AVR ogranicza prędkość do 115200 baud i wymaga co najmniej 1496 cykli CPU na znak 11-bitowy. To budżet projektowy. Potwierdź odbiór ciągły pod obciążeniem na płytce. STM32 sprawdza 16-bitowy BRR, nadpróbkowanie 16, błąd dzielnika do 2,5% oraz zakres timera 1 MHz.

## Kontrakt sterownika
<div class="bus"><span>enable_rcev</span><b>→</b><span>RX · timer</span><b>→</b><span>callback</span><b>→</b><span>check_modbus_request()</span></div>
W `modbus_driver_interface.c` zaimplementuj [tablicę sterownika](driver.md). Zachowaj wskaźnik RX do wyłączenia odbioru.
```c
@@subscriptions@@
```

1. W init przygotuj GPIO, UART i timery. Przechowuj osobny callback dla każdej subskrypcji.
2. W enable_rcev zachowaj bufor, kontroluj wolne miejsce i odrzuć przepełnienie. W disable_rcev zatrzymaj RX przed zwolnieniem bufora.
3. W send przełącz DE, przekaż dane do TX, poczekaj na koniec transmisji, przywróć kierunek i zgłoś zakończenie callbackiem.
4. Zgłaszaj błędy ramki i przerwy z odpowiednich procedur przerwań. Porównaj implementację z poniższą tablicą.

```c
@@table@@
```
Powtórz krok 1. Jeśli są bajty bez ramki, zmierz oba zdarzenia czasowe i sprawdź wektor IRQ.

## Minimalny szkielet sterownika

Dla kompletnego działającego targetu użyj wskazanego wcześniej dostarczonego szablonu. Poniższy szkielet to **przykład kontraktu sprawdzany składniowo**, nie gotowy firmware: zaimplementuj funkcje płytki i wywołuj zdarzenia z właściwych ISR. Warstwa sprzętowa odpowiada za błędy UART, piny RX/DE, timery RTU i powrót do synchronizacji; ustal stan odbioru na granicy nowej poprawnej ramki. Dla mastera użyj osobnego gettera i instancji.

```c
--8<-- "snippets/driver.inc"
```

| Zdarzenie sprzętowe | Akcja sterownika |
|---|---|
| Bajt RX | Zapis przez `modbus_RTU_store_byte`, restart timera, zgłoszenie przepełnienia |
| 1.5T, a potem łącznie 3.5T | Zgłoś każde zdarzenie na właściwej granicy |
| Obsługa UART TXE lub DMA | Podaj bajty; jeszcze nie zgłaszaj końca TX |
| USART TC | Przywróć DE do odbioru i zgłoś zakończenie transmisji |

Przed wymianą działającego sterownika zbuduj nowy i wykonaj [listę testów sprzętowych](testing.md).

[Dołącz bibliotekę →](link.md)
