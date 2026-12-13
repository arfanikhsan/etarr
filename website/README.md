# et.arr website

Homepage: the et.arr text across the top in red, edge to edge. Below it,
photos from [@et.arr](https://www.instagram.com/et.arr/) appear at random
spots. Every ~3 seconds the oldest photo fades out and a new one fades in
somewhere else. Clicking a photo opens its Instagram post.

## How the Instagram photos get here

The GitHub Action in `.github/workflows/website.yml` runs every 6 hours, on
every change to `website/`, and whenever you start it by hand. It:

1. asks the official Instagram API for the latest 60 posts
   (`fetch_instagram.py`): photos, the first image of carousels, and the
   cover image of videos and reels;
2. saves the pictures and each post's link;
3. publishes the site to GitHub Pages.

If Instagram can't be reached or the token is wrong, the run fails and the
site that's already online stays as it is.

## One-time setup

### 1. Get an Instagram access token

The account must be a **Professional** account (Business or Creator):
Instagram app → Settings → Account type and tools.

1. Go to <https://developers.facebook.com/apps>, log in, and **Create app**.
   Pick the use case for managing content on Instagram, app type *Business*.
2. In the app, open **Instagram → API setup with Instagram login**.
3. Under **Generate access tokens**, add the et.arr account (log in with it
   and accept), then click **Generate token**. Copy the token.

The app can stay in development mode; it only reads your own account.
Meta renames these buttons now and then, so the wording may differ a little.

### 2. Give the token to GitHub

Repository → **Settings → Secrets and variables → Actions → New repository
secret**. Name: `INSTAGRAM_TOKEN`, value: the token.

### 3. Turn on GitHub Pages

Repository → **Settings → Pages → Source: GitHub Actions**.

Then merge this into `main`, and in the **Actions** tab open **Website →
Run workflow**. The site's address shows up in the run and under Settings →
Pages.

### 4. Keep the token alive

Instagram tokens expire after 60 days. Every run extends the token. If
Instagram ever hands back a *new* token string, the workflow can only save it
if you add a second secret, `GH_ADMIN_TOKEN`: a
[fine-grained personal access token](https://github.com/settings/personal-access-tokens/new)
limited to this repository with **Secrets: Read and write** permission.
Without it the run shows a warning. If the token does expire, repeat step 1
and paste the new one into `INSTAGRAM_TOKEN`.

## Running it on your computer

Open `index.html` in a browser; no server needed. To pull the Instagram
photos locally too:

```bash
INSTAGRAM_TOKEN=your-token python3 fetch_instagram.py
```

Downloaded photos go in `images/ig/`, which git ignores.

## Your own photos (optional)

Photos placed directly in `images/` are mixed in with the Instagram ones.
After adding some, run `python3 update_images.py`. To link one to a post,
change its entry in `images/images.js` from `"photo.jpg"` to
`{ "src": "photo.jpg", "href": "https://www.instagram.com/p/..." }`.

With no photos at all, grey placeholder blocks are shown.

## Tweaking

- Colours: `--paper` and `--ink` at the top of `style.css`.
- Timing, number of photos, photo sizes: top of `script.js` (`SWAP_EVERY`)
  and `howMany()` / `findBox()`.
- How many posts to use: `INSTAGRAM_MAX_POSTS` (default 60).
