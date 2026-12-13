# et.arr website

Homepage: the et.arr text across the top in red, edge to edge. Below it,
photos from et.arr's Instagram appear at random spots. Every ~3 seconds the
oldest photo fades out and a new one fades in somewhere else.

## Adding photos

1. Save the Instagram photos into `website/images/` (jpg, png or webp).
2. From the `website` folder, run:

   ```bash
   python3 update_images.py
   ```

   This rewrites `images/images.js`, the list the page picks from.
3. Optional: to make a photo link to its Instagram post, edit its entry in
   `images/images.js` from `"photo.jpg"` to
   `{ "src": "photo.jpg", "href": "https://www.instagram.com/p/..." }`.
   Running the script again keeps these links.

With no photos in the list, grey placeholder blocks are shown instead.
Keep files around 1200 px wide so the page loads fast.

## Viewing

Open `index.html` in a browser; no server needed.

## Tweaking

- Colours: `--paper` and `--ink` at the top of `style.css`.
- Timing, number of photos, photo sizes: top of `script.js` (`SWAP_EVERY`)
  and `howMany()` / `findBox()`.
