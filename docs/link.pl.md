# 03 · Dołącz bibliotekę

## Własny projekt CMake

Skopiuj `lib/modbus`, LICENSE i [wyeksportowany port](port.md) do projektu. Po `add_executable(firmware ...)` ustaw ścieżki CMSIS oraz flagi CPU targetu i dodaj poniższe linie do CMakeLists.txt. Zachowaj startup i skrypt linkera płytki.

```cmake
--8<-- "snippets/link.inc"
```

`modbus_attach` dodaje źródła do istniejącego targetu. Wcześniej ustaw ścieżki nagłówków konfiguracji. Alternatywnie użyj `add_subdirectory(lib/modbus)` i raz podlinkuj `modbus_lib`. Biblioteka statyczna domyślnie buduje BRIDGE bez sterowników. Jeśli chcesz je dołączyć, przed dodaniem podkatalogu ustaw `MODBUS_ROLE` i katalogi aktywnych portów. Przekaż także bibliotece własną konfigurację i ścieżki nagłówków urządzenia.

## Gotowy projekt

Wybierz przykład pasujący do roli. Jego main wymaga konkretnej roli. Poniższy mostek G070RB używa programowego DE po stronie mastera i sprzętowego po stronie slave’a.

```sh
--8<-- "snippets/bridge.inc"
```

`MODBUS_ROLE` przyjmuje MASTER, SLAVE lub BRIDGE. W `MODBUS_MASTER_DRIVER_DIR` lub `MODBUS_SLAVE_DRIVER_DIR` wskaż osobny folder z `driver.cmake` dla każdej aktywnej roli. Cztery powyższe przełączniki przyjmują IRQ lub DMA dla TX oraz SW lub HW dla DE. RX pozostaje przerwaniowy. Sprawdź **Available options** i **Current configuration**. Po zmianie roli lub portu użyj nowego katalogu kompilacji, aby uniknąć starych opcji cache. Błędne pary, opcje nieaktywnej roli i kolizje zasobów zatrzymują konfigurację.

BRIDGE włącza dwie niezależne role. Buforowanie danych realizuje przykładowa aplikacja. We własnym projekcie sam określasz powiązania między rolami.

Ustaw [rozmiary tablic i timeout](api.md) w jednym nagłówku konfiguracji. Wykonaj czystą kompilację. W mapie linkera sprawdź jeden getter na rolę. Przy braku gettera sprawdź listę źródeł sterownika. Przy podwójnym main usuń punkt wejścia przykładu.

[Połącz aplikację →](roles.md)
