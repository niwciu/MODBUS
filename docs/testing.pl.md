# Przykłady i testy

Polecenia wykonuj z katalogu repozytorium. Przygotuj CMake 3.20+, Ninja i GCC.

## Unity

```sh
--8<-- "snippets/unity.inc"
```

Wymagaj zera błędów i sprawdź liczbę pominiętych testów. Atrapy sterowników testują maszyny stanów RTU. Okablowanie i opóźnienia przerwań wymagają pomiaru.

## Integracja programowa

Po kompilacji uruchom `ctest --test-dir test/modbus/out -L integration -V`. Grupy Unity w `test/integration` łączą publiczne API obu ról ze sterownikami G070 i rejestrami CMSIS w RAM dla wszystkich 16 kombinacji IRQ/DMA oraz programowego i sprzętowego DE na obu portach. Sprawdzają wymianę ramek, CRC, wyjątek, timeout, kierunek DE i powrót po błędzie DMA. Osobny test odtwarza starszy sterownik zerujący callbacki. CI uruchamia je również w Release i z ASan/UBSan. Symulacja wywołuje przerwania ręcznie. Pomiary na magistrali należą do HIL.

## Firmware

Wybierz [projekt](targets.md), osobny katalog wynikowy i kompilator z nagłówkami docelowymi. Dla STM32 użyj arm-none-eabi-gcc i [instrukcji startowej](run.md). Dla AVR przygotuj avr-gcc, avr-libc i Make.

```sh
--8<-- "snippets/avr.inc"
```

Sprawdź zegar i bezpieczniki przed programowaniem. Poniższe kontrole obejmują kompilację firmware i symulacje na hoście.

## Integracja i sprzęt

1. Porównaj `examples/src/main_app_master.c`, `main_app_slave.c` i definicje pinów. Uzgodnij parametry łącza, ID i interfejs fizyczny. Na stanowisku użyj pary projektów G070RB w `test/hw_test/`.
2. Odczytaj znany rejestr, zapisz i odczytaj testową cewkę. Odłącz urządzenie i sprawdź timeout oraz powrót komunikacji. Po błędnym CRC dane powinny pozostać niezmienione.
3. Dla `main_app_bridge.c` podłącz mastera i slave’a po przeciwnych stronach. Zmień cewkę i rejestr holding w slave, odczytaj po odświeżeniu przez mostek. Sprawdź stare dane po rozłączeniu. Nie zakładaj przekazywania zapisów.
4. Zapisz commit, płytkę, narzędzia, ustawienia, ramki oczekiwane i zmierzone, [przebiegi](driver.md) oraz wynik każdego przypadku.

## Diagnostyka

| Objaw | Sprawdź najpierw | Następna próba |
|---|---|---|
| Brak odpowiedzi | Port, ID, 115200 8N2, A/B, odniesienie, DE | [Znany odczyt FC03](run.md); zmierz RX i USART TC |
| CRC lub błąd ramki | Parzystość, baud, terminację, przerwę między znakami | Zapisz RX/TX przez ModbusSniffer lub analizator; wyślij poprawną ramkę po błędnej |
| Timeout/ponowienie | Tick 1 ms, czas odpowiedzi, ostatni bit stopu | Odłącz i podłącz peer; sprawdź timeout i następny poprawny odczyt |
| Zła wartość lub wyjątek 02 | Surowy adres, FC, mapę, czas życia wskaźnika | Odczytaj adres 0 i sprawdź zarejestrowaną wartość |
| Reset AVR / uszkodzone dane | Zapas stosu, rozmiary tablic, zegar | Sprawdź mapę/avr-size i zmierz szczyt stosu przy przerwaniach |
| Nieświeże dane bridge | Oba ID, UART-y i callback z dołu | Zmień rejestr na dole, odłącz/podłącz, obserwuj cache na górze |

Do przypadku błędnego zapisz commit, target, narzędzia, parametry portu, bajty TX/RX i wynik oczekiwany/rzeczywisty.

## Lokalne kontrole CI

Sprawdź [wyzwalacze i artefakty](release.md). Poniższe dodatkowe kontrole wymagają zależności target managera. Przy przejściu z Ninja na Make opcja `-r` odtwarza katalog wynikowy.

```sh
--8<-- "snippets/verify.inc"
```

Oba projekty `test/hw_test/` linkują `modbus_lib.a`. Zachowują USART1 (PB6/PB7), sprzętowe DE (PB3), TX IRQ, TIM7 i 115200 8N2. Test porównuje adresy ISR w sekcji ELF `.isr_vector` z numerami IRQ w CMSIS. CTest obejmuje także inicjalizację obu ról AVR na symulowanych rejestrach.

`check_firmware.py` buduje osiem przykładów i dwa projekty stanowiskowe z ustawieniami domyślnymi. Użyj czystych katalogów Debug i Release. `check_config.py` sprawdza błędne opcje, konflikty i osobny projekt. `check_matrix.py` buduje po 124 konfiguracje na tryb, w tym 16 par na każdy mostek. Wynik `largest_frame` pochodzi z raportów GCC dla pojedynczej funkcji. Do oceny szczytu stosu uwzględnij łańcuch wywołań i przerwania.

Bieżące API powstaje w `reports/doxygen/html/index.html`. Wersjonowane HTML i CHM są archiwalne. Symulacje przerwań i kompilacje wymagają weryfikacji sprzętowej.
