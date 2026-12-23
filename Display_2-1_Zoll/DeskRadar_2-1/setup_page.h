// Einrichtungsseite des DeskRadar (wird im Setup-WLAN unter http://192.168.4.1 angezeigt).
//
// Die Seite ist komplett eigenstaendig (keine Internetverbindung noetig).
// "__CFG__" wird vom Sketch durch die aktuellen Einstellungen (JSON) ersetzt.
// Gespeichert wird per POST an /save mit den Feldern
// ssid, pass, lat, lon, range, sweep, metric, hideground, oid, osec, pin.
//
// Die OpenSky-Datei credentials.json wird direkt im Browser gelesen; an das
// Geraet gehen nur Client-ID und Client-Secret.

#pragma once

const char SETUP_PAGE[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="color-scheme" content="light dark">
<title>DeskRadar einrichten</title>
<style>
:root{
  --bg:#f2f4f7;--card:#fff;--text:#111827;--muted:#6b7280;--line:#eceef2;--off:#d5d9e0;
  --field:#f4f5f8;--accent:#0e9f77;--accent-ink:#fff;--accent-soft:#e2f5ee;--danger:#dc3b3b;
  --shadow:0 1px 2px rgba(16,24,40,.04),0 6px 20px rgba(16,24,40,.06);
  --toast:#1f2937;--toast-ink:#fff;
}
@media (prefers-color-scheme:dark){
  :root{
    --bg:#0b0d11;--card:#161a20;--text:#eef1f5;--muted:#8d97a5;--line:#232831;--off:#3a414c;
    --field:#1e232b;--accent:#32d29f;--accent-ink:#06261c;--accent-soft:#12302a;--danger:#ff6b6b;
    --shadow:none;--toast:#eef1f5;--toast-ink:#111827;
  }
}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html{-webkit-text-size-adjust:100%}
body{margin:0;background:var(--bg);color:var(--text);
  font:16px/1.45 -apple-system,BlinkMacSystemFont,"SF Pro Text","Segoe UI",Roboto,Helvetica,Arial,sans-serif;
  -webkit-font-smoothing:antialiased}
main{max-width:560px;margin:0 auto;padding:28px 16px 132px}
svg{display:block}
.ico{width:20px;height:20px;fill:none;stroke:currentColor;stroke-width:2;stroke-linecap:round;stroke-linejoin:round}

header{display:flex;align-items:center;gap:14px;margin:0 4px 24px}
.logo{width:52px;height:52px;border-radius:16px;background:var(--accent);color:var(--accent-ink);
  display:grid;place-items:center;flex:none;box-shadow:0 6px 18px rgba(14,159,119,.28)}
.logo .ico{width:30px;height:30px}
h1{font-size:26px;line-height:1.15;margin:0;letter-spacing:-.025em}
header p{margin:3px 0 0;color:var(--muted);font-size:15px}

.card{background:var(--card);border-radius:22px;padding:20px;margin-bottom:14px;box-shadow:var(--shadow)}
.card>h2{font-size:18px;letter-spacing:-.01em;margin:0;display:flex;align-items:center;gap:10px}
.card>h2 .badge{width:32px;height:32px;border-radius:10px;background:var(--accent-soft);color:var(--accent);
  display:grid;place-items:center;flex:none}
.card>h2 .badge .ico{width:18px;height:18px}
.card>h2 small{margin-left:auto;font-size:13px;font-weight:500;color:var(--muted)}
.sub{color:var(--muted);font-size:14.5px;margin:6px 0 16px}
.hint{color:var(--muted);font-size:13.5px;margin:8px 2px 0}
.hint.ok{color:var(--accent)}
.hint.err{color:var(--danger)}
label.f{display:block;font-size:14px;font-weight:600;margin:16px 0 7px}

input[type=text],input[type=password],input[type=number]{
  width:100%;font:inherit;color:inherit;background:var(--field);border:1.5px solid transparent;
  border-radius:13px;padding:13px 14px;outline:none;transition:border-color .15s,background .15s;-webkit-appearance:none;appearance:none}
input::placeholder{color:var(--muted);opacity:.8}
input:focus{border-color:var(--accent);background:var(--card)}
input.bad{border-color:var(--danger)}
.pw{position:relative}
.pw input{padding-right:54px}
.pw button{position:absolute;right:5px;top:50%;transform:translateY(-50%);width:44px;height:40px;border:0;
  background:none;color:var(--muted);border-radius:10px;cursor:pointer;display:grid;place-items:center}

/* WLAN-Liste */
.nets{border-radius:15px;background:var(--field);overflow:hidden}
.net{display:flex;align-items:center;gap:10px;width:100%;min-height:50px;padding:12px 14px;border:0;
  border-top:1px solid var(--line);background:none;font:inherit;color:inherit;text-align:left;cursor:pointer}
.net:first-child{border-top:0}
.net .nm{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.net .chk{width:20px;height:20px;flex:none;color:var(--accent);visibility:hidden}
.net.on{background:var(--accent-soft)}
.net.on .nm{font-weight:600}
.net.on .chk{visibility:visible}
.net .meta{display:flex;align-items:center;gap:8px;color:var(--muted);flex:none}
.net .meta .ico{width:15px;height:15px}
.tag{font-size:12px;font-weight:600;color:var(--accent);background:var(--card);padding:2px 8px;border-radius:99px}
.net.more{color:var(--accent);font-weight:600;justify-content:center}
.empty{padding:16px;color:var(--muted);text-align:center;font-size:14.5px}

/* Schieberegler */
.rangehead{display:flex;align-items:baseline;justify-content:space-between;margin-top:18px}
.rangehead span{font-size:14px;font-weight:600}
.rangehead b{font-size:22px;letter-spacing:-.02em}
input[type=range]{-webkit-appearance:none;appearance:none;width:100%;height:6px;border-radius:6px;margin:16px 0 4px;
  background:linear-gradient(to right,var(--accent) var(--p,20%),var(--off) var(--p,20%));outline:none}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:28px;height:28px;border-radius:50%;background:#fff;
  box-shadow:0 1px 4px rgba(0,0,0,.25),0 0 0 .5px rgba(0,0,0,.06);cursor:pointer}
input[type=range]::-moz-range-thumb{width:28px;height:28px;border:0;border-radius:50%;background:#fff;
  box-shadow:0 1px 4px rgba(0,0,0,.25);cursor:pointer}
.scale{display:flex;justify-content:space-between;color:var(--muted);font-size:12.5px}
.pill{display:flex;align-items:center;gap:8px;margin-top:14px;padding:11px 13px;border-radius:13px;background:var(--field);font-size:14px}
.pill .ico{width:17px;height:17px;color:var(--accent);flex:none}

/* Schalter */
.row{display:flex;align-items:center;justify-content:space-between;gap:16px;padding:14px 0;border-top:1px solid var(--line)}
.card>h2+.row{border-top:0;margin-top:8px}
.row div{min-width:0}
.row b{display:block;font-weight:600;font-size:15.5px}
.row span{display:block;color:var(--muted);font-size:13.5px}
.sw{position:relative;width:51px;height:31px;flex:none}
.sw input{position:absolute;inset:0;margin:0;opacity:0;cursor:pointer;z-index:1}
.sw i{position:absolute;inset:0;border-radius:31px;background:var(--off);transition:background .2s}
.sw i::after{content:"";position:absolute;top:2px;left:2px;width:27px;height:27px;border-radius:50%;background:#fff;
  box-shadow:0 2px 5px rgba(0,0,0,.2);transition:transform .2s}
.sw input:checked+i{background:var(--accent)}
.sw input:checked+i::after{transform:translateX(20px)}
.seg{display:grid;grid-template-columns:1fr 1fr;gap:4px;padding:4px;margin-top:4px;border-radius:13px;background:var(--field)}
.seg button{border:0;background:none;font:inherit;font-size:14px;font-weight:600;color:var(--muted);padding:10px 6px;border-radius:10px;cursor:pointer}
.seg button.on{background:var(--card);color:var(--text);box-shadow:0 1px 3px rgba(0,0,0,.12)}
.seg button small{display:block;font-weight:500;font-size:12px;opacity:.8}

/* OpenSky */
.drop{display:flex;flex-direction:column;align-items:center;gap:4px;padding:26px 16px;border:2px dashed var(--off);
  border-radius:18px;text-align:center;cursor:pointer;transition:border-color .15s,background .15s}
.drop:hover,.drop.over{border-color:var(--accent);background:var(--accent-soft)}
.drop .up{width:46px;height:46px;border-radius:50%;background:var(--accent-soft);color:var(--accent);display:grid;place-items:center;margin-bottom:6px}
.drop b{font-size:16px}
.drop span{color:var(--muted);font-size:13.5px}
.drop input{display:none}
.acct{display:flex;align-items:center;gap:12px;padding:14px;border-radius:16px;background:var(--accent-soft)}
.acct .av{width:40px;height:40px;border-radius:50%;background:var(--accent);color:var(--accent-ink);display:grid;place-items:center;flex:none}
.acct div{flex:1;min-width:0}
.acct b{display:block;font-size:15.5px}
.acct span{display:block;color:var(--muted);font-size:13.5px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.actions{display:flex;gap:8px;margin-top:10px}
.btn2{flex:1;border:0;font:inherit;font-size:14.5px;font-weight:600;padding:11px;border-radius:12px;background:var(--field);color:var(--text);cursor:pointer}
.btn2.red{color:var(--danger)}
details{margin-top:12px;border-radius:14px;background:var(--field)}
summary{list-style:none;cursor:pointer;padding:13px 14px;font-size:14.5px;font-weight:600;display:flex;align-items:center;justify-content:space-between}
summary::-webkit-details-marker{display:none}
summary::after{content:"";width:8px;height:8px;border-right:2px solid var(--muted);border-bottom:2px solid var(--muted);transform:rotate(45deg);margin:-4px 4px 0}
details[open] summary::after{transform:rotate(-135deg);margin-top:4px}
details .in{padding:0 14px 14px;font-size:14.5px;color:var(--muted)}
details .in input{background:var(--card)}
details ol{margin:0;padding-left:20px}
details li{margin:4px 0}
details li b{color:var(--text);font-weight:600}
details .btn2{background:var(--accent);color:var(--accent-ink);margin-top:12px;width:100%}

/* Speichern */
.bar{position:fixed;left:0;right:0;bottom:0;padding:12px 16px max(14px,env(safe-area-inset-bottom));
  background:var(--bg);background:color-mix(in srgb,var(--bg) 82%,transparent);-webkit-backdrop-filter:blur(16px);backdrop-filter:blur(16px)}
.bar button{display:flex;align-items:center;justify-content:center;gap:10px;width:100%;max-width:528px;margin:0 auto;border:0;
  border-radius:16px;padding:16px;font:inherit;font-size:17px;font-weight:650;background:var(--accent);color:var(--accent-ink);
  cursor:pointer;box-shadow:0 8px 22px rgba(14,159,119,.3);transition:transform .1s,opacity .2s}
.bar button:active{transform:scale(.985)}
.bar button[disabled]{opacity:.65}
.spin{width:18px;height:18px;border-radius:50%;border:2.5px solid currentColor;border-right-color:transparent;animation:r .7s linear infinite}
@keyframes r{to{transform:rotate(360deg)}}

.toast{position:fixed;left:50%;bottom:96px;transform:translate(-50%,20px);width:max-content;max-width:calc(100% - 32px);padding:12px 18px;border-radius:14px;
  background:var(--toast);color:var(--toast-ink);font-size:14.5px;font-weight:500;box-shadow:0 10px 30px rgba(0,0,0,.25);opacity:0;pointer-events:none;
  transition:opacity .2s,transform .2s;text-align:center}
.toast.show{opacity:1;transform:translate(-50%,0)}
.toast.err{background:var(--danger);color:#fff}

.done{position:fixed;inset:0;background:var(--bg);display:grid;place-items:center;padding:24px;text-align:center;z-index:10}
.done[hidden]{display:none}
.done .big{width:84px;height:84px;border-radius:50%;background:var(--accent);color:var(--accent-ink);display:grid;place-items:center;
  margin:0 auto 20px;animation:pop .4s cubic-bezier(.2,1.4,.4,1)}
.done .big .ico{width:42px;height:42px;stroke-width:2.6}
.done h2{font-size:26px;letter-spacing:-.02em;margin:0 0 8px}
.done p{color:var(--muted);max-width:340px;margin:0 auto}
@keyframes pop{from{transform:scale(.4);opacity:0}}
footer{text-align:center;color:var(--muted);font-size:12.5px;margin-top:22px}
</style>
</head>
<body>
<main>
  <header>
    <div class="logo"><svg class="ico" viewBox="0 0 24 24"><circle cx="12" cy="12" r="9"/><circle cx="12" cy="12" r="4.5" opacity=".55"/><path d="M12 12l6.2-6.2"/><circle cx="15.6" cy="8.9" r="1.2" fill="currentColor" stroke="none"/></svg></div>
    <div><h1>DeskRadar</h1><p id="subtitle">In einer Minute eingerichtet</p></div>
  </header>

  <section class="card" id="pinCard" hidden>
    <h2><span class="badge"><svg class="ico" viewBox="0 0 24 24"><rect x="5" y="11" width="14" height="10" rx="2"/><path d="M8 11V8a4 4 0 0 1 8 0v3"/></svg></span>Geräte-PIN</h2>
    <p class="sub">Dieser DeskRadar ist mit einer PIN geschützt.</p>
    <input type="password" id="pin" inputmode="numeric" placeholder="PIN" autocomplete="off">
  </section>

  <section class="card">
    <h2><span class="badge"><svg class="ico" viewBox="0 0 24 24"><path d="M2 8.8a15 15 0 0 1 20 0M5.2 12.3a10.4 10.4 0 0 1 13.6 0M8.5 15.8a5.6 5.6 0 0 1 7 0"/><circle cx="12" cy="19.3" r=".9" fill="currentColor"/></svg></span>WLAN</h2>
    <p class="sub">Mit welchem Netzwerk soll sich der DeskRadar verbinden?</p>
    <div class="nets" id="nets"></div>
    <div id="otherWrap" hidden>
      <label class="f" for="ssidOther">Netzwerkname</label>
      <input type="text" id="ssidOther" placeholder="Name des WLANs" autocapitalize="none" autocorrect="off" spellcheck="false">
    </div>
    <div id="pwWrap">
      <label class="f" for="pass">Passwort</label>
      <div class="pw">
        <input type="password" id="pass" placeholder="WLAN-Passwort" autocapitalize="none" autocorrect="off" spellcheck="false" autocomplete="off">
        <button type="button" id="eye" aria-label="Passwort anzeigen"><svg class="ico" viewBox="0 0 24 24"><path d="M2 12s3.6-7 10-7 10 7 10 7-3.6 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/></svg></button>
      </div>
    </div>
  </section>

  <section class="card">
    <h2><span class="badge"><svg class="ico" viewBox="0 0 24 24"><path d="M12 21.5s-7-6.1-7-11.6a7 7 0 0 1 14 0c0 5.5-7 11.6-7 11.6z"/><circle cx="12" cy="9.8" r="2.5"/></svg></span>Standort</h2>
    <p class="sub">Die Mitte deines Radars – meist dein Zuhause.</p>
    <input type="text" id="coords" placeholder="z. B. 47.37690, 8.54170" inputmode="decimal" autocomplete="off" spellcheck="false">
    <p class="hint" id="coordsHint">Tipp: In Google Maps lange auf deinen Ort tippen und die Koordinaten kopieren.</p>
    <div class="rangehead"><span>Reichweite</span><b id="rangeVal">50 km</b></div>
    <input type="range" id="range" min="5" max="250" step="5" value="50">
    <div class="scale"><span id="rMin">5 km</span><span>übersichtlich ⟷ mehr Flugzeuge</span><span id="rMax">250 km</span></div>
    <div class="pill"><svg class="ico" viewBox="0 0 24 24"><path d="M21 12a9 9 0 1 1-2.6-6.4"/><path d="M21 4v5h-5"/></svg><span id="poll"></span></div>
  </section>

  <section class="card">
    <h2><span class="badge"><svg class="ico" viewBox="0 0 24 24"><path d="M4 7h9M17 7h3M4 17h3M11 17h9"/><circle cx="15" cy="7" r="2"/><circle cx="9" cy="17" r="2"/></svg></span>Anzeige</h2>
    <div class="row"><div><b>Radarstrahl</b><span>Animierter, rotierender Strahl</span></div><label class="sw"><input type="checkbox" id="sweep"><i></i></label></div>
    <div class="row"><div><b>Gelandete Flugzeuge ausblenden</b><span>Nur Flugzeuge in der Luft zeigen</span></div><label class="sw"><input type="checkbox" id="hideground"><i></i></label></div>
    <div class="row" style="display:block"><b style="margin-bottom:8px">Einheiten</b>
      <div class="seg" id="units">
        <button type="button" data-v="1">Metrisch<small>m · km/h</small></button>
        <button type="button" data-v="0">Luftfahrt<small>ft · Knoten</small></button>
      </div>
    </div>
  </section>

  <section class="card">
    <h2><span class="badge"><svg class="ico" viewBox="0 0 24 24"><path d="M17.8 19.2 16 11l3.5-3.5C21 6 21.5 4 21 3c-1-.5-3 0-4.5 1.5L13 8 4.8 6.2c-.5-.1-.9.1-1.1.5l-.3.5c-.2.5-.1 1 .3 1.3L9 12l-2 3H4l-1 1 3 2 2 3 1-1v-3l3-2 3.5 5.3c.3.4.8.5 1.3.3l.5-.2c.4-.3.6-.7.5-1.2z"/></svg></span>OpenSky-Konto<small>optional</small></h2>
    <p class="sub">Mit einem kostenlosen Konto aktualisiert das Radar etwa zehnmal häufiger.</p>

    <div id="acctOff">
      <label class="drop" id="drop">
        <input type="file" id="file" accept=".json,application/json,text/plain">
        <span class="up"><svg class="ico" viewBox="0 0 24 24"><path d="M12 15V4M7.5 8.5 12 4l4.5 4.5M4 15v3.5A1.5 1.5 0 0 0 5.5 20h13a1.5 1.5 0 0 0 1.5-1.5V15"/></svg></span>
        <b>credentials.json auswählen</b>
        <span>oder die Datei hierher ziehen</span>
      </label>
      <details>
        <summary>So bekommst du die Datei</summary>
        <div class="in"><ol>
          <li>Auf <b>opensky-network.org</b> kostenlos registrieren und anmelden.</li>
          <li>Im Konto unter <b>Account → API Client</b> einen Client erstellen.</li>
          <li><b>credentials.json</b> herunterladen und hier auswählen. Auf dem Handy liegt sie in den Downloads bzw. in der Dateien-App.</li>
        </ol>
        <p style="margin:10px 0 0" id="cnaHint">Öffnet sich die Dateiauswahl in diesem Fenster nicht? Dann im Browser <b>http://192.168.4.1</b> aufrufen.</p></div>
      </details>
      <details>
        <summary>Zugangsdaten von Hand eingeben</summary>
        <div class="in">
          <label class="f" for="mid">Client-ID</label>
          <input type="text" id="mid" placeholder="login-api-client" autocapitalize="none" autocorrect="off" spellcheck="false">
          <label class="f" for="msec">Client-Secret</label>
          <input type="password" id="msec" placeholder="Secret" autocapitalize="none" autocorrect="off" spellcheck="false" autocomplete="off">
          <button type="button" class="btn2" id="mApply">Übernehmen</button>
        </div>
      </details>
    </div>

    <div id="acctOn" hidden>
      <div class="acct">
        <span class="av"><svg class="ico" viewBox="0 0 24 24"><path d="M5 12.5 9.5 17 19 7.5"/></svg></span>
        <div><b id="acctTitle">Konto verbunden</b><span id="acctId"></span></div>
      </div>
      <div class="actions">
        <button type="button" class="btn2" id="acctReplace">Andere Datei</button>
        <button type="button" class="btn2 red" id="acctRemove">Entfernen</button>
      </div>
    </div>
  </section>

  <footer>Alle Einstellungen bleiben auf deinem DeskRadar gespeichert.</footer>
</main>

<div class="bar"><button type="button" id="save"><span id="saveLabel">Speichern &amp; starten</span></button></div>
<div class="toast" id="toast"></div>
<div class="done" id="done" hidden><div>
  <div class="big"><svg class="ico" viewBox="0 0 24 24"><path d="M5 12.5 9.5 17 19 7.5"/></svg></div>
  <h2 id="doneTitle">Alles bereit!</h2>
  <p id="doneText"></p>
</div></div>

<script>
const CFG = __CFG__;
const $ = s => document.querySelector(s);
const ICO = {
  check:'<svg class="ico chk" viewBox="0 0 24 24"><path d="M5 12.5 9.5 17 19 7.5"/></svg>',
  lock:'<svg class="ico" viewBox="0 0 24 24"><rect x="5" y="11" width="14" height="10" rx="2"/><path d="M8 11V8a4 4 0 0 1 8 0v3"/></svg>'
};

/* ---------- Hinweise ---------- */
let toastT;
function toast(msg, err){
  const t = $('#toast'); t.textContent = msg; t.className = 'toast show' + (err ? ' err' : '');
  clearTimeout(toastT); toastT = setTimeout(() => t.className = 'toast' + (err ? ' err' : ''), 3500);
}
function fail(msg, sel){
  toast(msg, true);
  if (sel){ const e = $(sel); e.classList.add('bad'); e.scrollIntoView({behavior:'smooth', block:'center'}); e.focus({preventScroll:true}); }
}
document.addEventListener('input', e => e.target.classList && e.target.classList.remove('bad'));

/* ---------- Modus ---------- */
// "setup": Setup-WLAN des DeskRadar  ·  "home": im Heim-WLAN unter deskradar.local
const HOME = CFG.mode === 'home';
if (HOME){
  document.title = 'DeskRadar Einstellungen';
  $('#subtitle').textContent = 'Einstellungen · ' + CFG.host;
  $('#saveLabel').textContent = 'Speichern & neu starten';
  $('#cnaHint').hidden = true;
}

/* ---------- PIN ---------- */
$('#pinCard').hidden = !CFG.pin;

/* ---------- WLAN ---------- */
let nets = [], scanning = false;
function setNets(list){
  nets = (list || []).slice().sort((a, b) => b.r - a.r);
  if (CFG.ssid && !nets.some(n => n.s === CFG.ssid)) nets.unshift({s: CFG.ssid, r: null, l: true});
}
setNets(CFG.nets);
let sel = CFG.ssid || '', other = false, showAll = false;

function bars(r){
  const b = r == null ? 0 : r > -55 ? 4 : r > -66 ? 3 : r > -76 ? 2 : 1;
  let s = '<svg width="17" height="13" viewBox="0 0 17 13">';
  for (let i = 0; i < 4; i++){ const h = 4 + i * 3; s += `<rect x="${i * 4.4}" y="${13 - h}" width="3" height="${h}" rx="1" fill="currentColor" opacity="${i < b ? 1 : .25}"/>`; }
  return s + '</svg>';
}
function renderNets(){
  const box = $('#nets'); box.innerHTML = '';
  const list = showAll ? nets : nets.slice(0, 6);
  if (!nets.length) box.insertAdjacentHTML('beforeend', '<div class="empty">Keine Netzwerke gefunden</div>');
  if (scanning) box.insertAdjacentHTML('beforeend', '<div class="empty">Suche weitere Netzwerke …</div>');
  list.forEach(n => {
    const b = document.createElement('button');
    b.type = 'button'; b.className = 'net' + (!other && n.s === sel ? ' on' : '');
    b.innerHTML = ICO.check + '<span class="nm"></span><span class="meta">' +
      (n.s === CFG.ssid ? '<span class="tag">Gespeichert</span>' : '') + (n.l ? ICO.lock : '') + bars(n.r) + '</span>';
    b.querySelector('.nm').textContent = n.s;
    b.onclick = () => { sel = n.s; other = false; renderNets(); };
    box.appendChild(b);
  });
  if (!showAll && nets.length > 6){
    const m = document.createElement('button'); m.type = 'button'; m.className = 'net more';
    m.textContent = `Alle ${nets.length} Netzwerke anzeigen`; m.onclick = () => { showAll = true; renderNets(); };
    box.appendChild(m);
  }
  const o = document.createElement('button'); o.type = 'button'; o.className = 'net' + (other ? ' on' : '');
  o.innerHTML = ICO.check + '<span class="nm">Anderes Netzwerk …</span>';
  o.onclick = () => { other = true; renderNets(); $('#ssidOther').focus(); };
  box.appendChild(o);
  $('#otherWrap').hidden = !other;

  const net = nets.find(n => n.s === sel);
  $('#pwWrap').hidden = !other && net && !net.l;  // offenes WLAN: kein Passwort
  $('#pass').placeholder = (!other && sel === CFG.ssid && CFG.hasPass) ? 'Gespeichertes Passwort' : 'WLAN-Passwort';
}
renderNets();
// Im Heim-WLAN sucht der DeskRadar die Netzwerke erst beim Aufruf der Seite
async function loadNets(tries){
  try {
    const j = await (await fetch('/nets', {cache: 'no-store'})).json();
    scanning = j.scanning && tries > 0;
    if (j.nets && j.nets.length) setNets(j.nets);
    renderNets();
    if (scanning) setTimeout(() => loadNets(tries - 1), 1500);
  } catch (e) { scanning = false; renderNets(); }
}
if (HOME){ scanning = true; renderNets(); setTimeout(() => loadNets(8), 1500); }
$('#eye').onclick = () => { const p = $('#pass'); p.type = p.type === 'password' ? 'text' : 'password'; };

/* ---------- Standort ---------- */
function parseCoords(s){
  const re = /(-?\d+(?:[.,]\d+)?)\s*°?\s*([NSEWO](?![a-z]))?/gi, v = [];
  let m;
  while ((m = re.exec(s)) && v.length < 2){
    let x = parseFloat(m[1].replace(',', '.'));
    if (m[2] && /[SW]/i.test(m[2])) x = -Math.abs(x);
    v.push(x);
  }
  if (v.length < 2 || Math.abs(v[0]) > 90 || Math.abs(v[1]) > 180) return null;
  return {lat: v[0], lon: v[1]};
}
function fmtCoords(c){
  return `${Math.abs(c.lat).toFixed(4)}° ${c.lat < 0 ? 'S' : 'N'} · ${Math.abs(c.lon).toFixed(4)}° ${c.lon < 0 ? 'W' : 'O'}`;
}
const coords = $('#coords'), hint = $('#coordsHint'), hintText = hint.textContent;
function checkCoords(){
  const v = coords.value.trim();
  if (!v){ hint.className = 'hint'; hint.textContent = hintText; return; }
  const c = parseCoords(v);
  hint.className = 'hint ' + (c ? 'ok' : 'err');
  hint.textContent = c ? '✓ ' + fmtCoords(c) : 'Bitte Breiten- und Längengrad eingeben, z. B. 47.37690, 8.54170';
  updatePoll();
}
if (CFG.lat != null) coords.value = `${(+CFG.lat).toFixed(5)}, ${(+CFG.lon).toFixed(5)}`;
coords.addEventListener('input', checkCoords);

/* ---------- Reichweite & Aktualisierung ---------- */
const range = $('#range');
range.min = CFG.minRange; range.max = CFG.maxRange; range.value = CFG.range;
$('#rMin').textContent = CFG.minRange + ' km'; $('#rMax').textContent = CFG.maxRange + ' km';
let acct = CFG.clientId ? {id: CFG.clientId, secret: '', saved: true} : null;

function pollSec(withAcct){
  const c = parseCoords(coords.value), lat = c ? c.lat : 47, r = +range.value;
  const dLat = r / 111.1, dLon = r / (111.1 * Math.cos(lat * Math.PI / 180)), area = 4 * dLat * dLon;
  const credits = area <= 25 ? 1 : area <= 100 ? 2 : area <= 400 ? 3 : 4;
  return Math.max(10, Math.ceil(86400 * credits * 1.1 / (withAcct ? 4000 : 400)));
}
const fmtSec = s => s < 90 ? `${s} Sekunden` : `${Math.round(s / 60)} Minuten`;
function updatePoll(){
  const r = +range.value;
  $('#rangeVal').textContent = r + ' km';
  range.style.setProperty('--p', ((r - range.min) / (range.max - range.min) * 100) + '%');
  $('#poll').textContent = acct
    ? `Neue Daten etwa alle ${fmtSec(pollSec(true))}`
    : `Neue Daten etwa alle ${fmtSec(pollSec(false))} – mit OpenSky-Konto alle ${fmtSec(pollSec(true))}`;
}
range.addEventListener('input', updatePoll);
checkCoords();

/* ---------- Anzeige ---------- */
$('#sweep').checked = CFG.sweep;
$('#hideground').checked = CFG.hideGround;
let metric = CFG.metric;
function renderUnits(){ document.querySelectorAll('#units button').forEach(b => b.classList.toggle('on', (b.dataset.v === '1') === metric)); }
document.querySelectorAll('#units button').forEach(b => b.onclick = () => { metric = b.dataset.v === '1'; renderUnits(); });
renderUnits();

/* ---------- OpenSky ---------- */
function renderAcct(){
  $('#acctOff').hidden = !!acct; $('#acctOn').hidden = !acct;
  if (acct){
    $('#acctTitle').textContent = acct.saved ? 'Konto verbunden' : 'Zugangsdaten übernommen';
    $('#acctId').textContent = acct.id;
  }
  updatePoll();
}
function findKey(o, key, depth){
  if (!o || typeof o !== 'object' || depth > 4) return;
  for (const k of Object.keys(o)) if (k.toLowerCase().replace(/[_\-\s]/g, '') === key && typeof o[k] === 'string') return o[k].trim();
  for (const k of Object.keys(o)){ const v = findKey(o[k], key, depth + 1); if (v) return v; }
}
function setAcct(id, secret){
  if (!id || !secret){ toast('Client-ID und Secret werden benötigt', true); return false; }
  // OpenSky-Client-IDs heissen "<Login>-api-client"; der Login darf eine E-Mail-Adresse sein
  if (!/-api-client$/i.test(id)) id += '-api-client';
  acct = {id, secret, saved: false}; renderAcct(); toast('OpenSky-Zugangsdaten übernommen');
  return true;
}
function readFile(f){
  if (!f) return;
  if (f.size > 20000){ toast('Diese Datei ist zu gross für eine credentials.json', true); return; }
  const r = new FileReader();
  r.onload = () => {
    let j;
    try { j = JSON.parse(r.result); } catch (e) { toast('Die Datei ist keine gültige JSON-Datei', true); return; }
    const id = findKey(j, 'clientid', 0), sec = findKey(j, 'clientsecret', 0);
    if (!id || !sec){ toast('In der Datei wurden keine OpenSky-Zugangsdaten gefunden', true); return; }
    setAcct(id, sec);
  };
  r.onerror = () => toast('Die Datei konnte nicht gelesen werden', true);
  r.readAsText(f);
}
const drop = $('#drop'), file = $('#file');
file.onchange = () => { readFile(file.files[0]); file.value = ''; };
['dragenter', 'dragover'].forEach(ev => drop.addEventListener(ev, e => { e.preventDefault(); drop.classList.add('over'); }));
['dragleave', 'drop'].forEach(ev => drop.addEventListener(ev, e => { e.preventDefault(); drop.classList.remove('over'); }));
drop.addEventListener('drop', e => readFile(e.dataTransfer.files[0]));
$('#acctReplace').onclick = () => file.click();
$('#acctRemove').onclick = () => { acct = null; renderAcct(); };
$('#mApply').onclick = () => { if (setAcct($('#mid').value.trim(), $('#msec').value.trim())){ $('#mid').value = ''; $('#msec').value = ''; } };
renderAcct();

/* ---------- Speichern ---------- */
$('#save').onclick = async () => {
  const p = new URLSearchParams();
  if (CFG.pin){
    const pin = $('#pin').value;
    if (!pin) return fail('Bitte die Geräte-PIN eingeben', '#pin');
    p.set('pin', pin);
  }
  const ssid = other ? $('#ssidOther').value.trim() : sel;
  if (!ssid) return other ? fail('Bitte den Namen des WLANs eingeben', '#ssidOther') : fail('Bitte ein WLAN auswählen');
  const c = parseCoords(coords.value);
  if (!c) return fail('Bitte deinen Standort eingeben', '#coords');

  p.set('ssid', ssid);
  p.set('pass', $('#pwWrap').hidden ? '' : $('#pass').value);
  p.set('lat', c.lat.toFixed(6)); p.set('lon', c.lon.toFixed(6));
  p.set('range', range.value);
  if ($('#sweep').checked) p.set('sweep', '1');
  if ($('#hideground').checked) p.set('hideground', '1');
  if (metric) p.set('metric', '1');
  if (acct){ p.set('oid', acct.id); p.set('osec', acct.secret); }

  const btn = $('#save'), label = btn.innerHTML;
  btn.disabled = true; btn.innerHTML = '<span class="spin"></span><span>Wird gespeichert …</span>';
  try {
    const r = await fetch('/save', {method: 'POST', body: p, headers: {'X-DeskRadar': '1'}});
    const t = await r.text();
    if (!r.ok) throw new Error(t || 'Fehler ' + r.status);
    const b = document.createElement('b'); b.textContent = '„' + ssid + '“';
    const t1 = document.createTextNode('Der DeskRadar startet neu und verbindet sich mit ');
    const t2 = document.createTextNode(HOME
      ? `. In wenigen Sekunden ist er wieder unter ${CFG.host} erreichbar.`
      : '. Das Setup-WLAN verschwindet dabei – du kannst dieses Fenster jetzt schliessen.');
    $('#doneTitle').textContent = HOME ? 'Gespeichert!' : 'Alles bereit!';
    $('#doneText').replaceChildren(t1, b, t2);
    $('#done').hidden = false;
  } catch (e) {
    toast(e.message && !/fetch|network/i.test(e.message) ? e.message : 'Keine Verbindung zum DeskRadar', true);
    btn.disabled = false; btn.innerHTML = label;
  }
};
</script>
</body>
</html>
)rawliteral";
