"""Check a strict MkDocs build as a project site under /MODBUS/."""
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import unquote, urljoin, urlsplit


class Page(HTMLParser):
    def __init__(self, path):
        super().__init__()
        self.ids = set()
        self.links = []
        self.languages = {}
        self.lang = None
        self.feed(path.read_text(encoding="utf-8"))
        self.close()

    def handle_starttag(self, tag, attrs):
        attr = dict(attrs)
        if tag == "html":
            self.lang = attr.get("lang")
        if "id" in attr:
            self.ids.add(attr["id"])
        if tag in ("a", "link", "script", "img"):
            link = attr.get("href", attr.get("src"))
            if link is not None:
                self.links.append(link)
                if tag == "a" and "hreflang" in attr:
                    self.languages[attr["hreflang"]] = link


root = Path("site")
base = "/MODBUS/"
pages = {path: Page(path) for path in root.rglob("index.html")}
if root / "index.html" not in pages:
    raise SystemExit("Run mkdocs build --strict first")

count = 0
for path, page in pages.items():
    current = base + path.relative_to(root).as_posix().removesuffix("index.html")
    local = current.removeprefix(base)
    lang = "pl" if local.startswith("pl/") else "en"
    suffix = local.removeprefix("pl/")
    expected = {"en": base + suffix, "pl": base + "pl/" + suffix}
    actual = {key: urljoin(current, value) for key, value in page.languages.items()}
    if page.lang != lang or actual != expected:
        raise SystemExit(f"{path}: invalid language or switch {actual}")

    for link in page.links:
        url = urlsplit(urljoin(current, link))
        if url.scheme or url.netloc:
            continue
        target = unquote(url.path)
        if not target.startswith(base) or ".." in Path(target).parts:
            raise SystemExit(f"{path}: link outside project {link}")
        dest = root / target.removeprefix(base)
        if dest.is_dir():
            dest /= "index.html"
        if not dest.is_file():
            raise SystemExit(f"{path}: missing target {link}")
        if url.fragment and dest in pages and unquote(url.fragment) not in pages[dest].ids:
            raise SystemExit(f"{path}: missing anchor {link}")
        count += 1

print(f"Checked {count} internal links and {len(pages)} language switches")
