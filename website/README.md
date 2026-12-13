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

## Logging in

The server is at **`139.190.106.142`** and you log in as **`etarr.research`**
with the key file `etarr.pem` (in `C:\Users\<you>\.ssh\` on your PC). Logging
in as `root` doesn't work, so every command on the server starts with `sudo`.
The first `sudo` asks for your Biznet password; nothing shows while you type it.

From PowerShell on your PC:

```bash
ssh -o ServerAliveInterval=30 -i "$HOME\.ssh\etarr.pem" etarr.research@139.190.106.142
```

You're in when the line starts with `etarr.research@etarr:~$`. Type `exit` to
get back to your PC. Look at the start of the line before typing:
`PS C:\...>` is your PC, `etarr.research@etarr:~$` is the server.

---

## One-time setup

### 1. Point the domain at the server (Hostinger)

hPanel → **Domains** → `etarr.social` → **DNS / Nameservers** → DNS records:

1. Delete the existing `A` records for `@` and `www`, and any `CNAME` for `www`.
2. Add an **A** record: Name `@`, Points to `139.190.106.142`.
3. Add an **A** record: Name `www`, Points to `139.190.106.142`.

Check it from PowerShell after 5–30 minutes: `nslookup etarr.social` should
show `139.190.106.142`.

### 2. Open the ports

In Biznet's **Security Group** for the server, allow inbound: **TCP 22**
(logging in), **TCP 80** and **TCP 443** (the website), **UDP 4210** (the
ESP32). TCP 8080 can be closed once step 6 works: Caddy passes `/breeze` to the
Breeze server inside the server itself.

`ufw` is off on Biznet's Ubuntu. If you turned it on, also run on the server:

```bash
sudo ufw allow 22/tcp && sudo ufw allow 80/tcp && sudo ufw allow 443/tcp && sudo ufw allow 4210/udp
```

### 3. Upload the folder

`scp` can't write into `/opt` directly, so it goes to your home folder first.
On your PC, in PowerShell, go to the folder that **contains** `website` (the
repo folder), then copy it:

```bash
scp -i "$HOME\.ssh\etarr.pem" -r website etarr.research@139.190.106.142:~/
```

Then log in and move it into place:

```bash
sudo rm -rf /opt/website && sudo mv ~/website /opt/ && sudo chown -R root:root /opt/website && sudo chmod -R a+rX /opt/website
```

The last two parts matter: files copied from Windows arrive private, and the
Breeze service and Caddy then can't open them (Breeze fails with
`status=200/CHDIR`, the homepage gives an error). Nothing secret is in this
folder, so it's safe for everyone on the server to read.

Do both again whenever you change something. Nothing you need is lost:
Breeze's data, the photos and the keys are kept outside `/opt/website`.

### 4. Install what's needed

On the server:

```bash
sudo apt update && sudo apt install -y nodejs python3 caddy
```

If `apt` can't find `caddy`, follow the install steps on caddyserver.com.

### 5. Breeze

**If Breeze already runs from `/opt/breeze`** (the first setup), move its
data over:

```bash
sudo grep BREEZE_KEY /etc/systemd/system/breeze.service
sudo systemctl stop breeze
sudo mkdir -p /var/lib/breeze
sudo cp -a /opt/breeze/data/. /var/lib/breeze/
sudo chown -R breeze /var/lib/breeze
```

The first line shows your current key: write it down, you need it below.

**If it's a new server**, make its user first:

```bash
sudo useradd -r -s /usr/sbin/nologin breeze
```

Then, either way, install the service. **Copying it resets the key**, so the
second line puts yours back: replace `YOUR-KEY` with it (the same text as
`LIVE_KEY` in the ESP32's `secrets.h`, letters and digits only):

```bash
sudo cp /opt/website/deploy/breeze.service /etc/systemd/system/
sudo sed -i 's/change-this-to-something-random/YOUR-KEY/' /etc/systemd/system/breeze.service
sudo systemctl daemon-reload
sudo systemctl enable breeze
sudo systemctl restart breeze
systemctl is-active breeze
```

The last line should say `active`. Then watch the log for a moment (Ctrl+C to
stop watching). With the ESP32 on, it shows `ESP32 online, sending from ...`:

```bash
sudo journalctl -u breeze -f
```

If it shows `ignored a packet ... wrong key`, the key in the service and
`LIVE_KEY` in `secrets.h` differ: run the `sed` line again with the right key
(or fix it with `sudo nano /etc/systemd/system/breeze.service`), then
`sudo systemctl daemon-reload && sudo systemctl restart breeze`.

When it all works, delete the old copy: `sudo rm -r /opt/breeze`.

### 6. Caddy (the web server, with https)

```bash
sudo cp /opt/website/deploy/Caddyfile /etc/caddy/Caddyfile
sudo systemctl reload caddy
```

Caddy gets the https certificate by itself, once the domain points to the
server (step 1) and TCP 80 and 443 are open (step 2). Open
`https://etarr.social` and `https://etarr.social/breeze`. If a page doesn't
load, `sudo journalctl -u caddy -n 30` says why.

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

**Put it on the server.** Never paste the token into a chat or a file in this
repo; it goes only into the file below:

```bash
sudo useradd -r -s /usr/sbin/nologin etarr
sudo mkdir -p /var/lib/etarr
sudo install -m 600 -o etarr /dev/null /var/lib/etarr/instagram_token
sudo nano /var/lib/etarr/instagram_token
```

In nano: paste the token (right-click in PowerShell), save with **Ctrl+O**,
**Enter**, and close with **Ctrl+X**. Then:

```bash
sudo cp /opt/website/deploy/etarr-instagram.service /opt/website/deploy/etarr-instagram.timer /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable --now etarr-instagram.timer
sudo systemctl start etarr-instagram
sudo journalctl -u etarr-instagram -n 20
```

The log should end with `... Instagram photo(s) online.` From then on it
fetches the latest 60 posts every 6 hours: photos, the first image of
carousels, and the cover of videos and reels. It also extends the token, which
would otherwise expire after 60 days (Instagram allows that once a day, so a
"could not refresh" warning on some runs is normal). If a run fails (no
internet, bad token), the photos already online stay.

### 8. The ESP32

In `secrets.h`, `SERVER_HOST` can now be `"etarr.social"` or stay
`"139.190.106.142"`. Keep `SERVER_PORT` 4210 and the same `LIVE_KEY`.

---

## Everyday use

On the server unless it says "on your PC".

| To... | Do this |
|---|---|
| Change the homepage or the Breeze page | Edit on your PC, then step 3 (copy, log in, move). A browser reload shows it |
| Change `breeze/server.js` | Step 3, then `sudo systemctl restart breeze` |
| See if the ESP32 is sending | Open https://etarr.social/breeze/stats: `lastSeen` = seconds since its last packet (`null` = none since the last restart), `rejected` above 0 = wrong key |
| Watch Breeze's log | `sudo journalctl -u breeze -f` (Ctrl+C to stop) |
| Download Breeze's data | On your PC: `scp -i "$HOME\.ssh\etarr.pem" -r etarr.research@139.190.106.142:/var/lib/breeze .` |
| Fetch Instagram now | `sudo systemctl start etarr-instagram` |
| See the Instagram job's log | `sudo journalctl -u etarr-instagram -n 50` |
| Check when it runs next | `systemctl list-timers etarr-instagram` |
| Replace an expired token | `sudo nano /var/lib/etarr/instagram_token`, paste the new one, then `sudo systemctl start etarr-instagram` |
| Change server settings in `deploy/` | Copy the changed file again as in steps 5–7. For `breeze.service`, run the `sed` line again to put your key back |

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
