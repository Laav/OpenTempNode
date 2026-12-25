#pragma once

#include <Arduino.h>

namespace otn {
namespace web {

// Compact, offline-first Dutch web interface stored in PROGMEM.
// Zero external frameworks or CDN dependencies so it works smoothly on ESP8266
// and inside the isolated AP configuration portal.
static const char kIndexHtml[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="nl">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>OpenTempNode</title>
<style>
:root{--bg:#f4f6f8;--card:#fff;--fg:#1c2530;--mut:#5f6b7a;--pri:#0f62fe;--ok:#198754;--bad:#dc3545;--warn:#d97706;--bdr:#dde2e7}
@media(prefers-color-scheme:dark){:root{--bg:#0f1419;--card:#182028;--fg:#e8edf2;--mut:#9aa7b5;--bdr:#2c3845}}
*{box-sizing:border-box}body{margin:0;font-family:system-ui,-apple-system,sans-serif;background:var(--bg);color:var(--fg);font-size:15px}
header{background:var(--pri);color:#fff;padding:14px 18px;display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:8px}
header h1{margin:0;font-size:1.15rem}header small{opacity:.9}
nav{display:flex;gap:4px;padding:10px 16px 0;max-width:860px;margin:auto;overflow-x:auto}
nav button{background:none;border:0;border-bottom:3px solid transparent;padding:10px 14px;color:var(--mut);font-weight:600;cursor:pointer;white-space:nowrap}
nav button.act{color:var(--pri);border-bottom-color:var(--pri)}
main{max-width:860px;margin:0 auto 36px;padding:14px 16px}
.card{background:var(--card);border:1px solid var(--bdr);border-radius:10px;padding:16px;margin-bottom:14px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:10px}
.kpi{padding:10px;border:1px solid var(--bdr);border-radius:8px}
.kpi label{display:block;font-size:.78rem;color:var(--mut)}.kpi strong{font-size:1.2rem}
.row{display:grid;grid-template-columns:1fr 1fr;gap:12px}@media(max-width:600px){.row{grid-template-columns:1fr}}
label.f{display:block;margin:10px 0 4px;font-size:.85rem;font-weight:600}
input,select{width:100%;padding:8px 10px;border:1px solid var(--bdr);border-radius:6px;background:var(--card);color:var(--fg);font-size:.95rem}
input[type=checkbox]{width:auto;margin-right:6px}
.chk{display:flex;align-items:center;margin:10px 0;font-size:.9rem}
.btn{background:var(--pri);color:#fff;border:0;border-radius:6px;padding:9px 15px;font-weight:600;cursor:pointer;margin-right:6px;margin-top:8px}
.btn.sec{background:#5f6b7a}.btn.bad{background:var(--bad)}.btn.ok{background:var(--ok)}
.badge{display:inline-block;padding:2px 8px;border-radius:12px;font-size:.78rem;font-weight:600;color:#fff}
.b-ok{background:var(--ok)}.b-bad{background:var(--bad)}.b-warn{background:var(--warn)}
.hide{display:none}.msg{padding:10px 12px;border-radius:6px;margin-bottom:12px;font-size:.9rem}
.msg.ok{background:#d1e7dd;color:#0f5132}.msg.bad{background:#f8d7da;color:#842029}
pre{background:rgba(127,127,127,.1);padding:10px;border-radius:6px;overflow:auto;font-size:.8rem;max-height:240px}
table{width:100%;border-collapse:collapse;font-size:.88rem}td{padding:6px 4px;border-bottom:1px solid var(--bdr)}
td:first-child{color:var(--mut);width:45%}.hint{font-size:.8rem;color:var(--mut);margin-top:2px}
</style>
</head>
<body>
<header>
  <div><h1 id="hdrName">OpenTempNode</h1><small id="hdrMeta">Laden...</small></div>
  <span id="hdrBadge" class="badge b-warn">Status</span>
</header>
<nav id="tabs">
  <button class="act" data-t="status">Status</button>
  <button data-t="wifi">Netwerk</button>
  <button data-t="api">API &amp; Auth</button>
  <button data-t="sys">Systeem</button>
  <button data-t="maint">Onderhoud</button>
</nav>
<main>
  <div id="msg" class="msg hide"></div>

  <section id="tab-status">
    <div class="card">
      <div class="grid">
        <div class="kpi"><label>Actuele temperatuur</label><strong id="sTemp">-</strong></div>
        <div class="kpi"><label>Min / Max</label><strong id="sMinMax">-</strong></div>
        <div class="kpi"><label>Geldige metingen</label><strong id="sCount">0</strong></div>
        <div class="kpi"><label>WiFi signaal (RSSI)</label><strong id="sRssi">-</strong></div>
      </div>
    </div>
    <div class="card">
      <h3>Sensor &amp; Verzendstatus</h3>
      <table>
        <tr><td>Sensorstatus</td><td id="sSensor">-</td></tr>
        <tr><td>Sensortype / pin</td><td id="sOw">-</td></tr>
        <tr><td>Luchtvochtigheid (DHT22)</td><td id="sHum">-</td></tr>
        <tr><td>Laatste geldige meting</td><td id="sLastRead">-</td></tr>
        <tr><td>Laatste succesvolle verzending</td><td id="sLastSend">-</td></tr>
        <tr><td>Laatste API HTTP-code</td><td id="sHttp">-</td></tr>
        <tr><td>Verzonden / Mislukt</td><td id="sTxStats">-</td></tr>
        <tr><td>Laatste foutmelding</td><td id="sErr">-</td></tr>
      </table>
      <button class="btn" onclick="doPost('/api/sensor/read','Meting uitgevoerd')">Nu meten</button>
      <button class="btn ok" onclick="doPost('/api/test-send','Testmeting verzonden')">Test API-verzending</button>
    </div>
  </section>

  <section id="tab-wifi" class="hide">
    <div class="card">
      <h3>WiFi-netwerk</h3>
      <table>
        <tr><td>Status</td><td id="wStatus">-</td></tr>
        <tr><td>IP-adres</td><td id="wIp">-</td></tr>
        <tr><td>RSSI</td><td id="wRssi">-</td></tr>
        <tr><td>AP fallback</td><td id="wAp">-</td></tr>
      </table>
      <button class="btn sec" onclick="scanWifi()">Netwerken scannen</button>
      <div id="scanList"></div>
      <label class="f" for="wifi_ssid">SSID</label>
      <input id="wifi_ssid" maxlength="32">
      <label class="f" for="wifi_password">WiFi-wachtwoord</label>
      <input id="wifi_password" type="password" maxlength="64" placeholder="Leeg laten om huidige te behouden">
      <div class="hint" id="wifiPwdHint"></div>
      <button class="btn" onclick="saveCfg({wifi_ssid:val('wifi_ssid'),wifi_password:val('wifi_password')})">WiFi opslaan</button>
    </div>
  </section>

  <section id="tab-api" class="hide">
    <div class="card">
      <h3>Apparaat &amp; API-instellingen</h3>
      <div class="row">
        <div><label class="f" for="device_name">Apparaatnaam</label><input id="device_name" maxlength="64"></div>
        <div><label class="f" for="device_id">Unieke Identifier (device_id)</label><input id="device_id" maxlength="48"></div>
      </div>
      <div class="row">
        <div><label class="f" for="sensor_type">Sensortype</label>
          <select id="sensor_type">
            <option value="ds18b20">DS18B20 (temperatuur)</option>
            <option value="dht22">DHT22 / AM2302 (temp + luchtvochtigheid)</option>
          </select>
        </div>
        <div><label class="f" for="onewire_pin">Sensor GPIO-pin</label><input id="onewire_pin" type="number" min="0" max="48"></div>
      </div>
      <label class="f" for="interval_sec">Meetinterval (seconden)</label><input id="interval_sec" type="number" min="30" max="86400">
      <label class="chk"><input type="checkbox" id="api_enabled"> API-verzending inschakelen</label>
      <div class="row">
        <div><label class="f" for="api_https">Protocol</label>
          <select id="api_https" onchange="syncPort()">
            <option value="true">HTTPS (aanbevolen, met certificaatvalidatie)</option>
            <option value="false">HTTP (alleen voor lokaal/legacy)</option>
          </select>
        </div>
        <div><label class="f" for="api_port">Poort</label><input id="api_port" type="number" min="1" max="65535"></div>
      </div>
      <div class="row">
        <div><label class="f" for="api_host">Serveradres (domein of IP)</label><input id="api_host" maxlength="128" placeholder="bijv. domein.nl"></div>
        <div><label class="f" for="api_path">API-pad</label><input id="api_path" maxlength="128" placeholder="/api/ingest.php"></div>
      </div>
      <div class="row">
        <div><label class="f" for="timeout_sec">HTTP time-out (sec)</label><input id="timeout_sec" type="number" min="3" max="60"></div>
        <div><label class="f" for="api_key">API-key / Device-token</label><input id="api_key" type="password" maxlength="128" placeholder="Leeg laten om huidige te behouden"></div>
      </div>
      <div class="hint" id="apiKeyHint"></div>
      <label class="chk"><input type="checkbox" id="api_hmac"> Verzend extra HMAC-SHA256 handtekening (X-Signature)</label>
      <label class="f" for="ota_manifest_url">OTA manifest URL (optioneel, https://...)</label>
      <input id="ota_manifest_url" maxlength="192" placeholder="https://.../manifest.json">
      <button class="btn" onclick="saveApi()">Instellingen opslaan</button>
      <button class="btn bad" onclick="if(confirm('API-key wissen?'))saveCfg({clear_api_key:true})">API-key wissen</button>
    </div>
  </section>

  <section id="tab-sys" class="hide">
    <div class="card">
      <h3>Systeeminformatie</h3>
      <table>
        <tr><td>Firmwareversie</td><td id="yFw">-</td></tr>
        <tr><td>Hardwaretype</td><td id="yHw">-</td></tr>
        <tr><td>Chip ID / MAC</td><td id="yId">-</td></tr>
        <tr><td>Partitie / rollback</td><td id="yPart">-</td></tr>
        <tr><td>Uptime</td><td id="yUp">-</td></tr>
        <tr><td>Vrij geheugen (heap)</td><td id="yHeap">-</td></tr>
        <tr><td>Heap fragmentatie</td><td id="yFrag">-</td></tr>
        <tr><td>Reset-reden</td><td id="yReset">-</td></tr>
        <tr><td>NTP gesynchroniseerd</td><td id="yNtp">-</td></tr>
      </table>
    </div>
    <div class="card">
      <h3>Recente meldingen &amp; foutlog</h3>
      <pre id="yLog">Laden...</pre>
    </div>
  </section>

  <section id="tab-maint" class="hide">
    <div class="card">
      <h3>Webinterface beveiliging</h3>
      <div class="row">
        <div><label class="f" for="admin_user">Gebruikersnaam</label><input id="admin_user" maxlength="32"></div>
        <div><label class="f" for="admin_password">Nieuw admin-wachtwoord</label><input id="admin_password" type="password" maxlength="64" placeholder="Leeg laten om te behouden"></div>
      </div>
      <div class="hint" id="admHint"></div>
      <button class="btn" onclick="saveCfg({admin_user:val('admin_user'),admin_password:val('admin_password')})">Beveiliging opslaan</button>
    </div>
    <div class="card">
      <h3>Firmware-update (OTA)</h3>
      <button class="btn sec" onclick="checkUpdate()">Controleer op nieuwe versie</button>
      <div id="updOut" class="hint" style="margin:8px 0"></div>
      <form id="otaForm" onsubmit="return uploadOta(event)">
        <label class="f" for="otaFile">Upload firmwarebestand (.bin)</label>
        <input type="file" id="otaFile" accept=".bin" required>
        <button class="btn" type="submit">Firmware uploaden &amp; bijwerken</button>
      </form>
      <div id="otaPct" class="hint"></div>
    </div>
    <div class="card">
      <h3>Apparaatbeheer</h3>
      <button class="btn sec" onclick="if(confirm('Apparaat herstarten?'))doPost('/api/reboot','Herstarten gestart')">Herstart apparaat</button>
      <button class="btn bad" onclick="if(confirm('Alle instellingen wissen en terug naar fabrieksinstellingen?'))doPost('/api/factory-reset','Fabrieksinstellingen hersteld')">Fabrieksinstellingen herstellen</button>
    </div>
  </section>
</main>
<script>
const $=id=>document.getElementById(id),val=id=>$(id).value;
function msg(t,ok=true){const m=$('msg');m.textContent=t;m.className='msg '+(ok?'ok':'bad');setTimeout(()=>m.classList.add('hide'),6000);}
document.querySelectorAll('#tabs button').forEach(b=>b.onclick=()=>{
  document.querySelectorAll('#tabs button').forEach(x=>x.classList.remove('act'));
  b.classList.add('act');
  document.querySelectorAll('main section').forEach(s=>s.classList.add('hide'));
  $('tab-'+b.dataset.t).classList.remove('hide');
});
function fmtUp(s){const d=Math.floor(s/86400),h=Math.floor(s%86400/3600),m=Math.floor(s%3600/60);return `${d}d ${h}u ${m}m ${s%60}s`;}
function fmtTime(ep,up){if(ep>0)return new Date(ep*1000).toLocaleString('nl-NL');return up>0?`uptime ${fmtUp(up)}`:'Nog niet';}
function syncPort(){$('api_port').value=$('api_https').value==='true'?443:80;}
async function loadStatus(){
  const r=await fetch('/api/status');if(!r.ok)return;const d=await r.json();
  $('hdrName').textContent=d.device_name||'OpenTempNode';
  $('hdrMeta').textContent=`${d.hardware_type} • ${d.firmware_version} • ${d.ip}`;
  const b=$('hdrBadge');
  b.textContent=d.sensor_ok?(d.wifi_connected?'OK':'Geen WiFi'):'Sensorfout';
  b.className='badge '+(d.sensor_ok&&d.wifi_connected?'b-ok':(d.sensor_ok?'b-warn':'b-bad'));
  $('sTemp').textContent=d.has_reading?d.temp_c.toFixed(2)+' °C':'-';
  $('sMinMax').textContent=d.has_reading?`${d.temp_min.toFixed(1)} / ${d.temp_max.toFixed(1)} °C`:'-';
  $('sCount').textContent=`${d.valid_reads} (${d.temp_errors} fouten)`;
  $('sRssi').textContent=d.wifi_connected?d.rssi+' dBm':'-';
  $('sSensor').textContent=d.sensor_status;
  $('sOw').textContent=`${(d.sensor_type||'ds18b20').toUpperCase()} • ${d.sensor_addr||'-'} (GPIO${d.onewire_pin})`;
  $('sHum').textContent=d.has_humidity?`${d.humidity_pct.toFixed(1)} % (min ${d.humidity_min.toFixed(1)} / max ${d.humidity_max.toFixed(1)} %)`:'-';
  $('sLastRead').textContent=fmtTime(d.last_read_epoch,d.last_read_uptime);
  $('sLastSend').textContent=fmtTime(d.last_send_epoch,d.last_send_uptime);
  $('sHttp').textContent=d.last_http_status?(d.last_http_status+(d.last_tls?' (TLS'+(d.last_mfln?'+MFLN':'')+')':'')):'-';
  $('sTxStats').textContent=`${d.tx_ok} / ${d.tx_fail}`;
  $('sErr').textContent=d.last_tx_error||d.last_log_error||'-';
  $('wStatus').textContent=d.wifi_status;$('wIp').textContent=d.ip;$('wRssi').textContent=d.wifi_connected?d.rssi+' dBm':'-';
  $('wAp').textContent=d.ap_active?`${d.ap_ssid} (${d.ap_ip})`:'Uit';
  $('yFw').textContent=d.firmware_version;$('yHw').textContent=d.hardware_type;
  $('yId').textContent=`${d.chip_id} / ${d.mac}`;
  $('yPart').textContent=`${d.partition} (rollback: ${d.hw_rollback?'ja':'nee'})`;
  $('yUp').textContent=fmtUp(d.uptime_sec);
  $('yHeap').textContent=`${d.free_heap} B (max blok ${d.max_alloc} B)`;
  $('yFrag').textContent=d.heap_frag+'%';
  $('yReset').textContent=d.reset_reason;
  $('yNtp').textContent=d.ntp_synced?'Ja':'Nee (vereist voor HTTPS)';
  $('yLog').textContent=(d.logs||[]).map(l=>`[${l.up}s ${l.lvl}] ${l.msg}`).join('\n')||'Geen meldingen';
}
async function loadCfg(){
  const r=await fetch('/api/config');if(!r.ok)return;const c=await r.json();
  ['device_name','device_id','sensor_type','onewire_pin','interval_sec','api_host','api_path','api_port','timeout_sec','wifi_ssid','admin_user','ota_manifest_url'].forEach(k=>{if($(k))$(k).value=c[k]??'';});
  $('api_enabled').checked=!!c.api_enabled;$('api_hmac').checked=!!c.api_hmac;
  $('api_https').value=c.api_https?'true':'false';
  $('wifiPwdHint').textContent=c.wifi_password_set?'Status: wachtwoord ingesteld (verborgen).':'Status: geen wachtwoord ingesteld.';
  $('apiKeyHint').textContent=c.api_key_set?'Status: API-key ingesteld (verborgen).':'Status: geen API-key ingesteld.';
  $('admHint').textContent=c.admin_password_set?'Status: admin-wachtwoord actief.':'Status: geen admin-wachtwoord ingesteld (open lokale toegang).';
  $('wifi_password').value='';$('api_key').value='';$('admin_password').value='';
}
async function saveCfg(obj){
  const r=await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(obj)});
  const d=await r.json().catch(()=>({}));
  if(r.ok){msg(d.message||'Configuratie opgeslagen',true);loadCfg();loadStatus();}else msg(d.error||'Opslaan mislukt',false);
}
function saveApi(){saveCfg({
  device_name:val('device_name'),device_id:val('device_id'),sensor_type:val('sensor_type'),onewire_pin:Number(val('onewire_pin')),
  interval_sec:Number(val('interval_sec')),api_enabled:$('api_enabled').checked,
  api_https:$('api_https').value==='true',api_port:Number(val('api_port')),
  api_host:val('api_host'),api_path:val('api_path'),timeout_sec:Number(val('timeout_sec')),
  api_key:val('api_key'),api_hmac:$('api_hmac').checked,ota_manifest_url:val('ota_manifest_url')
});}
async function doPost(url,okMsg){
  const r=await fetch(url,{method:'POST'});const d=await r.json().catch(()=>({}));
  msg(r.ok?(d.message||okMsg):(d.error||'Actie mislukt'),r.ok);loadStatus();
}
async function scanWifi(){
  $('scanList').innerHTML='<div class="hint">Scannen...</div>';
  const r=await fetch('/api/wifi/scan');if(!r.ok){$('scanList').textContent='Scan mislukt';return;}
  const arr=await r.json();const box=$('scanList');box.innerHTML='';
  arr.forEach(n=>{const b=document.createElement('button');b.className='btn sec';b.style.fontSize='.8rem';
    b.textContent=`${n.ssid} (${n.rssi} dBm)`;b.onclick=()=>{$('wifi_ssid').value=n.ssid;};box.appendChild(b);});
}
async function checkUpdate(){
  $('updOut').textContent='Controleren...';
  const r=await fetch('/api/ota/check');const d=await r.json().catch(()=>({}));
  $('updOut').textContent=r.ok?`Huidig: ${d.current_version} • Beschikbaar: ${d.latest_version||'-'} (${d.message||''})`:(d.error||'Controle mislukt');
}
function uploadOta(e){
  e.preventDefault();const f=$('otaFile').files[0];if(!f)return false;
  const fd=new FormData();fd.append('firmware',f);const xhr=new XMLHttpRequest();
  xhr.open('POST','/api/ota/upload',true);
  xhr.upload.onprogress=p=>{if(p.lengthComputable)$('otaPct').textContent='Upload: '+Math.round(p.loaded/p.total*100)+'%';};
  xhr.onload=()=>{if(xhr.status===200){msg('OTA gelukt! Apparaat herstart...',true);}else msg('OTA mislukt: '+xhr.responseText,false);};
  xhr.send(fd);return false;
}
loadCfg();loadStatus();setInterval(loadStatus,10000);
</script>
</body>
</html>
)HTML";

}  // namespace web
}  // namespace otn
