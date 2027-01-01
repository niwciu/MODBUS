# CI i procedura wydania

**Publikacja jest zablokowana.** Cztery workflowy mają dostęp do repozytorium tylko do odczytu. Ręczne uruchomienie tworzy jedynie tymczasowe artefakty Actions. Żaden workflow nie tworzy tagów ani wydań i nie wdraża Pages.

| Workflow | Uruchomienie | Kontrole i artefakty |
|---|---|---|
| CI Pipeline | Push, pull request, ręcznie | Unity i gcovr (minimum 90% linii), formatowanie, Cppcheck, Lizard, ASan/UBSan, logi firmware Debug i Release, HTML Doxygen |
| Documentation | Push, pull request, ręcznie, z Pages | [Przykłady kodu](testing.md), MkDocs strict, linki wewnętrzne, przełącznik EN/PL i archiwum strony |
| Pages dry run | Ręcznie | Wywołuje Documentation w celu przygotowania archiwum strony |
| Release dry run | Ręcznie | Pakuje `lib/modbus` i `LICENSE` z wybranego commitu wraz z SHA-256 |

Archiwum na licencji MIT zawiera rdzeń biblioteki i pliki CMake. Sterowniki, szablony i przykłady znajdziesz w pełnym repozytorium z tego samego commitu. Przed redystrybucją całości sprawdź osobno warunki licencji komponentów zewnętrznych.

## Jak sprawdzić wersję

1. W Actions wybierz gałąź i potwierdź SHA commitu w obu automatycznych przebiegach. Sprawdź każde zadanie i pobierz raporty w ciągu siedmiu dni. Kontrola firmware buduje też projekty stanowiskowe. Fizyczne HIL jest opcjonalne.
2. Gdy workflow znajdzie się na gałęzi domyślnej, wybierz **Run workflow** i wskaż gałąź. Sprawdź stronę w podkatalogu projektu. Pobierz i rozpakuj artefakt źródłowy, a następnie wykonaj `sha256sum -c SHA256SUMS`.
3. Przed przyszłą publikacją uzyskaj zgodę opiekuna na osobną zmianę workflowów, chronione środowiska i sprawdzony commit. Przejrzyj [migrację](migration.md) i uzupełnij [historię zmian](changelog.md). W vMAJOR.MINOR.PATCH kolejne liczby odpowiadają zmianom niezgodnym, zgodnym rozszerzeniom i poprawkom.

## Plan ręcznej publikacji (wyłączony)

1. Wyjaśnij otwarte kwestie z `THIRD_PARTY.md`, zatwierdź wersję, uzupełnij historię zmian i Doxygen oraz sprawdź PR wydania. Po osobno zatwierdzonym scaleniu zapisz pełny SHA main. Wymagaj zielonych przebiegów CI Pipeline i Documentation po push dla tego SHA.
2. Uruchom obie próby na main. Przerwij, jeśli SHA któregokolwiek przebiegu jest inny. Sprawdź sumę archiwum oraz stronę pod `/MODBUS/`. Przed każdą publikacją ponownie sprawdź main. Nie zastępuj istniejącego tagu.
3. **Release** — dopiero po wyraźnej zgodzie opiekun tworzy podpisany tag na zapisanym SHA i wysyła tylko ten tag. Sprawdź, czy zdalny tag wskazuje właściwy commit. W GitHub Releases wybierz istniejący tag, załącz sprawdzone archiwum i SHA256SUMS, dodaj opis migracji i zapisz szkic. Przed ręczną publikacją sprawdź szkic i załączniki. Workflow nie potrzebuje prawa zapisu.
4. **Pages** — po akceptacji dodaj osobno sprawdzony workflow uruchamiany wyłącznie ręcznie. Wymagaj main i zgodnego pełnego SHA na wejściu, chronionego środowiska github-pages ograniczonego do main z obowiązkową akceptacją oraz ponownej kontroli main po akceptacji. Buduj i sprawdzaj stronę tylko do odczytu, spakuj przez actions/upload-pages-artifact i użyj actions/deploy-pages w osobnym zadaniu. Przypnij akcje do zweryfikowanych SHA. Tylko zadanie wdrożenia wymaga pages: write i id-token: write. Pozostaw obie próby bez zmian.
