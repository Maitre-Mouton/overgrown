#!/usr/bin/env python3
"""Make the folder that goes online: dist/site/.

    python3 tools/make_site.py https://the.address dist/Overgrown-0.2.0-beta-mac.dmg

It is site/ with its address written in, and the installer in download/.

While the shop is closed (no checkout links in site/shop.js) everything about selling is left out: no price and no
"buy" button, not even hidden in the page. Fill the links in and the same command makes the site with the shop.
"""

import argparse
import re
import shutil
import sys
from pathlib import Path

SITE = Path(__file__).resolve().parent.parent / "site"
OUT = SITE.parent / "dist" / "site"
BIGGEST = 25 * 1024 * 1024  # what Cloudflare Pages takes for one file
SELLING = re.compile(r"if-open|data-buy|checkout|\bprices?\b|\bbuy\b|polar|&euro;|[€$£]\s?\d", re.I)


def without(html: str, name: str) -> str:
    """Drops every element that has this class. None of them holds another element of its own kind."""
    return re.sub(r'[ \t]*<(\w+)\b[^>]*\bclass="(?:[^"]*\s)?%s(?:\s[^"]*)?"[^>]*>.*?</\1>\n?' % re.escape(name), "", html, flags=re.S)


def without_shop(html: str) -> str:
    html = re.sub(r'<dialog id="buy".*?</dialog>\n?', "", html, flags=re.S)
    html = html.replace('<script src="shop.js"></script>\n', "")
    html = re.sub(r"[ \t]*<!--.*?-->\n?", "", html, flags=re.S)
    return without(html, "if-open")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("address", help="where the site will be, like https://example.com")
    parser.add_argument("installer", type=Path, help="the .dmg people download")
    args = parser.parse_args()
    address = args.address.rstrip("/") + "/"
    if not re.fullmatch(r"https://[^\s\"<>]+/", address):
        sys.exit(f"{args.address}: the address starts with https://")

    script = (SITE / "main.js").read_text()
    wanted = re.search(r'const BETA = "download/([^"]+)"', script)
    if not wanted or wanted[1] != args.installer.name:
        sys.exit(f"site/main.js offers {wanted[1] if wanted else 'nothing'}, not {args.installer.name}: change one of them.")
    if args.installer.stat().st_size > BIGGEST:
        sys.exit(f"{args.installer.name} is too big for the site: 25 MB at most.")

    checkout = re.search(r"const CHECKOUT = \{(.*?)\}", (SITE / "shop.js").read_text())
    is_open = any(re.findall(r':\s*"([^"]*)"', checkout[1]))

    shutil.rmtree(OUT, ignore_errors=True)
    shutil.copytree(SITE, OUT, ignore=shutil.ignore_patterns(".*"))
    page = OUT / "index.html"
    html = page.read_text()
    if not is_open:
        (OUT / "shop.js").unlink()
        html = without_shop(html)
    for name, value in (("og:url", address), ("og:image", address + "img/share.jpg")):
        html, count = re.subn(r'(<meta property="%s" content=")[^"]*' % name, lambda m: m[1] + value, html)
        assert count == 1, name
    page.write_text(html)
    (OUT / "download").mkdir()
    shutil.copy2(args.installer, OUT / "download")

    if not is_open:
        for path in (page, OUT / "main.js"):
            left = SELLING.findall(path.read_text())
            if left:
                sys.exit(f"The shop is closed, but {path.name} still says: {', '.join(sorted(set(left)))}")
    files = [f for f in OUT.rglob("*") if f.is_file()]
    print(f"{OUT}: {len(files)} files, {sum(f.stat().st_size for f in files) / 1e6:.1f} MB, for {address}")
    print("The shop is open." if is_open else "The shop is closed: nothing about buying is in it.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
