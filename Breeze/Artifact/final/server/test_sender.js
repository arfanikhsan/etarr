/*
  Fake ESP32 for testing the server without any hardware.
  Sends packets like the real ESP32 (every 50 ms): a visitor walks up to sensor 1,
  leaves, then walks up to sensor 2, and so on.

  Run (in a second window, while server.js runs):   node test_sender.js
  To another computer:                               node test_sender.js 203.0.113.10
  Uses BREEZE_KEY like the server (same default).
*/
const dgram = require("dgram");
const HOST = process.argv[2] || "127.0.0.1";
const PORT = Number(process.env.UDP_PORT || 4210);
const KEY = process.env.BREEZE_KEY || "change-this-to-something-random";
const OFF_CM = [73, 50], FULL_CM = [10, 10], MIN_SPEED = 50;   // same as the ESP32 settings

const sock = dgram.createSocket("udp4");
const start = Date.now();
let seq = 0;
const speed = [0, 0];

function distance(s, t) {                    // 24 s cycle: 8 s at sensor 1, 4 s gap, 8 s at sensor 2, 4 s gap
  const c = t % 24, local = s === 0 ? c : c - 12;
  if (local < 0 || local > 8) return -1;
  const cm = 90 - 75 * Math.sin((local / 8) * Math.PI);   // walks in from 90 cm to 15 cm and back
  return +(cm + (Math.random() - 0.5) * 1.5).toFixed(1);
}
function wanted(s, cm) {
  const off = OFF_CM[s], full = FULL_CM[s];
  if (cm <= 0 || cm >= off || (speed[s] === 0 && cm >= off - 2)) return 0;
  if (cm <= full) return 100;
  return Math.round(MIN_SPEED + ((off - cm) * (100 - MIN_SPEED)) / (off - full));
}

setInterval(() => {
  const t = (Date.now() - start) / 1000;
  const d = [distance(0, t), distance(1, t)];
  for (let s = 0; s < 2; s++) {
    const target = wanted(s, d[s]);
    if (speed[s] === 0 && target > 0) speed[s] = target;            // start straight at target, like the ESP32
    else speed[s] = speed[s] < target ? Math.min(speed[s] + 5, target) : Math.max(speed[s] - 5, target);
    if (target === 0 && speed[s] < MIN_SPEED) speed[s] = 0;
  }
  const f = [0, 0, 0, 0, 1, 1, 1, 1, 1].map((g) => speed[g]);
  const msg = JSON.stringify({ key: KEY, seq: ++seq, up: Date.now() - start, d, st: d.map((x) => (x > 0 ? 0 : 1)),
                               g: speed, f, test: -1, rssi: -55 - Math.round(Math.random() * 5), off: OFF_CM, full: FULL_CM,
                               p: speed.map((x) => (x > 0 ? 1 : 0)) });
  sock.send(msg, PORT, HOST);
}, 50);
console.log(`fake ESP32 sending to ${HOST}:${PORT} every 50 ms (Ctrl+C to stop)`);
