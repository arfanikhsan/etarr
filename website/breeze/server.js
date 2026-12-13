/*
  BREEZE POINT — LIVE SERVER
  ==========================
  ESP32 --UDP, every 50 ms--> this server --live stream--> the web page (any number of viewers)

  Run:   node server.js
  Open:  http://localhost:8080   (or http://YOUR-SERVER-IP:8080)

  Needs only Node.js 18 or newer. No "npm install".

  Settings (environment variables; the defaults are used if you don't set them):
    BREEZE_KEY   must be the same as LIVE_KEY in the ESP32's secrets.h
    HTTP_PORT    port of the web page            (default 8080)
    UDP_PORT     port the ESP32 sends to         (default 4210, SERVER_PORT in secrets.h)
    TZ           time zone for "today" and logs  (e.g. Asia/Jakarta)
    BREEZE_DATA  folder for the recorded data     (default: data/ next to this file)

  What it records, in the data folder:
    live-YYYY-MM-DD.csv   one line per second: distances, speeds, signal
    visits.csv            one line per visit: when, which sensor, how long, how close
    days.csv              one line per day: visitors per sensor
    stats.json            today's counts (so a restart doesn't lose them)
*/
const http = require("http");
const dgram = require("dgram");
const fs = require("fs");
const path = require("path");

// ============ SETTINGS ============
const EXAMPLE_KEY = "change-this-to-something-random";
const KEY       = process.env.BREEZE_KEY || EXAMPLE_KEY;
const HTTP_PORT = Number(process.env.HTTP_PORT || 8080);
const UDP_PORT  = Number(process.env.UDP_PORT || 4210);
const OFF_CM    = [50, 50]; // used only if the ESP32 doesn't send its own reach ("off") in each packet
const LEAVE_MS  = 1500;    // a visit ends when nobody has been there for this long
const OFFLINE_MS = 3000;   // no packet for this long: ESP32 counts as offline

const PUBLIC = path.join(__dirname, "public");
const DATA = process.env.BREEZE_DATA || path.join(__dirname, "data");
fs.mkdirSync(DATA, { recursive: true });

// ============ HELPERS ============
const pad = (n) => String(n).padStart(2, "0");
const day = (t = new Date()) => `${t.getFullYear()}-${pad(t.getMonth() + 1)}-${pad(t.getDate())}`;
const stamp = (ms = Date.now()) => { const t = new Date(ms); return `${day(t)} ${pad(t.getHours())}:${pad(t.getMinutes())}:${pad(t.getSeconds())}`; };
const log = (...a) => console.log(stamp(), ...a);
const num = (x, lo, hi) => (typeof x === "number" && isFinite(x) ? Math.min(hi, Math.max(lo, x)) : null);
function appendCsv(file, header, line) {
  const f = path.join(DATA, file);
  if (!fs.existsSync(f)) fs.writeFileSync(f, header + "\n");
  fs.appendFile(f, line + "\n", (e) => e && log("can't write", file, e.message));
}

// ============ LATEST STATE ============
let latest = null;               // last message from the ESP32 (cleaned, without the key)
let lastAt = 0;                  // when it arrived
let lastSeq = -1, lastUp = 0;
let received = 0, rejected = 0, perSecond = 0, countThisSecond = 0;
let espAddress = "", wasOnline = false, lastRejectLog = 0;
const viewers = new Set();       // open live streams (browsers)

// Accept only what we expect, as numbers: nothing else from the packet reaches the web page
function clean(m) {
  if (!m || typeof m !== "object" || m.key !== KEY) return null;
  if (!Array.isArray(m.d) || m.d.length !== 2 || !Array.isArray(m.st) || m.st.length !== 2) return null;
  if (!Array.isArray(m.g) || m.g.length !== 2 || !Array.isArray(m.f) || m.f.length !== 9) return null;
  const c = {
    seq: num(m.seq, 0, 4294967295), up: num(m.up, 0, 4294967295),
    d: m.d.map((x) => num(x, -1, 1000)), st: m.st.map((x) => num(x, 0, 3)),
    g: m.g.map((x) => num(x, 0, 100)), f: m.f.map((x) => num(x, 0, 100)),
    test: num(m.test, -1, 8), rssi: num(m.rssi, -127, 0), t: Date.now(),
    // each sensor's reach, sent by the ESP32 (older ESP32 code doesn't send it: use the defaults)
    off: Array.isArray(m.off) && m.off.length === 2 ? m.off.map((x) => num(x, 5, 400)) : [...OFF_CM],
    full: Array.isArray(m.full) && m.full.length === 2 ? m.full.map((x) => num(x, 2, 400)) : [10, 10],
    // someone there, per sensor, decided by the ESP32 (sensor 1 uses its echo filter). Older ESP32 code: by distance
    p: Array.isArray(m.p) && m.p.length === 2 ? m.p.map((x) => num(x, 0, 1)) : null,
  };
  const all = [c.seq, c.up, c.test, c.rssi, ...c.d, ...c.st, ...c.g, ...c.f, ...c.off, ...c.full, ...(c.p || [])];
  return all.includes(null) ? null : c;
}

// ============ VISITS ============
const STATS_FILE = path.join(DATA, "stats.json");
const freshStats = () => ({ day: day(), visits: [0, 0], seconds: [0, 0], longest: [0, 0], closest: [null, null] });
let stats = freshStats();
try { const s = JSON.parse(fs.readFileSync(STATS_FILE, "utf8")); if (s.day === day()) stats = s; } catch {}
const saveStats = () => fs.writeFile(STATS_FILE, JSON.stringify(stats), () => {});
const visit = [null, null];      // visit in progress per sensor: { start, lastNear, closest }

function newDayCheck() {
  if (stats.day === day()) return;
  appendCsv("days.csv", "day,visitors_sensor1,visitors_sensor2,total", `${stats.day},${stats.visits[0]},${stats.visits[1]},${stats.visits[0] + stats.visits[1]}`);
  stats = freshStats();
  saveStats();
}

function endVisit(s) {
  const v = visit[s];
  const secs = (v.lastNear - v.start) / 1000;
  stats.seconds[s] += secs;
  stats.longest[s] = Math.max(stats.longest[s], secs);
  stats.closest[s] = stats.closest[s] === null ? v.closest : Math.min(stats.closest[s], v.closest);
  appendCsv("visits.csv", "start,sensor,seconds,closest_cm", `${stamp(v.start)},${s + 1},${secs.toFixed(1)},${v.closest.toFixed(1)}`);
  visit[s] = null;
  saveStats();
}

function updateVisits(m, now) {
  newDayCheck();
  for (let s = 0; s < 2; s++) {
    const d = m.d[s], ok = m.st[s] === 0 && d > 0;
    const there = m.p ? m.p[s] === 1 : ok && d < m.off[s];          // the ESP32 says someone is there
    const arrived = m.p ? m.p[s] === 1 : ok && d < m.off[s] - 2;
    const v = visit[s];
    if (!v) {
      if (arrived) {                                    // someone arrived (same rule as the fans)
        visit[s] = { start: now, lastNear: now, closest: d };
        stats.visits[s]++;
        saveStats();
      }
    } else if (there) {                                 // still there
      v.lastNear = now;
      v.closest = Math.min(v.closest, d);
    } else if (now - v.lastNear > LEAVE_MS) {           // gone
      endVisit(s);
    }
  }
}

// ============ UDP: packets from the ESP32 ============
const udp = dgram.createSocket("udp4");
udp.on("message", (buf, rinfo) => {
  let m = null;
  try { m = clean(JSON.parse(buf.toString("utf8"))); } catch {}
  if (!m) {
    rejected++;
    if (Date.now() - lastRejectLog > 60000) {
      lastRejectLog = Date.now();
      log(`ignored a packet from ${rinfo.address}: wrong key or format (BREEZE_KEY must match LIVE_KEY in secrets.h)`);
    }
    return;
  }
  // UDP can arrive out of order: skip a packet older than the one we have. A much smaller "up" = ESP32 restarted.
  if (m.seq <= lastSeq && lastUp - m.up < 10000) return;
  if (m.up < lastUp) log("ESP32 restarted");
  lastSeq = m.seq; lastUp = m.up;

  const now = Date.now();
  latest = m; lastAt = now; received++; countThisSecond++;
  if (!wasOnline || espAddress !== `${rinfo.address}:${rinfo.port}`) {
    espAddress = `${rinfo.address}:${rinfo.port}`;
    log(`ESP32 online, sending from ${espAddress}`);
  }
  wasOnline = true;
  updateVisits(m, now);

  const msg = `data: ${JSON.stringify(m)}\n\n`;
  for (const res of viewers) res.write(msg);
});
udp.on("error", (e) => { log("UDP error:", e.message); process.exit(1); });
udp.bind(UDP_PORT, () => log(`listening for the ESP32 on UDP port ${UDP_PORT}`));

// ============ EVERY SECOND: summary, log line, offline check ============
function summary() {
  const online = Date.now() - lastAt < OFFLINE_MS;
  return {
    online, lastSeen: lastAt ? Math.round((Date.now() - lastAt) / 1000) : null, perSecond,
    viewers: viewers.size, received, rejected,
    today: { day: stats.day, visits: stats.visits, total: stats.visits[0] + stats.visits[1],
             avgSeconds: stats.seconds.map((x, s) => (stats.visits[s] ? +(x / stats.visits[s]).toFixed(1) : 0)),
             longest: stats.longest.map((x) => +x.toFixed(1)), closest: stats.closest },
  };
}

setInterval(() => {
  perSecond = countThisSecond; countThisSecond = 0;
  const now = Date.now();
  newDayCheck();
  for (let s = 0; s < 2; s++) if (visit[s] && now - visit[s].lastNear > LEAVE_MS && now - lastAt > LEAVE_MS) endVisit(s);
  if (wasOnline && now - lastAt > OFFLINE_MS) { wasOnline = false; log("ESP32 offline: no packets for 3 s"); }
  if (latest && now - lastAt < OFFLINE_MS && (visit[0] || visit[1])) {   // log only while someone is there
    const m = latest;
    appendCsv(`live-${day()}.csv`, "time,d1_cm,d2_cm,status1,status2,speed1,speed2,f1,f2,f3,f4,f5,f6,f7,f8,f9,rssi",
      [stamp(now), ...m.d, ...m.st, ...m.g, ...m.f, m.rssi].join(","));
  }
  const msg = `event: stats\ndata: ${JSON.stringify(summary())}\n\n`;
  for (const res of viewers) res.write(msg);
}, 1000);

// ============ HTTP: the web page and the live stream ============
const TYPES = { ".html": "text/html; charset=utf-8", ".js": "text/javascript", ".css": "text/css",
                ".svg": "image/svg+xml", ".png": "image/png", ".jpg": "image/jpeg", ".ico": "image/x-icon" };

const web = http.createServer((req, res) => {
  const url = new URL(req.url, "http://x");

  if (url.pathname === "/live") {                       // live stream (Server-Sent Events)
    req.socket.setNoDelay(true);
    res.writeHead(200, { "Content-Type": "text/event-stream", "Cache-Control": "no-cache",
                         Connection: "keep-alive", "X-Accel-Buffering": "no" });
    res.write("retry: 2000\n\n");
    if (latest) res.write(`data: ${JSON.stringify(latest)}\n\n`);
    res.write(`event: stats\ndata: ${JSON.stringify(summary())}\n\n`);
    viewers.add(res);
    req.on("close", () => viewers.delete(res));
    return;
  }
  if (url.pathname === "/stats") {
    res.writeHead(200, { "Content-Type": "application/json", "Cache-Control": "no-cache" });
    return res.end(JSON.stringify(summary()));
  }
  // files from public/ only
  const file = path.join(PUBLIC, path.normalize(decodeURIComponent(url.pathname === "/" ? "/index.html" : url.pathname)));
  if (!file.startsWith(PUBLIC + path.sep)) { res.writeHead(403); return res.end(); }
  fs.readFile(file, (err, body) => {
    if (err) { res.writeHead(404, { "Content-Type": "text/plain" }); return res.end("not found"); }
    res.writeHead(200, { "Content-Type": TYPES[path.extname(file)] || "application/octet-stream" });
    res.end(body);
  });
});
web.listen(HTTP_PORT, () => log(`web page on http://localhost:${HTTP_PORT}`));

if (KEY === EXAMPLE_KEY) log("WARNING: BREEZE_KEY is still the example key. Set your own (and the same LIVE_KEY in secrets.h).");
process.on("SIGTERM", () => { saveStats(); process.exit(0); });
process.on("SIGINT", () => { saveStats(); process.exit(0); });
