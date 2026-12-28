# 03 · Dołącz bibliotekę

Wykorzystaj [sprawdzony sterownik](port.md). Skopiuj `lib/modbus` i LICENSE. Dodaj te linie po zdefiniowaniu programu `firmware` w CMakeLists.txt. Zachowaj własny startup, zegary i linker.
```cmake
--8<-- "snippets/link.inc"
```
Dla dwóch portów zastąp pojedyncze źródło dwoma plikami sterowników z [wykazu](inventory.md). W IDE przenieś z C_SRCS i INCLUDE_DIRS wybranego przykładu tylko część biblioteczną. Nie kompiluj tych samych źródeł dwukrotnie.

Ustaw [rozmiary tablic i timeout](api.md) w jednym nagłówku konfiguracji. Wykonaj czystą kompilację. W mapie linkera sprawdź jeden getter na rolę. Przy braku gettera sprawdź listę źródeł sterownika. Przy podwójnym main usuń punkt wejścia przykładu.

[Połącz aplikację →](roles.md)
