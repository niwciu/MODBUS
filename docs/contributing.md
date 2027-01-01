# Contributing

Describe the affected role, board, toolchain and a minimal reproduction.
Include a regression test for behavior changes. Run [Unity](testing.md) and
`mkdocs build --strict` from the root after installing `requirements-docs.txt`.
Update the English reference, Polish guide if affected, and
[the changelog](changelog.md). Include hardware traces when available.
Review new third-party licensing separately. Preserve the root MIT license.

## Documentation preview

From the repository root with Python 3.11 and a POSIX shell run

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements-docs.txt
python snippets/check.py --integration
mkdocs build --strict
python snippets/check_links.py
mkdocs serve
```

Open http://127.0.0.1:8000/ and stop with Ctrl+C.
