# et.arr website: etarr.social

Everything that runs on the et.arr server, in one folder. Upload this folder
to the server; it serves:

| Address | What | From |
|---|---|---|
| `etarr.social` | Homepage: the et.arr text, with Instagram photos appearing at random spots. Clicking a photo opens its post. | `public/` |
| `etarr.social/breeze` | Breeze Point live page | `breeze/` (Node server) |

```
website/
├── public/      homepage (index.html, style.css, script.js)
├── breeze/      Breeze Point live server and its page (see breeze/README.md)
├── tools/       fetch_instagram.py: downloads the latest Instagram posts
└── deploy/      server settings: Caddyfile, breeze.service, etarr-instagram.service/.timer
```

**What stays on the server, outside this folder** (so uploading again never
overwrites it):

| Where | What |
|---|---|
| `/var/lib/breeze/` | Breeze's recorded data (visits, CSV logs) |
| `/var/lib/etarr/www/images/` | the downloaded Instagram photos |
| `/var/lib/etarr/instagram_token` | the Instagram access token (kept refreshed) |
| `/etc/systemd/system/breeze.service` | your Breeze key |

---

## One-time setup

The examples use `203.0.113.10` for the server's IP: use your Biznet IP.
Commands after `ssh` run on the server, logged in as root.

### 1. Point the domain at the server (Hostinger)

hPanel → **Domains** → `etarr.social` → **DNS / Nameservers** → DNS records:

1. Delete the existing `A` records for `@` and `www`, and any `CNAME` for `www`.
2. Add an **A** record: Name `@`, Points to `203.0.113.10`.
3. Add an **A** record: Name `www`, Points to `203.0.113.10`.

Check it from your PC after 5–30 minutes: `nslookup etarr.social` should show
your server's IP.

### 2. Open the ports

In Biznet's firewall panel (and `ufw`, if it's on): **TCP 80** and **TCP 443**
for the website, **UDP 4210** for the ESP32, TCP 22 for logging in. TCP 8080
can be closed: Caddy now passes `/breeze` to the Breeze server inside the
server itself.

```bash
ufw allow 80/tcp && ufw allow 443/tcp && ufw allow 4210/udp
```

### 3. Upload the folder

From PowerShell on your PC, in the folder that contains `website`:

```bash
scp -r website root@203.0.113.10:/opt/
```

It lands in `/opt/website`. Run the same command whenever you change something.

### 4. Install what's needed

```bash
ssh root@203.0.113.10
apt update && apt install -y nodejs python3 caddy
```

If `apt` can't find `caddy`, follow the install steps on caddyserver.com.

### 5. Breeze

**If Breeze already runs on this server** (the old `/opt/breeze` setup), move
it over, keeping its data and key:

```bash
grep BREEZE_KEY /etc/systemd/system/breeze.service   # note your key
systemctl stop breeze
mkdir -p /var/lib/breeze
cp -a /opt/breeze/data/. /var/lib/breeze/             # keep the recorded data
chown -R breeze /var/lib/breeze
```

**If it's a new server**, make its user first:

```bash
useradd -r -s /usr/sbin/nologin breeze
```

Then, either way:

```bash
cp /opt/website/deploy/breeze.service /etc/systemd/system/
nano /etc/systemd/system/breeze.service    # set BREEZE_KEY, save with Ctrl+O, Ctrl+X
systemctl daemon-reload
systemctl enable --now breeze
systemctl restart breeze
journalctl -u breeze -f                    # watch the log, Ctrl+C to stop watching
```

When it works, you can delete the old copy: `rm -r /opt/breeze`.

### 6. Caddy (the web server, with https)

```bash
cp /opt/website/deploy/Caddyfile /etc/caddy/Caddyfile
systemctl reload caddy
```

Caddy gets the https certificate by itself, once the domain points to the
server (step 1). Open `https://etarr.social` and `https://etarr.social/breeze`.

### 7. Instagram photos

The homepage shows grey blocks until this is done.

**Get a token.** The et.arr account must be a **Professional** account
(Instagram app → Settings → Account type and tools).

1. Go to <https://developers.facebook.com/apps>, log in, and **Create app**.
   Pick the use case for managing content on Instagram, app type *Business*.
2. In the app, open **Instagram → API setup with Instagram login**.
3. Under **Generate access tokens**, add the et.arr account (log in with it
   and accept), then click **Generate token**. Copy it.

The app can stay in development mode; it only reads your own account. Meta
renames these buttons now and then, so the wording may differ a little.

**Put it on the server:**

```bash
useradd -r -s /usr/sbin/nologin etarr
mkdir -p /var/lib/etarr
install -m 600 -o etarr /dev/null /var/lib/etarr/instagram_token
nano /var/lib/etarr/instagram_token        # paste the token, save with Ctrl+O, Ctrl+X
cp /opt/website/deploy/etarr-instagram.service /opt/website/deploy/etarr-instagram.timer /etc/systemd/system/
systemctl daemon-reload
systemctl enable --now etarr-instagram.timer
systemctl start etarr-instagram            # fetch now instead of waiting
journalctl -u etarr-instagram -n 20        # should end with "... Instagram photo(s) online."
```

From then on it fetches the latest 60 posts every 6 hours: photos, the first
image of carousels, and the cover of videos and reels. Each run also extends
the token, which would otherwise expire after 60 days. If a run fails (no
internet, bad token), the photos already online stay.

### 8. The ESP32

In `secrets.h`, `SERVER_HOST` can now be `"etarr.social"` (or stay the IP).
Keep `SERVER_PORT` 4210 and the same `LIVE_KEY`.

---

## Everyday use

| To... | Do this |
|---|---|
| Change the homepage or the Breeze page | Edit on your PC, upload again (step 3). A browser reload shows it |
| Change `breeze/server.js` | Upload again, then `systemctl restart breeze` |
| Fetch Instagram now | `systemctl start etarr-instagram` |
| See the Instagram job's log | `journalctl -u etarr-instagram -n 50` |
| Check when it runs next | `systemctl list-timers etarr-instagram` |
| Replace an expired token | Paste the new one into `/var/lib/etarr/instagram_token`, then `systemctl start etarr-instagram` |
| Watch Breeze's log | `journalctl -u breeze -f` |
| Download Breeze's data | From your PC: `scp -r root@203.0.113.10:/var/lib/breeze .` |
| Change server settings in `deploy/` | Copy the changed file again as in steps 5–7. For `breeze.service`, set `BREEZE_KEY` again after copying |

## On your own computer

- **Homepage:** open `public/index.html` in a browser. It shows grey blocks,
  or real photos after:
  ```bash
  INSTAGRAM_TOKEN=your-token python3 tools/fetch_instagram.py
  ```
  (They go in `public/images/`, which git ignores.)
- **Breeze:** see `breeze/README.md`, step 1.

## Tweaking the homepage

- Colours: `--paper` and `--ink` at the top of `public/style.css`.
- Timing, number of photos, photo sizes: `public/script.js` (`SWAP_EVERY`,
  `howMany()`, `findBox()`).
- Number of posts: `--max` in `deploy/etarr-instagram.service` (default 60).
