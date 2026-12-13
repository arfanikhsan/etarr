#!/usr/bin/env python3
"""Download et.arr's latest Instagram posts for the homepage.

Uses the official Instagram API (Instagram Login), so it needs an access token
for the et.arr account.

On the server (run every 6 hours by deploy/etarr-instagram.timer):
    fetch_instagram.py --token-file /var/lib/etarr/instagram_token --out /var/lib/etarr/www/images

On your own computer, to see real photos when opening public/index.html:
    INSTAGRAM_TOKEN=... python3 tools/fetch_instagram.py

It saves one picture per post in OUT/ig/ (videos: their cover image) and writes
OUT/images.js, the list the homepage picks from, with each post's link.
With --token-file it also extends the token's life (Instagram tokens last 60
days) and writes the refreshed token back into that file.
"""
import argparse
import json
import os
import shutil
import sys
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

DEFAULT_OUT = Path(__file__).resolve().parent.parent / "public" / "images"
API = "https://graph.instagram.com"


def get_json(url, params=None):
    full = url + "?" + urllib.parse.urlencode(params) if params else url
    try:
        with urllib.request.urlopen(full, timeout=30) as r:
            return json.load(r)
    except urllib.error.HTTPError as e:
        # Instagram explains the problem in the body; never print the URL (it holds the token)
        detail = e.read().decode("utf-8", "replace")
        raise SystemExit(f"Instagram API error {e.code}: {detail}")
    except urllib.error.URLError as e:
        raise SystemExit(f"Could not reach Instagram: {e.reason}")


def fetch_posts(token, limit):
    posts = []
    url = f"{API}/me/media"
    params = {
        "fields": "id,media_type,media_url,thumbnail_url,permalink,caption",
        "limit": 50,
        "access_token": token,
    }
    while url and len(posts) < limit:
        page = get_json(url, params)
        posts.extend(page.get("data", []))
        url = page.get("paging", {}).get("next")
        params = None  # the "next" link already carries everything
    return posts[:limit]


def picture_of(post):
    # Photos and carousels: media_url is the (first) image. Videos and reels: the cover.
    if post.get("media_type") == "VIDEO":
        return post.get("thumbnail_url")
    return post.get("media_url")


def download(url, dest):
    with urllib.request.urlopen(url, timeout=60) as r, open(dest, "wb") as f:
        shutil.copyfileobj(r, f)


def refresh(token, token_file):
    try:
        data = get_json(f"{API}/refresh_access_token",
                        {"grant_type": "ig_refresh_token", "access_token": token})
    except SystemExit as e:
        print(f"warning: could not refresh the token ({e})", file=sys.stderr)
        return
    print(f"Token refreshed, valid for about {int(data.get('expires_in', 0)) // 86400} more days.")
    new = data.get("access_token")
    if new and new != token:
        token_file.write_text(new + "\n", encoding="utf-8")
        print("Saved the new token.")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--token-file", type=Path, help="file holding the token (kept refreshed)")
    ap.add_argument("--out", type=Path, default=DEFAULT_OUT, help="where images.js and ig/ go")
    ap.add_argument("--max", type=int, default=60, help="how many recent posts to use (default 60)")
    args = ap.parse_args()

    if args.token_file:
        token = args.token_file.read_text(encoding="utf-8").strip()
    else:
        token = os.environ.get("INSTAGRAM_TOKEN", "").strip()
    if not token:
        raise SystemExit("No token: set INSTAGRAM_TOKEN or use --token-file.")

    posts = fetch_posts(token, args.max)

    # Download into a fresh folder, then swap it in, so the live site never
    # shows a half-finished set of photos.
    out = args.out
    out.mkdir(parents=True, exist_ok=True)
    new_dir, live_dir, old_dir = out / "ig.new", out / "ig", out / "ig.old"
    for d in (new_dir, old_dir):
        shutil.rmtree(d, ignore_errors=True)
    new_dir.mkdir()

    entries = []
    for post in posts:
        src = picture_of(post)
        if not src:
            continue
        name = f"{post['id']}.jpg"
        try:
            download(src, new_dir / name)
        except (urllib.error.URLError, OSError) as e:
            print(f"warning: skipped post {post['id']}: {e}", file=sys.stderr)
            continue
        entry = {"src": "ig/" + name, "href": post.get("permalink")}
        caption = (post.get("caption") or "").split("\n")[0].strip()
        if caption:
            entry["alt"] = caption[:140]
        entries.append(entry)

    if not entries and posts:
        shutil.rmtree(new_dir, ignore_errors=True)
        raise SystemExit("No photo could be downloaded; the current photos stay online.")

    if live_dir.exists():
        live_dir.rename(old_dir)
    new_dir.rename(live_dir)
    tmp_list = out / "images.js.new"
    tmp_list.write_text(
        "// Made by tools/fetch_instagram.py: the photos the homepage picks from.\n"
        "window.ETARR_IMAGES = " + json.dumps(entries, indent=2, ensure_ascii=False) + ";\n",
        encoding="utf-8",
    )
    tmp_list.replace(out / "images.js")
    shutil.rmtree(old_dir, ignore_errors=True)
    print(f"{len(entries)} Instagram photo(s) online.")

    if args.token_file:
        refresh(token, args.token_file)


if __name__ == "__main__":
    main()
