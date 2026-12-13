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
| `../deploy/breeze.service` | Keeps the server running on the et.arr server |

**Why it's fast:** the ESP32 sends small UDP packets that never wait for an answer. The server pushes each one straight to every open web page (Server-Sent Events). There's no polling and no database on the live path.

**Two ports:** the ESP32 sends to **UDP 4210**. The web page is on **TCP 8080** (on the server, Caddy passes https://etarr.social/breeze to it).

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

## Step 2: on the et.arr server

Breeze runs on the et.arr server next to the homepage, at
**https://etarr.social/breeze**. Setting up the server (domain, upload, the
`breeze` service, https) is in [`../README.md`](../README.md). On the server,
this folder is `/opt/website/breeze` and the recorded data is in
`/var/lib/breeze`.

Point the ESP32 at it: in `secrets.h`, set `SERVER_HOST = "etarr.social"` (or
the server's IP) and `LIVE_KEY` to the same secret as `BREEZE_KEY` in
`/etc/systemd/system/breeze.service`, then upload. The log shows
`ESP32 online, sending from ...`.

To test the server without the ESP32, from your laptop (PowerShell):
```
$env:BREEZE_KEY="your-secret"; node test_sender.js etarr.social
```

---

## Everyday use

| To... | Do this |
|---|---|
| Watch the log | `sudo journalctl -u breeze -f` |
| Restart | `sudo systemctl restart breeze` |
| Change the web page | Upload the `website` folder again (see `../README.md`). The page itself needs no restart; a browser reload is enough |
| Download the recorded data | From your laptop: `scp -i "$HOME\.ssh\etarr.pem" -r etarr.research@139.190.106.142:/var/lib/breeze .` |
| See today's numbers as JSON | Open https://etarr.social/breeze/stats |

## What gets recorded (`data/` on your laptop, `/var/lib/breeze` on the server)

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
