# Współpraca

Podaj rolę, płytkę, zestaw narzędzi i minimalną procedurę odtworzenia. Przy zmianach zachowania dodaj test regresji. Uruchom [Unity](testing.md), zainstaluj zależności z `requirements-docs.txt`, wykonaj `python snippets/check.py --integration` i `mkdocs build --strict` z katalogu głównego. Zaktualizuj obie wersje językowe oraz [zmiany niewydane](changelog.md). Dołącz dostępne pomiary sterowników. Sprawdź licencje nowych zależności i zachowaj główną licencję MIT.

## Lokalny podgląd dokumentacji

W katalogu głównym repozytorium użyj Pythona 3.11 i powłoki POSIX.

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements-docs.txt
python snippets/check.py --integration
mkdocs build --strict
python snippets/check_links.py
mkdocs serve
```

Otwórz http://127.0.0.1:8000/pl/ i zatrzymaj serwer skrótem Ctrl+C.
