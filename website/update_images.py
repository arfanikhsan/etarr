#!/usr/bin/env python3
"""Rewrite images/images.js, the list of photos the homepage picks from.

Usage (from the website folder):  python3 update_images.py

It lists:
  - Instagram photos in images/ig/ (fetched by fetch_instagram.py), each
    linked to its post;
  - any photo you put directly in images/ yourself.

For your own photos, links are kept: if images.js already has
{"src": "photo.jpg", "href": "https://www.instagram.com/p/..."},
that link stays after you run this again.
"""
import json
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
FOLDER = HERE / "images"
IG = FOLDER / "ig"
LIST = FOLDER / "images.js"
EXTS = {".jpg", ".jpeg", ".png", ".webp", ".gif", ".avif"}

HEADER = """// List of photos the homepage picks from at random. Made by update_images.py:
// edit the links of your own photos here if you like, the rest is rewritten.
// Each entry is a file name, or { "src": "...", "href": "link to the Instagram post" }.
"""

# Links you added by hand to your own photos
links = {}
if LIST.exists():
    match = re.search(r"=\s*(\[.*\])\s*;", LIST.read_text(encoding="utf-8"), re.S)
    if match:
        try:
            for item in json.loads(match.group(1)):
                if isinstance(item, dict) and item.get("href") and not item["src"].startswith("ig/"):
                    links[item["src"]] = item["href"]
        except json.JSONDecodeError:
            pass

entries = []

# Instagram photos, newest first
posts_file = IG / "posts.json"
if posts_file.exists():
    for post in json.loads(posts_file.read_text(encoding="utf-8")):
        if (IG / post["file"]).exists():
            entry = {"src": "ig/" + post["file"], "href": post.get("href")}
            if post.get("alt"):
                entry["alt"] = post["alt"]
            entries.append(entry)

# Your own photos
for f in sorted(FOLDER.iterdir()):
    if f.is_file() and f.suffix.lower() in EXTS:
        entries.append({"src": f.name, "href": links[f.name]} if f.name in links else f.name)

LIST.write_text(
    HEADER + "window.ETARR_IMAGES = " + json.dumps(entries, indent=2, ensure_ascii=False) + ";\n",
    encoding="utf-8",
)
print(f"{len(entries)} photo(s) listed in {LIST.relative_to(HERE)}")
