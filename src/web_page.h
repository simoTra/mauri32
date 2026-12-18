#pragma once

static const char INDEX_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="it">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>mauri32</title>
<style>
  :root { --bg:#0e0e12; --card:#1a1a22; --line:#2a2a36; --txt:#eee; --dim:#8a8a99; --acc:#ff7a2f; --ok:#4cd07d; }
  * { box-sizing:border-box; }
  body { margin:0; font-family:system-ui,-apple-system,sans-serif; background:var(--bg); color:var(--txt); }
  main { max-width:560px; margin:0 auto; padding:20px 16px 40px; }
  header { display:flex; justify-content:space-between; align-items:center; gap:12px; }
  h1 { font-size:22px; margin:0 0 4px; }
  .sub { color:var(--dim); font-size:13px; }
  .dot { display:inline-block; width:8px; height:8px; border-radius:50%; background:var(--dim); margin-right:6px; }
  .dot.ok { background:var(--ok); }
  h2 { font-size:13px; text-transform:uppercase; letter-spacing:.08em; color:var(--dim); margin:24px 0 10px; }
  .grid { display:grid; grid-template-columns:repeat(2,1fr); gap:10px; }
  .seg { display:grid; grid-template-columns:repeat(4,1fr); gap:6px; }
  button { font:inherit; cursor:pointer; }
  button.fx, .seg button { background:var(--card); color:var(--txt); border:1px solid var(--line); border-radius:12px;
    padding:16px 12px; font-size:15px; text-align:left; }
  .seg button { padding:12px 4px; font-size:13px; text-align:center; }
  button.on { border-color:var(--acc); box-shadow:0 0 0 1px var(--acc) inset; color:var(--acc); }
  .power { width:56px; height:32px; border-radius:16px; border:1px solid var(--line); background:var(--card); position:relative; flex:none; }
  .power::after { content:''; position:absolute; top:3px; left:3px; width:24px; height:24px; border-radius:50%; background:var(--dim); transition:.15s; }
  .power.on { background:var(--acc); border-color:var(--acc); }
  .power.on::after { left:27px; background:#fff; }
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
  <header>
    <div>
      <h1>mauri32</h1>
      <div class="sub"><span class="dot" id="mqttDot"></span><span id="mqtt"></span></div>
    </div>
    <button class="power" id="power" aria-label="Accendi/spegni"></button>
  </header>

  <h2>Modalità</h2>
  <div class="seg" id="modes"></div>

  <h2>Effetto</h2>
  <div class="grid" id="fx"></div>

  <h2>Regolazioni</h2>
  <div class="row">
    <label>Luminosità <span id="bv"></span></label>
    <input type="range" id="brightness" min="0" max="255">
  </div>
  <div class="row">
    <label>Velocità effetti <span id="sv"></span></label>
    <input type="range" id="speed" min="1" max="100">
  </div>
  <div class="row" id="rotRow">
    <label>Durata schermata <span id="rv"></span></label>
    <input type="range" id="rotation" min="5" max="120">
  </div>
  <div class="row hide" id="colorRow">
    <label>Colore</label>
    <input type="color" id="color">
  </div>
  <div class="err" id="err"></div>
</main>
<script>
const $ = id => document.getElementById(id);
let state = null;

function buttons(el, items, active, cls, onPick) {
  el.innerHTML = '';
  items.forEach((label, i) => {
    const b = document.createElement('button');
    b.className = cls + (i === active ? ' on' : '');
    b.textContent = label;
    b.onclick = () => onPick(i);
    el.appendChild(b);
  });
}

function render() {
  $('power').classList.toggle('on', state.on);
  $('mqttDot').classList.toggle('ok', state.mqtt);
  $('mqtt').textContent = state.mqtt ? 'Home Assistant connesso' : 'Home Assistant non connesso';
  buttons($('modes'), state.modes, state.mode, '', i => set({ mode: i }));
  buttons($('fx'), state.effects.map(e => e.name), state.effect, 'fx', i => set({ effect: i }));
  $('brightness').value = state.brightness;
  $('bv').textContent = Math.round(state.brightness / 2.55) + '%';
  $('speed').value = state.speed;
  $('sv').textContent = state.speed;
  $('rotation').value = state.rotation;
  $('rv').textContent = state.rotation + ' s';
  $('rotRow').classList.toggle('hide', state.mode !== 0);
  $('color').value = state.color;
  $('colorRow').classList.toggle('hide', state.effects[state.effect].id !== 'solid');
}

function set(p) {
  Object.assign(state, p);
  render();
  const wire = Object.assign({}, p);
  if ('on' in wire) wire.on = wire.on ? 1 : 0;
  if ('color' in wire) wire.color = wire.color.slice(1);
  send(wire);
}

// Al massimo una richiesta in volo; l'ultimo valore vince
let pending = null, busy = false, lastInput = 0;
async function send(p) {
  lastInput = Date.now();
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

$('power').onclick = () => set({ on: !state.on });
$('brightness').oninput = e => set({ brightness: +e.target.value });
$('speed').oninput = e => set({ speed: +e.target.value });
$('rotation').oninput = e => set({ rotation: +e.target.value });
$('color').oninput = e => set({ color: e.target.value });

// Rilegge lo stato ogni pochi secondi per vedere le modifiche fatte da Home Assistant
async function refresh() {
  if (busy || Date.now() - lastInput < 2000) return;
  try {
    state = await (await fetch('/api/state')).json();
    render();
    $('err').textContent = '';
  } catch (e) {
    $('err').textContent = 'Impossibile leggere lo stato';
  }
}
refresh();
setInterval(() => { if (!document.hidden) refresh(); }, 4000);
</script>
</body>
</html>
)HTML";
