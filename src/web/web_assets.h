#pragma once

#include <Arduino.h>

namespace otn {
namespace web {

static const char kIndexHtml[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="nl">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>OpenTempNode</title>
<style>
:root{--bg:#f4f6f8;--card:#fff;--fg:#1c2530;--mut:#5f6b7a;--pri:#0f62fe;--ok:#198754;--bad:#dc3545;--warn:#d97706;--bdr:#dde2e7;--msg-ok-bg:#d1e7dd;--msg-ok-fg:#0f5132;--msg-bad-bg:#f8d7da;--msg-bad-fg:#842029;--msg-info-bg:#cff4fc;--msg-info-fg:#055160;--hl-bg:#eef4ff;--hl-bdr:#0f62fe}
@media(prefers-color-scheme:dark){:root:not([data-theme="light"]){--bg:#0f1419;--card:#182028;--fg:#e8edf2;--mut:#9aa7b5;--bdr:#2c3845;--msg-ok-bg:#143627;--msg-ok-fg:#9ee0be;--msg-bad-bg:#3c181d;--msg-bad-fg:#f5a3ab;--msg-info-bg:#123440;--msg-info-fg:#8fdaf0;--hl-bg:#18283e;--hl-bdr:#4c8dff}}
:root[data-theme="dark"]{--bg:#0f1419;--card:#182028;--fg:#e8edf2;--mut:#9aa7b5;--bdr:#2c3845;--msg-ok-bg:#143627;--msg-ok-fg:#9ee0be;--msg-bad-bg:#3c181d;--msg-bad-fg:#f5a3ab;--msg-info-bg:#123440;--msg-info-fg:#8fdaf0;--hl-bg:#18283e;--hl-bdr:#4c8dff}
*{box-sizing:border-box}body{margin:0;font-family:system-ui,-apple-system,sans-serif;background:var(--bg);color:var(--fg);font-size:15px}
header{background:var(--pri);color:#fff;padding:14px 18px;display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:8px}
header h1{margin:0;font-size:1.15rem}header small{opacity:.9}
.hdr-right{display:flex;align-items:center;gap:8px}
.theme-btn{background:rgba(255,255,255,.18);color:#fff;border:1px solid rgba(255,255,255,.35);border-radius:16px;padding:4px 10px;font-size:.8rem;font-weight:600;cursor:pointer}
.theme-btn:hover{background:rgba(255,255,255,.28)}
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
input:disabled{opacity:.5;cursor:not-allowed}
input[type=checkbox]{width:auto;margin-right:6px}
.chk{display:flex;align-items:center;margin:10px 0;font-size:.9rem}
.api-box{margin:14px 0 10px;padding:12px 14px;border:1.5px solid var(--hl-bdr);border-radius:8px;background:var(--hl-bg)}
.api-box h4{margin:0 0 4px;font-size:.95rem;color:var(--fg)}
.api-box .chk{margin:4px 0 2px;font-weight:700;font-size:.95rem}
.btn{background:var(--pri);color:#fff;border:0;border-radius:6px;padding:9px 15px;font-weight:600;cursor:pointer;margin-right:6px;margin-top:8px}
.btn.sec{background:#5f6b7a}.btn.bad{background:var(--bad)}.btn.ok{background:var(--ok)}
.badge{display:inline-block;padding:2px 8px;border-radius:12px;font-size:.78rem;font-weight:600;color:#fff}
.b-ok{background:var(--ok)}.b-bad{background:var(--bad)}.b-warn{background:var(--warn)}
.hide{display:none}.msg{padding:10px 12px;border-radius:6px;margin-bottom:12px;font-size:.9rem}
.msg.ok{background:var(--msg-ok-bg);color:var(--msg-ok-fg)}.msg.bad{background:var(--msg-bad-bg);color:var(--msg-bad-fg)}.msg.info{background:var(--msg-info-bg);color:var(--msg-info-fg)}
#toast{position:fixed;top:20px;right:20px;padding:14px 20px;border-radius:10px;font-size:.95rem;font-weight:700;box-shadow:0 10px 28px rgba(0,0,0,.28);z-index:9999;max-width:min(420px,90vw);text-align:left;border:1px solid rgba(255,255,255,.22)}
#toast.ok{background:#198754;color:#fff}#toast.bad{background:#dc3545;color:#fff}#toast.info{background:#0f62fe;color:#fff}
pre{background:rgba(127,127,127,.12);padding:10px;border-radius:6px;overflow:auto;font-size:.8rem;max-height:240px}
table{width:100%;border-collapse:collapse;font-size:.88rem}td{padding:6px 4px;border-bottom:1px solid var(--bdr)}
td:first-child{color:var(--mut);width:45%}.hint{font-size:.8rem;color:var(--mut);margin-top:2px}
a{color:var(--pri)}
</style>
<script>try{const t=localStorage.getItem('otn_theme');if(t==='dark'||t==='light')document.documentElement.setAttribute('data-theme',t);}catch{}</script>
</head>
<body>
<header>
  <div><h1 id="hdrName">OpenTempNode</h1><small id="hdrMeta">Laden...</small></div>
  <div class="hdr-right">
    <button id="btnTheme" class="theme-btn" type="button" onclick="toggleTheme()" aria-label="Thema wisselen">Donker</button>
    <span id="hdrBadge" class="badge b-warn">Status</span>
  </div>
</header>
<nav id="tabs">
  <button class="act" data-t="status">Status</button>
  <button data-t="wifi">Netwerk</button>
  <button data-t="api">API &amp; Auth</button>
  <button data-t="sys">Systeem</button>
  <button data-t="maint">Onderhoud</button>
  <button data-t="help">Hulp</button>
</nav>
<main>
  <div id="msg" class="msg hide"></div>
  <section id="tab-setup" class="hide">
    <div class="card">
      <h2 style="margin-top:0">Eerste keer instellen</h2>
      <p class="hint" style="font-size:.94rem;line-height:1.5;margin-bottom:14px">
        Kies eerst een eigen wachtwoord om de instellingen van deze sensor te beveiligen.
        Je logt straks in met gebruikersnaam <strong><code>admin</code></strong> en dit wachtwoord.
      </p>
      <div class="row">
        <div>
          <label class="f" for="setup_pwd">Beheerwachtwoord (min. 8 tekens)</label>
          <input id="setup_pwd" type="password" maxlength="64" autocomplete="new-password" placeholder="Bijv. een makkelijk te onthouden zin">
        </div>
        <div>
          <label class="f" for="setup_pwd2">Herhaal wachtwoord</label>
          <input id="setup_pwd2" type="password" maxlength="64" autocomplete="new-password" placeholder="Typ hetzelfde wachtwoord nogmaals">
        </div>
      </div>
      <label class="chk"><input type="checkbox" id="setup_show_pwd" onchange="toggleSetupPwd()"> Wachtwoord tonen tijdens typen</label>

      <div id="setupWifiBox" style="margin-top:14px;padding-top:12px;border-top:1px solid var(--bdr)">
        <h3 style="margin:0 0 6px">Jouw WiFi-netwerk</h3>
        <p id="setupWifiHint" class="hint" style="font-size:.88rem;margin:0 0 8px"></p>
        <button class="btn sec" type="button" onclick="scanSetupWifi()">Netwerken scannen</button>
        <div id="setupScanList"></div>
        <div class="row">
          <div>
            <label class="f" for="setup_ssid">WiFi-naam (SSID)</label>
            <input id="setup_ssid" maxlength="32" placeholder="Naam van jouw WiFi">
          </div>
          <div>
            <label class="f" for="setup_wifi_pwd">WiFi-wachtwoord</label>
            <input id="setup_wifi_pwd" type="password" maxlength="64" placeholder="Leeg bij open WiFi">
          </div>
        </div>
      </div>

      <button class="btn ok" style="margin-top:14px" type="button" onclick="submitSetup()">Opslaan &amp; starten</button>
      <button id="btnSetupReload" class="btn hide" type="button" onclick="location.reload()">Doorgaan naar inloggen</button>
    </div>
  </section>

  <div id="updBanner" class="msg info hide">
    <span id="updBannerTxt"></span>
    <button class="btn ok" style="margin:0 0 0 10px;padding:5px 10px" onclick="installOta()">OK &ndash; installeer</button>
  </div>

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
        <tr><td>Sensortype / adres</td><td id="sOw">-</td></tr>
        <tr id="rowHum" class="hide"><td>Luchtvochtigheid (DHT22)</td><td id="sHum">-</td></tr>
        <tr id="rowPres" class="hide"><td>Luchtdruk (BMP280)</td><td id="sPres">-</td></tr>
        <tr><td>Laatste geldige meting</td><td id="sLastRead">-</td></tr>
        <tr><td>Laatste succesvolle verzending</td><td id="sLastSend">-</td></tr>
        <tr><td>Laatste API HTTP-code</td><td id="sHttp">-</td></tr>
        <tr><td>Verzonden / Mislukt</td><td id="sTxStats">-</td></tr>
        <tr><td>Firmware-update</td><td id="sOta">-</td></tr>
        <tr id="rowErr" class="hide"><td>Laatste foutmelding</td><td id="sErr">-</td></tr>
      </table>
      <button class="btn" onclick="doPost('/api/sensor/read','Meting uitgevoerd')">Nu meten</button>
      <button class="btn ok" onclick="runTestSend()">Test API-verzending</button>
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
      <button class="btn bad" onclick="if(confirm('WiFi-wachtwoord wissen (bijv. voor een open netwerk)?'))saveCfg({clear_wifi_password:true})">WiFi-wachtwoord wissen</button>
    </div>
  </section>

  <section id="tab-api" class="hide">
    <div class="card">
      <h3>Apparaat, Sensor &amp; API-instellingen</h3>
      <div class="row">
        <div>
          <label class="f" for="device_name">Apparaatnaam</label>
          <input id="device_name" maxlength="64">
        </div>
        <div>
          <label class="f" for="device_id">Unieke Identifier (device_id)</label>
          <input id="device_id" maxlength="48">
          <div class="hint">Wordt automatisch ingevuld op basis van het chip-id; alleen aanpassen als je een bestaand ID wilt overnemen.</div>
        </div>
      </div>
      <div class="row">
        <div><label class="f" for="sensor_type">Sensortype</label>
          <select id="sensor_type" onchange="toggleSensorPins()">
            <option value="ds18b20">DS18B20 (temperatuur, 1-Wire)</option>
            <option value="dht22">DHT22 / AM2302 (temp + luchtvochtigheid)</option>
            <option value="bmp280">BMP280 (temp + luchtdruk, I2C)</option>
          </select>
        </div>
        <div><label class="f" for="interval_sec">Meetinterval (seconden)</label><input id="interval_sec" type="number" min="30" max="86400"></div>
      </div>
      <div id="pinRowOw">
        <label class="f" for="onewire_pin">Sensor GPIO-pin (DS18B20 / DHT22)</label>
        <input id="onewire_pin" type="number" min="0" max="48">
      </div>
      <div id="pinRowI2c" class="row hide">
        <div><label class="f" for="i2c_sda_pin">I2C SDA-pin (BMP280)</label><input id="i2c_sda_pin" type="number" min="0" max="48"></div>
        <div><label class="f" for="i2c_scl_pin">I2C SCL-pin (BMP280)</label><input id="i2c_scl_pin" type="number" min="0" max="48"></div>
      </div>
      <div class="api-box">
        <h4>Dataverzending naar server</h4>
        <label class="chk"><input type="checkbox" id="api_enabled"> API-verzending inschakelen</label>
        <div class="hint">Schakel dit in om meetgegevens automatisch naar jouw eigen server te versturen.</div>
      </div>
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
        <div><label class="f" for="api_key">API-key (optioneel)</label><input id="api_key" type="password" maxlength="128" placeholder="Leeg laten om huidige te behouden"></div>
      </div>
      <div class="hint" id="apiKeyHint"></div>
      <div class="hint">Alleen invullen als jouw server een token vereist.</div>
      <div class="row">
        <div><label class="f" for="auth_mode">Authenticatiemodus</label>
          <select id="auth_mode" onchange="toggleAuthMode()">
            <option value="bearer">Bearer / X-API-Key (standaard, compatibel)</option>
            <option value="hmac_only">Alleen HMAC-SHA256 (geen sleutel in header)</option>
          </select>
        </div>
        <div><label class="f" for="hmac_secret">HMAC-secret (optioneel, apart)</label><input id="hmac_secret" type="password" maxlength="128" placeholder="Leeg laten om huidige te behouden"></div>
      </div>
      <div class="hint" id="hmacSecretHint"></div>
      <div id="hmacChkRow"><label class="chk"><input type="checkbox" id="api_hmac"> Verzend extra HMAC-SHA256 handtekening (X-Signature)</label></div>
      <button class="btn" onclick="saveApi()">Instellingen opslaan</button>
      <button class="btn bad" onclick="if(confirm('API-key wissen?'))saveCfg({clear_api_key:true})">API-key wissen</button>
      <button class="btn bad" onclick="if(confirm('HMAC-secret wissen?'))saveCfg({clear_hmac_secret:true})">HMAC-secret wissen</button>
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
        <tr id="rowResetInfo" class="hide"><td>Reset-info (epc1)</td><td id="yResetInfo" style="word-break:break-all;font-family:monospace;font-size:.82rem">-</td></tr>
        <tr id="rowPrevStop" class="hide"><td>Vorige stop (RTC)</td><td id="yPrevStop">-</td></tr>
        <tr><td>NTP gesynchroniseerd</td><td id="yNtp">-</td></tr>
      </table>
    </div>
    <div class="card">
      <h3>Recente meldingen &amp; foutlog</h3>
      <div id="yDebugNote" class="hint hide" style="margin-bottom:6px"><strong>BETA DEBUG actief:</strong> uitgebreide sensor-, netwerk- en heap-logging (24 regels + RTC/flash snapshot).</div>
      <pre id="yLog">Laden...</pre>
      <div id="yPrevLogWrap" class="hide" style="margin-top:10px">
        <div class="hint" style="margin-bottom:4px"><strong>Opgeslagen log vóór laatste TX/herstart:</strong></div>
        <pre id="yPrevLog"></pre>
      </div>
    </div>
    <div class="card">
      <h3>Over OpenTempNode</h3>
      <p class="hint" style="font-size:.88rem;line-height:1.5">
        Compacte open-source firmware (MIT) voor DS18B20-, DHT22- en BMP280-sensoren op ESP8266, ESP32 en ESP32-S3.
        Ontwikkeld voor betrouwbare, zelfstandige werking met strikte HTTPS/TLS-validatie en handmatig bevestigde OTA-updates.
        Met dank aan Sensor.Community, OneWireNg, DHTesp, ArduinoJson en ESP Web Tools.
      </p>
    </div>
  </section>

  <section id="tab-maint" class="hide">
    <div class="card">
      <h3>Updatecontrole (nooit automatisch installeren)</h3>
      <label class="chk"><input type="checkbox" id="ota_check_enabled" onchange="toggleOtaDays()"> Automatisch zoeken naar nieuwe firmware (alleen melden)</label>
      <div class="row">
        <div><label class="f" for="ota_check_days">Controle-interval (1&ndash;93 dagen)</label><input id="ota_check_days" type="number" min="1" max="93"></div>
        <div><label class="f" for="ota_channel">Updatekanaal</label>
          <select id="ota_channel">
            <option value="stable">Stable (aanbevolen)</option>
            <option value="beta">Beta (testversies)</option>
          </select>
        </div>
      </div>
      <label class="f" for="ota_manifest_url">OTA manifest basis-URL (https://...)</label>
      <input id="ota_manifest_url" maxlength="192" placeholder="bijv. https://domein.nl/ota">
      <div class="hint">Bij een basis-URL wordt automatisch <code>/stable.json</code> of <code>/beta.json</code> gebruikt.</div>
      <label class="chk"><input type="checkbox" id="ota_report_header"> <span>Stuur header <code>X-Update-Available</code> mee naar API (standaard uit)</span></label>
      <button class="btn" onclick="saveOta()">Update-instellingen opslaan</button>
      <button class="btn sec" onclick="checkUpdate()">Nu controleren</button>
      <button class="btn ok hide" id="btnInstallOta" onclick="installOta()">Installeer update</button>
      <div id="updOut" class="hint" style="margin-top:8px"></div>
    </div>
    <div id="otaUploadCard" class="card">
      <h3>Handmatige firmware-upload (.bin)</h3>
      <div id="otaBinInfo" class="hint" style="margin-bottom:8px;line-height:1.5">
        Benodigd bestand voor dit bordje: <strong id="otaBinName">-</strong><br>
        <a href="https://github.com/Laav/OpenTempNode/releases" target="_blank" rel="noopener">Alle releases bekijken op GitHub</a>
        <span id="otaDirectLinks"></span>
      </div>
      <form id="otaForm" onsubmit="return uploadOta(event)">
        <label class="f" for="otaFile">Upload firmwarebestand (.bin)</label>
        <input type="file" id="otaFile" accept=".bin" required>
        <button class="btn" id="btnUploadOta" type="submit">Firmware uploaden &amp; bijwerken</button>
      </form>
      <div id="otaNoSupport" class="hint hide">Dit bordje ondersteunt geen zelfstandige firmware-update (OTA). Controleren op nieuwe versies blijft beschikbaar; updaten gaat via USB.</div>
      <div id="otaAdminReq" class="hint hide">Let op: stel eerst een admin-wachtwoord in onder <em>Webinterface beveiliging</em> om OTA-updates, firmware-upload (.bin) en de manifest-URL te gebruiken.</div>
      <div id="otaPct" class="hint"></div>
    </div>
    <div class="card">
      <h3>Webinterface beveiliging</h3>
      <div class="row">
        <div><label class="f" for="admin_user">Gebruikersnaam</label><input id="admin_user" maxlength="32"></div>
        <div><label class="f" for="admin_password">Nieuw admin-wachtwoord</label><input id="admin_password" type="password" maxlength="64" placeholder="Leeg laten om te behouden"></div>
      </div>
      <div class="hint" id="admHint"></div>
      <button class="btn" onclick="saveCfg({admin_user:val('admin_user'),admin_password:val('admin_password')})">Beveiliging opslaan</button>
      <div class="hint" style="margin-top:6px">Een beheerwachtwoord is verplicht. Wachtwoord vergeten? Sluit het bordje aan via USB en kies op de flasherpagina <em>Erase device</em>.</div>
    </div>
    <div class="card">
      <h3>Apparaatbeheer</h3>
      <button class="btn sec" onclick="if(confirm('Apparaat herstarten?'))doPost('/api/reboot','Herstarten gestart')">Herstart apparaat</button>
      <button class="btn bad" onclick="if(confirm('Alle instellingen wissen en terug naar fabrieksinstellingen?'))doPost('/api/factory-reset','Fabrieksinstellingen hersteld')">Fabrieksinstellingen herstellen</button>
    </div>
  </section>

  <section id="tab-help" class="hide">
    <div class="card">
      <h3>Sensoren herkennen &amp; aansluiten</h3>
      <p class="hint" style="font-size:.88rem">Standaardpinnen voor ESP8266 (NodeMCU / D1 mini). Gebruik je een andere pin? Pas die dan aan onder <strong>API &amp; Auth</strong>.</p>
    </div>

    <div class="card">
      <h3>1. DS18B20 (temperatuur, 1-Wire)</h3>
      <div class="row" style="align-items:center">
        <svg viewBox="0 0 260 110" width="100%" style="max-width:260px" aria-label="DS18B20 aansluitschema">
          <rect x="12" y="18" width="76" height="58" rx="6" fill="#2b3440"/>
          <text x="50" y="45" fill="#fff" font-size="11" text-anchor="middle" font-family="sans-serif">DS18B20</text>
          <text x="50" y="60" fill="#9fb0c3" font-size="9" text-anchor="middle" font-family="sans-serif">TO-92 / kabel</text>
          <line x1="88" y1="28" x2="185" y2="28" stroke="#dc3545" stroke-width="2.5"/>
          <line x1="88" y1="47" x2="185" y2="47" stroke="#d97706" stroke-width="2.5"/>
          <line x1="88" y1="66" x2="185" y2="66" stroke="#475569" stroke-width="2.5"/>
          <line x1="138" y1="28" x2="138" y2="33" stroke="#0f62fe" stroke-width="2"/>
          <rect x="131" y="33" width="14" height="9" rx="2" fill="#e2e8f0" stroke="#0f62fe" stroke-width="1.5"/>
          <line x1="138" y1="42" x2="138" y2="47" stroke="#0f62fe" stroke-width="2"/>
          <text x="150" y="40" fill="#0f62fe" font-size="8.5" font-family="sans-serif">4.7k&Omega;</text>
          <rect x="185" y="16" width="65" height="62" rx="6" fill="#eef2f6" stroke="#94a3b8"/>
          <text x="192" y="32" fill="#dc3545" font-size="10" font-weight="bold" font-family="sans-serif">3V3</text>
          <text x="192" y="51" fill="#b45309" font-size="10" font-weight="bold" font-family="sans-serif">D7 (G13)</text>
          <text x="192" y="70" fill="#334155" font-size="10" font-weight="bold" font-family="sans-serif">GND</text>
          <text x="130" y="98" fill="#5f6b7a" font-size="9" text-anchor="middle" font-family="sans-serif">Rood = 3V3 &bull; Geel/Wit = Data &bull; Zwart = GND</text>
        </svg>
        <div>
          <p style="margin:0 0 6px;font-size:.92rem"><strong>Herkenning:</strong> kleine zwarte halfronde transistor (3 pootjes) óf waterdichte stalen probe aan een 3-aderige kabel.</p>
          <p class="hint" style="font-size:.86rem">Meestal aangesloten op <strong><code>D7</code> (<code>GPIO13</code>)</strong>. Plaats een 4,7 k&Omega; weerstand tussen <code>3V3</code> en <code>DATA</code> als die nog niet op het bordje zit.</p>
        </div>
      </div>
    </div>

    <div class="card">
      <h3>2. DHT22 / AM2302 (temperatuur + luchtvochtigheid)</h3>
      <div class="row" style="align-items:center">
        <svg viewBox="0 0 260 110" width="100%" style="max-width:260px" aria-label="DHT22 aansluitschema">
          <rect x="12" y="14" width="76" height="66" rx="6" fill="#f8fafc" stroke="#94a3b8" stroke-width="1.5"/>
          <line x1="24" y1="26" x2="76" y2="26" stroke="#cbd5e1" stroke-width="3"/>
          <line x1="24" y1="35" x2="76" y2="35" stroke="#cbd5e1" stroke-width="3"/>
          <line x1="24" y1="44" x2="76" y2="44" stroke="#cbd5e1" stroke-width="3"/>
          <text x="50" y="65" fill="#334155" font-size="11" font-weight="bold" text-anchor="middle" font-family="sans-serif">DHT22</text>
          <line x1="88" y1="28" x2="185" y2="28" stroke="#dc3545" stroke-width="2.5"/>
          <line x1="88" y1="47" x2="185" y2="47" stroke="#d97706" stroke-width="2.5"/>
          <line x1="88" y1="66" x2="185" y2="66" stroke="#475569" stroke-width="2.5"/>
          <rect x="185" y="16" width="65" height="62" rx="6" fill="#eef2f6" stroke="#94a3b8"/>
          <text x="192" y="32" fill="#dc3545" font-size="10" font-weight="bold" font-family="sans-serif">3V3</text>
          <text x="192" y="51" fill="#b45309" font-size="10" font-weight="bold" font-family="sans-serif">D7 (G13)</text>
          <text x="192" y="70" fill="#334155" font-size="10" font-weight="bold" font-family="sans-serif">GND</text>
          <text x="130" y="98" fill="#5f6b7a" font-size="9" text-anchor="middle" font-family="sans-serif">Pin 1: VCC &bull; Pin 2: DATA &bull; Pin 4: GND (pin 3 leeg)</text>
        </svg>
        <div>
          <p style="margin:0 0 6px;font-size:.92rem"><strong>Herkenning:</strong> witte geribbelde kunststof behuizing met 4 pootjes (of 3 pinnen op een klein printje: <code>+</code>, <code>out</code>, <code>-</code>).</p>
          <p class="hint" style="font-size:.86rem">Meestal aangesloten op <strong><code>D7</code> (<code>GPIO13</code>)</strong>. Kies in <em>API &amp; Auth</em> sensortype <code>DHT22</code>.</p>
        </div>
      </div>
    </div>

    <div class="card">
      <h3>3. BMP280 (temperatuur + luchtdruk, I2C)</h3>
      <div class="row" style="align-items:center">
        <svg viewBox="0 0 260 120" width="100%" style="max-width:260px" aria-label="BMP280 aansluitschema">
          <rect x="12" y="14" width="76" height="76" rx="6" fill="#4c1d95"/>
          <rect x="38" y="32" width="18" height="18" rx="2" fill="#cbd5e1"/>
          <text x="50" y="74" fill="#fff" font-size="11" font-weight="bold" text-anchor="middle" font-family="sans-serif">BMP280</text>
          <line x1="88" y1="24" x2="185" y2="24" stroke="#dc3545" stroke-width="2.5"/>
          <line x1="88" y1="42" x2="185" y2="42" stroke="#475569" stroke-width="2.5"/>
          <line x1="88" y1="60" x2="185" y2="60" stroke="#0f62fe" stroke-width="2.5"/>
          <line x1="88" y1="78" x2="185" y2="78" stroke="#198754" stroke-width="2.5"/>
          <rect x="185" y="12" width="65" height="78" rx="6" fill="#eef2f6" stroke="#94a3b8"/>
          <text x="192" y="28" fill="#dc3545" font-size="10" font-weight="bold" font-family="sans-serif">3V3</text>
          <text x="192" y="46" fill="#334155" font-size="10" font-weight="bold" font-family="sans-serif">GND</text>
          <text x="192" y="64" fill="#0f62fe" font-size="10" font-weight="bold" font-family="sans-serif">D2 (SDA)</text>
          <text x="192" y="82" fill="#198754" font-size="10" font-weight="bold" font-family="sans-serif">D1 (SCL)</text>
          <text x="130" y="108" fill="#5f6b7a" font-size="9" text-anchor="middle" font-family="sans-serif">VCC &bull; GND &bull; SDA (GPIO4) &bull; SCL (GPIO5)</text>
        </svg>
        <div>
          <p style="margin:0 0 6px;font-size:.92rem"><strong>Herkenning:</strong> klein paars of blauw printplaatje met een minuscuul zilveren metalen chipje (met gaatje) en 4 of 6 pinnen.</p>
          <p class="hint" style="font-size:.86rem">Gebruikt I2C: <strong><code>D2</code> (<code>GPIO4</code>) = SDA</strong> en <strong><code>D1</code> (<code>GPIO5</code>) = SCL</strong>. Adres <code>0x76</code> of <code>0x77</code> wordt automatisch gevonden. Kies in <em>API &amp; Auth</em> sensortype <code>BMP280</code>.</p>
        </div>
      </div>
    </div>

    <div class="card">
      <h3>WiFi-wachtwoord van het tijdelijke netwerk opzoeken</h3>
      <p class="hint" style="font-size:.88rem;line-height:1.5">
        Ieder bordje heeft een eigen willekeurig WPA2-wachtwoord voor <code>OpenTempNode-&lt;chip-id&gt;</code>.
        Om veiligheidsredenen staat dit wachtwoord <strong>nooit</strong> in deze webinterface.
        Sluit het bordje via een USB-datakabel aan op de computer, open de
        <strong>OpenTempNode Firmware Flasher</strong> in <strong>Microsoft Edge</strong> en klik op
        <strong>Toon WiFi-wachtwoord</strong>.
      </p>
    </div>
  </section>
</main>
<div id="toast" class="hide" role="status" aria-live="polite"></div>
<script>
const $=id=>document.getElementById(id),val=id=>$(id).value;
let _toastTimer=null,_curTab='status';
function showToast(t,cls='ok',ms=4500){
  const el=$('toast');if(!el)return;
  el.textContent=t;el.className=cls;
  if(_toastTimer)clearTimeout(_toastTimer);
  _toastTimer=setTimeout(()=>el.classList.add('hide'),ms);
}
function msg(t,cls='ok'){const m=$('msg');m.textContent=t;m.className='msg '+cls;showToast(t,cls,5000);setTimeout(()=>m.classList.add('hide'),7000);}
function selectTab(t){
  const btn=document.querySelector(`#tabs button[data-t="${t}"]`);
  const sec=$('tab-'+t);
  if(!btn||!sec)return;
  _curTab=t;
  document.querySelectorAll('#tabs button').forEach(x=>x.classList.remove('act'));
  btn.classList.add('act');
  document.querySelectorAll('main section').forEach(s=>s.classList.add('hide'));
  sec.classList.remove('hide');
  try{history.replaceState(null,'','#'+t);}catch{}
}
document.querySelectorAll('#tabs button').forEach(b=>b.onclick=()=>selectTab(b.dataset.t));
function fmtUp(s){const d=Math.floor(s/86400),h=Math.floor(s%86400/3600),m=Math.floor(s%3600/60);return `${d}d ${h}u ${m}m ${s%60}s`;}
function fmtTime(ep,up){if(ep>0)return new Date(ep*1000).toLocaleString('nl-NL');return up>0?`uptime ${fmtUp(up)}`:'Nog niet';}
function syncPort(){$('api_port').value=$('api_https').value==='true'?443:80;}
function toggleOtaDays(){$('ota_check_days').disabled=!$('ota_check_enabled').checked;}
function effectiveTheme(){
  const attr=document.documentElement.getAttribute('data-theme');
  if(attr==='dark'||attr==='light')return attr;
  return window.matchMedia&&window.matchMedia('(prefers-color-scheme:dark)').matches?'dark':'light';
}
function syncThemeBtn(){
  const btn=$('btnTheme');if(!btn)return;
  const dark=effectiveTheme()==='dark';
  btn.textContent=dark?'☀ Licht':'☾ Donker';
  btn.title=dark?'Schakel naar lichte modus':'Schakel naar donkere modus';
}
function toggleTheme(){
  const next=effectiveTheme()==='dark'?'light':'dark';
  document.documentElement.setAttribute('data-theme',next);
  try{localStorage.setItem('otn_theme',next);}catch{}
  syncThemeBtn();
}
function rssiPct(r){return Math.max(0,Math.min(100,Math.round(2*(r+100))));}
function fmtRssi(r){return `${r} dBm (${rssiPct(r)}%)`;}
function updateOtaAdminUi(){
  const otaOk=window._otaSupported!==false;
  const needAdm=window._admSet===false;
  $('otaForm').classList.toggle('hide',!otaOk);
  $('otaFile').disabled=!otaOk||needAdm;$('btnUploadOta').disabled=!otaOk||needAdm;
  $('ota_manifest_url').disabled=needAdm;
  if(!otaOk)$('btnInstallOta').classList.add('hide');
  $('btnInstallOta').disabled=!otaOk||needAdm;
  $('otaNoSupport').classList.toggle('hide',otaOk);
  $('otaAdminReq').classList.toggle('hide',!otaOk||!needAdm);
}
function toggleAuthMode(){$('hmacChkRow').classList.toggle('hide',val('auth_mode')==='hmac_only');}
function toggleSensorPins(){
  const isI2c=val('sensor_type')==='bmp280';
  $('pinRowOw').classList.toggle('hide',isI2c);
  $('pinRowI2c').classList.toggle('hide',!isI2c);
}
async function loadStatus(){
  const r=await fetch('/api/status');if(!r.ok)return;const d=await r.json();
  $('hdrName').textContent=d.device_name||'OpenTempNode';
  $('hdrMeta').textContent=`${d.hardware_type} • ${d.firmware_version}${d.debug_mode?' • DEBUG':''} • ${d.ip}`;
  const b=$('hdrBadge');
  b.textContent=d.sensor_ok?(d.wifi_connected?'OK':'Geen WiFi'):'Sensorfout';
  b.className='badge '+(d.sensor_ok&&d.wifi_connected?'b-ok':(d.sensor_ok?'b-warn':'b-bad'));
  $('sTemp').textContent=d.has_reading?d.temp_c.toFixed(2)+' °C':'-';
  $('sMinMax').textContent=d.has_reading?`${d.temp_min.toFixed(1)} / ${d.temp_max.toFixed(1)} °C`:'-';
  $('sCount').textContent=`${d.valid_reads} (${d.temp_errors} fouten)`;
  $('sRssi').textContent=d.wifi_connected?d.rssi+' dBm':'-';
  $('sSensor').textContent=d.sensor_status;
  const st=(d.sensor_type||'ds18b20').toUpperCase();
  $('sOw').textContent=st==='BMP280'?`${st} • ${d.sensor_addr||'-'} (SDA ${d.i2c_sda_pin}/SCL ${d.i2c_scl_pin})`:`${st} • ${d.sensor_addr||'-'} (GPIO${d.onewire_pin})`;
  const showHum=(st==='DHT22'||!!d.has_humidity);
  const showPres=(st==='BMP280'||!!d.has_pressure);
  $('rowHum').classList.toggle('hide',!showHum);
  $('rowPres').classList.toggle('hide',!showPres);
  $('sHum').textContent=d.has_humidity?`${d.humidity_pct.toFixed(1)} % (min ${d.humidity_min.toFixed(1)} / max ${d.humidity_max.toFixed(1)} %)`:'-';
  $('sPres').textContent=d.has_pressure?`${d.pressure_hpa.toFixed(1)} hPa (min ${d.pressure_min_hpa.toFixed(1)} / max ${d.pressure_max_hpa.toFixed(1)})`:'-';
  $('sLastRead').textContent=fmtTime(d.last_read_epoch,d.last_read_uptime);
  $('sLastSend').textContent=fmtTime(d.last_send_epoch,d.last_send_uptime);
  $('sHttp').textContent=d.last_http_status?(d.last_http_status+(d.last_tls?' (TLS'+(d.last_mfln?'+MFLN':'')+')':'')):'-';
  $('sTxStats').textContent=`${d.tx_ok} / ${d.tx_fail}`;
  $('sOta').textContent=d.ota_update_available?`Update beschikbaar: ${d.ota_latest_version} (${d.ota_channel})`:(d.ota_message||'Geen controle uitgevoerd');
  const errTxt=d.last_tx_error||d.last_log_error||'';
  $('rowErr').classList.toggle('hide',!errTxt);
  $('sErr').textContent=errTxt||'-';
  $('updBanner').classList.toggle('hide',!(d.ota_update_available&&d.ota_can_install));
  $('updBannerTxt').textContent=`Nieuwe firmware beschikbaar: ${d.ota_latest_version} (${d.ota_channel}).`;
  $('btnInstallOta').classList.toggle('hide',!(d.ota_update_available&&d.ota_can_install));
  window._otaSupported=d.ota_supported!==false;
  updateOtaAdminUi();
  $('wStatus').textContent=d.wifi_status;$('wIp').textContent=d.ip;$('wRssi').textContent=d.wifi_connected?fmtRssi(d.rssi):'-';
  $('wAp').textContent=d.ap_active?`${d.ap_ssid} (${d.ap_ip})`:'Uit';
  $('yFw').textContent=d.firmware_version;$('yHw').textContent=d.hardware_type;
  $('yId').textContent=`${d.chip_id} / ${d.mac}`;
  $('yPart').textContent=`${d.partition} (rollback: ${d.hw_rollback?'ja':'nee'})`;
  $('yUp').textContent=fmtUp(d.uptime_sec);
  $('yHeap').textContent=`${d.free_heap} B (max blok ${d.max_alloc} B)`;
  $('yFrag').textContent=d.heap_frag+'%';
  $('yReset').textContent=d.reset_reason;
  const dbg=!!d.debug_mode;
  $('rowResetInfo').classList.toggle('hide',!dbg);
  $('rowPrevStop').classList.toggle('hide',!dbg);
  $('yResetInfo').textContent=d.reset_info||'-';
  $('yPrevStop').textContent=d.prev_stop||'-';
  $('yNtp').textContent=d.ntp_synced?'Ja':'Nee (vereist voor HTTPS)';
  $('yDebugNote').classList.toggle('hide',!dbg);
  $('yLog').textContent=(d.logs||[]).map(l=>`[${l.up}s ${l.lvl}] ${l.msg}`).join('\n')||'Geen meldingen';
  const pl=dbg?(d.prev_log||''):'';
  $('yPrevLogWrap').classList.toggle('hide',!pl);
  $('yPrevLog').textContent=pl;
  const binMap={'esp8266-nodemcu':'opentempnode-esp8266-nodemcu.bin','esp8266-1m':'opentempnode-esp8266-1m.bin','esp32':'opentempnode-esp32dev.bin','esp32-s3':'opentempnode-esp32s3.bin'};
  const bn=binMap[d.hardware_type]||'';
  $('otaBinName').textContent=bn||d.hardware_type||'-';
  const dl=$('otaDirectLinks');dl.innerHTML='';
  if(bn&&d.ota_supported!==false){
    const s1=document.createTextNode(' • ');
    const a1=document.createElement('a');a1.href=`https://laav.github.io/OpenTempNode/stable/${bn}`;a1.target='_blank';a1.rel='noopener';a1.textContent='Laatste stable (.bin)';
    const s2=document.createTextNode(' • ');
    const a2=document.createElement('a');a2.href=`https://laav.github.io/OpenTempNode/beta/${bn}`;a2.target='_blank';a2.rel='noopener';a2.textContent='Laatste beta (.bin)';
    dl.append(s1,a1,s2,a2);
  }
}
async function loadCfg(){
  const r=await fetch('/api/config');if(!r.ok)return;const c=await r.json();
  ['device_name','device_id','sensor_type','onewire_pin','i2c_sda_pin','i2c_scl_pin','interval_sec','api_host','api_path','api_port','timeout_sec','auth_mode','wifi_ssid','admin_user','ota_manifest_url','ota_check_days','ota_channel'].forEach(k=>{if($(k))$(k).value=c[k]??'';});
  $('api_enabled').checked=!!c.api_enabled;$('api_hmac').checked=!!c.api_hmac;
  $('api_https').value=c.api_https?'true':'false';
  $('ota_check_enabled').checked=!!c.ota_check_enabled;
  $('ota_report_header').checked=!!c.ota_report_header;
  toggleOtaDays();toggleSensorPins();toggleAuthMode();
  $('wifiPwdHint').textContent=c.wifi_password_set?'Status: wachtwoord ingesteld (verborgen).':'Status: geen wachtwoord ingesteld.';
  $('apiKeyHint').textContent=c.api_key_set?'Status: API-key ingesteld (verborgen).':'Status: geen API-key ingesteld.';
  $('hmacSecretHint').textContent=c.hmac_secret_set?'Status: HMAC-secret ingesteld (verborgen).':'Status: geen apart HMAC-secret ingesteld (verplicht voor modus Alleen HMAC-SHA256).';
  $('admHint').textContent=c.admin_password_set?'Status: admin-wachtwoord actief.':'Status: geen admin-wachtwoord ingesteld (open lokale toegang).';
  window._admSet=!!c.admin_password_set;
  updateOtaAdminUi();
  $('wifi_password').value='';$('api_key').value='';$('hmac_secret').value='';$('admin_password').value='';
}
async function saveCfg(obj){
  const r=await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(obj)});
  const d=await r.json().catch(()=>({}));
  if(r.ok){
    const txt=d.message||'Instellingen opgeslagen';
    showToast(txt,'ok',5000);
    try{sessionStorage.setItem('otn_toast',JSON.stringify({t:txt,cls:'ok'}));sessionStorage.setItem('otn_tab',_curTab);}catch{}
    setTimeout(()=>location.reload(),1200);
  }else showToast(d.error||'Opslaan mislukt','bad',6000);
}
function saveApi(){saveCfg({
  device_name:val('device_name'),device_id:val('device_id'),sensor_type:val('sensor_type'),
  onewire_pin:Number(val('onewire_pin')),i2c_sda_pin:Number(val('i2c_sda_pin')),i2c_scl_pin:Number(val('i2c_scl_pin')),
  interval_sec:Number(val('interval_sec')),api_enabled:$('api_enabled').checked,
  api_https:$('api_https').value==='true',api_port:Number(val('api_port')),
  api_host:val('api_host'),api_path:val('api_path'),timeout_sec:Number(val('timeout_sec')),
  api_key:val('api_key'),hmac_secret:val('hmac_secret'),auth_mode:val('auth_mode'),api_hmac:$('api_hmac').checked
});}
function saveOta(){saveCfg({
  ota_check_enabled:$('ota_check_enabled').checked,
  ota_check_days:Number(val('ota_check_days')),
  ota_channel:val('ota_channel'),
  ota_manifest_url:val('ota_manifest_url'),
  ota_report_header:$('ota_report_header').checked
});}
async function doPost(url,okMsg){
  const r=await fetch(url,{method:'POST'});const d=await r.json().catch(()=>({}));
  msg(r.ok?(d.message||okMsg):(d.error||'Actie mislukt'),r.ok?'ok':'bad');loadStatus();
}
async function runTestSend(){
  const r=await fetch('/api/test-send',{method:'POST'});
  const d=await r.json().catch(()=>({}));
  if(!r.ok){msg(d.error||'Testverzending starten mislukt','bad');return;}
  showToast('Testverzending gestart...','info',15000);
  for(let i=0;i<45;i++){
    await new Promise(res=>setTimeout(res,800));
    try{
      const sr=await fetch('/api/test-send/status');
      if(!sr.ok)continue;
      const s=await sr.json();
      if(!s.pending&&s.done){
        msg(s.message||(s.ok?'Testverzending geslaagd':'Testverzending mislukt'),s.ok?'ok':'bad');
        loadStatus();
        return;
      }
    }catch{}
  }
  showToast('Geen resultaat ontvangen; controleer de log op Systeem.','bad',6000);
  loadStatus();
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
  if(!r.ok){$('updOut').textContent=d.error||'Controle mislukt';return;}
  $('updOut').textContent=`Huidig: ${d.current_version} • Laatste (${d.channel}): ${d.latest_version||'-'} — ${d.message||''}`;
  loadStatus();
}
async function installOta(){
  if(!confirm('Nieuwe firmware downloaden (HTTPS + SHA-256) en installeren? Het apparaat herstart daarna automatisch.'))return;
  msg('Firmware wordt gedownload en geïnstalleerd, even geduld...','info');
  const r=await fetch('/api/ota/install',{method:'POST'});const d=await r.json().catch(()=>({}));
  msg(r.ok?(d.message||'Update voltooid; herstart...'):(d.error||'Installatie mislukt'),r.ok?'ok':'bad');
}
function uploadOta(e){
  e.preventDefault();const f=$('otaFile').files[0];if(!f)return false;
  const fd=new FormData();fd.append('firmware',f);const xhr=new XMLHttpRequest();
  xhr.open('POST','/api/ota/upload',true);
  xhr.upload.onprogress=p=>{if(p.lengthComputable)$('otaPct').textContent='Upload: '+Math.round(p.loaded/p.total*100)+'%';};
  xhr.onload=()=>{if(xhr.status===200){msg('OTA gelukt! Apparaat herstart...','ok');}else msg('OTA mislukt: '+xhr.responseText,'bad');};
  xhr.send(fd);return false;
}
function toggleSetupPwd(){
  const t=$('setup_show_pwd').checked?'text':'password';
  $('setup_pwd').type=t;$('setup_pwd2').type=t;
}
async function scanSetupWifi(){
  $('setupScanList').innerHTML='<div class="hint">Scannen...</div>';
  const r=await fetch('/api/wifi/scan');if(!r.ok){$('setupScanList').textContent='Scan mislukt';return;}
  const arr=await r.json();const box=$('setupScanList');box.innerHTML='';
  arr.forEach(n=>{const b=document.createElement('button');b.className='btn sec';b.style.fontSize='.8rem';
    b.type='button';b.textContent=`${n.ssid} (${n.rssi} dBm)`;b.onclick=()=>{$('setup_ssid').value=n.ssid;};box.appendChild(b);});
}
async function submitSetup(){
  const p1=val('setup_pwd'),p2=val('setup_pwd2');
  if(p1.length<8){msg('Kies een beheerwachtwoord van minimaal 8 tekens.','bad');return;}
  if(p1!==p2){msg('De twee wachtwoorden zijn niet gelijk.','bad');return;}
  const body={admin_password:p1};
  const ssid=val('setup_ssid').trim();
  if(ssid){body.wifi_ssid=ssid;body.wifi_password=val('setup_wifi_pwd');}
  const r=await fetch('/api/setup',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});
  const d=await r.json().catch(()=>({}));
  if(r.ok){
    msg(d.message||'Opgeslagen! Log nu in als admin.','ok');
    $('btnSetupReload').classList.remove('hide');
  }else{
    msg(d.error||'Opslaan mislukt','bad');
  }
}
async function initApp(){
  try{
    const r=await fetch('/api/setup/status');
    if(r.ok){
      const s=await r.json();
      $('hdrName').textContent=s.device_name||'OpenTempNode';
      $('hdrMeta').textContent=`${s.hardware_type||''} • ${s.firmware_version||''}`;
      if(s.needs_admin_password){
        $('hdrBadge').textContent='Instellen';
        $('hdrBadge').className='badge b-warn';
        $('tabs').classList.add('hide');
        document.querySelectorAll('main section').forEach(sec=>sec.classList.add('hide'));
        $('tab-setup').classList.remove('hide');
        $('setupWifiHint').textContent=s.needs_wifi
          ?'Kies hier meteen jouw lokale WiFi-netwerk (dan hoef je dat maar één keer in te vullen).'
          :`Jouw huidige WiFi-netwerk (${s.wifi_ssid||'ingesteld'}) blijft behouden. Vul alleen iets in als je wilt wisselen.`;
        return;
      }
    }
  }catch{}
  try{
    const savedTab=(location.hash||'').replace('#','')||sessionStorage.getItem('otn_tab')||'';
    if(savedTab){selectTab(savedTab);sessionStorage.removeItem('otn_tab');}
    const pendingToast=sessionStorage.getItem('otn_toast');
    if(pendingToast){
      sessionStorage.removeItem('otn_toast');
      const pt=JSON.parse(pendingToast);
      if(pt&&pt.t)showToast(pt.t,pt.cls||'ok',4500);
    }
  }catch{}
  loadCfg();loadStatus();setInterval(loadStatus,10000);
}
initApp();syncThemeBtn();
if(window.matchMedia){const mq=window.matchMedia('(prefers-color-scheme:dark)');if(mq.addEventListener)mq.addEventListener('change',syncThemeBtn);}
</script>
</body>
</html>
)HTML";

}  // namespace web
}  // namespace otn
