#!/usr/bin/env python3
"""Make the folder that goes online: dist/site/.

    python3 tools/make_site.py https://the.address

It is site/ with its address written in. The plugin itself is on Gumroad: its link goes in GUMROAD, in site/main.js.
"""

import argparse
import re
import shutil
import sys
from pathlib import Path

SITE = Path(__file__).resolve().parent.parent / "site"
OUT = SITE.parent / "dist" / "site"
BIGGEST = 25 * 1024 * 1024  # what Cloudflare Pages takes for one file


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("address", help="where the site will be, like https://example.com")
    address = parser.parse_args().address.rstrip("/") + "/"
    if not re.fullmatch(r"https://[^\s\"<>]+/", address):
        sys.exit(f"{address}: the address starts with https://")

    script = (SITE / "main.js").read_text()
    # Gumroad's script only opens addresses like this one over the page.
    if not re.search(r'^const GUMROAD = "https://(?:[\w-]+\.)?gumroad\.com/l/[\w-]+";$', script, re.M):
        sys.exit("GUMROAD in site/main.js should be the product's link, like https://you.gumroad.com/l/overgrown")

    shutil.rmtree(OUT, ignore_errors=True)
    shutil.copytree(SITE, OUT, ignore=shutil.ignore_patterns(".*"))
    page = OUT / "index.html"
    html = page.read_text()
    for name, value in (("og:url", address), ("og:image", address + "img/share.jpg")):
        html, count = re.subn(r'(<meta property="%s" content=")[^"]*' % name, lambda m: m[1] + value, html)
        assert count == 1, name
    page.write_text(html)

    files = [f for f in OUT.rglob("*") if f.is_file()]
    for file in files:
        if file.stat().st_size > BIGGEST:
            sys.exit(f"{file.name} is too big for the site: 25 MB at most.")
    print(f"{OUT}: {len(files)} files, {sum(f.stat().st_size for f in files) / 1e6:.1f} MB, for {address}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
