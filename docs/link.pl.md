# 03 · Dołącz bibliotekę

## Własny projekt CMake

Skopiuj do projektu katalogi `lib/modbus`, `Drivers/CMSIS` z przykładu G474RE, plik LICENSE oraz [wyeksportowany port](port.md). Poniższy `CMakeLists.txt` sprawdza linkowanie dla STM32G474RE z toolchainem ARM GCC.

```cmake
--8<-- "snippets/link.inc"
```

Do próby linkowania użyj pliku `main.c` poniżej. Przed uruchomieniem na płytce zastąp testowe opcje `-nostartfiles -Wl,-e,main` startupem i skryptem linkera płytki oraz dodaj inicjalizację sprzętu i pętlę aplikacji.

```c
--8<-- "snippets/link_main.inc"
```

Przed `add_subdirectory` ustaw rolę, katalogi portów, ścieżki CMSIS, definicje i flagi CPU wspólne dla aplikacji i biblioteki. Biblioteka wybiera źródła z manifestów i buduje `modbus_lib.a`. Linkuj ją raz. W aplikacji zostaw własne callbacki i kod płytki. Bez konfiguracji portów samodzielna biblioteka domyślnie buduje rdzeń BRIDGE.

## Gotowy projekt

Wybierz przykład pasujący do roli. Jego main wymaga konkretnej roli. Poniższy mostek G070RB używa programowego DE po stronie mastera i sprzętowego po stronie slave’a.

```sh
--8<-- "snippets/bridge.inc"
```

`MODBUS_ROLE` przyjmuje MASTER, SLAVE lub BRIDGE. W `MODBUS_MASTER_DRIVER_DIR` lub `MODBUS_SLAVE_DRIVER_DIR` wskaż osobny folder z `driver.cmake` dla każdej aktywnej roli. Cztery powyższe przełączniki przyjmują IRQ lub DMA dla TX oraz SW lub HW dla DE. RX pozostaje przerwaniowy. Sprawdź **Available options** i **Current configuration**. Po zmianie roli lub portu użyj nowego katalogu kompilacji, aby uniknąć starych opcji cache. Błędne pary, opcje nieaktywnej roli i kolizje zasobów zatrzymują konfigurację.

BRIDGE włącza dwie niezależne role. Buforowanie danych realizuje przykładowa aplikacja. We własnym projekcie sam określasz powiązania między rolami.

Ustaw [rozmiary tablic i timeout](api.md) w jednym nagłówku konfiguracji. Wykonaj czystą kompilację. W mapie linkera sprawdź jeden getter na rolę. Przy braku gettera sprawdź katalog aktywnego portu i jego manifest `driver.cmake`. Przy podwójnym main usuń punkt wejścia przykładu.

[Połącz aplikację →](roles.md)
