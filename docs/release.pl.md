# CI i procedura wydania

**Gotowość wydania wymaga zweryfikowanej publicznej dokumentacji EN i PL.** Cztery dotychczasowe kontrole i próby pozostają tylko do odczytu. Wyłącznie ręczne zadanie wdrożenia Pages może opublikować stronę. Żaden workflow nie tworzy tagu ani GitHub Release.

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

## Wymagana kolejność publikacji

1. Sprawdź historię zmian, migrację, licencje i numer Doxygen. Tylko v0.1.0 korzysta z lekkiego tagu. Poprawiona dokumentacja pochodzi ze sprawdzonego następcy [commita wydania](https://github.com/niwciu/MODBUS/commit/4a68701222d05509466bd90a4399c07a997ea29d) na main. Różnice mogą obejmować wyłącznie strony Markdown i workflow wdrożenia Pages. Podsumowanie budowania zawiera oba SHA.
2. W PR wydania ustaw `VERSION` w deploy-pages.yml i zaktualizuj obie strony startowe, historie zmian oraz Doxygen. Dla wersji po v0.1.0 workflow używa sprawdzonego SHA main bez wymagania tagu ani opublikowanego wydania.
3. Po scaleniu zapisz pełny SHA main. Wymagaj sukcesu CI Pipeline, Documentation oraz obu prób dla tego SHA. Sprawdź sumę paczki. Środowisko github-pages musi wymagać akceptacji użytkownika niwciu jako jedynego recenzenta i dopuszczać wyłącznie gałąź main przez jedną regułę niestandardową. Zapis Pages i OIDC jest potrzebny tylko w zadaniu deploy.
4. Uruchom deploy-pages.yml z main z zapisanym SHA. Sprawdź źródło i zatwierdź wdrożenie. Wymagaj sukcesu **verify-live**, który porównuje wszystkie publiczne strony i baner z wynikiem budowania. Otwórz /MODBUS/ oraz /MODBUS/pl/ i sprawdź wersję oraz przełącznik języka. Zapisz link do przebiegu i SHA na liście kontrolnej wydania. Brak, pominięcie lub błąd kontroli blokuje gotowość. Po zmianie main powtórz kontrole.
5. Dopiero po akceptacji utwórz podpisany tag na sprawdzonym commicie i zweryfikuj podpis oraz cel zdalnego tagu. Dołącz archiwum i SHA256SUMS do szkicu, sprawdź opis i opublikuj ręcznie. Osoba z prawem zapisu w repozytorium może ominąć tę procedurę w interfejsie GitHub.
