// portal_page.h - The setup page served by the captive portal.
//
// One self-contained file: no CDN, no external fonts, no framework. A customer
// standing in a basement connected to a sensor's hotspot has NO INTERNET, so
// anything fetched from outside would simply fail to load. Everything here is
// inline for that reason.
//
// Kept as a raw string literal in flash. Roughly 9 KB, which is nothing against
// 4 MB.

#pragma once

static const char PORTAL_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>drumwise Laundry Sensor setup</title>
<style>
/* drumwise palette, BRAND.md. --ac is navy rather than the brand cyan because
   the primary button puts white text on it and white on cyan-500 is 1.9:1.
   --brand carries cyan-500 for graphics, where contrast rules do not apply.
   In dark mode --ac flips to cyan-500 with navy-900 text, which is 8.0:1. */
:root{--bg:#eef3f7;--fg:#1a1d21;--mut:#5c6570;--line:#d6e0ea;--card:#fff;
--ac:#284561;--on-ac:#fff;--brand:#00d2d3;--tl:#284561;--dr:#00d2d3;--ok:#0f6e56;--warn:#854f0b;
--cta:#00d2d3;--on-cta:#16283a;--cta-line:#0b7a87}
@media(prefers-color-scheme:dark){:root{--bg:#16283a;--fg:#f5f7fa;--mut:#9aa7b4;--tl:#00d2d3;--dr:#284561;
--line:#2c4257;--card:#1e3549;--ac:#00d2d3;--on-ac:#16283a;--cta-line:#00d2d3}}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--fg);font:16px/1.55 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;padding:16px 14px 48px}
.wrap{max-width:560px;margin:0 auto}
h1{font-size:21px;font-weight:500;margin:4px 0 2px}
.sub{color:#a9c0d4;font-size:13px;margin:3px 0 0}
fieldset{border:1px solid var(--line);border-radius:12px;background:var(--card);margin:0 0 16px;padding:14px 16px 18px}
legend{font-size:13px;font-weight:500;color:var(--mut);padding:0 6px;text-transform:none}
label{display:block;font-size:14px;margin:12px 0 5px}
label:first-of-type{margin-top:2px}
input,select{width:100%;padding:10px 11px;font-size:16px;border:1px solid var(--line);border-radius:8px;background:var(--bg);color:var(--fg)}
input:focus,select:focus{outline:2px solid var(--ac);outline-offset:-1px;border-color:var(--ac)}
.hint{font-size:13px;color:var(--mut);margin:5px 0 0}
.row{display:flex;gap:10px}.row>*{flex:1}.row>.mk{flex:0 0 auto}
button{font:inherit;font-size:15px;padding:11px 16px;border-radius:8px;border:1px solid var(--line);background:var(--card);color:var(--fg);cursor:pointer}
/* There were no hover or focus states at all. On a phone that is invisible, but
   the on-network page is reached from a desktop browser, where a control that
   never responds reads as broken. Focus-visible rather than focus so a mouse
   click does not leave a ring behind, while keyboard users still get one. */
button:hover{background:var(--bg);border-color:var(--mut)}
button:active{transform:scale(.99)}
button:focus-visible,a:focus-visible,summary:focus-visible{outline:3px solid var(--ac);outline-offset:2px}
/* Cyan, not navy. The label was never the problem -- white on navy is 9.9:1.
   The problem was that a navy button is the SAME colour as the header band
   (1.0:1 between them), so it read as another header block rather than a
   control. Cyan against the band is 5.3:1, and navy-900 on cyan is 8.0:1.
   The border is load-bearing: cyan fill against the page is only 1.7:1, which
   fails WCAG 1.4.11 for non-text UI boundaries, so without it the button has no
   visible edge. cyan-700 gives that edge 4.5:1. */
button.primary{background:var(--cta);border:1px solid var(--cta-line);
color:var(--on-cta);font-weight:600;width:100%;padding:14px;font-size:16px}
/* Hover darkens the fill rather than lightening it, so the dark label keeps its
   contrast: 8.0:1 at rest, 5.8:1 hovered, both clear of 4.5. Going lighter would
   have washed the label out at the exact moment the pointer is on it. */
button.primary:hover{background:#00b3b4;border-color:var(--cta-line)}
button.wide{width:100%}
.live{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin:2px 0 12px}
.stat{background:var(--bg);border-radius:8px;padding:10px 12px}
.stat b{display:block;font-size:12px;color:var(--mut);font-weight:400}
.stat span{font-size:19px;font-variant-numeric:tabular-nums}
.bar{height:8px;background:var(--bg);border-radius:4px;overflow:hidden;margin:8px 0 4px;border:1px solid var(--line)}
.bar i{display:block;height:100%;background:var(--brand);width:0;transition:width .25s}
.pill{display:inline-block;font-size:13px;padding:3px 10px;border-radius:20px;background:var(--bg);border:1px solid var(--line)}
.pill.run{background:#e1f5ee;color:var(--ok);border-color:#9fe1cb}
.msg{padding:11px 13px;border-radius:8px;font-size:14px;margin:0 0 14px;display:none}
.msg.err{background:#fceaea;color:#a32d2d;display:block}
.msg.ok{background:#e1f5ee;color:var(--ok);display:block}
.msg.busy{background:#faeeda;color:var(--warn);display:block}
details{margin-top:6px}summary{font-size:14px;cursor:pointer;color:var(--ac)}
.foot{color:var(--mut);font-size:12px;text-align:center;margin-top:22px}
.cr{color:var(--mut);font-size:11px;text-align:center;margin:8px 0 0}
.checks{margin:6px 0 0}
.ck{display:flex;align-items:center;gap:8px;font-size:14px;margin:0 0 6px;cursor:pointer}
.ck input{width:auto;flex:0 0 auto;margin:0}
.preview{background:var(--bg);border-radius:8px;padding:9px 11px;margin:7px 0 0;border:1px solid var(--line)}
.preview>div{display:flex;flex-direction:column;padding:4px 0}
.preview>div+div{border-top:1px solid var(--line);margin-top:4px;padding-top:7px}
.preview b{font-size:13px;font-weight:500}
.preview span{font-size:12px;color:var(--mut)}
.fingerprint{font-family:ui-monospace,monospace;font-size:11px;word-break:break-all;
background:var(--bg);color:var(--fg);border:1px solid var(--line);padding:8px;
border-radius:6px;margin:0 0 8px}
/* Brand lockup. The wordmark overflows the tile and the mark's letter IS the "d"
   of "drumwise", so nothing is drawn twice. "drum" sits on the tile, "wise"
   continues outside it.

   THE TILE IS A BACKGROUND ON A SPAN, NOT A SIZED BOX. The business card can fix
   the tile's width in millimetres because it knows it is set in Archivo. A web
   page cannot: if the font fails to load the fallback has different metrics, and
   a fixed width would put the colour boundary in the wrong place. An inline
   background hugs whatever renders, so the boundary is always exactly right.

   COLOURS ARE A CONTRAST CONSTRAINT. Cyan on white is 1.88:1 against a 4.5:1
   requirement, and ink on navy is 1.70:1, so --tl/--dr swap in dark mode: the
   tile goes cyan, "drum" goes navy, "wise" follows --fg to paper. Inverting only
   the text would leave a navy tile at 1.51:1 against the dark page, which sinks
   into it.

   THE PADDINGS ARE THE CARD'S OWN RATIOS, not chosen by eye. Tile top to baseline
   is 1.5130 em and baseline to tile bottom is 0.4059 em on the card; subtracting
   Archivo's ascent (0.878) and descent (0.210) gives .635em and .196em here. That
   top padding is what gives the arcs somewhere to sit -- with a small value they
   land on the letters. Everything is in em so this is the same drawing as the card
   at a different size.

   The font is real: Archivo subset to eight glyphs, served from /f.woff out of
   flash. See src/web/font_subset.h -- there is no internet on the setup AP, so a
   webfont could never load and the wordmark would be a different shape on every
   platform. */
@font-face{font-family:dw;src:url(/f.woff) format('woff');font-weight:600;font-style:normal;font-display:swap}.brand{margin:0 0 16px}.lock{display:inline-block;position:relative;padding:.66em 0 .22em;font:600 30px/1.05 dw,system-ui,-apple-system,'Segoe UI',Roboto,sans-serif;letter-spacing:-.02em;color:var(--fg)}.lock i{font-style:normal;background:var(--tl);color:var(--dr);border-radius:.4em;padding:.635em 0 .196em .243em}.lock svg{position:absolute;left:.630em;top:.385em;width:.628em;height:.370em;color:var(--dr)}.sub{color:var(--mut);font-size:13px;margin:6px 0 0}
/* Machine-type indicator. Lives beside the Type selector, not in the header --
   it says which machine this is, which is a different job from the brand. */
.mk{flex:0 0 auto;width:26px;height:26px}
.wsh{color:#0b7a87}.dry{color:#b03a2c}
@media(prefers-color-scheme:dark){.wsh{color:#8fe9ea}.dry{color:#e08a7a}
/* The status pill and the message banners had no dark variant, so they rendered
   as pale mint and pink chips glaring off a dark navy page. Readable, but they
   looked like a rendering fault. Dark fills sit close to the card in luminance,
   so the BORDER is what defines the chip's edge here rather than the fill. */
.pill.run{background:#123f34;color:#6fd9b4;border-color:#2f7f66}
.msg.err{background:#40201f;color:#f0a0a0}
.msg.ok{background:#123f34;color:#6fd9b4}
.msg.busy{background:#40311a;color:#f0c47a}}
</style></head><body><div class="wrap">

<div class="brand"><span class="lock"><i>drum<svg viewBox="0 0 34 20" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" aria-hidden="true"><circle cx="17" cy="17" r="3.1" fill="currentColor" stroke="none"/><path d="M7 17A10 10 0 0 1 27 17" opacity=".6"/><path d="M1 17A16 16 0 0 1 33 17" opacity=".35"/></svg></i>wise</span><p class="sub">Device <span id="did">&mdash;</span> &middot; first-time setup</p></div>
<div class="msg" id="msg"></div>

<form id="f">

<fieldset><legend>Wi-Fi</legend>
<label for="ssid">Network</label>
<div class="row">
  <select id="ssid" name="ssid"><option value="">Scanning…</option></select>
  <button type="button" id="rescan" style="flex:0 0 auto">Rescan</button>
</div>
<p class="hint" id="rssihint"></p>
<label for="pass">Password</label>
<input type="password" id="pass" name="pass" autocomplete="off" placeholder="Leave blank to keep the current password (or for an open network)">
<details><summary>My network is hidden</summary>
<label for="ssidman">Network name</label>
<input id="ssidman" name="ssidman" autocomplete="off" placeholder="Type the exact name">
</details>
</fieldset>

<fieldset><legend>This machine</legend>
<label for="name">Name</label>
<input id="name" name="name" maxlength="20" placeholder="Dryer" autocomplete="off">
<p class="hint">Short names read better. This goes straight into your alerts:</p>
<div class="preview">
  <div><b id="pv1">Dryer is done</b><span id="pv2">Dryer finished after 34 minutes.</span></div>
  <div><b id="pv3">Still in the Dryer</b><span id="pv4">Laundry has been sitting in the Dryer for 15 minutes.</span></div>
</div>
<p class="hint" id="namewarn" style="display:none;color:var(--warn)"></p>
<label for="mtype">Type</label>
<div class="row" style="align-items:center">
<select id="mtype" name="mtype">
  <option value="2">Dryer</option>
  <option value="1">Washer</option>
</select>
<svg id="mkW" class="mk wsh" style="display:none" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round"><path d="M11 3 14.5 10.5A4.95 4.95 0 1 1 7.5 10.5Z" fill="currentColor" stroke="none"/><path d="M17 13.8A2.6 2.6 0 0 1 19.6 16.4"/><path d="M17 11.8A4.6 4.6 0 0 1 21.6 16.4" opacity=".55"/></svg>
<svg id="mkD" class="mk dry" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><circle cx="11.4" cy="11.4" r="4.3"/><circle cx="16" cy="16" r="1.7" fill="currentColor" stroke="none"/><path d="M17 13.8A2.6 2.6 0 0 1 19.6 16.4"/><path d="M17 11.8A4.6 4.6 0 0 1 21.6 16.4" opacity=".55"/></svg>
</div>
<p class="hint">Washers pause mid-cycle, so they need a longer quiet period before a load counts as finished.</p>
<label for="duty">How often is it used?</label>
<select id="duty" name="duty">
  <option value="0">A few loads a week (home)</option>
  <option value="1">Many loads a day (laundromat)</option>
</select>
<p class="hint" id="dutyhint"></p>
</fieldset>

<fieldset><legend>Alerts</legend>
<label for="ntfy">Phone notifications</label>
<div class="row">
  <input id="ntfy" name="ntfy" autocomplete="off">
  <button type="button" id="gen" style="flex:0 0 auto">New</button>
</div>
<p class="hint">Install the free <b>ntfy</b> app, then subscribe to this exact topic. Keep it secret — anyone who knows it can see your alerts.</p>
<p class="hint" style="color:var(--warn)"><b>Subscribe your phone before you close the case.</b> A topic nothing is listening to looks exactly like a working one from here, and the sensor cannot tell you the difference. Use <b>Send a test notification</b> below to prove it.</p>
<label>Send me a notification when&hellip;</label>
<div class="checks">
  <label class="ck"><input type="checkbox" id="aDone" checked> a load finishes</label>
  <label class="ck"><input type="checkbox" id="aRemind" checked> laundry is left sitting in the machine</label>
  <label class="ck"><input type="checkbox" id="aHealth" checked> the machine may need attention</label>
</div>
<p class="hint" id="alerthint"></p>
<button type="button" class="wide" id="test">Send a test notification</button>
<details><summary>Home Assistant / MQTT (optional)</summary>
<label class="ck"><input type="checkbox" id="mqttOn"> Enable MQTT</label>
<label for="mhost">Broker address</label>
<input id="mhost" name="mhost" autocomplete="off" placeholder="192.168.1.10">
<div class="row">
  <div><label for="muser">Username</label><input id="muser" name="muser" autocomplete="off"></div>
  <div><label for="mport">Port</label><input id="mport" name="mport" inputmode="numeric" value="1883"></div>
</div>
<label for="mpass">Password</label>
<input type="password" id="mpass" name="mpass" autocomplete="off">
<p class="hint">Off by default. Turn it on and enter a broker address to publish Home Assistant entities. Turning it off keeps the saved broker details.</p>
</details>
</fieldset>

<fieldset><legend>Security</legend>
<label class="ck"><input type="checkbox" id="lockoutEnabled" checked> Lock sign-in after 3 failed attempts</label>
<label for="lockoutMinutes">Lockout duration (minutes)</label>
<input type="number" id="lockoutMinutes" min="1" max="60" step="1" value="5">
<p class="hint">When disabled, progressive sign-in delays still apply. The lockout state clears when the device restarts.</p>
</fieldset>

<fieldset><legend>Calibration</legend>
<p class="hint" style="margin:0 0 10px">Start a load now and watch the reading. It should sit near zero when the machine is still and rise clearly when it runs.</p>
<div class="live">
  <div class="stat"><b>Vibration now</b><span id="rms">—</span></div>
  <div class="stat"><b>Trigger level</b><span id="thr">—</span></div>
  <div class="stat"><b>Temperature (&deg;<span id="ambientUnit">C</span>)</b><span id="ambientTemp">Unavailable</span></div>
  <div class="stat"><b>Humidity (%RH)</b><span id="ambientHumidity">Unavailable</span></div>
</div>
<label for="tempUnit">Temperature unit</label>
<select id="tempUnit"><option value="C">Celsius</option><option value="F">Fahrenheit</option></select>
<p class="hint">Ambient values are from the SHT40; unavailable means no valid reading has been captured.</p>
<div class="bar"><i id="barfill"></i></div>
<p class="hint">Status: <span class="pill" id="state">—</span> <span id="quiet"></span></p>

<label for="thrmode">Trigger level</label>
<select id="thrmode" name="thrmode">
  <option value="0">Automatic — adapts to the room (recommended)</option>
  <option value="1">Manual</option>
</select>
<div id="thrmanual" style="display:none">
  <label for="thrval">Level (m/s²)</label>
  <input id="thrval" name="thrval" inputmode="decimal" value="0.10">
  <p class="hint">Raise it if the sensor thinks the machine is running when it is not.</p>
</div>

<label for="quietsec">Wait this long after the machine stops</label>
<select id="quietsec" name="quietsec">
  <option value="180">3 minutes</option>
  <option value="300">5 minutes</option>
  <option value="360" selected>6 minutes (recommended)</option>
  <option value="480">8 minutes</option>
</select>
<p class="hint">Too short and you get a false "done" alert during a mid-cycle pause. This is the most important setting here.</p>
</fieldset>

<button type="submit" class="primary" id="save">Save and connect</button>
</form>

<fieldset><legend>Cycle feedback</legend>
<p class="hint">Label the latest logged cycle (<span id="feedbackSeq">none</span>).</p>
<button type="button" class="wide" data-feedback="false_alarm">False alarm</button>
<button type="button" class="wide" data-feedback="confirmed">Looks right</button>
<button type="button" class="wide" data-feedback="fault_found">Fault found</button>
<button type="button" class="wide" data-feedback="missed">Missed load</button>
<p class="hint" id="feedbackMsg">Feedback improves the detector; it does not change settings.</p>
</fieldset>

<fieldset id="fwbox" style="display:none"><legend>Firmware</legend>
<p class="hint" style="margin:0 0 10px">Installed: <b id="fwver">—</b></p>
<label for="fwfile">Update file (.bin)</label>
<input type="file" id="fwfile" accept=".bin">
<p class="hint">Download the update file first, then choose it here. Your settings
are kept. If anything goes wrong the device falls back to the current firmware on
its own.</p>
<div class="bar" style="margin-top:10px"><i id="fwbar"></i></div>
<button type="button" class="wide" id="fwgo" style="margin-top:8px">Install update</button>
</fieldset>

<fieldset id="certbox" style="display:none"><legend>Security fingerprint</legend>
<p class="hint" style="margin:0 0 8px">Once this sensor is on your WiFi you can reach
it in a browser to download its history or install updates. The first time, your
browser will warn you the connection is not private. That is expected — the sensor
signs its own certificate because it has no name on the public internet.</p>
<p class="hint" style="margin:0 0 8px"><b>Check this fingerprint matches</b> before you
choose to continue:</p>
<p id="fp" class="fingerprint">—</p>
<p class="hint" style="margin:0"><b>You should only ever see that warning once.</b>
If it comes back later, stop and get in touch — it can mean something else is
answering in place of your sensor.</p>
</fieldset>

<p class="foot">Settings are stored on the device. Hold the BOOT button while powering on to start over.</p>
<p class="cr">&copy; 2026 drumwise &middot; drumwiselaundry.com</p>
</div>

<script>
var $=function(i){return document.getElementById(i)};
function mark(){var d=$('mtype').value=='2';
  $('mkD').style.display=d?'':'none';$('mkW').style.display=d?'none':''}
var msg=$('msg');
function show(t,k){msg.textContent=t;msg.className='msg '+k}
function hide(){msg.className='msg'}

function scan(){
  var s=$('ssid');s.innerHTML='<option value="">Scanning…</option>';
  var tries=0;
  (function poll(){
  fetch('/api/scan').then(function(r){return r.json()}).then(function(d){
    if(d.scanning){
      if(++tries>45){s.innerHTML='<option value="">Scan timed out — tap Rescan</option>';return}
      setTimeout(poll,700);return
    }
    s.innerHTML='';
    if(!d.nets||!d.nets.length){s.innerHTML='<option value="">No networks found</option>';return}
    d.nets.forEach(function(n){
      var o=document.createElement('option');
      o.value=n.s;o.textContent=n.s+'  ('+n.r+' dBm'+(n.e?', secured':', open')+')';
      o.dataset.r=n.r;s.appendChild(o)
    });
    rssi()
  }).catch(function(){s.innerHTML='<option value="">Scan failed</option>'})
  })();
}
function rssi(){
  var o=$('ssid').selectedOptions[0],h=$('rssihint');
  if(!o||!o.dataset.r){h.textContent='';return}
  var r=parseInt(o.dataset.r,10);
  h.textContent = r>-60 ? 'Signal: strong.' : r>-75 ? 'Signal: usable.'
    : 'Signal: weak ('+r+' dBm). Alerts may not arrive reliably here.';
}
$('ssid').addEventListener('change',rssi);
$('rescan').addEventListener('click',scan);

function applyDutyDefaults(){
  var commercial=$('duty').value=='1';
  $('aDone').checked=!commercial;
  $('aRemind').checked=!commercial;
  $('aHealth').checked=true;
  updateAlertHint();
}
function updateAlertHint(){
  var commercial=$('duty').value=='1';
  $('dutyhint').textContent = commercial
    ? 'Sixty machines finishing all day is noise, so finish alerts default to off here.'
    : '';
  var mqttOn=$('mqttOn').checked&&!!$('mhost').value.trim();
  var mqttHint=mqttOn?' Status and battery data are still published to MQTT.':'';
  var n=0;
  if($('aDone').checked)n++; if($('aRemind').checked)n++; if($('aHealth').checked)n++;
  $('alerthint').textContent = n===0
    ? 'No phone notifications will be sent.'+mqttHint
    : (commercial && !$('aDone').checked
        ? 'Faults only.'+mqttHint
        : '');
}
$('duty').addEventListener('change',applyDutyDefaults);
['aDone','aRemind','aHealth'].forEach(function(i){
  $(i).addEventListener('change',updateAlertHint)});
['mqttOn','mhost'].forEach(function(i){
  $(i).addEventListener('change',updateAlertHint);
  $(i).addEventListener('input',updateAlertHint)});

$('mtype').addEventListener('change',function(){
  mark();
  if(!$('name').value.trim()){
    $('name').placeholder=this.value=='1'?'Washer':'Dryer';
    updatePreview();
  }
});

$('gen').addEventListener('click',function(){
  fetch('/api/topic').then(function(r){return r.json()}).then(function(d){$('ntfy').value=d.topic})
});

$('test').addEventListener('click',function(){
  var t=$('ntfy').value.trim();
  if(!t){show('Enter a notification topic first.','err');return}
  show('Sending… this only works once the device is on your Wi-Fi.','busy');
  fetch('/api/test?topic='+encodeURIComponent(t)).then(function(r){return r.json()})
   .then(function(d){d.ok?show('Sent. Check your phone.','ok')
     :show('Could not send: '+(d.err||'no internet yet')+'. Save your Wi-Fi first, then retry.','err')})
   .catch(function(){show('Could not reach the device.','err')})
});

function nameNow(){
  return ($('name').value.trim()||$('name').placeholder||'Dryer');
}
function updatePreview(){
  var n=nameNow();
  $('pv1').textContent=n+' is done';
  $('pv2').textContent=n+' finished after 34 minutes.';
  $('pv3').textContent='Still in the '+n;
  $('pv4').textContent='Laundry has been sitting in the '+n+' for 15 minutes.';
  var w=$('namewarn');
  if(n.length>14){
    w.textContent='That is a long name \u2014 phones cut alerts off after about two lines. Something like "Dryer" or "Basement" reads better.';
    w.style.display='block';
  } else { w.style.display='none' }
}
$('name').addEventListener('input',updatePreview);
updatePreview();

$('thrmode').addEventListener('change',function(){
  $('thrmanual').style.display=this.value=='1'?'block':'none'
});

var hasNtfy=false;
var tempUnit='C',latestTempC=null;
try{tempUnit=localStorage.getItem('laundryTempUnit')==='F'?'F':'C'}catch(e){}
function paintTemp(){
  $('ambientUnit').textContent=tempUnit;
  $('ambientTemp').textContent=latestTempC===null?'Unavailable':
    (tempUnit==='F'?latestTempC*9/5+32:latestTempC).toFixed(2);
}
$('tempUnit').value=tempUnit;
$('tempUnit').addEventListener('change',function(){
  tempUnit=this.value;
  try{localStorage.setItem('laundryTempUnit',tempUnit)}catch(e){}
  paintTemp();
});
var poll=setInterval(function(){
  fetch('/api/status').then(function(r){return r.json()}).then(function(d){
    $('did').textContent=d.id;
    $('rms').textContent=d.rms.toFixed(3);
    $('thr').textContent=d.thr.toFixed(3);
    var ambientValid=d.ambient_valid&&d.ambient_temp_c!==null&&d.humidity_pct!==null;
    latestTempC=ambientValid?Number(d.ambient_temp_c):null;
    paintTemp();
    $('ambientHumidity').textContent=ambientValid?Number(d.humidity_pct).toFixed(2):'Unavailable';
    $('feedbackSeq').textContent=d.latest_seq===null?'none':d.latest_seq;
    document.querySelectorAll('[data-feedback]').forEach(function(b){
      b.disabled=d.latest_seq===null
    });
    var p=Math.min(100,d.thr>0?(d.rms/(d.thr*3))*100:0);
    $('barfill').style.width=p.toFixed(0)+'%';
    var st=$('state');st.textContent=d.state;
    st.className='pill'+(d.state=='running'?' run':'');
    $('quiet').textContent=d.state=='running'&&d.quiet>0?'· still for '+d.quiet+'s':'';
    if($('name').placeholder!=d.name&&d.name){$('name').placeholder=d.name;updatePreview()}
  if(d.maint){
    $('fwbox').style.display='block';
    $('fwver').textContent=d.fw||'?';
    document.querySelector('.sub').textContent='Device '+d.id+' \u00b7 maintenance';
    $('save').textContent='Save changes';
  }
  if(d.fp){$('certbox').style.display='block';$('fp').textContent=d.fp}
  }).catch(function(){
    latestTempC=null;paintTemp();
    $('ambientHumidity').textContent='Unavailable';
  })
},1000);

document.querySelectorAll('[data-feedback]').forEach(function(b){
  b.addEventListener('click',function(){
    fetch('/api/status').then(function(r){return r.json()}).then(function(d){
      if(d.latest_seq===null)throw Error('no logged cycle');
      var seq=d.latest_seq,tag=b.getAttribute('data-feedback');
      document.querySelectorAll('[data-feedback]').forEach(function(x){x.disabled=true});
      $('feedbackMsg').textContent='Saving feedback…';
      return fetch('/api/feedback?seq='+encodeURIComponent(seq)+'&tag='+
        encodeURIComponent(tag),{method:'POST'}).then(function(r){
          if(!r.ok)throw Error('save failed');
          return r.json()
        }).then(function(){
          $('feedbackMsg').textContent='Feedback saved for cycle '+seq+'.'
        })
    }).catch(function(){
      $('feedbackMsg').textContent='Could not save feedback; refresh and retry.'
    }).finally(function(){
      document.querySelectorAll('[data-feedback]').forEach(function(x){
        x.disabled=$('feedbackSeq').textContent==='none'
      })
    })
  })
});

fetch('/api/settings').then(function(r){return r.json()}).then(function(d){
  if(d.ssid)$('ssid').value=d.ssid;
  $('name').value=d.name||'';
  $('mtype').value=d.mtype;$('duty').value=d.duty;
  mark();
  updatePreview();
  hasNtfy=!!d.hasNtfy;
  /* Show the topic, do not merely hint that one exists. It is an address the
     customer has to type into the ntfy app -- a field they cannot read is a
     field they cannot act on, and a unit whose topic was generated and never
     displayed can never be subscribed to by anyone. */
  if(d.ntfy){$('ntfy').value=d.ntfy}
  else if(d.hasNtfy){$('ntfy').placeholder='(already set \u2014 leave blank to keep)'}
  $('mhost').value=d.mhost||'';$('mport').value=d.mport||1883;$('muser').value=d.muser||'';
  $('mqttOn').checked=!!d.mqttEnabled;
  $('lockoutEnabled').checked=d.lockoutEnabled!==false;
  $('lockoutMinutes').value=d.lockoutMinutes||5;
  updateAlertHint();
  if(typeof d.aDone!=='undefined'){
    $('aDone').checked=!!d.aDone;
    $('aRemind').checked=!!d.aRemind;
    $('aHealth').checked=!!d.aHealth;
    updateAlertHint();
  }
  if(d.thr>0){$('thrmode').value='1';$('thrmanual').style.display='block';$('thrval').value=d.thr}
  if(d.quiet)$('quietsec').value=d.quiet;
});

$('fwgo').addEventListener('click',function(){
  var f=$('fwfile').files[0];
  if(!f){show('Choose an update file first.','err');return}
  clearInterval(poll);
  $('fwgo').disabled=true;
  show('Uploading '+Math.round(f.size/1024)+' KB. Do not unplug the device.','busy');
  var fd=new FormData();fd.append('firmware',f);
  var xhr=new XMLHttpRequest();
  xhr.upload.onprogress=function(e){
    if(e.lengthComputable)$('fwbar').style.width=(e.loaded/e.total*100).toFixed(0)+'%'};
  xhr.onload=function(){
    var r={};try{r=JSON.parse(xhr.responseText)}catch(x){}
    if(r.ok){show('Installed. The device is restarting \u2014 this page will stop responding, which means it worked.','ok')}
    else{show('Rejected: '+(r.err||'the file was not accepted')+'. The current firmware is untouched.','err');$('fwgo').disabled=false}
  };
  xhr.onerror=function(){show('Upload failed. The current firmware is untouched.','err');$('fwgo').disabled=false};
  xhr.open('POST','/api/update');
  xhr.send(fd);
});

$('f').addEventListener('submit',function(e){
  e.preventDefault();
  var ssid=$('ssidman').value.trim()||$('ssid').value;
  if(!ssid){show('Choose a Wi-Fi network.','err');return}
  var anyAlert=$('aDone').checked||$('aRemind').checked||$('aHealth').checked;
  var mqttOn=$('mqttOn').checked,mqttHost=$('mhost').value.trim();
  var lockoutMinutes=Number($('lockoutMinutes').value);
  if(!isFinite(lockoutMinutes)||lockoutMinutes<1||lockoutMinutes>60||lockoutMinutes%1){
    show('Lockout duration must be a whole number from 1 to 60 minutes.','err');return}
  if(mqttOn&&!mqttHost){show('Enter a broker address or turn MQTT off.','err');return}
  if(anyAlert&&!$('ntfy').value.trim()&&!(mqttOn&&mqttHost)&&!hasNtfy){
    show('Set up phone notifications or an MQTT broker, otherwise alerts have nowhere to go.','err');return}
  clearInterval(poll);
  $('save').disabled=true;
  show('Testing the Wi-Fi connection to '+ssid+'…','busy');
  var b=new URLSearchParams();
  b.set('ssid',ssid);b.set('pass',$('pass').value);
  b.set('name',$('name').value.trim()||$('name').placeholder);
  b.set('mtype',$('mtype').value);b.set('duty',$('duty').value);
  b.set('ntfy',$('ntfy').value.trim());
  b.set('mqtt',mqttOn?'1':'0');
  b.set('lockoutEnabled',$('lockoutEnabled').checked?'1':'0');
  b.set('lockoutMinutes',$('lockoutMinutes').value);
  b.set('mhost',mqttHost);b.set('mport',$('mport').value);
  b.set('muser',$('muser').value);b.set('mpass',$('mpass').value);
  var al=[];
  if($('aDone').checked)al.push('done');
  if($('aRemind').checked)al.push('remind');
  if($('aHealth').checked)al.push('health');
  b.set('alerts',al.join(',')||'none');
  b.set('thr',$('thrmode').value=='1'?$('thrval').value:'0');
  b.set('quiet',$('quietsec').value);
  fetch('/api/save',{method:'POST',body:b}).then(function(r){return r.json()}).then(function(d){
    if(d.ok){show('Wi-Fi verified and settings saved. The device is restarting and joining '+ssid+
      '. This hotspot will disappear — that means it worked.','ok')}
    else{show('Save failed: '+(d.err||'unknown'),'err');$('save').disabled=false}
  }).catch(function(){
    show('Saved. The hotspot has closed, which is expected.','ok')
  })
});
</script></body></html>)HTML";
