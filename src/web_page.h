#pragma once

static const char INDEX_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="it">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>mauri32</title>
<style>
  :root { --bg:#0e0e12; --card:#1a1a22; --line:#2a2a36; --txt:#eee; --dim:#8a8a99; --acc:#ff7a2f; }
  * { box-sizing:border-box; }
  body { margin:0; font-family:system-ui,-apple-system,sans-serif; background:var(--bg); color:var(--txt); }
  main { max-width:560px; margin:0 auto; padding:20px 16px 40px; }
  h1 { font-size:22px; margin:0 0 4px; }
  .sub { color:var(--dim); font-size:13px; margin-bottom:20px; }
  h2 { font-size:13px; text-transform:uppercase; letter-spacing:.08em; color:var(--dim); margin:24px 0 10px; }
  .grid { display:grid; grid-template-columns:repeat(2,1fr); gap:10px; }
  button.fx { background:var(--card); color:var(--txt); border:1px solid var(--line); border-radius:12px;
    padding:16px 12px; font-size:15px; text-align:left; cursor:pointer; }
  button.fx.on { border-color:var(--acc); box-shadow:0 0 0 1px var(--acc) inset; color:var(--acc); }
  .row { background:var(--card); border:1px solid var(--line); border-radius:12px; padding:14px 16px; margin-bottom:10px; }
  .row label { display:flex; justify-content:space-between; font-size:14px; margin-bottom:8px; }
  .row label span { color:var(--dim); font-variant-numeric:tabular-nums; }
  input[type=range] { width:100%; accent-color:var(--acc); }
  input[type=color] { width:100%; height:44px; border:none; background:none; padding:0; }
  .hide { display:none; }
  .err { color:#ff6b6b; font-size:13px; min-height:18px; margin-top:12px; }
</style>
</head>
<body>
<main>
  <h1>mauri32</h1>
  <div class="sub">Pannello LED 64×32</div>

  <h2>Effetto</h2>
  <div class="grid" id="fx"></div>

  <h2>Regolazioni</h2>
  <div class="row">
    <label>Luminosità <span id="bv"></span></label>
    <input type="range" id="brightness" min="0" max="255">
  </div>
  <div class="row">
    <label>Velocità <span id="sv"></span></label>
    <input type="range" id="speed" min="1" max="100">
  </div>
  <div class="row hide" id="colorRow">
    <label>Colore</label>
    <input type="color" id="color">
  </div>
  <div class="err" id="err"></div>
</main>
<script>
const $ = id => document.getElementById(id);
let state = {};

function render() {
  $('fx').innerHTML = '';
  state.effects.forEach((e, i) => {
    const b = document.createElement('button');
    b.className = 'fx' + (i === state.effect ? ' on' : '');
    b.textContent = e.name;
    b.onclick = () => { state.effect = i; render(); send({ effect: i }); };
    $('fx').appendChild(b);
  });
  $('brightness').value = state.brightness;
  $('bv').textContent = Math.round(state.brightness / 2.55) + '%';
  $('speed').value = state.speed;
  $('sv').textContent = state.speed;
  $('color').value = state.color;
  $('colorRow').classList.toggle('hide', state.effects[state.effect].id !== 'solid');
}

// Al massimo una richiesta in volo; l'ultimo valore vince
let pending = null, busy = false;
async function send(p) {
  pending = Object.assign(pending || {}, p);
  if (busy) return;
  busy = true;
  while (pending) {
    const body = new URLSearchParams(pending);
    pending = null;
    try {
      const r = await fetch('/api/set', { method: 'POST', body });
      if (!r.ok) throw new Error(r.status);
      $('err').textContent = '';
    } catch (e) {
      $('err').textContent = 'Connessione persa con il pannello';
    }
  }
  busy = false;
}

$('brightness').oninput = e => { state.brightness = +e.target.value; render(); send({ brightness: e.target.value }); };
$('speed').oninput = e => { state.speed = +e.target.value; render(); send({ speed: e.target.value }); };
$('color').oninput = e => { state.color = e.target.value; send({ color: e.target.value.slice(1) }); };

fetch('/api/state').then(r => r.json()).then(s => { state = s; render(); })
  .catch(() => $('err').textContent = 'Impossibile leggere lo stato');
</script>
</body>
</html>
)HTML";
