# Breeze Point: live server

```
ESP32 (esp32_live) ──UDP, every 50 ms──► server.js ──live stream──► web page (anyone, anywhere)
                                            └─► data/ (CSV logs, visitor counts)
```

| File | What it is |
|---|---|
| `server.js` | The server. Needs only Node.js 18+, nothing to install |
| `public/index.html` | The live web page (edit freely: it's yours to design) |
| `test_sender.js` | A fake ESP32, so you can test without hardware |
| `breeze.service` | Keeps the server running on a Linux server |

**Why it's fast:** the ESP32 sends small UDP packets that never wait for an answer. The server pushes each one straight to every open web page (Server-Sent Events). There's no polling and no database on the live path.

**Two ports:** the ESP32 sends to **UDP 4210**. The web page is on **TCP 8080**.

---

## Step 1: try it on your laptop (about 15 minutes)

1. Install **Node.js** (the "LTS" version) from nodejs.org.
2. Open a terminal in this `server` folder and run:
   ```
   node server.js
   ```
3. Open **http://localhost:8080**. It says "waiting for the installation…".
4. Open a second terminal in the same folder and run:
   ```
   node test_sender.js
   ```
   The page comes alive: a fake visitor walks up to sensor 1, then sensor 2. Stop it with Ctrl+C.
5. **Now the real ESP32:**
   1. In `esp32_live`, copy `secrets_example.h` and rename the copy to `secrets.h`. Fill in your Wi-Fi name and password.
   2. For `SERVER_HOST`, use your laptop's IP: run `ipconfig`, then read "IPv4 Address", e.g. `192.168.1.50`. The laptop and the ESP32 must be on the same Wi-Fi.
   3. Upload `esp32_live.ino`. When Windows asks whether Node.js may use the network, allow it on **private networks**.
   4. In the Serial Monitor you'll see `LIVE: Wi-Fi connected` and `LIVE: sending to ...`. The page now shows your real sensors.

## Step 2: your own server on the internet

1. **Rent a small VPS** (virtual server): the smallest plan is enough, roughly US$4–6 a month. Choose **Ubuntu 24.04** and a data centre in **Jakarta or Singapore** for a short delay. You get a **public IP** (e.g. `203.0.113.10`) and a root login.
2. **Open the ports** in the provider's firewall panel: TCP 22 (login), **TCP 8080** (web page) and **UDP 4210** (ESP32).
3. **Copy this folder to the server.** From PowerShell, in the folder that contains `server`:
   ```
   scp -r server root@203.0.113.10:/opt/breeze
   ```
4. **Log in and install Node.js:**
   ```
   ssh root@203.0.113.10
   apt update && apt install -y nodejs
   ```
5. **Keep it running.** This makes a `breeze` user, then sets the service up to start at boot and restart if it ever stops:
   ```
   useradd -r -s /usr/sbin/nologin breeze
   chown -R breeze /opt/breeze
   nano /opt/breeze/breeze.service          # set BREEZE_KEY to your own secret, save with Ctrl+O, Ctrl+X
   cp /opt/breeze/breeze.service /etc/systemd/system/
   systemctl daemon-reload
   systemctl enable --now breeze
   journalctl -u breeze -f                  # watch the log (Ctrl+C to stop watching)
   ```
   If the server's own firewall is on (`ufw status`), also run `ufw allow 8080/tcp` and `ufw allow 4210/udp`.
6. **Check it.** Open **http://203.0.113.10:8080**. From your laptop, send fake data to it (PowerShell):
   ```
   $env:BREEZE_KEY="your-secret"; node test_sender.js 203.0.113.10
   ```
7. **Point the ESP32 at it.** In `secrets.h`, set `SERVER_HOST = "203.0.113.10"` and `LIVE_KEY` to the same secret, then upload. The log shows `ESP32 online, sending from ...`.

## Step 3 (optional): your own domain with https

1. At your domain registrar, add an **A record**, e.g. `breeze.yourdomain.com` → your server's IP.
   - **Namecheap:** Domain List → **Manage** → **Advanced DNS**. Delete the default parking records (a CNAME for `www` and a URL Redirect for `@`). Add an **A Record**, Host `@`, Value your server's IP, TTL Automatic, and another with Host `www`. Save each one with ✓.
   - At checkout you don't need PremiumDNS, email or hosting.
   - On **Cloudflare**, set the record to **DNS only** (grey cloud): the orange-cloud proxy doesn't pass UDP and holds back the live stream.
   - Check from your PC after 5–30 minutes: `nslookup yourdomain.com` should show your server's IP. `http://yourdomain.com:8080` then opens the page.
2. On the server:
   ```
   apt install -y caddy
   nano /etc/caddy/Caddyfile
   ```
   Replace everything in that file with these 3 lines:
   ```
   breeze.yourdomain.com {
       reverse_proxy localhost:8080
   }
   ```
   Then run `systemctl reload caddy`, and open TCP 80 and 443 in the firewall. Caddy gets the https certificate by itself.
3. The page is now at **https://breeze.yourdomain.com**. You can close TCP 8080 again. Keep **UDP 4210** open for the ESP32, and you can use the domain as `SERVER_HOST`.

If `apt install caddy` can't find it, follow the install steps on caddyserver.com.

---

## Everyday use

| To... | Do this |
|---|---|
| Watch the log | `journalctl -u breeze -f` |
| Restart | `systemctl restart breeze` |
| Change the web page | Copy the new `public/index.html` to `/opt/breeze/public/`. The page itself needs no restart; a browser reload is enough |
| Download the recorded data | From your laptop: `scp -r root@203.0.113.10:/opt/breeze/data .` |
| See today's numbers as JSON | Open `/stats`, e.g. http://203.0.113.10:8080/stats |

## What gets recorded (`data/`)

| File | One line per... |
|---|---|
| `live-YYYY-MM-DD.csv` | second, **only while someone is there** (a visit is in progress): distances, sensor status, group speeds, F1–F9, Wi-Fi signal |
| `visits.csv` | visit: start time, sensor, seconds in front, closest distance |
| `days.csv` | day: visitors per sensor |
| `stats.json` | today's running counts, so a restart doesn't lose them |

A **visit** starts when the ESP32 says someone is there (`p` in each packet), which is the same rule that starts the fans: someone seen for at least 0.4 s inside the reach (73 cm for sensor 1, 50 cm for sensor 2), with sensor 1 ignoring its bowl's echo at about 61 cm. It ends when nobody has been there for 1.5 s. Older ESP32 code that doesn't send `p` is counted by distance.

## Good to know

- **Delay:** the ESP32 sends every 50 ms. What a viewer sees is typically 0.1–0.3 s behind reality, depending on the mobile network and the viewer's connection.
- **Sensors update less often than packets go out:** each sensor is read every 120 ms (they take turns), so some packets repeat the last distance. The fan speeds change every packet.
- **Data use (SIM router):** about 12 MB per hour while someone is in front (20 packets/s), and about 15 MB per day idle (1 packet/s). With people in front 3 hours a day, that's roughly 1.5 GB a month. If you set `LIVE_IDLE_MS = 50` (always 50 ms), it's about 9 GB a month.
- **The key** stops strangers sending fake data. UDP isn't encrypted, so the key isn't a strong secret; that's fine here because the data is only anonymous distances.
- **Server offline?** The ESP32 just keeps sending into the void, and the fans keep working. The page shows "installation offline" when no data arrives for 3 s.
