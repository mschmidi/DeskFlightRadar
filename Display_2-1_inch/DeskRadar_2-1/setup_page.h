// DeskRadar setup page (shown on the setup Wi-Fi at http://192.168.4.1).
//
// The page is fully self-contained (no internet connection needed).
// The sketch replaces "__CFG__" with the current settings (JSON).
// Settings are saved via POST to /save with the fields
// ssid, pass, lat, lon, range, sweep, metric, hideground, oid, osec, pin.
// POST /lang (field lang) stores the page language, POST /reset (field pin)
// erases all settings.
//
// Languages: the texts in the page are English; the table DE in the script
// holds the German translation for each of them. A text that is missing there
// stays English. Error messages of the sketch are translated the same way.
//
// The OpenSky file credentials.json is read directly in the browser; only the
// client ID and client secret are sent to the device.

#pragma once

const char SETUP_PAGE[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="color-scheme" content="light dark">
<title>Set up DeskRadar</title>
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
header>div:nth-child(2){min-width:0;overflow-wrap:anywhere}
#lang{margin:0 0 0 auto;flex:none;background:var(--off)}
#lang button{min-width:44px;min-height:36px;padding:6px 8px;color:var(--text)}
@media (max-width:350px){.logo{display:none}}
#rMin,#rMax{white-space:nowrap}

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

/* Wi-Fi list */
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

/* Slider */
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

/* Switches */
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
.btn2.fill{background:var(--danger);color:#fff}
.btn2:disabled{opacity:.6}
.warn{margin:0;font-size:14.5px;font-weight:600;color:var(--danger)}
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

/* Save */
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
.done[hidden],.actions[hidden]{display:none}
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
    <div><h1>DeskRadar</h1><p id="subtitle">Ready in one minute</p></div>
    <div class="seg" id="lang">
      <button type="button" data-v="de" lang="de" aria-label="Deutsch">DE</button>
      <button type="button" data-v="en" lang="en" aria-label="English">EN</button>
    </div>
  </header>

  <section class="card" id="pinCard" hidden>
    <h2><span class="badge"><svg class="ico" viewBox="0 0 24 24"><rect x="5" y="11" width="14" height="10" rx="2"/><path d="M8 11V8a4 4 0 0 1 8 0v3"/></svg></span>Device PIN</h2>
    <p class="sub">This DeskRadar is protected by a PIN.</p>
    <input type="password" id="pin" inputmode="numeric" placeholder="PIN" autocomplete="off">
  </section>

  <section class="card">
    <h2><span class="badge"><svg class="ico" viewBox="0 0 24 24"><path d="M2 8.8a15 15 0 0 1 20 0M5.2 12.3a10.4 10.4 0 0 1 13.6 0M8.5 15.8a5.6 5.6 0 0 1 7 0"/><circle cx="12" cy="19.3" r=".9" fill="currentColor"/></svg></span>Wi-Fi</h2>
    <p class="sub">Which network should the DeskRadar connect to?</p>
    <div class="nets" id="nets"></div>
    <div id="otherWrap" hidden>
      <label class="f" for="ssidOther">Network name</label>
      <input type="text" id="ssidOther" placeholder="Name of the Wi-Fi network" autocapitalize="none" autocorrect="off" spellcheck="false">
    </div>
    <div id="pwWrap">
      <label class="f" for="pass">Password</label>
      <div class="pw">
        <input type="password" id="pass" placeholder="Wi-Fi password" autocapitalize="none" autocorrect="off" spellcheck="false" autocomplete="off">
        <button type="button" id="eye" aria-label="Show password"><svg class="ico" viewBox="0 0 24 24"><path d="M2 12s3.6-7 10-7 10 7 10 7-3.6 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/></svg></button>
      </div>
    </div>
  </section>

  <section class="card">
    <h2><span class="badge"><svg class="ico" viewBox="0 0 24 24"><path d="M12 21.5s-7-6.1-7-11.6a7 7 0 0 1 14 0c0 5.5-7 11.6-7 11.6z"/><circle cx="12" cy="9.8" r="2.5"/></svg></span>Location</h2>
    <p class="sub">The center of your radar, usually your home.</p>
    <input type="text" id="coords" placeholder="e.g. 47.37690, 8.54170" inputmode="text" autocapitalize="none" autocorrect="off" autocomplete="off" spellcheck="false">
    <p class="hint" id="coordsHint">Tip: In Google Maps, press and hold on your place and copy the coordinates.</p>
    <div class="actions" id="locHome" hidden><button type="button" class="btn2" id="locBtn">Use my current location</button></div>
    <p class="hint" id="locSetup" hidden>Later, on your home Wi-Fi, you can fill in the location of your phone here with one tap.</p>
    <div class="rangehead"><span>Range</span><b id="rangeVal">50 km</b></div>
    <input type="range" id="range" min="5" max="250" step="5" value="50">
    <div class="scale"><span id="rMin">5 km</span><span>clearer ⟷ more aircraft</span><span id="rMax">250 km</span></div>
    <div class="pill"><svg class="ico" viewBox="0 0 24 24"><path d="M21 12a9 9 0 1 1-2.6-6.4"/><path d="M21 4v5h-5"/></svg><span id="poll"></span></div>
  </section>

  <section class="card">
    <h2><span class="badge"><svg class="ico" viewBox="0 0 24 24"><path d="M4 7h9M17 7h3M4 17h3M11 17h9"/><circle cx="15" cy="7" r="2"/><circle cx="9" cy="17" r="2"/></svg></span>Display</h2>
    <div class="row"><div><b>Radar sweep</b><span>Animated rotating beam</span></div><label class="sw"><input type="checkbox" id="sweep"><i></i></label></div>
    <div class="row"><div><b>Hide aircraft on the ground</b><span>Only show aircraft in the air</span></div><label class="sw"><input type="checkbox" id="hideground"><i></i></label></div>
    <div class="row" style="display:block"><b style="margin-bottom:8px">Units</b>
      <div class="seg" id="units">
        <button type="button" data-v="1">Metric<small>m · km/h</small></button>
        <button type="button" data-v="0">Aviation<small>ft · knots</small></button>
      </div>
    </div>
  </section>

  <section class="card">
    <h2><span class="badge"><svg class="ico" viewBox="0 0 24 24"><path d="M17.8 19.2 16 11l3.5-3.5C21 6 21.5 4 21 3c-1-.5-3 0-4.5 1.5L13 8 4.8 6.2c-.5-.1-.9.1-1.1.5l-.3.5c-.2.5-.1 1 .3 1.3L9 12l-2 3H4l-1 1 3 2 2 3 1-1v-3l3-2 3.5 5.3c.3.4.8.5 1.3.3l.5-.2c.4-.3.6-.7.5-1.2z"/></svg></span>OpenSky account<small>optional</small></h2>
    <p class="sub">With a free account the radar updates about ten times more often.</p>

    <div id="acctOff">
      <label class="drop" id="drop">
        <input type="file" id="file" accept=".json,application/json,text/plain">
        <span class="up"><svg class="ico" viewBox="0 0 24 24"><path d="M12 15V4M7.5 8.5 12 4l4.5 4.5M4 15v3.5A1.5 1.5 0 0 0 5.5 20h13a1.5 1.5 0 0 0 1.5-1.5V15"/></svg></span>
        <b>Choose credentials.json</b>
        <span>or drag the file here</span>
      </label>
      <details>
        <summary>How to get the file</summary>
        <div class="in"><ol>
          <li>Register for free at <b>opensky-network.org</b> and sign in.</li>
          <li>In your account, create a client under <b>Account → API Client</b>.</li>
          <li>Download <b>credentials.json</b> and choose it here. On a phone it is in your downloads or in the Files app.</li>
        </ol>
        <p style="margin:10px 0 0" id="cnaHint">The file picker does not open in this window? Then open <b>http://192.168.4.1</b> in your browser.</p></div>
      </details>
      <details>
        <summary>Enter the credentials by hand</summary>
        <div class="in">
          <label class="f" for="mid">Client ID</label>
          <input type="text" id="mid" placeholder="login-api-client" autocapitalize="none" autocorrect="off" spellcheck="false">
          <label class="f" for="msec">Client secret</label>
          <input type="password" id="msec" placeholder="Secret" autocapitalize="none" autocorrect="off" spellcheck="false" autocomplete="off">
          <button type="button" class="btn2" id="mApply">Apply</button>
        </div>
      </details>
    </div>

    <div id="acctOn" hidden>
      <div class="acct">
        <span class="av"><svg class="ico" viewBox="0 0 24 24"><path d="M5 12.5 9.5 17 19 7.5"/></svg></span>
        <div><b id="acctTitle">Account connected</b><span id="acctId"></span></div>
      </div>
      <div class="actions">
        <button type="button" class="btn2" id="acctReplace">Other file</button>
        <button type="button" class="btn2 red" id="acctRemove">Remove</button>
      </div>
    </div>
  </section>

  <section class="card">
    <h2><span class="badge"><svg class="ico" viewBox="0 0 24 24"><path d="M3 12a9 9 0 1 0 2.6-6.4"/><path d="M3 4v5h5"/></svg></span>Factory reset</h2>
    <p class="sub">Erases Wi-Fi, location, OpenSky account and all other settings. The DeskRadar then starts like new.</p>
    <div class="actions" style="margin:0" id="resetAsk"><button type="button" class="btn2 red" id="resetOpen">Reset to factory settings</button></div>
    <div id="resetConfirm" hidden>
      <p class="warn">Really erase everything? This cannot be undone.</p>
      <div class="actions">
        <button type="button" class="btn2" id="resetCancel">Cancel</button>
        <button type="button" class="btn2 fill" id="resetGo">Erase everything</button>
      </div>
    </div>
  </section>

  <footer>All settings stay stored on your DeskRadar.</footer>
</main>

<div class="bar"><button type="button" id="save"><span id="saveLabel">Save &amp; start</span></button></div>
<div class="toast" id="toast"></div>
<div class="done" id="done" hidden><div>
  <div class="big"><svg class="ico" viewBox="0 0 24 24"><path d="M5 12.5 9.5 17 19 7.5"/></svg></div>
  <h2 id="doneTitle">All set!</h2>
  <p id="doneText"></p>
</div></div>

<script>
const CFG = __CFG__;
const $ = s => document.querySelector(s);
const ICO = {
  check:'<svg class="ico chk" viewBox="0 0 24 24"><path d="M5 12.5 9.5 17 19 7.5"/></svg>',
  lock:'<svg class="ico" viewBox="0 0 24 24"><rect x="5" y="11" width="14" height="10" rx="2"/><path d="M8 11V8a4 4 0 0 1 8 0v3"/></svg>'
};

/* ---------- Language ---------- */
const DE = {
  'Ready in one minute': 'In einer Minute startklar',
  'Device PIN': 'Geräte-PIN',
  'This DeskRadar is protected by a PIN.': 'Dieses DeskRadar ist mit einer PIN geschützt.',
  'Wi-Fi': 'WLAN',
  'Which network should the DeskRadar connect to?': 'Mit welchem Netzwerk soll sich das DeskRadar verbinden?',
  'Network name': 'Name des Netzwerks',
  'Name of the Wi-Fi network': 'Name des WLANs',
  'Password': 'Passwort',
  'Wi-Fi password': 'WLAN-Passwort',
  'Show password': 'Passwort anzeigen',
  'Location': 'Standort',
  'The center of your radar, usually your home.': 'Die Mitte deines Radars, meistens dein Zuhause.',
  'e.g. 47.37690, 8.54170': 'z. B. 47.37690, 8.54170',
  'Tip: In Google Maps, press and hold on your place and copy the coordinates.': 'Tipp: Drücke in Google Maps lange auf deinen Ort und kopiere die Koordinaten.',
  'Use my current location': 'Meinen aktuellen Standort übernehmen',
  'Later, on your home Wi-Fi, you can fill in the location of your phone here with one tap.': 'Später, im WLAN zu Hause, kannst du hier den Standort deines Handys mit einem Tippen übernehmen.',
  'Location filled in. Now save it at the bottom.': 'Standort eingetragen. Jetzt unten speichern.',
  'The browser blocked the new window. Please allow it and try again.': 'Der Browser hat das neue Fenster blockiert. Bitte erlaube es und versuche es nochmals.',
  'This is Zurich Airport. For your own location, press and hold on your place in Google Maps and copy the coordinates here.': 'Das ist der Flughafen Zürich. Für deinen eigenen Standort drücke in Google Maps lange auf deinen Ort und kopiere die Koordinaten hierher.',
  'Range': 'Reichweite',
  'clearer ⟷ more aircraft': 'übersichtlicher ⟷ mehr Flugzeuge',
  'Display': 'Anzeige',
  'Radar sweep': 'Radarstrahl',
  'Animated rotating beam': 'Animierter, drehender Strahl',
  'Hide aircraft on the ground': 'Flugzeuge am Boden ausblenden',
  'Only show aircraft in the air': 'Nur Flugzeuge in der Luft zeigen',
  'Units': 'Einheiten',
  'Metric': 'Metrisch',
  'Aviation': 'Luftfahrt',
  'ft · knots': 'ft · Knoten',
  'OpenSky account': 'OpenSky-Konto',
  'With a free account the radar updates about ten times more often.': 'Mit einem kostenlosen Konto erhält das Radar etwa zehnmal so oft neue Daten.',
  'Choose credentials.json': 'credentials.json auswählen',
  'or drag the file here': 'oder die Datei hierher ziehen',
  'How to get the file': 'So bekommst du die Datei',
  'Register for free at': 'Registriere dich kostenlos auf',
  'and sign in.': 'und melde dich an.',
  'In your account, create a client under': 'Erstelle in deinem Konto einen Client unter',
  'Download': 'Lade',
  'and choose it here. On a phone it is in your downloads or in the Files app.': 'herunter und wähle die Datei hier aus. Am Handy liegt sie bei den Downloads oder in der Dateien-App.',
  'The file picker does not open in this window? Then open': 'Die Dateiauswahl öffnet sich in diesem Fenster nicht? Dann öffne',
  'in your browser.': 'im Browser.',
  'Enter the credentials by hand': 'Zugangsdaten von Hand eingeben',
  'Client ID': 'Client-ID',
  'Client secret': 'Client-Secret',
  'Apply': 'Übernehmen',
  'Account connected': 'Konto verbunden',
  'Credentials applied': 'Zugangsdaten übernommen',
  'Other file': 'Andere Datei',
  'Remove': 'Entfernen',
  'Factory reset': 'Werksreset',
  'Erases Wi-Fi, location, OpenSky account and all other settings. The DeskRadar then starts like new.': 'Löscht WLAN, Standort, OpenSky-Konto und alle anderen Einstellungen. Danach startet das DeskRadar wie neu.',
  'Reset to factory settings': 'Auf Werkseinstellungen zurücksetzen',
  'Really erase everything? This cannot be undone.': 'Wirklich alles löschen? Das lässt sich nicht rückgängig machen.',
  'Cancel': 'Abbrechen',
  'Erase everything': 'Alles löschen',
  'Erasing …': 'Wird gelöscht …',
  'All settings stay stored on your DeskRadar.': 'Alle Einstellungen bleiben auf deinem DeskRadar gespeichert.',
  'Set up DeskRadar': 'DeskRadar einrichten',
  'DeskRadar settings': 'DeskRadar-Einstellungen',
  'Settings': 'Einstellungen',
  'Save & start': 'Speichern & starten',
  'Save & restart': 'Speichern & neu starten',
  'No networks found': 'Keine Netzwerke gefunden',
  'Looking for more networks …': 'Suche weitere Netzwerke …',
  'Saved': 'Gespeichert',
  'Show all {0} networks': 'Alle {0} Netzwerke anzeigen',
  'Other network …': 'Anderes Netzwerk …',
  'Saved password': 'Gespeichertes Passwort',
  'Please enter latitude and longitude, e.g. 47.37690, 8.54170': 'Bitte Breiten- und Längengrad eingeben, z. B. 47.37690, 8.54170',
  '{0} seconds': '{0} Sekunden',
  '{0} minutes': '{0} Minuten',
  'New data about every {0}': 'Neue Daten etwa alle {0}',
  'New data about every {0}, with an OpenSky account every {1}': 'Neue Daten etwa alle {0}, mit OpenSky-Konto alle {1}',
  'Client ID and secret are required': 'Client-ID und Secret werden benötigt',
  'OpenSky credentials applied': 'OpenSky-Zugangsdaten übernommen',
  'This file is too big for a credentials.json': 'Diese Datei ist zu groß für eine credentials.json',
  'This is not a valid JSON file': 'Das ist keine gültige JSON-Datei',
  'No OpenSky credentials found in this file': 'In dieser Datei sind keine OpenSky-Zugangsdaten',
  'The file could not be read': 'Die Datei konnte nicht gelesen werden',
  'Please enter the device PIN': 'Bitte die Geräte-PIN eingeben',
  'Please enter the name of the Wi-Fi network': 'Bitte den Namen des WLANs eingeben',
  'Please choose a Wi-Fi network': 'Bitte ein WLAN auswählen',
  'Please enter your location': 'Bitte deinen Standort eingeben',
  'Saving …': 'Wird gespeichert …',
  'Error {0}': 'Fehler {0}',
  'No connection to the DeskRadar': 'Keine Verbindung zum DeskRadar',
  'Saved!': 'Gespeichert!',
  'All set!': 'Alles bereit!',
  'The DeskRadar restarts and connects to {0}. In a few seconds it will be back at {1}.': 'Das DeskRadar startet neu und verbindet sich mit {0}. In ein paar Sekunden ist es wieder unter {1} erreichbar.',
  'The DeskRadar restarts and connects to {0}. The setup Wi-Fi disappears now, so you can close this window.': 'Das DeskRadar startet neu und verbindet sich mit {0}. Das Einrichtungs-WLAN verschwindet jetzt, du kannst dieses Fenster schließen.',
  'Reset done!': 'Zurückgesetzt!',
  'The DeskRadar restarts and has forgotten all settings. To set it up again, scan the QR code on its display.': 'Das DeskRadar startet neu und hat alle Einstellungen vergessen. Um es neu einzurichten, scanne den QR-Code auf dem Bildschirm.',
  'Invalid request': 'Ungültige Anfrage',
  'Wrong PIN': 'Falsche PIN',
  'Invalid coordinates': 'Ungültige Koordinaten',
  'Invalid range': 'Ungültige Reichweite',
  'The OpenSky client secret is missing': 'Das OpenSky-Client-Secret fehlt',
  'The reset failed, please try again': 'Der Werksreset ist fehlgeschlagen, bitte nochmals versuchen',
};
// Language stored on the device, otherwise the language of the browser
let lang = CFG.lang || (/^de/i.test(navigator.language || '') ? 'de' : 'en');
function tr(s, ...args){
  const t = (lang === 'de' && DE[s]) || s;
  return t.replace(/\{(\d)\}/g, (m, i) => args[i]);
}
// All fixed texts of the page: [English text, function that shows the translation]
const fixed = [];
(function(){
  const w = document.createTreeWalker(document.querySelector('main'), NodeFilter.SHOW_TEXT);
  while (w.nextNode()){
    const n = w.currentNode, raw = n.data, key = raw.trim();
    if (DE[key]) fixed.push([key, t => n.data = raw.replace(key, () => t)]);
  }
  document.querySelectorAll('[placeholder],[aria-label]').forEach(e => ['placeholder', 'aria-label'].forEach(a => {
    const key = e.getAttribute(a);
    if (DE[key]) fixed.push([key, t => e.setAttribute(a, t)]);
  }));
})();

/* ---------- Requests ---------- */
async function post(url, body){
  let r, t;
  try {
    r = await fetch(url, {method: 'POST', body, headers: {'X-DeskRadar': '1'}});
    t = await r.text();
  } catch (e) { throw new Error(tr('No connection to the DeskRadar')); }
  if (!r.ok) throw new Error(t ? tr(t) : tr('Error {0}', r.status));
}

/* ---------- Messages ---------- */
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

/* ---------- Mode ---------- */
// "setup": setup Wi-Fi of the DeskRadar  ·  "home": on the home Wi-Fi at deskradar.local
const HOME = CFG.mode === 'home';
if (HOME) $('#cnaHint').hidden = true;

/* ---------- PIN ---------- */
$('#pinCard').hidden = !CFG.pin;

/* ---------- Wi-Fi ---------- */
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
  if (!nets.length) box.insertAdjacentHTML('beforeend', '<div class="empty">' + tr('No networks found') + '</div>');
  if (scanning) box.insertAdjacentHTML('beforeend', '<div class="empty">' + tr('Looking for more networks …') + '</div>');
  list.forEach(n => {
    const b = document.createElement('button');
    b.type = 'button'; b.className = 'net' + (!other && n.s === sel ? ' on' : '');
    b.innerHTML = ICO.check + '<span class="nm"></span><span class="meta">' +
      (n.s === CFG.ssid ? '<span class="tag">' + tr('Saved') + '</span>' : '') + (n.l ? ICO.lock : '') + bars(n.r) + '</span>';
    b.querySelector('.nm').textContent = n.s;
    b.onclick = () => { sel = n.s; other = false; renderNets(); };
    box.appendChild(b);
  });
  if (!showAll && nets.length > 6){
    const m = document.createElement('button'); m.type = 'button'; m.className = 'net more';
    m.textContent = tr('Show all {0} networks', nets.length); m.onclick = () => { showAll = true; renderNets(); };
    box.appendChild(m);
  }
  const o = document.createElement('button'); o.type = 'button'; o.className = 'net' + (other ? ' on' : '');
  o.innerHTML = ICO.check + '<span class="nm">' + tr('Other network …') + '</span>';
  o.onclick = () => { other = true; renderNets(); $('#ssidOther').focus(); };
  box.appendChild(o);
  $('#otherWrap').hidden = !other;

  const net = nets.find(n => n.s === sel);
  $('#pwWrap').hidden = !other && net && !net.l;  // open network: no password
  $('#pass').placeholder = (!other && sel === CFG.ssid && CFG.hasPass) ? tr('Saved password') : tr('Wi-Fi password');
}
renderNets();
// On the home Wi-Fi the DeskRadar only scans for networks when the page is opened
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

/* ---------- Location ---------- */
function parseCoords(s){
  s = s.replace(/[−–]/g, '-');   // minus sign or dash instead of a hyphen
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
  return `${Math.abs(c.lat).toFixed(4)}° ${c.lat < 0 ? 'S' : 'N'} · ${Math.abs(c.lon).toFixed(4)}° ${c.lon < 0 ? 'W' : lang === 'de' ? 'O' : 'E'}`;
}
const coords = $('#coords'), hint = $('#coordsHint'), hintText = 'Tip: In Google Maps, press and hold on your place and copy the coordinates.',
  defaultText = 'This is Zurich Airport. For your own location, press and hold on your place in Google Maps and copy the coordinates here.';
function checkCoords(){
  const v = coords.value.trim();
  if (!v){ hint.className = 'hint'; hint.textContent = tr(hintText); return; }
  if (CFG.defaultLoc && v === savedCoords){ hint.className = 'hint'; hint.textContent = tr(defaultText); updatePoll(); return; }
  const c = parseCoords(v);
  hint.className = 'hint ' + (c ? 'ok' : 'err');
  hint.textContent = c ? '✓ ' + fmtCoords(c) : tr('Please enter latitude and longitude, e.g. 47.37690, 8.54170');
  updatePoll();
}
const savedCoords = `${(+CFG.lat).toFixed(5)}, ${(+CFG.lon).toFixed(5)}`;
coords.value = savedCoords;
coords.addEventListener('input', checkCoords);

// Location of the phone: browsers only give it to HTTPS pages, which the DeskRadar
// cannot serve. A small HTTPS page (docs/location in the repository) asks for it in a
// new window and passes it back here. The setup Wi-Fi has no internet, so home only.
const LOCATION_PAGE = 'https://mschmidi.github.io/DeskFlightRadar/location/';
let locWin = null;
$('#locHome').hidden = !HOME; $('#locSetup').hidden = HOME;
$('#locBtn').onclick = () => {
  locWin = window.open(LOCATION_PAGE + '#' + new URLSearchParams({to: location.origin, lang}), '_blank');
  if (!locWin) toast(tr('The browser blocked the new window. Please allow it and try again.'), true);
};
window.addEventListener('message', e => {
  if (e.origin !== new URL(LOCATION_PAGE).origin || !locWin || e.source !== locWin) return;
  const d = e.data;
  if (!d || d.deskradar !== 'location' || !isFinite(d.lat) || !isFinite(d.lon)) return;
  coords.value = `${(+d.lat).toFixed(5)}, ${(+d.lon).toFixed(5)}`;
  coords.classList.remove('bad'); checkCoords();
  toast(tr('Location filled in. Now save it at the bottom.'));
});

/* ---------- Range & updates ---------- */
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
const fmtSec = s => s < 90 ? tr('{0} seconds', s) : tr('{0} minutes', Math.round(s / 60));
function updatePoll(){
  const r = +range.value;
  $('#rangeVal').textContent = r + ' km';
  range.style.setProperty('--p', ((r - range.min) / (range.max - range.min) * 100) + '%');
  $('#poll').textContent = acct
    ? tr('New data about every {0}', fmtSec(pollSec(true)))
    : tr('New data about every {0}, with an OpenSky account every {1}', fmtSec(pollSec(false)), fmtSec(pollSec(true)));
}
range.addEventListener('input', updatePoll);
checkCoords();

/* ---------- Display ---------- */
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
    $('#acctTitle').textContent = acct.saved ? tr('Account connected') : tr('Credentials applied');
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
  if (!id || !secret){ toast(tr('Client ID and secret are required'), true); return false; }
  // OpenSky client IDs are named "<login>-api-client"; the login may be an email address
  if (!/-api-client$/i.test(id)) id += '-api-client';
  acct = {id, secret, saved: false}; renderAcct(); toast(tr('OpenSky credentials applied'));
  return true;
}
function readFile(f){
  if (!f) return;
  if (f.size > 20000){ toast(tr('This file is too big for a credentials.json'), true); return; }
  const r = new FileReader();
  r.onload = () => {
    let j;
    try { j = JSON.parse(r.result); } catch (e) { toast(tr('This is not a valid JSON file'), true); return; }
    const id = findKey(j, 'clientid', 0), sec = findKey(j, 'clientsecret', 0);
    if (!id || !sec){ toast(tr('No OpenSky credentials found in this file'), true); return; }
    setAcct(id, sec);
  };
  r.onerror = () => toast(tr('The file could not be read'), true);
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

/* ---------- Save ---------- */
$('#save').onclick = async () => {
  const p = new URLSearchParams();
  if (CFG.pin){
    const pin = $('#pin').value;
    if (!pin) return fail(tr('Please enter the device PIN'), '#pin');
    p.set('pin', pin);
  }
  const ssid = other ? $('#ssidOther').value.trim() : sel;
  if (!ssid) return other ? fail(tr('Please enter the name of the Wi-Fi network'), '#ssidOther') : fail(tr('Please choose a Wi-Fi network'));
  const c = parseCoords(coords.value);
  if (!c) return fail(tr('Please enter your location'), '#coords');

  p.set('ssid', ssid);
  p.set('pass', $('#pwWrap').hidden ? '' : $('#pass').value);
  p.set('lat', c.lat.toFixed(6)); p.set('lon', c.lon.toFixed(6));
  p.set('range', range.value);
  if ($('#sweep').checked) p.set('sweep', '1');
  if ($('#hideground').checked) p.set('hideground', '1');
  if (metric) p.set('metric', '1');
  if (acct){ p.set('oid', acct.id); p.set('osec', acct.secret); }

  const btn = $('#save'), label = btn.innerHTML;
  btn.disabled = true; btn.innerHTML = '<span class="spin"></span><span></span>';
  btn.lastChild.textContent = tr('Saving …');
  try {
    await post('/save', p);
    const b = document.createElement('b'); b.textContent = lang === 'de' ? '„' + ssid + '“' : '“' + ssid + '”';
    const parts = tr(HOME
      ? 'The DeskRadar restarts and connects to {0}. In a few seconds it will be back at {1}.'
      : 'The DeskRadar restarts and connects to {0}. The setup Wi-Fi disappears now, so you can close this window.', '\n', CFG.host).split('\n');
    showDone(HOME ? 'Saved!' : 'All set!', parts[0], b, parts[1]);
  } catch (e) {
    toast(e.message, true);
    btn.disabled = false; btn.innerHTML = label; applyLang();
  }
};
function showDone(title, ...text){
  $('#doneTitle').textContent = tr(title);
  $('#doneText').replaceChildren(...text);
  $('#done').hidden = false;
}

/* ---------- Factory reset ---------- */
function askReset(on){ $('#resetAsk').hidden = on; $('#resetConfirm').hidden = !on; }
$('#resetOpen').onclick = () => { askReset(true); $('#resetConfirm').scrollIntoView({behavior: 'smooth', block: 'center'}); };
$('#resetCancel').onclick = () => askReset(false);
$('#resetGo').onclick = async () => {
  const p = new URLSearchParams();
  if (CFG.pin){
    const pin = $('#pin').value;
    if (!pin) return fail(tr('Please enter the device PIN'), '#pin');
    p.set('pin', pin);
  }
  const btns = [$('#resetGo'), $('#resetCancel'), $('#save')];
  btns.forEach(b => b.disabled = true);
  $('#resetGo').firstChild.data = tr('Erasing …');
  try {
    await post('/reset', p);
    showDone('Reset done!', tr('The DeskRadar restarts and has forgotten all settings. To set it up again, scan the QR code on its display.'));
  } catch (e) {
    toast(e.message, true);
    btns.forEach(b => b.disabled = false);
    $('#resetGo').firstChild.data = tr('Erase everything');
  }
};

/* ---------- Switch language ---------- */
function applyLang(){
  document.documentElement.lang = lang;
  document.title = tr(HOME ? 'DeskRadar settings' : 'Set up DeskRadar');
  fixed.forEach(([key, show]) => show(tr(key)));
  if (HOME) $('#subtitle').textContent = tr('Settings') + ' · ' + CFG.host;
  const label = $('#saveLabel');   // missing while saving
  if (label) label.textContent = tr(HOME ? 'Save & restart' : 'Save & start');
  document.querySelectorAll('#lang button').forEach(b => {
    b.classList.toggle('on', b.dataset.v === lang);
    b.setAttribute('aria-pressed', b.dataset.v === lang);
  });
  renderNets(); checkCoords(); renderAcct();
}
document.querySelectorAll('#lang button').forEach(b => b.onclick = () => {
  if (b.dataset.v === lang) return;
  lang = b.dataset.v; applyLang();
  // Remember the choice on the device, so every phone and computer gets it
  post('/lang', new URLSearchParams({lang})).catch(e => toast(e.message, true));
});
applyLang();
</script>
</body>
</html>
)rawliteral";
