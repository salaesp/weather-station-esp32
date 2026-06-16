#pragma once
//
// web_page.h — The single-page dashboard, embedded in flash as a raw string.
//
// Fully self-contained: no CDN, no external JS. The chart is drawn with plain
// canvas 2D so the page works even with no internet on the LAN. Kept in its own
// header just to keep web.cpp readable.

static const char INDEX_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Weather Station</title>
<style>
  :root { color-scheme: light dark; }
  body { font-family: system-ui, sans-serif; margin: 0; background:#0f1115; color:#e6e6e6; }
  header { padding: 16px 20px; }
  h1 { font-size: 15px; letter-spacing:.12em; text-transform:uppercase; color:#8a8f98; margin:0 0 12px; }
  .now { display:flex; gap:28px; align-items:baseline; flex-wrap:wrap; }
  .big { font-size:56px; font-weight:700; line-height:1; }
  .unit { font-size:20px; color:#8a8f98; }
  .rh { font-size:28px; color:#9ecbff; }
  .meta { font-size:12px; color:#666; margin-top:8px; }
  main { padding: 0 20px 24px; }
  .ranges { display:flex; gap:8px; margin:8px 0 14px; }
  button { background:#1b1f27; color:#cfd3da; border:1px solid #2a2f3a; border-radius:7px;
           padding:6px 12px; font-size:13px; cursor:pointer; }
  button.active { background:#2b6cb0; color:#fff; border-color:#2b6cb0; }
  .wrap { position:relative; }
  canvas { width:100%; height:320px; display:block; background:#141821; border-radius:10px; }
  .legend { display:flex; gap:18px; font-size:12px; color:#8a8f98; margin-top:8px; }
  .sw { display:inline-block; width:10px; height:10px; border-radius:2px; margin-right:6px; vertical-align:middle; }
  .stats { font-size:12px; color:#8a8f98; margin-top:6px; }
</style>
</head>
<body>
<header>
  <h1>Weather Station</h1>
  <div class="now">
    <div><span id="t" class="big">--</span><span class="unit">&deg;C</span></div>
    <div class="rh">RH <span id="rh">--</span>%</div>
  </div>
  <div class="meta" id="meta">connecting...</div>
</header>
<main>
  <div class="ranges" id="ranges">
    <button data-r="24h" class="active">24h</button>
    <button data-r="7d">7d</button>
    <button data-r="30d">30d</button>
    <button data-r="all">all</button>
  </div>
  <div class="wrap"><canvas id="chart"></canvas></div>
  <div class="legend">
    <span><span class="sw" style="background:#ff7a59"></span>Temperature &deg;C</span>
    <span><span class="sw" style="background:#4aa3ff"></span>Humidity %</span>
  </div>
  <div class="stats" id="stats"></div>
</main>
<script>
let range = "24h", data = [];

function fmtTime(ts) {
  const d = new Date(ts * 1000);
  return d.toLocaleString();
}

async function loadNow() {
  try {
    const r = await fetch("/api/now"); const j = await r.json();
    document.getElementById("t").textContent  = j.t  != null ? j.t.toFixed(1)  : "--";
    document.getElementById("rh").textContent = j.rh != null ? j.rh.toFixed(0) : "--";
    let m = "IP " + (j.ip || "?") + " &middot; RSSI " + j.rssi + " dBm &middot; " + j.count + " samples";
    if (j.ts) m += " &middot; last " + fmtTime(j.ts);
    document.getElementById("meta").innerHTML = m;
  } catch (e) { document.getElementById("meta").textContent = "offline"; }
}

async function loadHistory() {
  const r = await fetch("/api/history?range=" + range);
  const j = await r.json();
  data = j.samples || [];
  draw();
  loadStats();
}

async function loadStats() {
  try {
    const r = await fetch("/api/stats?range=" + range); const j = await r.json();
    if (j.count > 0) {
      document.getElementById("stats").textContent =
        "T min " + j.t_min.toFixed(1) + " / avg " + j.t_avg.toFixed(1) + " / max " + j.t_max.toFixed(1) + " °C" +
        "   •   RH min " + j.rh_min.toFixed(0) + " / avg " + j.rh_avg.toFixed(0) + " / max " + j.rh_max.toFixed(0) + " %";
    } else {
      document.getElementById("stats").textContent = "no data in range yet";
    }
  } catch (e) {}
}

function draw() {
  const c = document.getElementById("chart");
  const dpr = window.devicePixelRatio || 1;
  const W = c.clientWidth, H = c.clientHeight;
  c.width = W * dpr; c.height = H * dpr;
  const x = c.getContext("2d"); x.scale(dpr, dpr);
  x.clearRect(0, 0, W, H);
  if (data.length < 2) {
    x.fillStyle = "#666"; x.font = "13px sans-serif";
    x.fillText("collecting data...", 14, 24);
    return;
  }
  const padL = 38, padR = 38, padT = 14, padB = 22;
  const t0 = data[0][0], t1 = data[data.length - 1][0];
  const ts = data.map(d => d[0]), tv = data.map(d => d[1]), rv = data.map(d => d[2]);
  const tmin = Math.min(...tv), tmax = Math.max(...tv);
  const rmin = Math.min(...rv), rmax = Math.max(...rv);
  const px = t => padL + (t - t0) / Math.max(1, t1 - t0) * (W - padL - padR);
  const pyT = v => padT + (1 - (v - tmin) / Math.max(0.1, tmax - tmin)) * (H - padT - padB);
  const pyR = v => padT + (1 - (v - rmin) / Math.max(0.1, rmax - rmin)) * (H - padT - padB);

  // grid
  x.strokeStyle = "#222834"; x.lineWidth = 1;
  for (let i = 0; i <= 4; i++) {
    const y = padT + i / 4 * (H - padT - padB);
    x.beginPath(); x.moveTo(padL, y); x.lineTo(W - padR, y); x.stroke();
  }
  // axes labels
  x.fillStyle = "#777"; x.font = "10px sans-serif";
  x.fillText(tmax.toFixed(1), 4, padT + 8);
  x.fillText(tmin.toFixed(1), 4, H - padB);
  x.textAlign = "right";
  x.fillText(rmax.toFixed(0), W - 4, padT + 8);
  x.fillText(rmin.toFixed(0), W - 4, H - padB);
  x.textAlign = "left";

  const line = (vals, py, color) => {
    x.strokeStyle = color; x.lineWidth = 1.8; x.beginPath();
    for (let i = 0; i < vals.length; i++) {
      const X = px(ts[i]), Y = py(vals[i]);
      i ? x.lineTo(X, Y) : x.moveTo(X, Y);
    }
    x.stroke();
  };
  line(rv, pyR, "#4aa3ff");
  line(tv, pyT, "#ff7a59");

  // time labels
  x.fillStyle = "#777";
  x.fillText(new Date(t0 * 1000).toLocaleString(), padL, H - 6);
  x.textAlign = "right";
  x.fillText(new Date(t1 * 1000).toLocaleString(), W - padR, H - 6);
  x.textAlign = "left";
}

document.getElementById("ranges").addEventListener("click", e => {
  if (e.target.tagName !== "BUTTON") return;
  for (const b of document.querySelectorAll("#ranges button")) b.classList.remove("active");
  e.target.classList.add("active");
  range = e.target.dataset.r;
  loadHistory();
});

window.addEventListener("resize", draw);
loadNow(); loadHistory();
setInterval(loadNow, 10000);
setInterval(loadHistory, 60000);
</script>
</body>
</html>)HTML";
