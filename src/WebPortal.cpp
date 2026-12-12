#include "WebPortal.h"
#include "RadarView.h"
#include <ArduinoJson.h>
#include <Update.h>
#include <WiFi.h>
#include <sys/time.h>
#include <time.h>

static const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="cs">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32 Smart Hub v2</title>
<style>
  :root { --bg:#060e16; --card:#0d1a26; --card2:#122334; --bd:#1d3549; --acc:#00e5ff; --acc2:#38e54d; --txt:#eaf4fc; --dim:#84a2b8; }
  * { box-sizing:border-box; }
  body { margin:0; font-family:system-ui,-apple-system,Segoe UI,sans-serif; background:var(--bg); color:var(--txt); padding:16px; }
  .wrap { max-width:820px; margin:0 auto; display:grid; gap:14px; }
  .card { background:var(--card); border:1px solid var(--bd); border-radius:14px; padding:16px; box-shadow:0 8px 24px rgba(0,0,0,.28); }
  .hdr { display:flex; flex-wrap:wrap; justify-content:space-between; align-items:center; gap:8px; margin-bottom:10px; }
  h1 { margin:0; font-size:1.25rem; color:var(--acc); letter-spacing:.3px; }
  h2 { margin:0 0 10px; font-size:1.02rem; color:var(--txt); }
  .badge { background:var(--card2); border:1px solid var(--bd); border-radius:999px; padding:4px 10px; font-size:.78rem; color:var(--dim); }
  .modes { display:grid; grid-template-columns:repeat(auto-fit,minmax(115px,1fr)); gap:8px; }
  .mbtn { background:var(--card2); color:var(--txt); border:1px solid var(--bd); border-radius:10px; padding:11px 8px; font-weight:600; font-size:.9rem; cursor:pointer; transition:.15s; }
  .mbtn:hover { border-color:var(--acc); }
  .mbtn.active { background:var(--acc); color:#03121c; border-color:var(--acc); }
  .bright-row { display:flex; align-items:center; gap:12px; margin-top:12px; padding-top:12px; border-top:1px solid var(--bd); font-size:.86rem; color:var(--dim); }
  .bright-row input[type=range] { flex:1; accent-color:var(--acc); }
  .wx-top { display:flex; flex-wrap:wrap; justify-content:space-between; align-items:baseline; gap:8px; }
  .wx-temp { font-size:1.7rem; font-weight:700; color:var(--acc); }
  .days { display:grid; grid-template-columns:repeat(3,1fr); gap:8px; margin-top:10px; }
  .day { background:var(--card2); border:1px solid var(--bd); border-radius:10px; padding:8px 10px; text-align:center; font-size:.84rem; }
  .day b { display:block; color:var(--dim); font-size:.75rem; margin-bottom:3px; }
  .tbl-wrap { overflow-x:auto; }
  table { width:100%; border-collapse:collapse; margin-top:6px; font-size:.88rem; }
  th, td { text-align:left; padding:7px 8px; border-bottom:1px solid var(--bd); white-space:nowrap; }
  th { color:var(--dim); font-weight:600; font-size:.78rem; text-transform:uppercase; }
  .grid { display:grid; grid-template-columns:repeat(auto-fit,minmax(135px,1fr)); gap:10px; }
  label { display:block; font-size:.78rem; color:var(--dim); margin-bottom:4px; }
  input[type=number], input[type=text], input[type=password], input[type=file], select { width:100%; padding:8px 10px; border-radius:8px; border:1px solid var(--bd); background:#060e16; color:var(--txt); }
  .checks { display:flex; flex-wrap:wrap; gap:14px; margin-top:10px; }
  .chk { display:flex; align-items:center; gap:6px; font-size:.86rem; cursor:pointer; }
  .btn { background:var(--acc); color:#03121c; font-weight:700; border:0; border-radius:9px; padding:10px 18px; cursor:pointer; }
  .btn-sec { background:var(--card2); color:var(--txt); border:1px solid var(--bd); font-weight:600; border-radius:9px; padding:9px 14px; cursor:pointer; }
  .actions { display:flex; flex-wrap:wrap; gap:10px; align-items:center; margin-top:12px; }
  .ota-msg { font-size:.85rem; color:var(--acc2); margin-top:8px; }
  .eye-pad-wrap { display:flex; flex-direction:column; align-items:center; gap:10px; margin:8px 0 12px; }
  .eye-pad { width:210px; height:210px; border-radius:50%; background:radial-gradient(circle,#fff6a0 8%,#ff7b00 48%,#7a0600 80%,#120204 100%); border:3px solid #ff5500; position:relative; touch-action:none; cursor:crosshair; box-shadow:0 0 28px rgba(255,85,0,.38); user-select:none; }
  .eye-pup { width:20px; height:84px; border-radius:50%; background:#000; box-shadow:0 0 14px 4px #ffee55; position:absolute; left:50%; top:50%; transform:translate(-50%,-50%); pointer-events:none; transition:transform .04s linear; }
  .expr-grid { display:grid; grid-template-columns:repeat(auto-fit,minmax(135px,1fr)); gap:8px; width:100%; }
  .ebtn { background:var(--card2); color:var(--txt); border:1px solid var(--bd); border-radius:9px; padding:9px 10px; font-weight:600; font-size:.84rem; cursor:pointer; }
  .ebtn.active { border-color:#ff7b00; background:#2b1206; color:#ffbe55; }
</style>
</head>
<body>
<div class="wrap">
  <div class="card">
    <div class="hdr">
      <h1 id="hubTitle">ESP32 Kulatý Smart Hub v2</h1>
      <span class="badge" id="meta">Načítání...</span>
    </div>
    <div class="modes">
      <button class="mbtn" data-m="5" onclick="setMode(5)" style="border-color:#ff5500">🔥 Sauronovo oko</button>
      <button class="mbtn" data-m="0" onclick="setMode(0)">Radar</button>
      <button class="mbtn" data-m="1" onclick="setMode(1)">Hodiny</button>
      <button class="mbtn" data-m="2" onclick="setMode(2)">Blízký let</button>
      <button class="mbtn" data-m="3" onclick="setMode(3)">Počasí</button>
      <button class="mbtn" data-m="4" onclick="setMode(4)">Systém</button>
    </div>
    <div class="bright-row">
      <span>Jas displeje: <b id="bVal">100%</b></span>
      <input type="range" id="bright" min="15" max="100" step="5" value="100" oninput="previewBright(this.value)" onchange="saveBright(this.value)">
    </div>
  </div>

  <div class="card" id="sauronCard" style="border-color:#662200">
    <div class="hdr">
      <h2 style="margin:0;color:#ff8833">👁️ Ovladač Sauronova oka (živý touchpad)</h2>
      <span class="badge">Táhni prstem / myší</span>
    </div>
    <div class="eye-pad-wrap">
      <div class="eye-pad" id="eyePad"><div class="eye-pup" id="eyePup"></div></div>
      <div style="font-size:.78rem;color:var(--dim);text-align:center">Táhni pro pohyb oka. Po puštění se zase rozhlíží samo (pokud není zapnuté Podržet pohled).</div>
      <div style="display:flex;flex-wrap:wrap;gap:8px;width:100%;max-width:520px">
        <button class="btn" type="button" style="flex:1;background:#ff6a00;color:#fff" onclick="sauronBlink()">Mrknout</button>
        <button class="ebtn" type="button" id="holdBtn" style="flex:1" onclick="toggleHoldGaze()">Podržet pohled</button>
        <button class="ebtn active" type="button" id="autoDirBtn" style="flex:1.2" onclick="toggleAutoDir()">🎬 Auto-výrazy: ZAP</button>
        <button class="ebtn active" type="button" id="randAllBtn" style="flex:1.1" onclick="enableAllRandom()">🎲 Vše náhodně</button>
      </div>
      <div style="display:flex;flex-wrap:wrap;gap:8px;align-items:center;justify-content:center;width:100%">
        <span class="badge" id="sceneNow" style="color:#ffbe55;border-color:#662200">Aktivní scéna: Klid / Pátrání</span>
        <span class="badge" id="clockNow">🕒 Čas: --:--</span>
        <button class="ebtn" type="button" id="sleepQuickBtn" style="padding:5px 12px" onclick="toggleQuickSleep()">🌙 Uspat teď</button>
      </div>
      <div style="width:100%;font-size:.78rem;color:var(--dim);margin-top:2px">Speciální filmové pohyby (8 scén — spustí se hned, nebo se samy střídají):</div>
      <div class="expr-grid">
        <button class="ebtn" data-a="1" onclick="runAct(1)">💍 Vidím tě! (Prsten)</button>
        <button class="ebtn" data-a="2" onclick="runAct(2)">🗼 Maják Barad-dûr</button>
        <button class="ebtn" data-a="3" onclick="runAct(3)">👀 Dvojitý záškub</button>
        <button class="ebtn" data-a="4" onclick="runAct(4)">💓 Tep Prstenu</button>
        <button class="ebtn" data-a="5" onclick="runAct(5)">🌋 Otřes Hory osudu</button>
        <button class="ebtn" data-a="6" onclick="runAct(6)">🐉 Dračí škleb</button>
        <button class="ebtn" data-a="7" onclick="runAct(7)">🌀 Hypnóza Palantíru</button>
        <button class="ebtn" data-a="8" onclick="runAct(8)">⚡ Záchvat vzteku</button>
      </div>
      <div style="width:100%;font-size:.78rem;color:var(--dim);margin-top:2px">Základní výrazy oka:</div>
      <div class="expr-grid">
        <button class="ebtn active" data-e="0" onclick="setExpr(0)">0 Klid / Pátrání</button>
        <button class="ebtn" data-e="1" onclick="setExpr(1)">1 Přimhouření</button>
        <button class="ebtn" data-e="2" onclick="setExpr(2)">2 Běsnící žár</button>
        <button class="ebtn" data-e="3" onclick="setExpr(3)">3 Temný hněv</button>
        <button class="ebtn" data-e="4" onclick="setExpr(4)">4 Dřímající žár</button>
      </div>

      <div style="width:100%;border-top:1px solid var(--bd);padding-top:12px;margin-top:4px">
        <div style="font-size:.86rem;font-weight:700;color:#ffaa55;margin-bottom:8px">🎨 Vzhled, chování &amp; Noční spánek (Sleep Mode)</div>
        <div class="grid">
          <div>
            <label>Barevné téma ohně</label>
            <select id="sPal" onchange="saveSauronOpts()">
              <option value="6">🎲 Náhodně střídat (všech 6 barev)</option>
              <option value="0">🔥 Mordor (Sauron)</option>
              <option value="1">💜 Přízrak (Nazgûl)</option>
              <option value="2">💙 Modrý plamen</option>
              <option value="3">💚 Nekromant (Zelený)</option>
              <option value="4">🩸 Krvavá láva</option>
              <option value="5">☀️ Zlatý Maiar</option>
            </select>
          </div>
          <div>
            <label>Tvar zornice</label>
            <select id="sPup" onchange="saveSauronOpts()">
              <option value="4">🎲 Náhodně střídat (všechny 4 tvary)</option>
              <option value="0">🐱 Kočičí čepel (Sauron)</option>
              <option value="1">🐉 Dračí kosočtverec</option>
              <option value="2">🗡️ Jehlová žiletka</option>
              <option value="3">⚫ Démonický ovál</option>
            </select>
          </div>
          <div>
            <label>Rychlost plamenů: <b id="flVal">100%</b></label>
            <input type="range" id="sFlSpd" min="30" max="220" step="10" value="100" style="width:100%;accent-color:#ff6a00" oninput="document.getElementById('flVal').textContent=this.value+'%'" onchange="saveSauronOpts()">
          </div>
          <div>
            <label>Šířka zornice: <b id="pwVal">100%</b></label>
            <input type="range" id="sPupSc" min="50" max="180" step="10" value="100" style="width:100%;accent-color:#ff6a00" oninput="document.getElementById('pwVal').textContent=this.value+'%'" onchange="saveSauronOpts()">
          </div>
          <div>
            <label>Aktivita pohledu: <b id="agVal">100%</b></label>
            <input type="range" id="sAgil" min="30" max="200" step="10" value="100" style="width:100%;accent-color:#ff6a00" oninput="document.getElementById('agVal').textContent=this.value+'%'" onchange="saveSauronOpts()">
          </div>
          <div style="display:flex;align-items:end;padding-bottom:4px">
            <label class="chk"><input type="checkbox" id="sClk" onchange="saveSauronOpts()"> Hodiny v okraji oka</label>
          </div>
        </div>

        <div style="margin-top:12px;padding:10px 12px;background:var(--card2);border:1px solid var(--bd);border-radius:10px">
          <div style="display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:8px;margin-bottom:8px">
            <label class="chk" style="margin:0;font-weight:700;color:var(--txt)"><input type="checkbox" id="slpEn" onchange="saveSauronOpts()"> 🌙 Automatický noční spánek (Sleep Mode)</label>
            <button class="btn-sec" type="button" style="padding:4px 10px;font-size:.76rem" onclick="syncTimeNow()">Synchronizovat čas z mobilu/PC</button>
          </div>
          <div class="grid">
            <div><label>Uspat večer v (hod)</label><input type="number" id="slpSt" min="0" max="23" step="1" value="22" onchange="saveSauronOpts()"></div>
            <div><label>Probudit ráno v (hod)</label><input type="number" id="slpEnH" min="0" max="23" step="1" value="7" onchange="saveSauronOpts()"></div>
            <div>
              <label>Režim spánku</label>
              <select id="slpSty" onchange="saveSauronOpts()">
                <option value="0">🌑 Černý spánek (úplná tma)</option>
                <option value="1">🔥 Dřímající uhlík (10% žár)</option>
              </select>
            </div>
          </div>
        </div>

        <div style="margin-top:12px;padding:10px 12px;background:var(--card2);border:1px solid #4d1b1b;border-radius:10px">
          <div style="display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:8px;margin-bottom:8px">
            <span style="font-weight:700;color:#ff8a8a">📡 24 GHz Radar (HLK-LD2410B) &amp; 🚨 Oční alarm</span>
            <span class="badge" id="ldState">⚪ Čidlo nepřipojeno</span>
          </div>
          <div id="alarmBanner" style="display:none;margin-bottom:8px;padding:8px 12px;border-radius:8px;background:#7f0000;color:#fff;font-weight:700;text-align:center;border:1px solid #ff4444">
            🚨 OČNÍ ALARM AKTIVNÍ! Detekován pohyb!
          </div>
          <div class="checks" style="margin-top:0;margin-bottom:8px">
            <label class="chk" style="color:#ff9999;font-weight:700"><input type="checkbox" id="ldAlarm" onchange="saveSauronOpts()"> 🚨 Zapnout Oční alarm (poplach při pohybu)</label>
            <label class="chk"><input type="checkbox" id="ldReact" onchange="saveSauronOpts()"> 👁️ Reakce oka na vzdálenost</label>
            <label class="chk"><input type="checkbox" id="ldAutoSleep" onchange="saveSauronOpts()"> 💤 Auto-spánek v prázdné místnosti</label>
          </div>
          <div class="grid">
            <div><label>Dosah alarmu (cm)</label><input type="number" id="ldAlarmCm" min="30" max="500" step="10" value="180" onchange="saveSauronOpts()"></div>
            <div><label>Uspat po prázdnu (s)</label><input type="number" id="ldIdleS" min="15" max="1800" step="15" value="120" onchange="saveSauronOpts()"></div>
            <div>
              <label>Indikátor detekce na displeji</label>
              <select id="ldHud" onchange="saveSauronOpts()">
                <option value="1">🔥 Nenápadná tečka (+ kontrolka alarmu)</option>
                <option value="2">🌙 Oblouk vzdálenosti po okraji</option>
                <option value="0">Vypnuto</option>
              </select>
            </div>
            <div style="display:flex;gap:6px;align-items:end">
              <button class="ebtn" type="button" style="flex:1;border-color:#a82020;color:#ff9999" onclick="triggerAlarm(1)">🚨 Test alarmu</button>
              <button class="ebtn" type="button" style="flex:1" onclick="triggerAlarm(0)">🔕 Ztišit</button>
            </div>
          </div>
          <div style="margin-top:8px;font-size:.78rem;color:var(--dim)" id="alarmMeta">Poplachů: 0 • Poslední: —</div>
        </div>
      </div>
    </div>
  </div>

  <div class="card">
    <div class="wx-top">
      <div>
        <h2 style="margin-bottom:2px">Počasí v místě</h2>
        <div class="badge" style="border:0;padding:0;background:none" id="wxSub">Načítání...</div>
      </div>
      <div class="wx-temp" id="wxTemp">-- °C</div>
    </div>
    <div class="days" id="wxDays"></div>
  </div>

  <div class="card">
    <div class="hdr">
      <h2 style="margin:0">Letadla v dosahu (<span id="acCnt">0</span>)</h2>
      <button class="btn-sec" onclick="forceRefresh()" style="padding:5px 10px;font-size:.8rem">Obnovit teď</button>
    </div>
    <div class="tbl-wrap">
      <table>
        <thead><tr><th>Let</th><th>Typ / Reg</th><th>Výška</th><th>Rychlost</th><th>Směr od nás</th></tr></thead>
        <tbody id="rows"></tbody>
      </table>
    </div>
  </div>

  <div class="card">
    <h2>Nastavení &amp; Automatické střídání</h2>
    <form id="cfgForm">
      <div class="grid">
        <div><label>Šířka (lat)</label><input type="number" step="0.000001" id="lat"></div>
        <div><label>Délka (lon)</label><input type="number" step="0.000001" id="lon"></div>
        <div><label>Dosah radaru (km)</label><input type="number" min="5" max="250" step="1" id="rangeKm"></div>
        <div><label>ADS-B interval (s)</label><input type="number" min="5" max="120" step="1" id="refreshS"></div>
        <div><label>Auto-střídání (s, 0=vyp)</label><input type="number" min="0" max="300" step="1" id="autoCycleS"></div>
        <div><label>Rotace displeje (0–3)</label><input type="number" min="0" max="3" step="1" id="rotation"></div>
      </div>
      <div style="margin-top:10px;font-size:.8rem;color:var(--dim)">Režimy zahrnuté do auto-střídání:</div>
      <div class="checks">
        <label class="chk"><input type="checkbox" class="cm" value="32"> Sauronovo oko</label>
        <label class="chk"><input type="checkbox" class="cm" value="1"> Radar</label>
        <label class="chk"><input type="checkbox" class="cm" value="2"> Hodiny</label>
        <label class="chk"><input type="checkbox" class="cm" value="4"> Blízký let</label>
        <label class="chk"><input type="checkbox" class="cm" value="8"> Počasí</label>
        <label class="chk"><input type="checkbox" class="cm" value="16"> Systém</label>
      </div>
      <div class="checks" style="padding-top:8px;border-top:1px solid var(--bd)">
        <label class="chk"><input type="checkbox" id="radarSweep"> Paprsek radaru</label>
        <label class="chk"><input type="checkbox" id="showRunways"> Dráhy letišť</label>
        <label class="chk"><input type="checkbox" id="autoNightDim"> Noční ztlumení (22–06h)</label>
        <label class="chk"><input type="checkbox" id="useMiles"> Jednotky v mílích / uzlech</label>
      </div>
      <div class="actions">
        <button class="btn" type="submit">Uložit nastavení</button>
        <button class="btn-sec" type="button" onclick="rebootEsp()">Restartovat ESP32</button>
      </div>
    </form>
  </div>

  <div class="card">
    <div class="hdr">
      <h2 style="margin:0">📶 Připojení k domácí Wi-Fi</h2>
      <span class="badge" id="wifiState">Kontrola...</span>
    </div>
    <div class="grid" style="margin-top:8px">
      <div>
        <label>Dostupné 2.4 GHz sítě v okolí</label>
        <div style="display:flex;gap:6px">
          <select id="wifiList" onchange="if(this.value)document.getElementById('wSsid').value=this.value">
            <option value="">-- Klikni na Hledat --</option>
          </select>
          <button class="btn-sec" type="button" id="scanBtn" style="white-space:nowrap" onclick="scanWifi()">🔍 Hledat</button>
        </div>
      </div>
      <div>
        <label>Název Wi-Fi (SSID)</label>
        <input type="text" id="wSsid" maxlength="32" placeholder="např. WiFi_IoT">
      </div>
      <div>
        <label>Heslo k Wi-Fi</label>
        <input type="password" id="wPass" maxlength="64" placeholder="Zadej heslo">
      </div>
    </div>
    <div class="checks">
      <label class="chk"><input type="checkbox" onchange="document.getElementById('wPass').type=this.checked?'text':'password'"> Zobrazit heslo</label>
    </div>
    <div class="actions">
      <button class="btn" type="button" onclick="saveWifi(false)">💾 Uložit Wi-Fi a připojit</button>
      <button class="btn-sec" type="button" onclick="saveWifi(true)">Jen přenosný hotspot (Sauron-Eye)</button>
    </div>
    <div class="ota-msg" id="wifiMsg"></div>
  </div>

  <div class="card">
    <h2>Bezdrátová aktualizace firmwaru (Web OTA)</h2>
    <form id="otaForm">
      <div class="actions" style="margin-top:0">
        <input type="file" id="otaFile" accept=".bin" style="max-width:340px">
        <button class="btn-sec" type="submit">Nahrát firmware.bin</button>
      </div>
      <div class="ota-msg" id="otaMsg"></div>
    </form>
  </div>
</div>

<script>
const DAY_NAMES = ['Dnes', 'Zítra', 'Pozítří'];
let holdGaze = false, autoDir = true, isSleepingNow = false, timeSyncedOnce = false, padDown = false, inFlight = false, pendingUrl = null;
const EYE_BG = [
  'radial-gradient(circle,#fff6a0 8%,#ff7b00 48%,#7a0600 80%,#120204 100%)',
  'radial-gradient(circle,#fff0ff 8%,#c838ff 48%,#3a046e 80%,#0b0116 100%)',
  'radial-gradient(circle,#f0ffff 8%,#1ea8ff 48%,#042472 80%,#010618 100%)',
  'radial-gradient(circle,#f4ffb8 8%,#42e61c 48%,#064a0c 80%,#011204 100%)',
  'radial-gradient(circle,#ffd060 8%,#dc1400 48%,#460000 80%,#0d0000 100%)',
  'radial-gradient(circle,#ffffe0 8%,#ffc814 48%,#683a00 80%,#140a00 100%)'
];
const PAL_NAMES = ['🔥 Mordor','💜 Přízrak','💙 Modrý','💚 Nekromant','🩸 Láva','☀️ Maiar'];
const PUP_NAMES = ['🐱 Čepel','🐉 Kosočtverec','🗡️ Žiletka','⚫ Ovál'];
function updatePupilDot(nx, ny) {
  document.getElementById('eyePup').style.transform = `translate(calc(-50% + ${nx*58}px), calc(-50% + ${ny*48}px))`;
}
function pumpGaze(url) {
  if (inFlight) { pendingUrl = url; return; }
  inFlight = true;
  fetch(url).finally(() => {
    inFlight = false;
    if (pendingUrl) { const u = pendingUrl; pendingUrl = null; pumpGaze(u); }
  });
}
function sendGaze(e, rel) {
  const r = document.getElementById('eyePad').getBoundingClientRect();
  let nx = ((e.clientX - r.left) / r.width) * 2 - 1;
  let ny = ((e.clientY - r.top) / r.height) * 2 - 1;
  const len = Math.hypot(nx, ny);
  if (len > 1) { nx /= len; ny /= len; }
  updatePupilDot(nx, ny);
  pumpGaze(`/api/sauron?x=${nx.toFixed(3)}&y=${ny.toFixed(3)}${rel?'&rel=1':''}`);
}
const padEl = document.getElementById('eyePad');
padEl.addEventListener('pointerdown', e => { padDown = true; padEl.setPointerCapture(e.pointerId); sendGaze(e, false); });
padEl.addEventListener('pointermove', e => { if (padDown) sendGaze(e, false); });
padEl.addEventListener('pointerup', e => { if (padDown) { padDown = false; sendGaze(e, true); if (!holdGaze) setTimeout(()=>updatePupilDot(0,0), 1600); } });
function sauronBlink() { fetch('/api/sauron?blink=1'); }
function toggleHoldGaze() {
  holdGaze = !holdGaze;
  document.getElementById('holdBtn').classList.toggle('active', holdGaze);
  fetch('/api/sauron?hold=' + (holdGaze ? 1 : 0));
}
function setExpr(e) {
  document.querySelectorAll('[data-e]').forEach(b => b.classList.toggle('active', Number(b.dataset.e) === e));
  document.querySelectorAll('[data-a]').forEach(b => b.classList.remove('active'));
  fetch('/api/sauron?expr=' + e);
}
function runAct(a) {
  document.querySelectorAll('[data-a]').forEach(b => b.classList.toggle('active', Number(b.dataset.a) === a));
  fetch('/api/sauron?act=' + a).then(() => setTimeout(loadStatus, 150));
}
function toggleAutoDir() {
  autoDir = !autoDir;
  const b = document.getElementById('autoDirBtn');
  b.classList.toggle('active', autoDir);
  b.textContent = '🎬 Auto-výrazy: ' + (autoDir ? 'ZAP' : 'VYP');
  fetch('/api/sauron?autodir=' + (autoDir ? 1 : 0)).then(() => setTimeout(loadStatus, 150));
}
async function enableAllRandom() {
  autoDir = true;
  document.getElementById('sPal').value = '6';
  document.getElementById('sPup').value = '4';
  await fetch('/api/sauron?autodir=1');
  await saveSauronOpts();
}
async function toggleQuickSleep() {
  const targetOvr = isSleepingNow ? 2 : 1; // 1=force sleep, 2=force wake
  await fetch('/api/sauron?sleepovr=' + targetOvr);
  loadStatus();
}
async function triggerAlarm(on) {
  await fetch('/api/sauron?alarm=' + (on ? 1 : 0));
  loadStatus();
}
async function syncTimeNow() {
  const ep = Math.floor(Date.now() / 1000);
  await fetch('/api/time?epoch=' + ep);
  loadStatus();
}
async function saveSauronOpts() {
  const pal = Number(document.getElementById('sPal').value);
  if (pal < 6) document.getElementById('eyePad').style.background = EYE_BG[pal] || EYE_BG[0];
  const body = new URLSearchParams({
    sPal: pal,
    sPup: document.getElementById('sPup').value,
    sFlSpd: document.getElementById('sFlSpd').value,
    sPupSc: document.getElementById('sPupSc').value,
    sAgil: document.getElementById('sAgil').value,
    sClk: document.getElementById('sClk').checked ? '1' : '0',
    slpEn: document.getElementById('slpEn').checked ? '1' : '0',
    slpSt: document.getElementById('slpSt').value,
    slpEnH: document.getElementById('slpEnH').value,
    slpSty: document.getElementById('slpSty').value,
    ldAlarm: document.getElementById('ldAlarm').checked ? '1' : '0',
    ldAlarmCm: document.getElementById('ldAlarmCm').value,
    ldReact: document.getElementById('ldReact').checked ? '1' : '0',
    ldAutoSleep: document.getElementById('ldAutoSleep').checked ? '1' : '0',
    ldIdleS: document.getElementById('ldIdleS').value,
    ldHud: document.getElementById('ldHud').value
  });
  await fetch('/api/config', { method:'POST', body });
  loadStatus();
}
async function setMode(m) {
  await fetch('/api/mode', { method:'POST', body: new URLSearchParams({ mode: m }) });
  loadStatus();
}
function previewBright(v) { document.getElementById('bVal').textContent = v + '%'; }
async function saveBright(v) {
  previewBright(v);
  await fetch('/api/bright', { method:'POST', body: new URLSearchParams({ bright: v }) });
}
async function forceRefresh() {
  await fetch('/api/mode', { method:'POST', body: new URLSearchParams({ refresh: 1 }) });
  setTimeout(loadStatus, 1200);
}
async function rebootEsp() {
  if (!confirm('Opravdu restartovat ESP32?')) return;
  await fetch('/api/reboot', { method:'POST' });
}
async function scanWifi() {
  const btn = document.getElementById('scanBtn');
  const sel = document.getElementById('wifiList');
  btn.textContent = 'Hledám...';
  btn.disabled = true;
  try {
    const r = await fetch('/api/wifiscan');
    const list = await r.json();
    sel.innerHTML = '<option value="">-- Vyber síť (' + list.length + ') --</option>' +
      list.map(n => `<option value="${n.ssid.replace(/"/g,'&quot;')}">${n.ssid} (${n.rssi} dBm${n.open?' • otevřená':''})</option>`).join('');
  } catch (e) {
    sel.innerHTML = '<option value="">Chyba skenu</option>';
  }
  btn.textContent = '🔍 Hledat';
  btn.disabled = false;
}
async function saveWifi(clearIt) {
  const ssid = clearIt ? '' : document.getElementById('wSsid').value.trim();
  const pass = clearIt ? '' : document.getElementById('wPass').value;
  if (!clearIt && !ssid) { alert('Zadej nebo vyber název Wi-Fi (SSID).'); return; }
  if (clearIt && !confirm('Zapomenout domácí Wi-Fi a přepnout trvale na přenosný hotspot Sauron-Eye (192.168.4.1)?')) return;
  document.getElementById('wifiMsg').textContent = clearIt
    ? 'Přepínám na hotspot Sauron-Eye (192.168.4.1) a restartuji...'
    : `Ukládám síť "${ssid}" a restartuji ESP32! Nová IP adresa se za pár sekund vypíše přímo na kulatém displeji.`;
  await fetch('/api/wifisave', { method:'POST', body: new URLSearchParams({ ssid, pass }) });
}
async function loadStatus() {
  try {
    const r = await fetch('/api/status');
    const d = await r.json();
    if (d.chip) {
      document.getElementById('hubTitle').textContent = d.chip + ' Kulatý Smart Hub v2';
      document.title = d.chip + ' Smart Hub v2';
    }
    const upM = Math.floor(d.uptimeS / 60), upH = Math.floor(upM / 60);
    const upTxt = upH > 0 ? `${upH}h ${upM%60}m` : `${upM}m ${d.uptimeS%60}s`;
    document.getElementById('meta').textContent =
      `WiFi ${d.rssi} dBm • RAM ${Math.round(d.freeHeap/1024)} KB • CPU ${d.cpuTempC.toFixed(0)}°C • ${upTxt}` +
      (d.lastError ? ` • Chyba: ${d.lastError}` : '');
    if (d.wifi) {
      document.getElementById('wifiState').textContent = d.wifi.sta
        ? `Připojeno: ${d.wifi.ssid} (${d.wifi.ip})`
        : `Hotspot: Sauron-Eye (${d.wifi.ip})`;
      if (!document.getElementById('wSsid').dataset.init && d.wifi.savedSsid) {
        document.getElementById('wSsid').value = d.wifi.savedSsid;
        document.getElementById('wSsid').dataset.init = '1';
      }
    }
    document.getElementById('acCnt').textContent = d.count;
    document.querySelectorAll('.mbtn').forEach(b => {
      b.classList.toggle('active', Number(b.dataset.m) === d.config.mode);
    });
    if (d.sauron) {
      if (!d.sauron.timeValid && !timeSyncedOnce) {
        timeSyncedOnce = true;
        fetch('/api/time?epoch=' + Math.floor(Date.now() / 1000));
      }
      autoDir = d.sauron.autoDir;
      isSleepingNow = d.sauron.sleeping;
      const ab = document.getElementById('autoDirBtn');
      ab.classList.toggle('active', autoDir);
      ab.textContent = '🎬 Auto-výrazy: ' + (autoDir ? 'ZAP' : 'VYP');
      const allRand = autoDir && d.config.sPal === 6 && d.config.sPup === 4;
      document.getElementById('randAllBtn').classList.toggle('active', allRand);
      if (typeof d.sauron.pal === 'number') {
        document.getElementById('eyePad').style.background = EYE_BG[d.sauron.pal] || EYE_BG[0];
      }
      const palLbl = PAL_NAMES[d.sauron.pal] || '';
      const pupLbl = PUP_NAMES[d.sauron.pup] || '';
      document.getElementById('sceneNow').textContent = isSleepingNow
        ? '🌙 Režim spánku (oko spí)'
        : (`Aktivní: ${d.sauron.label} • ${palLbl} • ${pupLbl}`);
      document.getElementById('clockNow').textContent = '🕒 ' + (d.sauron.timeStr || '--:--');
      const sq = document.getElementById('sleepQuickBtn');
      sq.textContent = isSleepingNow ? '☀️ Probudit teď' : '🌙 Uspat teď';
      sq.classList.toggle('active', isSleepingNow);
      document.querySelectorAll('[data-a]').forEach(b => b.classList.toggle('active', Number(b.dataset.a) === d.sauron.act));
      document.querySelectorAll('[data-e]').forEach(b => b.classList.toggle('active', d.sauron.act === 0 && Number(b.dataset.e) === d.sauron.expr));
    }
    if (d.radar24) {
      const ldEl = document.getElementById('ldState');
      if (!d.radar24.connected) {
        ldEl.textContent = '⚪ Čidlo nepřipojeno (volitelné)';
      } else if (d.radar24.moving) {
        ldEl.textContent = `🔴 Pohyb ${d.radar24.distCm} cm (energie ${d.radar24.moveEnergy})`;
      } else if (d.radar24.present) {
        ldEl.textContent = `🟢 Přítomnost ${d.radar24.distCm} cm (klid ${d.radar24.statEnergy})`;
      } else {
        ldEl.textContent = '🟡 Připojeno • Místnost prázdná';
      }
      document.getElementById('alarmBanner').style.display = d.radar24.alarmActive ? 'block' : 'none';
      document.getElementById('alarmMeta').textContent = `Poplachů: ${d.radar24.alarmCount} • Poslední: ${d.radar24.lastAlarm}`;
    }
    if (d.weather && d.weather.valid) {
      document.getElementById('wxTemp').textContent = `${d.weather.tempC.toFixed(1)} °C`;
      document.getElementById('wxSub').textContent =
        `${d.weather.text} • Pocitově ${d.weather.feelsLikeC.toFixed(1)} °C • Vlhkost ${d.weather.humidityPct}% • Vítr ${d.weather.windKmh.toFixed(0)} km/h • ${d.weather.pressureHpa.toFixed(0)} hPa`;
      document.getElementById('wxDays').innerHTML = (d.weather.days || []).map((x, i) =>
        `<div class="day"><b>${DAY_NAMES[i]}</b>${x.text}<br><span style="color:#00e5ff">${x.minC.toFixed(0)}° / ${x.maxC.toFixed(0)}°C</span> (${x.precip}%)</div>`
      ).join('');
    }
    const tb = document.getElementById('rows');
    tb.innerHTML = d.aircraft.map(a => {
      const altTxt = a.onGround ? 'GND' : `${Math.round(a.altFt*0.3048)} m (FL${Math.round(a.altFt/100)})` + (a.vr > 250 ? ' ↑' : (a.vr < -250 ? ' ↓' : ''));
      const spdTxt = `${Math.round(a.speedKt*1.852)} km/h`;
      const tr = [a.type, a.reg].filter(Boolean).join(' • ') || '—';
      return `<tr><td><b style="color:#00e5ff">${a.callsign}</b></td><td>${tr}</td><td>${altTxt}</td><td>${spdTxt}</td><td>${a.distKm.toFixed(1)} km (${a.dir})</td></tr>`;
    }).join('') || '<tr><td colspan="5" style="color:#84a2b8">Žádná letadla v dosahu</td></tr>';

    if (!document.getElementById('lat').dataset.loaded) {
      document.getElementById('lat').value = d.config.lat;
      document.getElementById('lon').value = d.config.lon;
      document.getElementById('rangeKm').value = d.config.rangeKm;
      document.getElementById('refreshS').value = d.config.refreshS;
      document.getElementById('autoCycleS').value = d.config.autoCycleS;
      document.getElementById('rotation').value = d.config.rotation;
      document.getElementById('bright').value = d.config.brightnessPct;
      previewBright(d.config.brightnessPct);
      document.getElementById('radarSweep').checked = d.config.radarSweep;
      document.getElementById('showRunways').checked = d.config.showRunways;
      document.getElementById('autoNightDim').checked = d.config.autoNightDim;
      document.getElementById('useMiles').checked = d.config.useMiles;
      document.querySelectorAll('.cm').forEach(cb => {
        cb.checked = (d.config.cycleMask & Number(cb.value)) !== 0;
      });
      document.getElementById('sPal').value = d.config.sPal;
      if (d.config.sPal < 6) document.getElementById('eyePad').style.background = EYE_BG[d.config.sPal] || EYE_BG[0];
      document.getElementById('sPup').value = d.config.sPup;
      document.getElementById('sFlSpd').value = d.config.sFlSpd;
      document.getElementById('flVal').textContent = d.config.sFlSpd + '%';
      document.getElementById('sPupSc').value = d.config.sPupSc;
      document.getElementById('pwVal').textContent = d.config.sPupSc + '%';
      document.getElementById('sAgil').value = d.config.sAgil;
      document.getElementById('agVal').textContent = d.config.sAgil + '%';
      document.getElementById('sClk').checked = d.config.sClk;
      document.getElementById('slpEn').checked = d.config.slpEn;
      document.getElementById('slpSt').value = d.config.slpSt;
      document.getElementById('slpEnH').value = d.config.slpEnH;
      document.getElementById('slpSty').value = d.config.slpSty;
      document.getElementById('ldAlarm').checked = !!d.config.ldAlarm;
      document.getElementById('ldAlarmCm').value = d.config.ldAlarmCm || 180;
      document.getElementById('ldReact').checked = d.config.ldReact !== false;
      document.getElementById('ldAutoSleep').checked = d.config.ldAutoSleep !== false;
      document.getElementById('ldIdleS').value = d.config.ldIdleS || 120;
      document.getElementById('ldHud').value = (typeof d.config.ldHud === 'number') ? d.config.ldHud : 1;
      document.getElementById('lat').dataset.loaded = '1';
    }
  } catch (e) {}
}
document.getElementById('cfgForm').addEventListener('submit', async e => {
  e.preventDefault();
  let mask = 0;
  document.querySelectorAll('.cm:checked').forEach(cb => mask |= Number(cb.value));
  if (mask === 0) mask = 31;
  const body = new URLSearchParams({
    lat: document.getElementById('lat').value,
    lon: document.getElementById('lon').value,
    rangeKm: document.getElementById('rangeKm').value,
    refreshS: document.getElementById('refreshS').value,
    autoCycleS: document.getElementById('autoCycleS').value,
    rotation: document.getElementById('rotation').value,
    cycleMask: mask,
    radarSweep: document.getElementById('radarSweep').checked ? '1' : '0',
    showRunways: document.getElementById('showRunways').checked ? '1' : '0',
    autoNightDim: document.getElementById('autoNightDim').checked ? '1' : '0',
    useMiles: document.getElementById('useMiles').checked ? '1' : '0'
  });
  await fetch('/api/config', { method:'POST', body });
  setTimeout(loadStatus, 400);
});
document.getElementById('otaForm').addEventListener('submit', e => {
  e.preventDefault();
  const f = document.getElementById('otaFile').files[0];
  if (!f) return;
  const msg = document.getElementById('otaMsg');
  const fd = new FormData();
  fd.append('firmware', f);
  const xhr = new XMLHttpRequest();
  xhr.open('POST', '/update');
  xhr.upload.onprogress = ev => {
    if (ev.lengthComputable) msg.textContent = `Nahrávání: ${Math.round(ev.loaded*100/ev.total)} %...`;
  };
  xhr.onload = () => {
    msg.textContent = xhr.status === 200 ? 'Hotovo! ESP32 se restartuje...' : ('Chyba: ' + xhr.responseText);
    if (xhr.status === 200) setTimeout(() => location.reload(), 6000);
  };
  xhr.send(fd);
});
loadStatus();
setInterval(loadStatus, 4000);
</script>
</body>
</html>)rawliteral";

void WebPortal::begin(RadarConfig& cfg, AdsbState& adsb, WeatherState& weather,
                      SemaphoreHandle_t mutex,
                      void (*onConfigChanged)(), void (*onForceRefresh)(),
                      void (*onOtaStatus)(const char* msg)) {
    _cfg = &cfg;
    _adsb = &adsb;
    _weather = &weather;
    _mutex = mutex;
    _onConfigChanged = onConfigChanged;
    _onForceRefresh = onForceRefresh;
    _onOtaStatus = onOtaStatus;

    _server.on("/", HTTP_GET, [this]() { handleRoot(); });
    _server.on("/api/status", HTTP_GET, [this]() { handleStatus(); });
    _server.on("/api/config", HTTP_POST, [this]() { handleSaveConfig(); });
    _server.on("/api/mode", HTTP_POST, [this]() { handleSetMode(); });
    _server.on("/api/bright", HTTP_POST, [this]() { handleSetBrightness(); });
    _server.on("/api/sauron", HTTP_ANY, [this]() { handleSauron(); });
    _server.on("/api/time", HTTP_ANY, [this]() { handleSyncTime(); });
    _server.on("/api/wifiscan", HTTP_GET, [this]() { handleWifiScan(); });
    _server.on("/api/wifisave", HTTP_POST, [this]() { handleWifiSave(); });
    _server.on("/api/reboot", HTTP_POST, [this]() { handleReboot(); });
    _server.on("/update", HTTP_POST,
               [this]() { handleOtaDone(); },
               [this]() { handleOtaUpload(); });
    _server.enableDelay(false);
    _server.begin();
}

void WebPortal::handleClient() {
    _server.handleClient();
}

void WebPortal::handleRoot() {
    _server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

void WebPortal::handleStatus() {
    JsonDocument doc;
    doc["chip"]     = ESP.getChipModel();
    doc["freeHeap"] = ESP.getFreeHeap();
    doc["rssi"]     = WiFi.RSSI();
    doc["cpuTempC"] = temperatureRead();
    doc["uptimeS"]  = millis() / 1000;

    if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);

    doc["count"]      = _adsb->count;
    doc["totalInApi"] = _adsb->totalInApi;
    doc["lastError"]  = _adsb->lastError;

    JsonObject c = doc["config"].to<JsonObject>();
    c["lat"]           = _cfg->lat;
    c["lon"]           = _cfg->lon;
    c["rangeKm"]       = _cfg->rangeKm;
    c["refreshS"]      = _cfg->refreshS;
    c["autoCycleS"]    = _cfg->autoCycleS;
    c["cycleMask"]     = _cfg->cycleMask;
    c["brightnessPct"] = _cfg->brightnessPct;
    c["rotation"]      = _cfg->rotation;
    c["mode"]          = _cfg->mode;
    c["radarSweep"]    = _cfg->radarSweep;
    c["showRunways"]   = _cfg->showRunways;
    c["autoNightDim"]  = _cfg->autoNightDim;
    c["useMiles"]      = _cfg->useMiles;
    c["slpEn"]         = _cfg->sleepEnabled;
    c["slpSt"]         = _cfg->sleepStartH;
    c["slpEnH"]        = _cfg->sleepEndH;
    c["slpSty"]        = _cfg->sleepStyle;
    c["sPal"]          = _cfg->sauronPalette;
    c["sPup"]          = _cfg->sauronPupil;
    c["sFlSpd"]        = _cfg->flameSpeedPct;
    c["sPupSc"]        = _cfg->pupilScalePct;
    c["sAgil"]         = _cfg->agilityPct;
    c["sClk"]          = _cfg->sauronClock;
    c["ldReact"]       = _cfg->ldReact;
    c["ldAutoSleep"]   = _cfg->ldAutoSleep;
    c["ldIdleS"]       = _cfg->ldIdleS;
    c["ldAlarm"]       = _cfg->ldAlarm;
    c["ldAlarmCm"]     = _cfg->ldAlarmCm;
    c["ldHud"]         = _cfg->ldHud;

    JsonObject w = doc["weather"].to<JsonObject>();
    w["valid"]       = _weather->valid;
    w["tempC"]       = _weather->tempC;
    w["feelsLikeC"]  = _weather->feelsLikeC;
    w["pressureHpa"] = _weather->pressureHpa;
    w["humidityPct"] = _weather->humidityPct;
    w["windKmh"]     = _weather->windKmh;
    w["text"]        = weatherCodeTextCzUtf8(_weather->wmoCode);

    JsonArray daysArr = w["days"].to<JsonArray>();
    for (int i = 0; i < 3; ++i) {
        JsonObject dObj = daysArr.add<JsonObject>();
        dObj["minC"]   = _weather->days[i].tempMinC;
        dObj["maxC"]   = _weather->days[i].tempMaxC;
        dObj["precip"] = _weather->days[i].precipProb;
        dObj["text"]   = weatherCodeTextCzUtf8(_weather->days[i].wmoCode);
    }

    JsonArray arr = doc["aircraft"].to<JsonArray>();
    for (size_t i = 0; i < _adsb->count; ++i) {
        const Aircraft& ac = _adsb->list[i];
        JsonObject o = arr.add<JsonObject>();
        o["callsign"] = ac.callsign;
        o["type"]     = ac.type;
        o["reg"]      = ac.reg;
        o["altFt"]    = ac.altFt;
        o["onGround"] = ac.onGround;
        o["vr"]       = ac.vertRateFpm;
        o["speedKt"]  = ac.speedKt;
        o["trackDeg"] = ac.trackDeg;
        o["distKm"]   = ac.distKm;
        o["dir"]      = bearingCardinalCz(ac.bearingDeg);
    }

    int sExpr = 0, sAct = 0, sOvr = 0;
    bool sAuto = true;
    uint8_t sLivePal = 0, sLivePup = 0;
    const char* sLbl = "";
    RadarView::sauronGetInfo(sExpr, sAct, sAuto, sLbl, sLivePal, sLivePup);

    time_t nowEp = time(nullptr);
    bool timeValid = (nowEp > 1700000000L);
    struct tm tmLocal;
    char tBuf[16] = "nenastaven";
    if (timeValid) {
        localtime_r(&nowEp, &tmLocal);
        snprintf(tBuf, sizeof(tBuf), "%02d:%02d", tmLocal.tm_hour, tmLocal.tm_min);
    }
    bool sleeping = RadarView::isCurrentlySleeping(*_cfg, timeValid ? &tmLocal : nullptr, sOvr);

    JsonObject sObj = doc["sauron"].to<JsonObject>();
    sObj["expr"]      = sExpr;
    sObj["act"]       = sAct;
    sObj["autoDir"]   = sAuto;
    sObj["label"]     = sLbl;
    sObj["pal"]       = sLivePal;
    sObj["pup"]       = sLivePup;
    sObj["sleeping"]  = sleeping;
    sObj["sleepOvr"]  = sOvr;
    sObj["timeValid"] = timeValid;
    sObj["timeStr"]   = tBuf;

    bool almAct = false;
    uint32_t almCnt = 0;
    const char* almLast = "—";
    RadarView::sauronGetAlarmInfo(almAct, almCnt, almLast);
    JsonObject r24 = doc["radar24"].to<JsonObject>();
    r24["connected"]   = _ld ? _ld->connected : false;
    r24["present"]     = _ld ? _ld->present : false;
    r24["moving"]      = _ld ? _ld->moving : false;
    r24["stationary"]  = _ld ? _ld->stationary : false;
    r24["distCm"]      = _ld ? _ld->detectDistCm : 0;
    r24["moveEnergy"]  = _ld ? _ld->moveEnergy : 0;
    r24["statEnergy"]  = _ld ? _ld->statEnergy : 0;
    r24["alarmActive"] = almAct;
    r24["alarmCount"]  = almCnt;
    r24["lastAlarm"]   = almLast;

    bool isSta = (WiFi.status() == WL_CONNECTED);
    JsonObject wInfo = doc["wifi"].to<JsonObject>();
    wInfo["sta"]       = isSta;
    wInfo["ssid"]      = isSta ? WiFi.SSID() : String("Sauron-Eye");
    wInfo["ip"]        = isSta ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
    wInfo["savedSsid"] = _cfg->wifiSsid;

    if (_mutex) xSemaphoreGive(_mutex);

    String out;
    serializeJson(doc, out);
    _server.send(200, "application/json", out);
}

void WebPortal::handleSaveConfig() {
    if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);
    if (_server.hasArg("lat"))          _cfg->lat = _server.arg("lat").toDouble();
    if (_server.hasArg("lon"))          _cfg->lon = _server.arg("lon").toDouble();
    if (_server.hasArg("rangeKm"))      _cfg->rangeKm = constrain(_server.arg("rangeKm").toFloat(), 5.0f, 250.0f);
    if (_server.hasArg("refreshS"))     _cfg->refreshS = constrain(_server.arg("refreshS").toInt(), 5, 120);
    if (_server.hasArg("autoCycleS"))   _cfg->autoCycleS = constrain(_server.arg("autoCycleS").toInt(), 0, 300);
    if (_server.hasArg("cycleMask"))    _cfg->cycleMask = _server.arg("cycleMask").toInt() & 0x3F;
    if (_server.hasArg("rotation"))     _cfg->rotation = _server.arg("rotation").toInt() & 3;
    if (_server.hasArg("radarSweep"))   _cfg->radarSweep   = (_server.arg("radarSweep") == "1");
    if (_server.hasArg("showRunways"))  _cfg->showRunways  = (_server.arg("showRunways") == "1");
    if (_server.hasArg("autoNightDim")) _cfg->autoNightDim = (_server.arg("autoNightDim") == "1");
    if (_server.hasArg("useMiles"))     _cfg->useMiles     = (_server.arg("useMiles") == "1");
    if (_server.hasArg("slpEn"))        _cfg->sleepEnabled = (_server.arg("slpEn") == "1");
    if (_server.hasArg("slpSt"))        _cfg->sleepStartH  = constrain(_server.arg("slpSt").toInt(), 0, 23);
    if (_server.hasArg("slpEnH"))       _cfg->sleepEndH    = constrain(_server.arg("slpEnH").toInt(), 0, 23);
    if (_server.hasArg("slpSty"))       _cfg->sleepStyle   = constrain(_server.arg("slpSty").toInt(), 0, 1);
    if (_server.hasArg("sPal"))         _cfg->sauronPalette = constrain(_server.arg("sPal").toInt(), 0, 6);
    if (_server.hasArg("sPup"))         _cfg->sauronPupil   = constrain(_server.arg("sPup").toInt(), 0, 4);
    if (_server.hasArg("sFlSpd"))       _cfg->flameSpeedPct = constrain(_server.arg("sFlSpd").toInt(), 30, 220);
    if (_server.hasArg("sPupSc"))       _cfg->pupilScalePct = constrain(_server.arg("sPupSc").toInt(), 50, 180);
    if (_server.hasArg("sAgil"))        _cfg->agilityPct    = constrain(_server.arg("sAgil").toInt(), 30, 200);
    if (_server.hasArg("sClk"))         _cfg->sauronClock   = (_server.arg("sClk") == "1");
    if (_server.hasArg("ldReact"))      _cfg->ldReact       = (_server.arg("ldReact") == "1");
    if (_server.hasArg("ldAutoSleep"))  _cfg->ldAutoSleep   = (_server.arg("ldAutoSleep") == "1");
    if (_server.hasArg("ldIdleS"))      _cfg->ldIdleS       = constrain(_server.arg("ldIdleS").toInt(), 15, 1800);
    if (_server.hasArg("ldAlarm"))      _cfg->ldAlarm       = (_server.arg("ldAlarm") == "1");
    if (_server.hasArg("ldAlarmCm"))    _cfg->ldAlarmCm     = constrain(_server.arg("ldAlarmCm").toInt(), 30, 500);
    if (_server.hasArg("ldHud"))        _cfg->ldHud         = constrain(_server.arg("ldHud").toInt(), 0, 2);
    if (_cfg->cycleMask == 0) _cfg->cycleMask = 0x3F;
    RadarConfig copy = *_cfg;
    if (_mutex) xSemaphoreGive(_mutex);

    saveRadarConfig(copy);
    if (_onConfigChanged) _onConfigChanged();
    if (_onForceRefresh)  _onForceRefresh();
    _server.send(200, "application/json", "{\"ok\":true}");
}

void WebPortal::handleSetMode() {
    if (_server.hasArg("mode")) {
        if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);
        _cfg->mode = _server.arg("mode").toInt() % MODE_COUNT;
        RadarConfig copy = *_cfg;
        if (_mutex) xSemaphoreGive(_mutex);
        saveRadarConfig(copy);
        if (_onConfigChanged) _onConfigChanged();
    }
    if (_server.hasArg("refresh")) {
        if (_onForceRefresh) _onForceRefresh();
    }
    _server.send(200, "application/json", "{\"ok\":true}");
}

void WebPortal::handleSetBrightness() {
    if (_server.hasArg("bright")) {
        if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);
        _cfg->brightnessPct = constrain(_server.arg("bright").toInt(), 15, 100);
        RadarConfig copy = *_cfg;
        if (_mutex) xSemaphoreGive(_mutex);
        saveRadarConfig(copy);
        if (_onConfigChanged) _onConfigChanged();
    }
    _server.send(200, "application/json", "{\"ok\":true}");
}

void WebPortal::handleSauron() {
    bool hasGaze = _server.hasArg("x") && _server.hasArg("y");
    float nx = hasGaze ? _server.arg("x").toFloat() : 0.0f;
    float ny = hasGaze ? _server.arg("y").toFloat() : 0.0f;
    bool rel  = _server.hasArg("rel");
    bool hasHold = _server.hasArg("hold");
    bool hold = hasHold && (_server.arg("hold").toInt() != 0);
    bool blink = _server.hasArg("blink");
    int expr = _server.hasArg("expr") ? _server.arg("expr").toInt() : -1;
    int act  = _server.hasArg("act")  ? _server.arg("act").toInt()  : -1;
    int autoDir = _server.hasArg("autodir") ? _server.arg("autodir").toInt() : -1;
    RadarView::sauronControl(nx, ny, hasGaze, rel, hold, hasHold, blink, expr);
    if (act >= 0 || autoDir >= 0) {
        RadarView::sauronAction(act, autoDir);
    }
    if (_server.hasArg("sleepovr")) {
        RadarView::sauronSetSleepOverride(_server.arg("sleepovr").toInt());
        if (_onConfigChanged) _onConfigChanged();
    }
    if (_server.hasArg("alarm")) {
        time_t nowEp = time(nullptr);
        struct tm tmLocal;
        bool tv = (nowEp > 1700000000L);
        if (tv) localtime_r(&nowEp, &tmLocal);
        RadarView::sauronTriggerAlarm(_server.arg("alarm").toInt() != 0, tv ? &tmLocal : nullptr);
        if (_onConfigChanged) _onConfigChanged();
    }
    _server.send(200, "application/json", "{\"ok\":true}");
}

void WebPortal::handleSyncTime() {
    if (_server.hasArg("epoch")) {
        time_t ep = (time_t)_server.arg("epoch").toInt();
        if (ep > 1700000000L) {
            struct timeval tv = { .tv_sec = ep, .tv_usec = 0 };
            settimeofday(&tv, nullptr);
            setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
            tzset();
            if (_onConfigChanged) _onConfigChanged();
        }
    }
    _server.send(200, "application/json", "{\"ok\":true}");
}

void WebPortal::handleReboot() {
    _server.send(200, "application/json", "{\"ok\":true}");
    delay(300);
    ESP.restart();
}

void WebPortal::handleWifiScan() {
    int n = WiFi.scanNetworks(false, false);
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
    for (int i = 0; i < n; ++i) {
        String s = WiFi.SSID(i);
        if (s.length() == 0) continue;
        bool dup = false;
        for (JsonVariant v : arr) {
            if (v["ssid"].as<String>() == s) { dup = true; break; }
        }
        if (dup) continue;
        JsonObject o = arr.add<JsonObject>();
        o["ssid"] = s;
        o["rssi"] = WiFi.RSSI(i);
        o["open"] = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN);
    }
    WiFi.scanDelete();
    String out;
    serializeJson(doc, out);
    _server.send(200, "application/json", out);
}

void WebPortal::handleWifiSave() {
    String ssid = _server.arg("ssid");
    String pass = _server.arg("pass");
    ssid.trim();

    if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);
    strncpy(_cfg->wifiSsid, ssid.c_str(), sizeof(_cfg->wifiSsid) - 1);
    _cfg->wifiSsid[sizeof(_cfg->wifiSsid) - 1] = '\0';
    strncpy(_cfg->wifiPass, pass.c_str(), sizeof(_cfg->wifiPass) - 1);
    _cfg->wifiPass[sizeof(_cfg->wifiPass) - 1] = '\0';
    RadarConfig copy = *_cfg;
    if (_mutex) xSemaphoreGive(_mutex);

    saveRadarConfig(copy);
    if (ssid.length() == 0) {
        WiFi.disconnect(true, true);
    }
    _server.send(200, "application/json", "{\"ok\":true}");
    delay(450);
    ESP.restart();
}

void WebPortal::handleOtaUpload() {
    HTTPUpload& up = _server.upload();
    if (up.status == UPLOAD_FILE_START) {
        Serial.printf("OTA Start: %s\n", up.filename.c_str());
        if (_onOtaStatus) _onOtaStatus("Nahravam FW...");
        Update.begin(UPDATE_SIZE_UNKNOWN);
    } else if (up.status == UPLOAD_FILE_WRITE) {
        Update.write(up.buf, up.currentSize);
    } else if (up.status == UPLOAD_FILE_END) {
        if (Update.end(true)) {
            Serial.printf("OTA Success: %u B\n", up.totalSize);
            if (_onOtaStatus) _onOtaStatus("Hotovo! Restart...");
        } else {
            Update.printError(Serial);
        }
    }
}

void WebPortal::handleOtaDone() {
    if (Update.hasError()) {
        _server.send(500, "text/plain", "OTA selhalo");
    } else {
        _server.send(200, "text/plain", "OK");
        delay(500);
        ESP.restart();
    }
}
