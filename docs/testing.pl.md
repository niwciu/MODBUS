# Przykłady i testy

Polecenia wykonuj z katalogu repozytorium. Przygotuj CMake 3.20+, Ninja i GCC.

## Unity

```sh
--8<-- "snippets/unity.inc"
```

Wymagaj zera błędów i sprawdź liczbę pominiętych testów. Atrapy sterowników testują maszyny stanów RTU. Okablowanie i opóźnienia przerwań wymagają pomiaru.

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

## Lokalne kontrole CI

```sh
--8<-- "snippets/verify.inc"
```

Bieżące API powstaje w `reports/doxygen/html/index.html`. Wersjonowane HTML i CHM są archiwalne. Symulacje przerwań i kompilacje wymagają weryfikacji sprzętowej.
