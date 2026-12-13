#!/usr/bin/env python3
"""Download et.arr's latest Instagram posts for the homepage.

Uses the official Instagram API (Instagram Login), so it needs an access token
for the et.arr account in the INSTAGRAM_TOKEN environment variable.

    INSTAGRAM_TOKEN=... python3 fetch_instagram.py

What it does:
  1. Asks Instagram for the newest posts (photos, carousels, videos).
  2. Saves one picture per post into images/ig/  (videos: their cover image).
  3. Writes images/ig/posts.json with each post's link and caption.
  4. Runs update_images.py so images/images.js lists them, linked to their posts.

With --refresh-to FILE it also extends the token's life (Instagram tokens last
60 days) and writes the refreshed token to FILE if it changed.
Without INSTAGRAM_TOKEN it prints a warning and only rebuilds the list.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = HERE / "images" / "ig"
API = "https://graph.instagram.com"
MAX_POSTS = int(os.environ.get("INSTAGRAM_MAX_POSTS", "60"))


def get_json(url, params):
    full = url + "?" + urllib.parse.urlencode(params) if params else url
    try:
        with urllib.request.urlopen(full, timeout=30) as r:
            return json.load(r)
    except urllib.error.HTTPError as e:
        # Instagram explains the problem in the body; never print the URL (it holds the token)
        detail = e.read().decode("utf-8", "replace")
        raise SystemExit(f"Instagram API error {e.code}: {detail}")


def fetch_posts(token):
    posts = []
    url = f"{API}/me/media"
    params = {
        "fields": "id,media_type,media_url,thumbnail_url,permalink,caption,timestamp",
        "limit": 50,
        "access_token": token,
    }
    while url and len(posts) < MAX_POSTS:
        page = get_json(url, params)
        posts.extend(page.get("data", []))
        url = page.get("paging", {}).get("next")
        params = None  # the "next" link already carries everything
    return posts[:MAX_POSTS]


def picture_of(post):
    # Photos and carousels: media_url is the (first) image. Videos: use the cover.
    if post.get("media_type") == "VIDEO":
        return post.get("thumbnail_url")
    return post.get("media_url")


def download(url, dest):
    tmp = dest.with_suffix(".part")
    with urllib.request.urlopen(url, timeout=60) as r, open(tmp, "wb") as f:
        shutil.copyfileobj(r, f)
    tmp.replace(dest)


def refresh_token(token, out_file):
    try:
        data = get_json(f"{API}/refresh_access_token",
                        {"grant_type": "ig_refresh_token", "access_token": token})
    except SystemExit as e:
        print(f"warning: could not refresh the token ({e})", file=sys.stderr)
        return
    days = int(data.get("expires_in", 0)) // 86400
    print(f"Token refreshed, valid for about {days} more days.")
    new = data.get("access_token")
    if new and new != token:
        Path(out_file).write_text(new, encoding="utf-8")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--refresh-to", help="extend the token and write it here if it changed")
    args = ap.parse_args()

    token = os.environ.get("INSTAGRAM_TOKEN", "").strip()
    if not token:
        print("warning: INSTAGRAM_TOKEN is not set, so no Instagram photos were fetched.",
              file=sys.stderr)
    else:
        posts = fetch_posts(token)
        if OUT.exists():
            shutil.rmtree(OUT)
        OUT.mkdir(parents=True)

        saved = []
        for post in posts:
            src = picture_of(post)
            if not src:
                continue
            name = f"{post['id']}.jpg"
            try:
                download(src, OUT / name)
            except (urllib.error.URLError, OSError) as e:
                print(f"warning: skipped post {post['id']}: {e}", file=sys.stderr)
                continue
            caption = (post.get("caption") or "").split("\n")[0].strip()
            saved.append({
                "file": name,
                "href": post.get("permalink"),
                "alt": caption[:140],
                "timestamp": post.get("timestamp"),
            })

        (OUT / "posts.json").write_text(json.dumps(saved, indent=2, ensure_ascii=False),
                                        encoding="utf-8")
        print(f"Saved {len(saved)} Instagram photo(s) to {OUT.relative_to(HERE)}")

        if args.refresh_to:
            refresh_token(token, args.refresh_to)

    subprocess.run([sys.executable, str(HERE / "update_images.py")], check=True)


if __name__ == "__main__":
    main()
