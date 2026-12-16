/*
  BREEZE POINT — LOCAL DEBUG PAGE
  ===============================
  A web page served by the ESP32 itself. It shows what both sensors see, live, on any phone or
  laptop on the same Wi-Fi. It does NOT need the server (etarr.social): it works when the server
  is down, when SERVER_HOST is wrong, and when the venue Wi-Fi has no internet.

  Open:  http://breeze-point.local        (the name is OTA_NAME in live_sender.h)
     or  http://192.168.x.x               (the ESP32's IP: the Serial Monitor prints a "DEBUG:" line
                                           when Wi-Fi connects; your router's device list shows it too)

  The page shows, per sensor: every reading (dot chart, last 20 s), the ghost band, the reach,
  whether the echo filter sees a person, the group speed, and the fans. While the page is open,
  your browser also records everything, and "Download CSV" saves it.

  How it stays out of the exhibition's way (same rules as live_sender.h):
    - Two small tasks on core 0. The exhibition code (loop) runs on core 1.
    - It only READS the exhibition's values. The page has no buttons that change anything.
    - It starts after the first Wi-Fi connection. No Wi-Fi: it simply never starts.

  Serial Monitor: lines starting with "DEBUG:" come from this file.
*/
#pragma once
#include <WebServer.h>
#include <ESPmDNS.h>
#include <stdarg.h>

// ============ DEBUG SETTINGS ============
const int DEBUG_SAMPLE_MS = 40;    // take a snapshot of both sensors this often
const int DEBUG_SAMPLES   = 512;   // snapshots kept on the ESP32: 512 x 40 ms = about 20 s
const int DEBUG_PORT      = 80;    // http://... with no port number

// One snapshot. Distances in tenths of a cm (452 = 45.2 cm). -1 nothing, -2 no reply, -3 ECHO stuck.
struct DebugSample {
  uint32_t t;            // ms since power-on
  int16_t  raw[2];       // the sensor's latest reading
  int16_t  cm[2];        // the person's distance (echo filter), -1 = no person
  uint8_t  flags;        // bit 0/1: person at sensor 1/2, bit 2: fan test, bit 3/4: checking someone at sensor 1/2
  uint8_t  speed[2];     // group speed %
};

DebugSample  debugRing[DEBUG_SAMPLES];
uint32_t     debugSeq = 0;                       // snapshots taken since power-on
portMUX_TYPE debugMux = portMUX_INITIALIZER_UNLOCKED;
WebServer    debugServer(DEBUG_PORT);

int16_t debugTenths(float v) {
  if (v <= 0) return (int16_t)v;                 // -1, -2, -3 stay as they are
  if (v > 3000) v = 3000;
  return (int16_t)lroundf(v * 10);
}

// Someone seen but not yet for CONFIRM_MS: how long so far (0 = nobody being checked)
unsigned long debugCheckingMs(int s, unsigned long now) {
  unsigned long seen = lastSeen[s], since = seenSince[s];
  if (person[s] || seen == 0 || now - seen > (unsigned long)GAP_MS || now < since) return 0;
  return now - since;
}

// ============ SNAPSHOTS ============
void debugSampleTask(void*) {
  TickType_t wake = xTaskGetTickCount();
  for (;;) {
    vTaskDelayUntil(&wake, pdMS_TO_TICKS(DEBUG_SAMPLE_MS));
    unsigned long now = millis();
    DebugSample x;
    x.t = now;
    x.flags = (testFan >= 0) ? 4 : 0;
    for (int s = 0; s < 2; s++) {
      x.raw[s]   = debugTenths(lastReading[s]);
      x.cm[s]    = person[s] ? debugTenths(personCm[s]) : -1;
      x.speed[s] = (uint8_t)constrain(groupSpeed[s], 0, 100);
      if (person[s]) x.flags |= 1 << s;
      if (debugCheckingMs(s, now) > 0) x.flags |= 8 << s;
    }
    portENTER_CRITICAL(&debugMux);
    debugRing[debugSeq % DEBUG_SAMPLES] = x;
    debugSeq++;
    portEXIT_CRITICAL(&debugMux);
  }
}

// ============ ANSWER: small pieces of text, sent as they fill up ============
char debugBuf[1400];
int  debugLen = 0;

void debugFlush() {
  if (debugLen > 0) debugServer.sendContent(debugBuf, debugLen);
  debugLen = 0;
}

void debugAdd(const char* fmt, ...) {
  char tmp[400];
  va_list ap;
  va_start(ap, fmt);
  int k = vsnprintf(tmp, sizeof(tmp), fmt, ap);
  va_end(ap);
  if (k <= 0) return;
  if (k >= (int)sizeof(tmp)) k = sizeof(tmp) - 1;
  if (debugLen + k > (int)sizeof(debugBuf)) debugFlush();
  memcpy(debugBuf + debugLen, tmp, k);
  debugLen += k;
}

// Text as a JSON string (quotes and backslashes escaped, control characters dropped)
const char* debugJson(const char* s, char* out, int size) {
  int k = 0;
  out[k++] = '"';
  for (; *s && k < size - 3; s++) {
    if (*s == '"' || *s == '\\') { out[k++] = '\\'; out[k++] = *s; }
    else if ((unsigned char)*s >= 0x20) out[k++] = *s;
  }
  out[k++] = '"';
  out[k] = 0;
  return out;
}

// /data?since=N -> current state + every snapshot after N
void debugHandleData() {
  uint32_t since = debugServer.hasArg("since") ? strtoul(debugServer.arg("since").c_str(), NULL, 10) : 0;
  uint32_t seq;
  portENTER_CRITICAL(&debugMux);
  seq = debugSeq;
  portEXIT_CRITICAL(&debugMux);
  uint32_t oldest = seq > (uint32_t)(DEBUG_SAMPLES - 16) ? seq - (DEBUG_SAMPLES - 16) : 0;
  uint32_t from = since > seq ? seq : (since < oldest ? oldest : since);
  unsigned long now = millis();
  char a[96], b[160];

  debugServer.setContentLength(CONTENT_LENGTH_UNKNOWN);
  debugServer.sendHeader("Cache-Control", "no-store");
  debugServer.send(200, "application/json", "");
  debugLen = 0;

  debugAdd("{\"now\":%lu,\"seq\":%lu,\"heap\":%u,", now, (unsigned long)seq, (unsigned)ESP.getFreeHeap());
  debugAdd("\"wifi\":{\"name\":%s,\"rssi\":%d,\"ip\":\"%s\"},", debugJson(WIFI_NAME, a, sizeof(a)),
           (int)WiFi.RSSI(), WiFi.localIP().toString().c_str());
  debugAdd("\"server\":{\"host\":%s,\"port\":%d,\"found\":%d,\"ip\":\"%s\",\"sent\":%lu,\"failed\":%lu},",
           debugJson(SERVER_HOST, a, sizeof(a)), SERVER_PORT, liveHaveServer ? 1 : 0,
           liveHaveServer ? liveServerIp.toString().c_str() : "", liveSent, liveFailed);
  debugAdd("\"cfg\":{\"off\":[%d,%d],\"full\":[%d,%d],\"gmin\":[%.1f,%.1f],\"gmax\":[%.1f,%.1f],"
           "\"confirm\":%d,\"gap\":%d,\"leave\":%d,\"min\":%d,\"name\":\"%s\"},",
           OFF_CM[0], OFF_CM[1], FULL_CM[0], FULL_CM[1], GHOST_MIN_CM[0], GHOST_MIN_CM[1],
           GHOST_MAX_CM[0], GHOST_MAX_CM[1], CONFIRM_MS, GAP_MS, LEAVE_MS, MIN_SPEED, OTA_NAME);
  debugAdd("\"sensor\":[");
  for (int s = 0; s < 2; s++) {
    debugAdd("%s{\"code\":%d,\"status\":%s,\"raw\":%.1f,\"smooth\":%.1f,\"person\":%d,\"cm\":%.1f,\"checking\":%lu,\"fails\":%d}",
             s ? "," : "", liveSensorCode(s), debugJson(sensorStatus(s).c_str(), b, sizeof(b)),
             lastReading[s], smoothDistance(s), person[s] ? 1 : 0, person[s] ? personCm[s] : NOTHING,
             debugCheckingMs(s, now), failsInRow[s]);
  }
  debugAdd("],\"g\":[%d,%d],\"test\":%d,\"fans\":[", groupSpeed[0], groupSpeed[1], testFan);
  for (int f = 0; f < 9; f++) debugAdd("%s[%d,%d]", f ? "," : "", fanNow[f], manual[f]);
  debugAdd("],\"samples\":[");

  bool first = true;
  for (uint32_t i = from; i < seq; i++) {
    DebugSample x;
    bool ok;
    portENTER_CRITICAL(&debugMux);
    ok = debugSeq - i < (uint32_t)DEBUG_SAMPLES;   // not overwritten yet
    x = debugRing[i % DEBUG_SAMPLES];
    portEXIT_CRITICAL(&debugMux);
    if (!ok) continue;
    debugAdd("%s[%lu,%d,%d,%d,%d,%u,%u,%u]", first ? "" : ",", (unsigned long)x.t, x.raw[0], x.raw[1],
             x.cm[0], x.cm[1], (unsigned)x.flags, (unsigned)x.speed[0], (unsigned)x.speed[1]);
    first = false;
  }
  debugAdd("]}");
  debugFlush();
  debugServer.sendContent("");                     // end of answer
}

extern const char DEBUG_PAGE[] PROGMEM;

void debugWebTask(void*) {
  debugServer.on("/", []() { debugServer.send_P(200, "text/html", DEBUG_PAGE); });
  debugServer.on("/data", debugHandleData);
  debugServer.onNotFound([]() { debugServer.send(404, "text/plain", "Breeze Point debug page: open / instead."); });
  debugServer.begin();
  MDNS.addService("http", "tcp", DEBUG_PORT);
  for (;;) {
    debugServer.handleClient();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

// Called by live_sender.h every time Wi-Fi connects (the IP can change)
void debugAnnounce() {
  Serial.printf("DEBUG: sensor page, on a phone or laptop on the same Wi-Fi: http://%s.local  or  http://%s\n",
                OTA_NAME, WiFi.localIP().toString().c_str());
}

// Called once by live_sender.h, after the first Wi-Fi connection
void debugStart() {
  xTaskCreatePinnedToCore(debugSampleTask, "dbgSample", 3072, NULL, 1, NULL, 0);
  xTaskCreatePinnedToCore(debugWebTask, "dbgWeb", 8192, NULL, 1, NULL, 0);
}

// ============ THE PAGE ============
const char DEBUG_PAGE[] PROGMEM = R"rawpage(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Breeze Point · local debug</title>
<style>
:root{--bg:#f5f6f7;--card:#fff;--ink:#1d2329;--mute:#68737d;--line:#e2e5e8;--blue:#2f6fde;--orange:#e08a2c;--green:#2e9d5b;--red:#d64545;--grey:#b3bbc2}
*{box-sizing:border-box}
body{margin:0;font:15px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--ink)}
main{max-width:1000px;margin:0 auto;padding:12px}
header{display:flex;flex-wrap:wrap;gap:6px 14px;align-items:center;margin:4px 0 12px}
h1{font-size:18px;margin:0}
h2{font-size:15px;margin:0 0 6px;display:flex;justify-content:space-between;align-items:center;gap:8px}
.pill{padding:2px 10px;border-radius:99px;font-size:13px;font-weight:600;background:#e8ebee;white-space:nowrap}
.ok{background:#dcf2e4;color:#1d6b3d}.bad{background:#fbe0e0;color:#9b2c2c}.warn{background:#fdefd9;color:#8a5212}
.mute{color:var(--mute)}.small{font-size:13px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(310px,1fr));gap:12px;margin-bottom:12px}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:12px;margin-bottom:12px}
.grid .card{margin:0}
.big{font-size:28px;font-weight:700;line-height:1.2}
canvas{width:100%;height:180px;display:block;margin:8px 0 4px}
.legend span{margin-right:10px;white-space:nowrap}
.dot{display:inline-block;width:9px;height:9px;border-radius:50%;margin-right:4px;vertical-align:-1px}
.bar{height:8px;background:#edf0f2;border-radius:4px;overflow:hidden;margin-top:4px}
.bar i{display:block;height:100%;width:0;background:var(--blue)}
table{border-collapse:collapse;width:100%;margin-top:6px}
td{padding:2px 0;vertical-align:top}td:first-child{color:var(--mute);width:38%;padding-right:8px}
.fans{display:grid;grid-template-columns:repeat(9,1fr);gap:4px;text-align:center;font-size:12px}
.fan b{display:block;font-size:13px}
.vbar{height:64px;width:16px;margin:4px auto;background:#edf0f2;border-radius:4px;display:flex;flex-direction:column-reverse;overflow:hidden}
.vbar i{display:block;background:var(--blue)}
#log{max-height:240px;overflow:auto;font:13px/1.6 ui-monospace,Menlo,Consolas,monospace;margin:0;white-space:pre-wrap}
button{font:inherit;padding:6px 14px;border-radius:8px;border:1px solid #cfd5da;background:#fff;cursor:pointer;margin:6px 8px 0 0}
</style></head><body><main>
<header><h1>Breeze Point · local debug</h1><span id="conn" class="pill">connecting…</span><span id="up" class="mute small"></span></header>
<div class="card small" id="net">Waiting for the ESP32…</div>
<div class="grid"><div class="card" id="s0"></div><div class="card" id="s1"></div></div>
<div class="card"><h2><span>Fans</span><span id="ftest" class="mute small"></span></h2><div class="fans" id="fans"></div></div>
<div class="card"><h2><span>What happened</span><span id="visits" class="mute small"></span></h2><pre id="log"></pre></div>
<div class="card small"><h2><span>Recording in this browser</span></h2>
<div id="rec" class="mute"></div>
<button id="dl">Download CSV</button><button id="clr">Clear</button>
<div class="mute" style="margin-top:8px">Read-only page: nothing here changes the fans. The ESP32 keeps the last 20 s; this page keeps everything since you opened it (up to about 2 hours), until you close or reload it.</div></div>
</main>
<script>
var $=function(i){return document.getElementById(i)};
var GROUP=["F1–F4","F5–F9"],WIN=20000,YMAX=150,KEEP=180000;
var since=0,busy=false,offset=0,cfg=null,last=null,lastOk=0;
var rec=[];            // [wall ms, esp ms, raw1, raw2, cm1, cm2, flags, g1, g2]
var prevFlags=-1,visit=[null,null],visits=[0,0];
function cm(t){return t>0?t/10:t}
function f1(v){return v>0?v.toFixed(1)+" cm":(v==-1?"nothing":v==-2?"no reply":v==-3?"ECHO stuck":"–")}
function kind(s,v){ // what a reading means for the echo filter
  if(v==-2||v==-3)return "err"; if(v<=0)return "none";
  if(cfg.gmax[s]>0&&v>=cfg.gmin[s]&&v<=cfg.gmax[s])return "ghost";
  return v<cfg.off[s]?"person":"far";}
var COL={person:"#2f6fde",ghost:"#e08a2c",far:"#b3bbc2",none:"#d5dade",err:"#d64545"};
var NAME={person:"looks like a person",ghost:"ghost band (ignored)",far:"beyond reach",none:"nothing",err:"sensor error"};
function hms(ms){var d=new Date(ms);return d.toLocaleTimeString([], {hour12:false})}
function log(ms,txt){var l=$("log");l.textContent=hms(ms)+"  "+txt+"\n"+l.textContent.split("\n").slice(0,200).join("\n")}
function el(h){var d=document.createElement("div");d.innerHTML=h;return d.firstChild}
for(var s=0;s<2;s++){
  $("s"+s).innerHTML='<h2><span>Sensor '+(s+1)+' · fans '+GROUP[s]+'</span><span class="pill" data-k="badge">–</span></h2>'+
  '<div class="big" data-k="big">–</div><div class="small mute" data-k="speedtxt"></div><div class="bar"><i data-k="speed"></i></div>'+
  '<canvas></canvas><div class="legend small mute">'+["person","ghost","far","none","err"].map(function(k){return '<span><i class="dot" style="background:'+COL[k]+'"></i>'+NAME[k]+'</span>'}).join("")+
  '<span><i class="dot" style="background:#cdeed8;border-radius:2px"></i>person confirmed</span></div>'+
  '<table class="small"><tr><td>Last reading</td><td data-k="raw"></td></tr><tr><td>Middle of last 3</td><td data-k="smooth"></td></tr>'+
  '<tr><td>Sensor</td><td data-k="status"></td></tr><tr><td>Last 10 s</td><td data-k="mix"></td></tr><tr><td>Settings</td><td data-k="cfg"></td></tr></table>';
}
function q(s,k){return $("s"+s).querySelector('[data-k="'+k+'"]')}
var fh="";for(var f=0;f<9;f++)fh+='<div class="fan"><b>F'+(f+1)+'</b><div class="vbar"><i id="fb'+f+'"></i></div><span id="fp'+f+'">0%</span></div>';
$("fans").innerHTML=fh;

function events(r){ // person confirmed / left, from the snapshots
  var fl=r[6];
  for(var s=0;s<2;s++){
    var on=(fl>>s)&1,was=prevFlags<0?0:(prevFlags>>s)&1,d=cm(r[4+s]);
    if(on&&!was){visit[s]={t:r[1],min:d};log(r[0],"Sensor "+(s+1)+": person confirmed at "+d.toFixed(1)+" cm, fans "+GROUP[s]+" start")}
    if(on&&visit[s]&&d>0&&d<visit[s].min)visit[s].min=d;
    if(!on&&was&&visit[s]){visits[s]++;log(r[0],"Sensor "+(s+1)+": person left after "+((r[1]-visit[s].t)/1000).toFixed(1)+" s (closest "+visit[s].min.toFixed(1)+" cm)");visit[s]=null}
  }
  prevFlags=fl;
}
function draw(s,end){
  var c=$("s"+s).querySelector("canvas"),dpr=window.devicePixelRatio||1,W=c.clientWidth,H=c.clientHeight;
  if(c.width!=W*dpr||c.height!=H*dpr){c.width=W*dpr;c.height=H*dpr}
  var g=c.getContext("2d");g.setTransform(dpr,0,0,dpr,0,0);g.clearRect(0,0,W,H);
  var L=34,T=16,B=H-16,PW=W-L-4,t0=end-WIN;
  function X(t){return L+(t-t0)/WIN*PW}function Y(v){return B-Math.min(v,YMAX)/YMAX*(B-T)}
  var i=rec.length-1;while(i>0&&rec[i-1][1]>=t0)i--;
  // person confirmed: green background
  g.fillStyle="#dcf2e4";
  for(var k=i;k<rec.length;k++)if((rec[k][6]>>s)&1){var x0=X(rec[k][1]),x1=k+1<rec.length?X(rec[k+1][1]):X(end);g.fillRect(x0,T,Math.max(1,x1-x0),B-T)}
  // checking someone: light orange strip on top
  g.fillStyle="#fbe3c4";
  for(var k=i;k<rec.length;k++)if((rec[k][6]>>(3+s))&1){var x0=X(rec[k][1]),x1=k+1<rec.length?X(rec[k+1][1]):X(end);g.fillRect(x0,T,Math.max(1,x1-x0),6)}
  // ghost band
  if(cfg.gmax[s]>0){g.fillStyle="rgba(224,138,44,.12)";g.fillRect(L,Y(cfg.gmax[s]),PW,Y(cfg.gmin[s])-Y(cfg.gmax[s]))}
  // grid + labels
  g.font="11px system-ui,sans-serif";g.fillStyle="#68737d";g.strokeStyle="#e8ebee";g.lineWidth=1;g.textAlign="right";
  [0,50,100,150].forEach(function(v){g.beginPath();g.moveTo(L,Y(v)+.5);g.lineTo(L+PW,Y(v)+.5);g.stroke();g.fillText(v,L-5,Y(v)+4)});
  g.textAlign="right";g.fillText("cm",L-5,T-6);g.textAlign="right";g.fillText("now",L+PW,H-3);g.textAlign="left";g.fillText("−20 s",L,H-3);
  // reach line
  g.strokeStyle="#2e9d5b";g.setLineDash([5,4]);g.beginPath();g.moveTo(L,Y(cfg.off[s])+.5);g.lineTo(L+PW,Y(cfg.off[s])+.5);g.stroke();g.setLineDash([]);
  // readings
  var pv=null;
  for(var k=i;k<rec.length;k++){var v=cm(rec[k][2+s]);if(pv!==null&&v===pv&&k%3)continue;pv=v;
    var kd=kind(s,v),y=kd=="err"?B-3:kd=="none"?T+3:Y(v);g.fillStyle=COL[kd];g.beginPath();g.arc(X(rec[k][1]),y,kd=="none"?2:2.8,0,7);g.fill()}
  // reach label on a white patch, above the dots
  var lt="reach "+cfg.off[s]+" cm",lw=g.measureText(lt).width,ly=Y(cfg.off[s]);
  g.fillStyle="rgba(255,255,255,.85)";g.fillRect(L+2,ly-15,lw+6,13);g.fillStyle="#2e9d5b";g.textAlign="left";g.fillText(lt,L+5,ly-5);
}
function show(j){
  cfg=j.cfg;var now=j.now;
  $("conn").textContent="connected";$("conn").className="pill ok";
  var up=Math.floor(now/1000);$("up").textContent="ESP32 on for "+Math.floor(up/3600)+" h "+Math.floor(up%3600/60)+" min · "+Math.round(j.heap/1024)+" kB free";
  var sv=j.server,w=j.wifi;
  $("net").innerHTML="<b>Wi-Fi</b> “"+esc(w.name)+"” · signal "+w.rssi+" dBm"+(w.rssi<-75?' <span class="pill warn">weak</span>':"")+" · ESP32 at "+w.ip+
   " (also http://"+esc(cfg.name)+".local)<br><b>Server</b> "+(sv.found?"sending to "+esc(sv.host)+" ("+sv.ip+":"+sv.port+") · "+sv.sent+" sent, "+sv.failed+" failed. "+
   '<span class="mute">UDP gets no receipt: whether the server is up, its /breeze/stats page tells you.</span>':
   '<span class="pill warn">can’t find “'+esc(sv.host)+'”</span> nothing is sent. Fans and this page work anyway.');
  for(var s=0;s<2;s++){
    var x=j.sensor[s],b=q(s,"badge");
    if(x.code>=2){b.textContent=x.code==3?"ECHO stuck":"no reply";b.className="pill bad"}
    else if(x.person){b.textContent="PERSON";b.className="pill ok"}
    else if(x.checking>0){b.textContent="checking "+Math.min(x.checking,cfg.confirm)+" / "+cfg.confirm+" ms";b.className="pill warn"}
    else{b.textContent="nobody";b.className="pill"}
    q(s,"big").textContent=x.person?x.cm.toFixed(1)+" cm":"–";
    q(s,"speedtxt").textContent="Fans "+GROUP[s]+": "+j.g[s]+" %";q(s,"speed").style.width=j.g[s]+"%";
    var kd=kind(s,x.raw);q(s,"raw").innerHTML='<i class="dot" style="background:'+COL[kd]+'"></i>'+f1(x.raw)+' <span class="mute">('+NAME[kd]+')</span>';
    q(s,"smooth").textContent=f1(x.smooth);
    q(s,"status").textContent=x.status;q(s,"status").style.color=x.code>=2?"#9b2c2c":"";
    q(s,"cfg").textContent="reach below "+cfg.off[s]+" cm, full speed at "+cfg.full[s]+" cm"+(cfg.gmax[s]>0?", ignores "+cfg.gmin[s]+"–"+cfg.gmax[s]+" cm":"")+", must stay "+cfg.confirm+" ms";
    // share of time in the last 10 s
    var n=0,cnt={person:0,ghost:0,far:0,none:0,err:0};
    for(var k=rec.length-1;k>=0&&rec[k][1]>=now-10000;k--){cnt[kind(s,cm(rec[k][2+s]))]++;n++}
    q(s,"mix").innerHTML=n?["person","ghost","far","none","err"].filter(function(k){return cnt[k]}).map(function(k){return '<span style="color:'+COL[k]+'">■</span> '+NAME[k]+" "+Math.round(cnt[k]*100/n)+"%"}).join("<br>"):"–";
    draw(s,now);
  }
  for(var f=0;f<9;f++){var p=j.fans[f][0];$("fb"+f).style.height=p+"%";$("fb"+f).style.background=j.test==f?"#e08a2c":"#2f6fde";
    $("fp"+f).textContent=p+"%"+(j.fans[f][1]>=0?" hold":"")}
  $("ftest").textContent=j.test>=0?"fan test running: F"+(j.test+1):"";
  $("visits").textContent="since page opened: sensor 1 "+visits[0]+" visits, sensor 2 "+visits[1];
  var mins=rec.length?Math.round((rec[rec.length-1][0]-rec[0][0])/60000):0;
  $("rec").textContent=rec.length+" snapshots ("+mins+" min), one every 40 ms.";
}
function esc(t){return String(t).replace(/[&<>"]/g,function(c){return{"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;"}[c]})}
function poll(){
  if(busy)return;busy=true;
  var ctl=new AbortController(),tm=setTimeout(function(){ctl.abort()},2500);
  fetch("/data?since="+since,{cache:"no-store",signal:ctl.signal}).then(function(r){return r.json()}).then(function(j){
    if(j.seq<since){log(Date.now(),"ESP32 restarted");since=0;prevFlags=-1;visit=[null,null];busy=false;return}
    offset=Date.now()-j.now;
    j.samples.forEach(function(x){var r=[x[0]+offset].concat(x);rec.push(r);events(r)});
    if(rec.length>KEEP)rec.splice(0,rec.length-KEEP);
    since=j.seq;lastOk=Date.now();last=j;show(j);
  }).catch(function(){
    if(Date.now()-lastOk>3000){$("conn").textContent="lost the ESP32: same Wi-Fi? powered?";$("conn").className="pill bad"}
  }).then(function(){clearTimeout(tm);busy=false});
}
setInterval(poll,250);poll();
window.addEventListener("resize",function(){if(last)show(last)});
function pad(n,w){return String(n).padStart(w||2,"0")}
$("dl").onclick=function(){
  var lines=["time,esp_ms,s1_cm,s2_cm,s1_person,s1_person_cm,s2_person,s2_person_cm,f1_f4_speed,f5_f9_speed,fan_test"];
  rec.forEach(function(r){var d=new Date(r[0]);
    lines.push(d.getFullYear()+"-"+pad(d.getMonth()+1)+"-"+pad(d.getDate())+" "+pad(d.getHours())+":"+pad(d.getMinutes())+":"+pad(d.getSeconds())+"."+pad(d.getMilliseconds(),3)+","+
      r[1]+","+cm(r[2])+","+cm(r[3])+","+(r[6]&1)+","+cm(r[4])+","+((r[6]>>1)&1)+","+cm(r[5])+","+r[7]+","+r[8]+","+((r[6]>>2)&1))});
  var a=document.createElement("a"),d=new Date();
  a.href=URL.createObjectURL(new Blob([lines.join("\n")+"\n"],{type:"text/csv"}));
  a.download="breeze-debug-"+d.getFullYear()+pad(d.getMonth()+1)+pad(d.getDate())+"-"+pad(d.getHours())+pad(d.getMinutes())+".csv";
  document.body.appendChild(a);a.click();a.remove();
};
$("clr").onclick=function(){rec=[];visits=[0,0];$("log").textContent=""};
</script></body></html>)rawpage";
