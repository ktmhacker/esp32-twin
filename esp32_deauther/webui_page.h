/* ESP32 Deauther (Education Build) - admin dashboard (served from PROGMEM)

   Structured after the ESP8266 build's interface - Scan / SSIDs / Attack /
   Settings - because that layout works: each screen is one job, and the
   controls for that job are on it. The differences here are deliberate:

     - tabs instead of separate pages, so switching never reloads and the
       live counters keep running while you move around
     - one status bar, always visible, so you can watch rates from any tab
     - checkbox selection with select-all, instead of one click per row
     - "clone selected APs" carried over, it is the best beacon demo
     - a settings tab that changes deauth rate and TX power live

   Everything routes through /cmd, so any button is a command a student
   could have typed, and the console tab shows exactly what was sent.
*/

#pragma once

#include <Arduino.h>

static const char WEBUI_HTML[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#12161c">
<title>ESP32 Deauther</title>
<style>
  :root{--bg:#12161c;--panel:#1a1f27;--panel2:#212832;--line:#2b333f;--fg:#e2e8f0;
        --mut:#8b96a5;--acc:#4da3ff;--on:#3ddc84;--warn:#ffb020;--bad:#ff5c5c;}
  *{box-sizing:border-box}
  html,body{margin:0;padding:0}
  body{background:var(--bg);color:var(--fg);
       font:14px/1.55 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;
       padding-bottom:40px;-webkit-text-size-adjust:100%}

  /* ---------- header + status bar ---------- */
  header{background:var(--panel);border-bottom:1px solid var(--line);
         position:sticky;top:0;z-index:20}
  .htop{display:flex;align-items:center;gap:10px;padding:10px 14px 8px}
  .htop h1{font-size:15px;margin:0;font-weight:600;letter-spacing:.2px}
  .htop .ver{color:var(--mut);font-size:11.5px}
  .dot{width:8px;height:8px;border-radius:50%;background:var(--on);flex:none}
  .dot.bad{background:var(--bad)}
  .bar{display:flex;flex-wrap:wrap;gap:14px;padding:0 14px 9px;font-size:11.5px;color:var(--mut)}
  .bar b{color:var(--fg);font-weight:600}
  nav{display:flex;overflow-x:auto;border-top:1px solid var(--line);scrollbar-width:none}
  nav::-webkit-scrollbar{display:none}
  nav button{flex:none;background:none;border:0;border-bottom:2px solid transparent;
             color:var(--mut);padding:9px 15px;font-size:13px;cursor:pointer;font-family:inherit}
  nav button.sel{color:var(--acc);border-bottom-color:var(--acc);font-weight:600}

  /* ---------- layout ---------- */
  main{padding:14px;max-width:1100px;margin:0 auto}
  .tab{display:none}.tab.sel{display:block}
  .card{background:var(--panel);border:1px solid var(--line);border-radius:9px;
        padding:13px;margin-bottom:13px}
  .card h2{font-size:11.5px;text-transform:uppercase;letter-spacing:.08em;
           color:var(--mut);margin:0 0 11px;font-weight:600}
  .grid{display:grid;gap:13px;grid-template-columns:repeat(auto-fit,minmax(290px,1fr))}

  /* ---------- controls ---------- */
  button.b{background:var(--panel2);color:var(--fg);border:1px solid var(--line);
           border-radius:6px;padding:7px 12px;font-size:13px;cursor:pointer;
           margin:0 5px 5px 0;font-family:inherit}
  button.b:hover{border-color:var(--acc)}
  button.b.on{background:var(--on);border-color:var(--on);color:#06301a;font-weight:600}
  button.b.go{background:var(--acc);border-color:var(--acc);color:#07121e;font-weight:600}
  button.b.red:hover{border-color:var(--bad);color:var(--bad)}
  input,select{background:#0d1116;color:var(--fg);border:1px solid var(--line);
               border-radius:6px;padding:7px 9px;font-size:13px;font-family:inherit}
  input[type=range]{padding:0;background:none}
  label.f{display:flex;align-items:center;gap:9px;margin-bottom:9px;font-size:13px;flex-wrap:wrap}
  label.f span{color:var(--mut);min-width:104px}
  .row{display:flex;gap:7px;flex-wrap:wrap;align-items:center;margin-top:9px}

  /* ---------- tables ---------- */
  .wrap{overflow-x:auto;-webkit-overflow-scrolling:touch}
  table{width:100%;border-collapse:collapse;font-size:12.5px;white-space:nowrap}
  th{text-align:left;color:var(--mut);font-weight:600;padding:6px 8px;
     border-bottom:1px solid var(--line);font-size:11.5px;text-transform:uppercase;letter-spacing:.04em}
  td{padding:6px 8px;border-bottom:1px solid rgba(43,51,63,.55)}
  tr.sel td{background:rgba(77,163,255,.10)}
  tr.hit td{color:var(--mut)}
  input[type=checkbox]{width:16px;height:16px;accent-color:var(--acc);cursor:pointer}
  .mono{font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace}
  .empty{color:var(--mut);padding:14px 8px;font-size:12.5px}

  /* ---------- misc ---------- */
  .pill{display:inline-block;padding:1px 9px;border-radius:20px;font-size:11px;font-weight:600}
  .pill.on{background:rgba(61,220,132,.16);color:var(--on)}
  .pill.off{background:rgba(139,150,165,.16);color:var(--mut)}
  .note{background:rgba(255,176,32,.09);border-left:3px solid var(--warn);
        color:#d8c49a;border-radius:0 6px 6px 0;padding:9px 12px;font-size:12.5px;margin-bottom:12px}
  .note b{color:var(--warn)}
  .err{background:rgba(255,92,92,.10);border-left:3px solid var(--bad);color:#f0b4b4;
       border-radius:0 6px 6px 0;padding:9px 12px;font-size:12.5px;margin-bottom:12px}
  pre{background:#0d1116;border:1px solid var(--line);border-radius:6px;padding:10px;
      font-size:12px;max-height:340px;overflow:auto;white-space:pre-wrap;margin:9px 0 0;
      font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace}
  .cred{color:var(--warn);font-weight:600}
  .kv{display:flex;justify-content:space-between;gap:12px;padding:4px 0;font-size:12.5px;
      border-bottom:1px solid rgba(43,51,63,.4)}
  .kv:last-child{border-bottom:0}
  .kv span:first-child{color:var(--mut)}
</style>
</head>
<body>

<header>
  <div class="htop">
    <div class="dot" id="dot"></div>
    <h1>ESP32 Deauther</h1>
    <span class="ver" id="ver"></span>
  </div>
  <div class="bar">
    <span>ch <b id="s-ch">-</b></span>
    <span>tx <b id="s-tx">-</b></span>
    <span>APs <b id="s-ap">0</b></span>
    <span>clients <b id="s-st">0</b></span>
    <span>fake <b id="s-ss">0</b></span>
    <span>out <b id="s-tx2">0</b>/s</span>
    <span>deauth seen <b id="s-dt">0</b></span>
    <span>heap <b id="s-hp">-</b></span>
    <span>up <b id="s-up">-</b></span>
  </div>
  <nav id="nav"></nav>
</header>

<main>
  <div id="alerts"></div>

  <!-- ================= SCAN ================= -->
  <section class="tab" id="t-scan">
    <div class="card">
      <h2>Scan</h2>
      <label class="f"><span>Station scan</span>
        <input type="number" id="scanSec" value="20" min="5" max="300" style="width:76px"> seconds
      </label>
      <label class="f"><span>Radio channel</span>
        <select id="chSel"></select>
        <button class="b" onclick="run('channel '+v('chSel'))">Park here</button>
      </label>
      <div class="row">
        <button class="b go" onclick="run('scan aps')">Scan access points</button>
        <button class="b" onclick="run('scan stations '+v('scanSec'))">Scan clients</button>
        <button class="b" onclick="run('scan sniffer')">Sniffer</button>
        <button class="b red" onclick="run('scan stop')">Stop</button>
      </div>
      <div class="note" style="margin-top:12px">
        <b>Client scanning hops channels.</b> This access point hops with it, so this page
        may stall for a few seconds at a time. It settles when the scan ends. Clients only
        appear once they send traffic — a phone with a dark screen may be invisible.
      </div>
    </div>

    <div class="card">
      <h2>Access points <span id="apn" style="color:var(--mut)"></span></h2>
      <div class="row" style="margin:0 0 9px">
        <button class="b" onclick="run('select ap all')">Select all</button>
        <button class="b" onclick="run('select ap none')">Clear</button>
        <button class="b" onclick="run('ssid clone')">Clone names &rarr; beacon spam</button>
      </div>
      <div class="wrap"><table id="aps"></table></div>
    </div>

    <div class="card">
      <h2>Clients <span id="stn" style="color:var(--mut)"></span></h2>
      <div class="row" style="margin:0 0 9px">
        <button class="b" onclick="run('select sta all')">Select all</button>
        <button class="b" onclick="run('select sta none')">Clear</button>
      </div>
      <div class="wrap"><table id="stations"></table></div>
    </div>
  </section>

  <!-- ================= SSIDS ================= -->
  <section class="tab" id="t-ssids">
    <div class="card">
      <h2>Add a fake network</h2>
      <label class="f"><span>Name</span>
        <input type="text" id="ssidName" maxlength="32" placeholder="e.g. Free_Campus_WiFi" style="flex:1;min-width:150px">
      </label>
      <label class="f"><span>Show as</span>
        <select id="ssidEnc"><option value="">WPA2 (locked)</option><option value="open">Open</option></select>
      </label>
      <div class="row">
        <button class="b go" onclick="addSsid()">Add</button>
        <button class="b" onclick="run('ssid random '+(prompt('How many random names?','12')||12))">Random batch</button>
        <button class="b" onclick="run('ssid clone')">Clone selected APs</button>
        <button class="b red" onclick="run('ssid clear')">Clear all</button>
      </div>
      <div class="note" style="margin-top:12px">
        <b>Clone selected APs</b> copies the networks ticked on the Scan tab into this list.
        Beaconing them makes every one appear twice in a phone's WiFi list — the clearest
        demonstration that a network name proves nothing about who is running it.
      </div>
    </div>
    <div class="card">
      <h2>Fake network list <span id="ssn" style="color:var(--mut)"></span></h2>
      <div class="wrap"><table id="ssids"></table></div>
    </div>
  </section>

  <!-- ================= ATTACK ================= -->
  <section class="tab" id="t-attack">
    <div class="card">
      <h2>Attacks</h2>
      <div class="wrap"><table id="atk"></table></div>
      <div class="row" style="margin-top:11px">
        <button class="b red" onclick="run('stop')">Stop everything</button>
      </div>
    </div>
    <div class="card">
      <h2>Deauth rate</h2>
      <label class="f"><span>Rounds/target/s</span>
        <input type="range" id="drate" min="1" max="200" value="50" style="flex:1;min-width:130px"
               oninput="$('drateV').textContent=this.value">
        <b id="drateV" style="min-width:34px;text-align:right">50</b>
        <button class="b" onclick="run('deauthrate '+v('drate'))">Apply</button>
      </label>
      <div class="note">
        Each round puts <b>2 frames</b> on the air for a broadcast target and <b>4</b> for a
        named client, so 50 rounds is 100–200 frames/s. Applies instantly, even mid-attack.
      </div>
      <div class="err">
        <b>A WPA3 target will not drop, no matter the rate.</b> WPA3 requires Protected
        Management Frames, which makes forged deauth frames unusable. That is the defence
        working — test against WPA2 to see the attack succeed.
      </div>
    </div>
  </section>

  <!-- ================= EVIL TWIN ================= -->
  <section class="tab" id="t-twin">
    <div class="card">
      <h2>Evil twin</h2>
      <div id="twinState"></div>
      <label class="f" style="margin-top:11px"><span>Clone AP #</span>
        <input type="number" id="twinIdx" min="0" style="width:76px" placeholder="0">
        <button class="b go" onclick="run('twin start '+v('twinIdx'))">Start</button>
        <button class="b" onclick="run('twin start '+v('twinIdx')+' deauth')">Start + deauth</button>
      </label>
      <label class="f"><span>Or invent one</span>
        <input type="text" id="twinName" placeholder="Free_WiFi" maxlength="32" style="flex:1;min-width:130px">
        <button class="b" onclick="run('twin manual \"'+v('twinName')+'\" 1')">Start</button>
      </label>
      <div class="row"><button class="b red" onclick="run('twin stop')">Stop evil twin</button></div>
      <div class="note" style="margin-top:12px">
        The twin is an <b>open</b> network — the ESP32 cannot clone WPA2 without the real key.
        A network that suddenly stops asking for its password is the tell students should learn.
        Starting the twin takes this dashboard down; drive it from serial or the OLED.
      </div>
    </div>
    <div class="card">
      <h2>Captured <span id="cdn" style="color:var(--mut)"></span></h2>
      <div class="wrap"><table id="creds"></table></div>
      <div class="row"><button class="b red" onclick="run('twin clear')">Clear captures</button></div>
    </div>
  </section>

  <!-- ================= SETTINGS ================= -->
  <section class="tab" id="t-set">
    <div class="card">
      <h2>Radio</h2>
      <label class="f"><span>TX power</span>
        <input type="range" id="txp" min="2" max="20" step="1" value="14" style="flex:1;min-width:130px"
               oninput="$('txpV').textContent=this.value">
        <b id="txpV" style="min-width:34px;text-align:right">14</b> dBm
        <button class="b" onclick="run('txpower '+v('txp'))">Apply</button>
      </label>
      <div class="note">
        Higher is longer range but much higher current draw. If the board resets or drops off
        USB when an attack starts, it is browning out — lower this to 11 and power the board
        from a phone charger or power bank rather than a laptop port.
      </div>
    </div>
    <div class="card">
      <h2>Device</h2>
      <div id="devinfo"></div>
      <div class="row" style="margin-top:11px">
        <button class="b red" onclick="if(confirm('Reboot the board?'))run('reboot')">Reboot</button>
        <button class="b" onclick="run('clear')">Empty all lists</button>
      </div>
    </div>
  </section>

  <!-- ================= CONSOLE ================= -->
  <section class="tab" id="t-con">
    <div class="card">
      <h2>Console</h2>
      <div class="row">
        <input type="text" id="cmd" placeholder="type a command, e.g. help" style="flex:1;min-width:170px"
               onkeydown="if(event.key==='Enter')send()">
        <button class="b go" onclick="send()">Run</button>
        <button class="b" onclick="run('help')">help</button>
        <button class="b" onclick="run('status')">status</button>
      </div>
      <pre id="outp">Every button on this page runs one of these commands. Type 'help' for the list.</pre>
    </div>
  </section>
</main>

<script>
"use strict";
var $ = function(id){ return document.getElementById(id); };
var v = function(id){ return $(id).value.trim(); };
var esc = function(s){ return String(s).replace(/[&<>"']/g, function(c){
  return {'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]; }); };

var TABS = [['scan','Scan'],['ssids','SSIDs'],['attack','Attack'],
            ['twin','Evil twin'],['set','Settings'],['con','Console']];
var cur = 'scan', st = {}, fails = 0, busy = false;

/* ---------- tabs ---------- */
TABS.forEach(function(t){
  var b = document.createElement('button');
  b.textContent = t[1];
  b.onclick = function(){ show(t[0]); };
  b.id = 'nav-' + t[0];
  $('nav').appendChild(b);
});
function show(id){
  cur = id;
  TABS.forEach(function(t){
    $('t'+'-'+t[0]).className = 'tab' + (t[0]===id ? ' sel' : '');
    $('nav-'+t[0]).className  = (t[0]===id ? 'sel' : '');
  });
}
show('scan');

/* channel dropdown */
(function(){
  var s = $('chSel');
  for (var i=1;i<=13;i++){
    var o=document.createElement('option'); o.value=i; o.textContent=i; s.appendChild(o);
  }
})();

/* ---------- command plumbing ---------- */
function run(c){
  if (!c) return;
  busy = true;
  fetch('/cmd?c='+encodeURIComponent(c))
    .then(function(r){ return r.text(); })
    .then(function(t){
      if (t && t.trim()) { $('outp').textContent = t; }
      busy = false; refresh();
    })
    .catch(function(){ busy = false; });
}
function send(){ var c=v('cmd'); if(c){ run(c); $('cmd').value=''; } }
function addSsid(){
  var n = v('ssidName');
  if (!n) { alert('Enter a network name first'); return; }
  run('ssid add "'+n+'" '+v('ssidEnc'));
  $('ssidName').value='';
}
function toggle(kind, i){ run('select '+kind+' '+i); }

/* Starting the twin swaps this access point for the rogue one, so the
   browser is dropped the instant it works. Say so before it happens. */
function twinFrom(i){
  if (!confirm('Start an evil twin of AP #'+i+'?\n\n'
    + 'This control network is replaced by the rogue AP, so this page WILL disconnect.\n\n'
    + 'Reconnect to the cloned network and reopen this console at:\n'
    + '   http://192.168.4.1/admin\n\n'
    + 'Serial and the OLED keep working throughout.')) return;
  run('twin start '+i+' deauth');
}
function tog(what){
  var a = st.attack && st.attack[what] && st.attack[what].active;
  run(a ? what+' stop' : what);
}

/* ---------- polling ---------- */
function refresh(){
  fetch('/api/state',{cache:'no-store'})
    .then(function(r){ return r.json(); })
    .then(function(s){ st=s; fails=0; $('alerts').innerHTML=''; $('dot').className='dot'; render(s); })
    .catch(function(){
      fails++;
      $('dot').className = 'dot bad';
      if (fails === 3) {
        $('alerts').innerHTML =
          '<div class="err"><b>Lost contact with the board.</b><br>'
        + 'If an attack or scan just started, the radio moved to another channel and this '
        + 'access point went with it — rejoin <b>'
        + esc((st.cfg && st.cfg.adminSsid) || 'esp32-lab')
        + '</b>. It returns to channel '
        + esc((st.cfg && st.cfg.adminCh) || 1) + ' when the job stops.<br>'
        + 'If the board rebooted instead, the serial banner says why on the '
        + '<code>last reset:</code> line. Repeated dropouts under load mean the board is '
        + 'browning out — use a power bank, or lower TX power.</div>';
      }
    });
}

function render(s){
  $('ver').textContent = s.version;
  $('s-ch').textContent = s.channel;
  $('s-tx').textContent = (s.cfg ? s.cfg.txPower : '-') + ' dBm';
  $('s-ap').textContent = s.counts.aps;
  $('s-st').textContent = s.counts.stations;
  $('s-ss').textContent = s.counts.ssids;
  $('s-tx2').textContent = s.attack.total;
  $('s-dt').textContent = s.scan.deauthTotal;
  $('s-hp').textContent = Math.round(s.heap/1024)+'k';
  $('s-up').textContent = s.uptime+'s';

  if (!s.injection) {
    $('alerts').innerHTML = '<div class="err"><b>Raw injection is blocked.</b> '
      + 'The WiFi driver is rejecting forged deauth frames, so deauth will not transmit. '
      + 'See the README section "Required linker flag".</div>';
  }

  /* ---- access points ---- */
  $('apn').textContent = '('+s.aps.length+')';
  $('aps').innerHTML = s.aps.length
    ? '<tr><th></th><th>#</th><th>SSID</th><th>BSSID</th><th>ch</th><th>signal</th><th>security</th><th></th></tr>'
      + s.aps.map(function(a,i){
          return '<tr class="'+(a.sel?'sel':'')+'">'
          + '<td><input type="checkbox" '+(a.sel?'checked':'')+' onchange="toggle(\'ap\','+i+')"></td>'
          + '<td>'+i+'</td><td>'+esc(a.ssid)+'</td>'
          + '<td class="mono">'+a.bssid+'</td><td>'+a.ch+'</td><td>'+a.rssi+' dBm</td>'
          + '<td>'+a.enc+'</td>'
          + '<td><button class="b" onclick="twinFrom('+i+')">twin</button></td></tr>';
        }).join('')
    : '<tr><td class="empty">Nothing yet — run an access point scan.</td></tr>';

  /* ---- stations ---- */
  $('stn').textContent = '('+s.stations.length+')';
  $('stations').innerHTML = s.stations.length
    ? '<tr><th></th><th>#</th><th>MAC</th><th>connected to</th><th>pkts</th><th>signal</th></tr>'
      + s.stations.map(function(t,i){
          return '<tr class="'+(t.sel?'sel':'')+'">'
          + '<td><input type="checkbox" '+(t.sel?'checked':'')+' onchange="toggle(\'sta\','+i+')"></td>'
          + '<td>'+i+'</td><td class="mono">'+t.mac+'</td><td>'+esc(t.ap)+'</td>'
          + '<td>'+t.pkts+'</td><td>'+t.rssi+' dBm</td></tr>';
        }).join('')
    : '<tr><td class="empty">Nothing yet — run a client scan.</td></tr>';

  /* ---- fake SSIDs ---- */
  $('ssn').textContent = '('+s.ssids.length+')';
  $('ssids').innerHTML = s.ssids.length
    ? '<tr><th>#</th><th>name</th><th>advertised as</th><th></th></tr>'
      + s.ssids.map(function(n,i){
          return '<tr><td>'+i+'</td><td>'+esc(n.ssid)+'</td>'
          + '<td>'+(n.wpa2?'WPA2':'open')+'</td>'
          + '<td><button class="b red" onclick="run(\'ssid remove '+i+'\')">remove</button></td></tr>';
        }).join('')
    : '<tr><td class="empty">Empty — add a name, or clone the APs you ticked on the Scan tab.</td></tr>';

  /* ---- attack table ---- */
  var cfg = s.cfg || {};
  var rows = [
    ['Deauth', 'deauth', (cfg.apSel||0)+' AP + '+(cfg.staSel||0)+' client selected'],
    ['Beacon', 'beacon', s.counts.ssids+' fake networks'],
    ['Probe',  'probe',  s.counts.ssids+' fake networks']
  ];
  $('atk').innerHTML =
    '<tr><th>attack</th><th>targets</th><th>frames/s</th><th>state</th><th></th></tr>'
    + rows.map(function(r){
        var a = s.attack[r[1]];
        return '<tr class="'+(a.active?'':'hit')+'"><td><b>'+r[0]+'</b></td><td>'+r[2]+'</td>'
        + '<td><b>'+a.pps+'</b></td>'
        + '<td><span class="pill '+(a.active?'on':'off')+'">'+(a.active?'RUNNING':'idle')+'</span></td>'
        + '<td><button class="b '+(a.active?'on':'go')+'" onclick="tog(\''+r[1]+'\')">'
        + (a.active?'STOP':'START')+'</button></td></tr>';
      }).join('');

  /* ---- evil twin ---- */
  $('twinState').innerHTML =
      kv('State', s.twin.running
          ? '<span class="pill on">cloning "'+esc(s.twin.ssid)+'" on ch '+s.twin.ch+'</span>'
          : '<span class="pill off">stopped</span>')
    + kv('Clients on the twin', s.twin.clients)
    + kv('Passwords captured', s.creds.length);

  $('cdn').textContent = '('+s.creds.length+')';
  $('creds').innerHTML = s.creds.length
    ? '<tr><th>network</th><th>password</th><th>from</th><th>MAC</th></tr>'
      + s.creds.map(function(c){
          return '<tr><td>'+esc(c.ssid)+'</td><td class="cred mono">'+esc(c.password)+'</td>'
          + '<td class="mono">'+c.ip+'</td><td class="mono">'+c.mac+'</td></tr>';
        }).join('')
    : '<tr><td class="empty">Nothing captured yet.</td></tr>';

  /* ---- settings ---- */
  $('devinfo').innerHTML =
      kv('Firmware', esc(s.version))
    + kv('Control AP', esc(cfg.adminSsid||'')+' (channel '+(cfg.adminCh||'?')+')')
    + kv('Radio channel now', s.channel)
    + kv('Raw injection', s.injection ? '<span class="pill on">available</span>'
                                      : '<span class="pill off">blocked</span>')
    + kv('Free heap', s.heap+' bytes')
    + kv('Uptime', s.uptime+' s')
    + kv('Deauth frames seen', s.scan.deauthTotal+' ('+s.scan.deauthPps+'/s)');

  /* keep sliders in step with the device unless the user is dragging */
  if (document.activeElement !== $('drate')) {
    $('drate').value = cfg.deauthRate || 50;
    $('drateV').textContent = cfg.deauthRate || 50;
  }
  if (document.activeElement !== $('txp')) {
    $('txp').value = Math.round(cfg.txPower || 14);
    $('txpV').textContent = Math.round(cfg.txPower || 14);
  }
}

function kv(k,val){ return '<div class="kv"><span>'+k+'</span><span>'+val+'</span></div>'; }

refresh();
setInterval(function(){ if(!busy) refresh(); }, 1500);
</script>
</body>
</html>
)rawliteral";
