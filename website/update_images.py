#!/usr/bin/env python3
"""Rewrite images/images.js with every photo in the images folder.

Usage (from the website folder):  python3 update_images.py

Links to Instagram posts are kept: if images.js already has
{"src": "photo.jpg", "href": "https://www.instagram.com/p/..."},
that link stays after you run this again.
"""
import json
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
FOLDER = HERE / "images"
LIST = FOLDER / "images.js"
EXTS = {".jpg", ".jpeg", ".png", ".webp", ".gif", ".avif"}

HEADER = """// List of photos the homepage picks from at random.
// Put image files in this folder, then run:  python3 update_images.py
// (from the website folder) to rewrite this list.
// Each entry is a file name, or { "src": "...", "href": "link to the Instagram post" }.
"""

links = {}
if LIST.exists():
    match = re.search(r"=\s*(\[.*\])\s*;", LIST.read_text(encoding="utf-8"), re.S)
    if match:
        try:
            for item in json.loads(match.group(1)):
                if isinstance(item, dict) and item.get("href"):
                    links[item["src"]] = item["href"]
        except json.JSONDecodeError:
            pass

entries = []
for f in sorted(FOLDER.iterdir()):
    if f.suffix.lower() in EXTS:
        entries.append({"src": f.name, "href": links[f.name]} if f.name in links else f.name)

LIST.write_text(
    HEADER + "window.ETARR_IMAGES = " + json.dumps(entries, indent=2, ensure_ascii=False) + ";\n",
    encoding="utf-8",
)
print(f"{len(entries)} photo(s) listed in {LIST.relative_to(HERE)}")
