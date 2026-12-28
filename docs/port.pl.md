# 02 · Przenieś sterownik

Zachowaj [pierwszy odczyt](run.md). Skopiuj przykład obok oryginału, aby zachować ścieżki względne. Zmień nazwę projektu CMake i użyj nowego katalogu wynikowego.

## STM32

Dostosuj łącznie `core_init.c`, wektory startowe, urządzenie CMSIS, flagi CPU i pamięć linkera. Użyj pary plików sterownika z przykładu. W `examples/modbus driver templates` wybierz MCU, rolę i port. Dla STM32 skopiuj `modbus_<rola>_driver_config_<port>.h` jako `modbus_<rola>_driver_config.h`. Kompiluj odpowiedni `modbus_<rola>_driver_interface.c`. DMA jest częścią sterownika. Rozdziel IRQ lub użyj wspólnego handlera. Mostek G070RB używa DMA tylko dla mastera.

Zacznij bez DMA. Uzgodnij bramki RCC, częstotliwości, port, maski trybu, funkcje alternatywne, polaryzację DE i nazwę IRQ timera z wektorem startowym. DMA włącz po sprawdzeniu kanału, mapowania żądań i obsługi przerwań.

## AVR

Dopasuj MMCU i oscylator do płytki. Ustaw DDR, PORT i pin DE. Uzgodnij preskaler Timer1 z maskami start/stop. RX zapisuje bajt, UDRE dostarcza kolejny, TX sygnalizuje koniec transmisji. Zachowaj Timer2 dla zegara mastera.

## Kontrakt sterownika
<div class="bus"><span>enable_rcev</span><b>→</b><span>RX · timer</span><b>→</b><span>callback</span><b>→</b><span>check_modbus_request()</span></div>
W `modbus_driver_interface.c` zaimplementuj [tablicę sterownika](driver.md). Zachowaj wskaźnik RX do wyłączenia odbioru. Zarejestruj callbacki przed włączeniem przerwań. Porównaj kolejność z kodem slave’a.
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

[Dołącz bibliotekę →](link.md)

Szablony G474RE obsługują przerwania DMA lokalnie. Pomiń `modbus_dma_it.h`. Przed próbami na sprzęcie uruchom `python3 test/driver/check_firmware.py`, aby połączyć szablony i sprawdzić firmware przykładów.
