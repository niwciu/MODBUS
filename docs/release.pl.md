# Procedura wydania

**Wydanie zablokowane.** Po usunięciu [usterek](migration.md) powtórz weryfikację. Usuń jawne zatrzymanie trybów release i pages w osobnej zmianie poddanej przeglądowi.

Stosuj vMAJOR.MINOR.PATCH. Zwiększ MAJOR przy niezgodnych zmianach API lub sterownika, MINOR przy zgodnych rozszerzeniach, PATCH przy zgodnych poprawkach. Przed scaleniem przejrzyj różnice względem poprzedniego tagu i dodaj datowaną sekcję z opisem migracji do [historii](changelog.md).

## Warunki publikacji

Chroń main oraz tagi wersji. Ogranicz środowiska release i github-pages do main i wymagaj zatwierdzenia przez recenzenta. W Pages wybierz GitHub Actions. Dopiero po sprawdzeniu ograniczeń ustaw zmienną repozytorium `PUBLICATION_ENABLED` na `true`. Wymagaj CI Pipeline i Documentation. Sprawdź pominięte kontrole i dołącz [wyniki sprzętowe](testing.md) do przeglądu.

## Uruchomienie ręczne

1. Na main uruchom Manual publication w trybie check. Sprawdź archiwum i sumę kontrolną. Paczka zawiera źródła, CMake i licencję MIT. Projekty płytek i SDK są dostępne w pełnym repozytorium.
2. Po akceptacji opiekun tworzy chroniony tag na przetestowanym końcu main. Wybierz release na main i podaj istniejący tag. Przed zatwierdzeniem środowiska porównaj commit i wynik CI dla push.
3. Po kontroli wydania uruchom pages na main, zatwierdź github-pages i sprawdź nawigację oraz wyszukiwanie. Poprawki samej dokumentacji można wdrażać po CI. Strona pokazuje ostatnią zatwierdzoną wersję.
4. Aby wycofać stronę, wdróż zatwierdzone odwrócenie zmiany na main. Kod popraw nową wersją PATCH, zachowaj poprzednie tagi.
