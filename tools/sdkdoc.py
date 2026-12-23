"""Search the 3DO SDK manuals in the container image, as plain text.

The manuals' file names say nothing (MapCel is 01gpr045.html), so search by
title or text, then print a page.

  container/run.sh python3 tools/sdkdoc.py MapCel          pages whose title matches
  container/run.sh python3 tools/sdkdoc.py -t "safe swap"  pages whose text matches
  container/run.sh python3 tools/sdkdoc.py -p ggsfldr/gprfldr/01gpr045.html

Patterns are case-insensitive regular expressions.
"""
import argparse
import html
import os
import re
import sys
from pathlib import Path

ROOT = Path(os.environ["TDO_DEVKIT_PATH"]) / "docs" / "3dosdk"


def text_of(path):
    raw = path.read_text(encoding="latin-1")
    raw = html.unescape(re.sub(r"(?s)<[^>]*>", "", raw))
    return re.sub(r"\n\s*\n+", "\n\n", raw).strip()


def main():
    ap = argparse.ArgumentParser()
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("-t", "--text", action="store_true")
    mode.add_argument("-p", "--print", action="store_true", dest="show")
    ap.add_argument("what")
    args = ap.parse_args()

    pages = [p for p in sorted(ROOT.rglob("*")) if p.suffix.lower() == ".html"]
    if args.show:
        found = [p for p in pages if str(p).endswith("/" + args.what)]
        if len(found) != 1:
            sys.exit(f"{len(found)} pages end in {args.what}")
        print(text_of(found[0]))
        return

    pattern = re.compile(args.what, re.IGNORECASE)
    hits = 0
    for page in pages:
        text = text_of(page)
        title = text.split("\n", 1)[0].strip()
        match = pattern.search(text if args.text else title)
        if not match:
            continue
        hits += 1
        line = f"{page.relative_to(ROOT)}  {title}"
        if args.text:
            around = text[max(0, match.start() - 60):match.end() + 60]
            line += "\n    ..." + " ".join(around.split()) + "..."
        print(line)
    if not hits:
        sys.exit("no pages match")


main()
