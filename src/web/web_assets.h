#pragma once

#include <Arduino.h>

namespace otn {
namespace web {

// Readable source of truth for the embedded web UI.
// At firmware build time, tools/gen_web_assets.py minifies and gzip-compresses
// kIndexHtml into include/generated/web_assets_gz.h (PROGMEM).
static const char kIndexHtml[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="nl">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>OpenTempNode</title>
<link id="favicon" rel="icon" type="image/svg+xml" href="data:,">
<style>
:root{color-scheme:light;--bg:#f5f5f2;--card:#fff;--fg:#1c2220;--mut:#5c6763;--pri:#1c6758;--on:#fff;--ok:#1f6f43;--bad:#b0271d;--warn:#8a5600;--bdr:#cfd4cf;--bdr-s:#e3e6e1}
:root[data-theme=dark]{color-scheme:dark;--bg:#131615;--card:#1b1f1e;--fg:#e5e9e6;--mut:#9ba6a1;--pri:#7cc4b0;--on:#10201b;--ok:#79c795;--bad:#f0938a;--warn:#e2b25f;--bdr:#3b4340;--bdr-s:#292f2d}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.5 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
.hide{display:none!important}
a,.lnk{color:var(--pri);text-underline-offset:2px}
header,main,footer{max-width:900px;margin:0 auto;padding:0 20px}
header{display:flex;align-items:center;gap:16px;padding-top:18px}
header>div{flex:1;min-width:0}
h1{margin:0;font-size:1.3rem;font-weight:650;overflow-wrap:anywhere;line-height:1.25}
#hdrMeta{font-size:.82rem;color:var(--mut)}
#hdrMeta.warn{color:var(--warn)}#hdrMeta.bad{color:var(--bad)}
#btnTheme{background:none;border:0;padding:9px;margin-right:-9px;color:var(--mut);cursor:pointer;line-height:0}
#btnTheme svg,.back svg{width:18px;height:18px;fill:none;stroke:currentColor;stroke-width:2;stroke-linecap:round;stroke-linejoin:round}
nav{display:flex;gap:24px;margin:12px auto 0;width:calc(100% - 40px);max-width:860px;padding:0;border-bottom:1px solid var(--bdr)}
nav a{padding:9px 0;margin-bottom:-1px;border-bottom:2px solid transparent;color:var(--mut);text-decoration:none;font-weight:550}
nav a:hover{color:var(--fg)}
nav a[aria-current]{color:var(--fg);border-color:var(--pri)}
main{padding-top:24px;padding-bottom:40px}
h2{margin:0 0 12px;font-size:1.12rem;font-weight:650}
h3{margin:0 0 6px;font-size:.98rem;font-weight:650}
p{margin:0 0 12px}
.box{background:var(--card);border:1px solid var(--bdr-s);border-radius:6px;padding:20px;margin-bottom:20px}
.box>:last-child{margin-bottom:0}
.part{margin-top:22px;padding-top:18px;border-top:1px solid var(--bdr-s)}
.hint{font-size:.85rem;color:var(--mut);margin:4px 0 0}
.note{border-left:3px solid var(--warn);padding:2px 0 2px 12px;margin:12px 0;font-size:.9rem}
.note.ok{border-color:var(--ok)}
.info{background:var(--card);border:1px solid var(--bdr);border-left:4px solid var(--pri);border-radius:4px;padding:12px 14px;margin-bottom:20px}
.info.bad{border-left-color:var(--bad)}.info.ok{border-left-color:var(--ok)}
.info .btn{margin:8px 8px 0 0}
.now{display:flex;flex-wrap:wrap;align-items:flex-end;gap:8px 44px;margin-bottom:22px}
.now strong{display:block;font-size:3.3rem;font-weight:500;line-height:1.05;letter-spacing:-.03em;font-variant-numeric:tabular-nums}
.now .two strong{font-size:2rem}
.now span{color:var(--mut);font-size:.9rem}
.list{list-style:none;margin:0;padding:0}
.list li{display:grid;grid-template-columns:22px 82px 1fr;gap:0 8px;padding:11px 0;border-top:1px solid var(--bdr-s)}
.list li:first-child{border-top:0;padding-top:0}
.list li:last-child{padding-bottom:0}
.list b{font-weight:600}
.list small{display:block;font-size:.85rem;color:var(--mut)}
.mark{font-weight:700;color:var(--mut)}
.mark.ok{color:var(--ok)}.mark.warn{color:var(--warn)}.mark.bad{color:var(--bad)}
.acts{display:flex;flex-wrap:wrap;gap:10px;margin-top:16px;align-items:center}
.btn{font:inherit;font-size:.92rem;font-weight:550;padding:8px 15px;min-height:40px;border:1px solid var(--bdr);border-radius:5px;background:var(--card);color:var(--fg);cursor:pointer}
.btn:hover:not(:disabled){border-color:var(--mut)}
.btn.pri{background:var(--pri);border-color:var(--pri);color:var(--on)}
.btn.pri:hover:not(:disabled){filter:brightness(1.1)}
.btn.bad{color:var(--bad)}
.btn:disabled{opacity:.45;cursor:default}
.lnk{font:inherit;font-size:.85rem;background:none;border:0;padding:0;text-decoration:underline;cursor:pointer}
:focus-visible{outline:2px solid var(--pri);outline-offset:2px}
label.f{display:block;margin:14px 0 4px;font-size:.9rem;font-weight:550}
input,select{font:inherit;width:100%;max-width:440px;min-height:42px;padding:8px 10px;border:1px solid var(--bdr);border-radius:5px;background:var(--bg);color:var(--fg)}
input[type=number]{max-width:130px}
input[type=file]{padding:7px}
input[type=checkbox]{width:18px;height:18px;min-height:0;margin:2px 10px 0 0;flex:none;accent-color:var(--pri)}
.chk{display:flex;margin:14px 0 0;font-weight:550}
.chk+.hint,.chk+.hint~.hint{margin-left:28px}
.sub{margin-left:28px}
.row{display:flex;flex-wrap:wrap;gap:0 16px}
details{margin-top:20px;padding-top:14px;border-top:1px solid var(--bdr-s)}
summary{cursor:pointer;font-weight:550;color:var(--mut)}
.save{display:flex;flex-wrap:wrap;align-items:center;gap:10px 14px;margin-top:22px;padding-top:16px;border-top:1px solid var(--bdr-s)}
.set{display:grid;grid-template-columns:230px minmax(0,1fr);gap:28px;align-items:start}
.menu a{display:block;padding:10px 12px;border-left:3px solid transparent;color:inherit;text-decoration:none}
.menu a:hover{background:var(--card)}
.menu a[aria-current]{border-color:var(--pri);background:var(--card)}
.menu b{font-weight:600}
.menu small{display:block;color:var(--mut);overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.menu .dirty b::after{content:" (niet opgeslagen)";font-weight:400;font-size:.82rem;color:var(--warn)}
.back{display:none;align-items:center;gap:4px;margin-bottom:14px}
table{border-collapse:collapse;width:100%;font-size:.9rem}
td{padding:6px 0;border-top:1px solid var(--bdr-s);vertical-align:top;overflow-wrap:anywhere}
tr:first-child td{border-top:0}
td:first-child{width:42%;padding-right:12px;color:var(--mut)}
.wire td:first-child{width:auto;color:inherit}
.wire i{display:inline-block;width:22px;height:4px;border-radius:2px;margin-right:9px;vertical-align:middle}
pre{margin:0;padding:12px;max-height:280px;overflow:auto;background:var(--bg);border:1px solid var(--bdr-s);border-radius:5px;font:12px/1.55 ui-monospace,Consolas,monospace;white-space:pre-wrap;overflow-wrap:anywhere}
code{font:.92em ui-monospace,Consolas,monospace}
.nets{display:flex;flex-wrap:wrap;gap:8px;margin-top:10px}
#msg{position:fixed;left:50%;bottom:20px;transform:translateX(-50%);width:max-content;max-width:min(560px,calc(100vw - 32px));padding:12px 16px;border-radius:5px;background:#1c2220;color:#fff;border-left:5px solid #7cc4b0;box-shadow:0 4px 18px rgba(0,0,0,.28);z-index:9;cursor:pointer}
#msg.bad{border-color:#f0685c}
.h-head{display:flex;flex-wrap:wrap;justify-content:space-between;gap:8px;margin-bottom:12px}
.h-head h2{margin:0}
.seg{display:inline-flex;border:1px solid var(--bdr);border-radius:5px;overflow:hidden;margin:0 8px 0 0}
.seg button{font:inherit;font-size:.85rem;border:0;padding:5px 11px;background:none;color:var(--mut);cursor:pointer}
.seg button[aria-pressed=true]{background:var(--bdr-s);color:var(--fg)}
.plot{position:relative;height:200px;touch-action:pan-y}
.plot svg{display:block;width:100%;height:100%;overflow:visible}
.plot text{font-size:11.5px;fill:var(--mut);font-variant-numeric:tabular-nums}
.h-tip{position:absolute;top:0;padding:4px 9px;border:1px solid var(--bdr);border-radius:4px;background:var(--card);font-size:.8rem;color:var(--mut);white-space:nowrap;pointer-events:none}
.h-tip strong{display:block;font-size:.95rem;color:var(--fg)}
.h-foot{display:flex;flex-wrap:wrap;justify-content:space-between;gap:4px 14px;margin-top:10px;font-size:.87rem;color:var(--mut);font-variant-numeric:tabular-nums}
.h-foot b{color:var(--fg);font-weight:550}
.h-foot span span{margin-right:12px;white-space:nowrap}
footer{padding-bottom:28px;font-size:.82rem;color:var(--mut)}
@media(max-width:720px){
header,main,footer{padding-left:16px;padding-right:16px}
nav{width:calc(100% - 32px);gap:0 18px;flex-wrap:wrap}
.box{padding:16px}
.set{display:block}
.set .menu a{border-left:0;border-top:1px solid var(--bdr-s);padding:13px 4px;background:none}
.set .menu a:first-child{border-top:0}
.set.in .menu,.set:not(.in) .pages{display:none}
.set.in .back{display:inline-flex}
.list li{grid-template-columns:20px 62px 1fr}
input,select{max-width:none;font-size:16px}
}
</style>
<script>
// Light or dark follows the system until someone chooses
{let t=null;try{t=localStorage.getItem('otn_theme');}catch{}
const mq=matchMedia('(prefers-color-scheme:dark)'),set=()=>{document.documentElement.dataset.theme=t||(mq.matches?'dark':'light');};
set();mq.addEventListener('change',set);
window.toggleTheme=()=>{t=document.documentElement.dataset.theme==='dark'?'light':'dark';set();try{localStorage.setItem('otn_theme',t);}catch{}};}
</script>
</head>
<body>
<header>
  <div><h1 id="hdrName">OpenTempNode</h1><span id="hdrMeta">Laden...</span></div>
  <button id="btnTheme" type="button" aria-label="Licht of donker" title="Licht of donker" onclick="toggleTheme()"><svg viewBox="0 0 24 24" aria-hidden="true"><circle cx="12" cy="12" r="9"/><path d="M12 3v18a9 9 0 0 0 0-18z" fill="currentColor"/></svg></button>
</header>
<nav id="tabs" class="hide"><a href="#overzicht">Overzicht</a><a href="#instellingen">Instellingen</a><a href="#onderhoud">Onderhoud</a></nav>
<main>
<div id="offline" class="info bad hide" role="alert"></div>
<div id="netInfo" class="info hide"><span id="netInfoTxt"></span><div><button id="btnForceWifi" class="btn hide" type="button" onclick="forceWifi()">Toch opslaan</button><button id="btnCloseTest" class="btn hide" type="button" onclick="closeTest(_last.wifi_test_id);renderNet(_last)">Sluiten</button></div></div>

<section id="p-setup" class="hide">
<div class="box">
<h2>Dit bordje instellen</h2>
<p>Drie dingen, daarna controleert het bordje zichzelf.</p>
<p id="setupSensor" class="note hide"></p>
<label class="f" for="setup_name">1. Hoe heet dit bordje?</label>
<input id="setup_name" maxlength="64" autocomplete="off" placeholder="Bijvoorbeeld AED Dorpshuis">
<p class="hint">Een naam of plek waaraan je het herkent, ook in je router.</p>
<div class="part">
<h3>2. Op welke WiFi?</h3>
<p id="setupWifiHint" class="hint hide"></p>
<div class="acts" style="margin-top:8px"><button class="btn" type="button" onclick="scanInto('setupNets','setup_ssid','setup_wifi_pwd')">Netwerken zoeken</button></div>
<div id="setupNets" class="nets"></div>
<label class="f" for="setup_ssid">Naam van het netwerk</label>
<input id="setup_ssid" maxlength="32" autocomplete="off">
<label class="f" for="setup_wifi_pwd">WiFi-wachtwoord</label>
<input id="setup_wifi_pwd" type="password" maxlength="64" autocomplete="off" placeholder="Leeg bij een open netwerk">
</div>
<div class="part">
<h3>3. Beheerwachtwoord</h3>
<p class="hint">Hiermee log je later in, met gebruikersnaam <code>admin</code>. Minstens 8 tekens.</p>
<label class="f" for="setup_pwd">Wachtwoord</label>
<input id="setup_pwd" type="password" maxlength="64" autocomplete="new-password">
<label class="f" for="setup_pwd2">Nog een keer</label>
<input id="setup_pwd2" type="password" maxlength="64" autocomplete="new-password">
<label class="chk"><input type="checkbox" id="setup_show" onchange="['setup_pwd','setup_pwd2','setup_wifi_pwd'].forEach(i=>$(i).type=this.checked?'text':'password')">Wachtwoorden tonen</label>
</div>
<div class="save"><button id="btnSetup" class="btn pri" type="button" onclick="submitSetup()">Opslaan</button><button id="btnSetupNext" class="btn pri hide" type="button" onclick="location.hash='controle';location.reload()">Inloggen en controleren</button></div>
<p id="setupDone" class="note hide"></p>
</div>
</section>

<section id="p-overzicht" class="hide">
<div id="updBanner" class="info hide"><span id="updBannerTxt"></span> <a href="#onderhoud">Bekijken</a></div>
<div class="now">
<div><span id="sTempLbl">Temperatuur</span><strong id="sTemp">-</strong><span id="sWhen"></span><br><span id="sNext"></span></div>
<div class="two"><span id="sSecondLbl"></span><strong id="sSecond"></strong></div>
</div>
<div class="box"><ul class="list" id="chain"></ul></div>
<div class="box">
<div class="h-head"><h2 id="hTitle">Verloop</h2><div><span id="hWhat" class="seg hide" role="group" aria-label="Meetwaarde"><button type="button" onclick="setHist('what',0)">Temperatuur</button><button type="button" id="hSecond" onclick="setHist('what',1)">-</button></span><span id="hSpan" class="seg hide" role="group" aria-label="Periode"><button type="button" onclick="setHist('span',0)">24 uur</button><button type="button" onclick="setHist('span',1)">7 dagen</button></span></div></div>
<p id="hEmpty" class="hint">Het verloop verschijnt hier na de eerste metingen.</p>
<div id="hPlot" class="plot hide" tabindex="0" role="img"></div>
<div id="hFoot" class="h-foot hide"><span id="hStat"></span></div>
</div>
<div class="acts"><button class="btn" type="button" onclick="doPost('/api/sensor/read')">Nu meten</button><a class="btn" style="text-decoration:none" href="#controle">Installatie controleren</a></div>
</section>

<section id="p-controle" class="hide">
<div class="box">
<h2>Installatiecontrole</h2>
<ul class="list" id="checks"></ul>
<p id="checkEnd" class="part hide" role="status"></p>
<div class="acts"><button id="btnCheck" class="btn pri" type="button" onclick="runCheck()">Opnieuw controleren</button><a class="btn" style="text-decoration:none" href="#overzicht">Naar het overzicht</a></div>
</div>
</section>

<section id="p-instellingen" class="hide">
<div class="set" id="set">
<div class="menu" id="menu">
<a href="#instellingen/bordje"><b>Bordje</b><small></small></a>
<a href="#instellingen/sensor"><b>Sensor</b><small></small></a>
<a href="#instellingen/wifi"><b>WiFi</b><small></small></a>
<a href="#instellingen/server"><b>Server</b><small></small></a>
<a href="#instellingen/toegang"><b>Toegang</b><small></small></a>
</div>
<div class="pages">
<a class="back" href="#instellingen"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M15 5l-7 7 7 7"/></svg>Alle instellingen</a>

<form class="box" id="s-bordje">
<h2>Bordje</h2>
<label class="f" for="device_name">Naam</label>
<input id="device_name" data-c maxlength="64">
<p class="hint">Staat bovenaan deze pagina en in de apparatenlijst van je router.</p>
<div data-has="mdns_supported">
<label class="chk"><input type="checkbox" id="mdns_enabled" data-c>Bereikbaar op naam</label>
<p class="hint"><span id="mdnsNow"></span> Handig als het IP-adres wisselt. De naam is zichtbaar op je eigen netwerk.</p>
</div>
<div class="part">
<h3>Lampje</h3>
<label class="chk"><input type="checkbox" id="led_enabled" data-c>Het lampje op het bordje gebruiken</label>
<p class="hint">Wie bij het bordje staat, ziet zo of het werkt. Tijdens een meting brandt het een seconde.</p>
<div class="sub" data-if="led_enabled">
<table style="margin-top:10px"><tr><td>Heel kort, elke 5 s</td><td>Alles werkt</td></tr><tr><td>2 keer</td><td>Geen WiFi</td></tr><tr><td>3 keer</td><td>Server niet bereikt</td></tr><tr><td>4 keer</td><td>Sensor geeft geen meting</td></tr><tr><td>Rustig aan en uit</td><td>WiFi nog niet ingesteld</td></tr></table>
<label class="f" for="led_pin">Pin van het lampje (GPIO)</label>
<input id="led_pin" data-c type="number" min="0" max="48" required>
<p class="hint">Meestal 2. ESP32-S3: 48, of 38 op nieuwere bordjes. Niet elk bordje heeft een lampje.</p>
</div>
</div>
<details><summary>Geavanceerd</summary>
<label class="f" for="device_id">Apparaat-ID</label>
<input id="device_id" data-c maxlength="48">
<p class="hint">Hieraan herkent je server dit bordje. Standaard het chipnummer; wijzig het alleen om een ander bordje te vervangen.</p>
<div class="acts"><button class="btn" type="button" onclick="doPost('/api/find')">Zoek dit bordje</button></div>
<p class="hint">Het lampje knippert dan een minuut snel, ook als het lampje uit staat.</p>
</details>
<div class="save"><button class="btn pri" type="submit">Opslaan</button></div>
</form>

<form class="box" id="s-sensor">
<h2>Sensor</h2>
<p class="hint">Welke sensor eraan zit en hoe vaak hij meet.</p>
<label class="f" for="sensor_type">Soort</label>
<select id="sensor_type" data-c><option value="ds18b20">DS18B20 (temperatuur)</option><option value="dht22">DHT22 / AM2302 (temperatuur en vocht)</option><option value="bmp280">BMP280 / BME280 (temperatuur en luchtdruk, BME280 ook vocht)</option></select>
<label class="f" for="interval_sec">Meten elke (minuten)</label>
<input id="interval_sec" data-c data-mul="60" type="number" min="0.5" max="1440" step="any" required>
<div class="part">
<h3>Aansluiten</h3>
<table class="wire" id="wires"></table>
<p id="wireNote" class="hint"></p>
<div data-if="sensor_type!bmp280"><label class="f" for="onewire_pin">Datapin (GPIO)</label><input id="onewire_pin" data-c type="number" min="0" max="48" required></div>
<div class="row" data-if="sensor_type=bmp280"><div><label class="f" for="i2c_sda_pin">SDA-pin (GPIO)</label><input id="i2c_sda_pin" data-c type="number" min="0" max="48" required></div><div><label class="f" for="i2c_scl_pin">SCL-pin (GPIO)</label><input id="i2c_scl_pin" data-c type="number" min="0" max="48" required></div></div>
<p id="pinNote" class="hint"></p>
</div>
<div class="part" data-if="sensor_type=ds18b20">
<h3>Tweede sensor</h3>
<p>Sensor 1: <code id="sensor1Id">-</code></p>
<label class="f" for="sensor2_id">Sensor 2, een extra DS18B20 op dezelfde draden</label>
<select id="sensor2_id" data-c><option value="">Geen</option></select>
<p class="hint" id="secondNote"></p>
</div>
<details><summary>Metingen bijstellen</summary>
<p class="hint">Wordt bij elke meting opgeteld. <span id="calNow"></span></p>
<div class="row"><div><label class="f" for="temp_offset_c">Temperatuur (&deg;C)</label><input id="temp_offset_c" data-c type="number" min="-10" max="10" step="0.1" required></div>
<div data-if="sensor_type!ds18b20"><label class="f" for="hum_offset_pct">Vocht (%)</label><input id="hum_offset_pct" data-c type="number" min="-20" max="20" step="0.1" required></div>
<div data-if="sensor_type=bmp280"><label class="f" for="pres_offset_hpa">Luchtdruk (hPa)</label><input id="pres_offset_hpa" data-c type="number" min="-50" max="50" step="0.1" required></div></div>
</details>
<div class="save"><button class="btn pri" type="submit">Opslaan</button></div>
</form>

<form class="box" id="s-wifi">
<h2>WiFi</h2>
<p class="hint">Via dit netwerk verstuurt het bordje zijn metingen.</p>
<div class="acts"><button class="btn" type="button" onclick="scanInto('nets')">Netwerken zoeken</button></div>
<div id="nets" class="nets"></div>
<div id="netPick" class="info hide" style="margin:12px 0 0"></div>
<label class="f" for="wifi_ssid">Naam van het netwerk</label>
<input id="wifi_ssid" data-c maxlength="32" autocomplete="off">
<label class="f" for="wifi_password">Wachtwoord</label>
<input id="wifi_password" data-c type="password" maxlength="64" autocomplete="off">
<p class="hint" data-secret="wifi_password"></p>
<div><label class="chk"><input type="checkbox" data-show="wifi_password">Wachtwoord tonen</label></div>
<p class="hint">Een ander netwerk wordt eerst geprobeerd. Lukt het niet, dan komt het bordje hier terug.</p>
<div class="part">
<h3>Reservenetwerk</h3>
<label class="chk"><input type="checkbox" id="wifi2_enabled" data-c>Overstappen als het gewone netwerk wegvalt</label>
<p class="hint">Het bordje kijkt na 10 minuten, en daarna steeds minder vaak, of het gewone netwerk terug is.</p>
<div class="sub" data-if="wifi2_enabled">
<label class="f" for="wifi2_ssid">Naam van het reservenetwerk</label>
<input id="wifi2_ssid" data-c maxlength="32" autocomplete="off">
<label class="f" for="wifi2_password">Wachtwoord</label>
<input id="wifi2_password" data-c type="password" maxlength="64" autocomplete="off">
<p class="hint" data-secret="wifi2_password"></p>
<div><label class="chk"><input type="checkbox" data-show="wifi2_password">Wachtwoord tonen</label></div>
<p class="hint">Deze gegevens worden niet getest. Zet je router een keer uit om te zien of het werkt.</p>
</div>
</div>
<details><summary>Geavanceerd</summary>
<label class="chk"><input type="checkbox" id="dns_external" data-c>Eigen DNS-servers in plaats van die van de router</label>
<p class="hint">Namen die alleen je router kent werken dan niet meer. Deze pagina blijft altijd bereikbaar.</p>
<div class="row sub" data-if="dns_external"><div><label class="f" for="dns_server_1">DNS-server 1</label><input id="dns_server_1" data-c maxlength="15" inputmode="decimal" placeholder="9.9.9.9"></div><div><label class="f" for="dns_server_2">DNS-server 2</label><input id="dns_server_2" data-c maxlength="15" inputmode="decimal" placeholder="Mag leeg blijven"></div></div>
<div data-has="wifi_tx_power_supported"><label class="f" for="wifi_tx_power">Zendvermogen</label>
<select id="wifi_tx_power" data-c data-num><option value="0">Maximaal (standaard)</option><option value="17">17 dBm</option><option value="15">15 dBm</option><option value="13">13 dBm (bij een zwakke adapter)</option><option value="11">11 dBm</option><option value="8">8,5 dBm (dicht bij de router)</option></select>
<p class="hint">Lager helpt als het bordje herstart tijdens het verzenden.</p></div>
</details>
<div class="save"><button class="btn pri" type="submit">Opslaan</button></div>
</form>

<form class="box" id="s-server">
<h2>Server</h2>
<p class="hint">Waar je metingen naartoe gaan, bijvoorbeeld je eigen portal.</p>
<label class="chk"><input type="checkbox" id="api_enabled" data-c>Metingen naar een server sturen</label>
<div data-if="api_enabled">
<label class="f" for="api_host">Adres</label>
<input id="api_host" data-c maxlength="300" placeholder="meting.voorbeeld.nl" autocomplete="off" onchange="splitUrl()">
<p class="hint">Je mag hier ook het volledige webadres plakken.</p>
<label class="f" for="api_path">Pad</label>
<input id="api_path" data-c maxlength="128">
<div class="row"><div><label class="f" for="api_https">Verbinding</label><select id="api_https" data-c data-bool onchange="$('api_port').value=this.value==='true'?443:80"><option value="true">HTTPS (beveiligd)</option><option value="false">HTTP (alleen eigen netwerk)</option></select></div><div><label class="f" for="api_port">Poort</label><input id="api_port" data-c type="number" min="1" max="65535" required></div></div>
<p class="note" data-if="api_https=false">Zonder HTTPS gaat de sleutel onversleuteld over het netwerk, en werken verzoeken van de server niet.</p>
<label class="f" for="api_key">Sleutel (API-key)</label>
<input id="api_key" data-c type="password" maxlength="128" autocomplete="off">
<p class="hint" data-secret="api_key"></p>
<div class="part">
<h3>Extra voor je portal</h3>
<p class="hint">Voor een server die ze verwerkt. <a href="https://github.com/Laav/OpenTempNode/blob/main/docs/portal-koppeling.md" target="_blank" rel="noopener">Beschrijving voor de server</a></p>
<label class="chk"><input type="checkbox" id="buffer_enabled" data-c>Metingen bewaren bij een storing en later nazenden</label>
<p class="hint">Bij stroomuitval gaan ze verloren.</p>
<label class="chk"><input type="checkbox" id="health_enabled" data-c>Gezondheid meesturen</label>
<p class="hint">Geheugen, herstarts en storingen. Ook een bericht als de sensor stuk is. <span data-acc="1"></span></p>
<label class="chk"><input type="checkbox" id="portal_config_enabled" data-c>Instellingen en herstart vanuit de server toestaan</label>
<p class="hint">Je server kan dan het meetinterval wijzigen en het bordje herstarten, alleen via HTTPS. WiFi, wachtwoorden en sleutels blijven buiten bereik. <span data-acc="2"></span></p>
<div data-has="hw_rollback"><label class="chk"><input type="checkbox" id="portal_updates_enabled" data-c>Updates uitvoeren die de server klaarzet</label>
<p class="hint"><b>Aan:</b> kies je in je portal een update voor dit bordje, dan installeert het die zelf na de volgende meting. Het meet dan een paar minuten niet, herstart en meldt de uitslag aan je portal. Je instellingen blijven bewaard.</p>
<p class="hint"><b>Uit:</b> een update uit de portal wordt genegeerd. Je installeert alleen zelf, bij Onderhoud.</p>
<p class="hint">Het bordje kiest nooit zelf een update. Het accepteert alleen een nieuwere, ondertekende versie uit zijn eigen updatekanaal. Start die niet goed, dan gaat het terug naar de vorige. <span data-acc="4"></span></p></div>
</div>
<details><summary>Geavanceerd</summary>
<label class="f" for="auth_mode">Aanmelden bij de server</label>
<select id="auth_mode" data-c><option value="bearer">Met de sleutel (standaard)</option><option value="hmac_only">Alleen met een handtekening (HMAC)</option></select>
<label class="chk" data-if="auth_mode=bearer"><input type="checkbox" id="api_hmac" data-c>Ook een handtekening meesturen</label>
<label class="f" for="hmac_secret">Geheim voor de handtekening</label>
<input id="hmac_secret" data-c type="password" maxlength="128" autocomplete="off">
<p class="hint" data-secret="hmac_secret"></p>
<label class="f" for="timeout_sec">Wachten op antwoord (seconden)</label>
<input id="timeout_sec" data-c type="number" min="3" max="60" required>
<label class="chk"><input type="checkbox" id="ota_report_header" data-c>Melden dat er een update is (<code>X-Update-Available</code>)</label>
</details>
</div>
<div class="save"><button class="btn pri" type="submit">Opslaan</button><button class="btn" type="button" data-if="api_enabled" onclick="testSend()">Testmeting sturen</button></div>
</form>

<form class="box" id="s-toegang">
<h2>Toegang</h2>
<label class="f" for="admin_user">Gebruikersnaam</label>
<input id="admin_user" data-c maxlength="32" autocomplete="username" required>
<label class="f" for="admin_password">Nieuw wachtwoord</label>
<input id="admin_password" data-c type="password" maxlength="64" autocomplete="new-password" placeholder="Leeg laten om het te houden">
<p class="hint">Vergeten? Dan helpt alleen opnieuw installeren via USB, met <em>Erase device</em> op de flasherpagina.</p>
<div class="save"><button class="btn pri" type="submit">Opslaan</button></div>
</form>
</div>
</div>
</section>

<section id="p-onderhoud" class="hide">
<form class="box" id="s-update">
<h2>Firmware</h2>
<table><tr><td>Ge&iuml;nstalleerd</td><td id="mCurFw">-</td></tr><tr><td>Update</td><td id="mOta">-</td></tr></table>
<div class="acts"><button class="btn pri hide" type="button" id="btnInstallOta" onclick="installOta()">Installeer update</button><button class="btn" type="button" onclick="checkUpdate()">Nu controleren</button></div>
<p data-has="!ota_supported" class="note">Dit bordje heeft te weinig geheugen voor updates via het netwerk. Bijwerken gaat via USB.</p>
<div class="part">
<label class="chk" style="margin-top:0"><input type="checkbox" id="ota_check_enabled" data-c>Zelf zoeken naar updates</label>
<p class="hint">Alleen melden. Installeren doe je zelf<span data-has="hw_rollback">, of vanuit je portal als dat bij Server aan staat</span>.</p>
<div class="row"><div data-if="ota_check_enabled"><label class="f" for="ota_check_days">Elke (dagen)</label><input id="ota_check_days" data-c type="number" min="1" max="93" required></div>
<div><label class="f" for="ota_channel">Kanaal</label><select id="ota_channel" data-c><option value="stable">Stabiel</option><option value="beta">B&egrave;ta (testversies)</option></select></div></div>
<details><summary>Geavanceerd</summary>
<label class="f" for="ota_manifest_url">Adres van de updates</label>
<input id="ota_manifest_url" data-c maxlength="192">
<p class="hint">Alleen wijzigen als je zelf firmware aanbiedt.</p>
</details>
<div class="save"><button class="btn pri" type="submit">Opslaan</button></div>
</div>
<details data-has="ota_supported"><summary>Zelf een bestand installeren</summary>
<p class="hint">Nodig voor dit bordje: <strong id="otaBinName">-</strong> <span id="otaLinks"></span><br>Alleen ondertekende firmware vanaf OTN-1.5.3 wordt geaccepteerd.</p>
<label class="f" for="otaFile">Bestand (.bin)</label>
<input type="file" id="otaFile" accept=".bin">
<div class="acts"><button class="btn" id="btnUploadOta" type="button" onclick="uploadOta()">Uploaden en installeren</button><span id="otaPct" class="hint" role="status"></span></div>
</details>
</form>
<div class="box">
<h2>Meldingen</h2>
<pre id="yLog">Laden...</pre>
<details id="tech"><summary>Technische gegevens</summary><table id="facts" style="margin-top:10px"></table><div id="prevLog" class="hide"><p class="hint" style="margin:14px 0 6px">Meldingen van v&oacute;&oacute;r de laatste verzending of herstart</p><pre id="yPrevLog"></pre></div></details>
<div class="acts"><button class="btn" type="button" onclick="exportDiag()">Diagnose downloaden</button></div>
<p class="hint">Dit bestand bevat geen wachtwoorden, sleutels, namen of adressen.</p>
</div>
<div class="box">
<h2>Reservekopie van de instellingen</h2>
<p class="hint">Wachtwoorden en sleutels gaan nooit mee. Bij terugzetten blijven die van dit bordje staan.</p>
<div class="acts"><button class="btn" type="button" onclick="exportConfig()">Downloaden</button></div>
<label class="f" for="cfgFile">Terugzetten (.json)</label>
<input type="file" id="cfgFile" accept=".json,application/json">
<div class="acts"><button class="btn" type="button" onclick="importConfig()">Terugzetten</button></div>
</div>
<div class="box">
<h2>Herstarten en wissen</h2>
<div class="acts"><button class="btn" type="button" onclick="if(confirm('Het bordje herstarten?'))doPost('/api/reboot')">Herstarten</button><button class="btn bad" type="button" onclick="if(confirm('Alle instellingen wissen? Het bordje begint daarna opnieuw met zijn eigen hotspot.'))doPost('/api/factory-reset')">Alles wissen</button></div>
</div>
</section>
</main>
<footer><span id="ftrVer">OpenTempNode</span> &middot; <a href="https://github.com/Laav/OpenTempNode" target="_blank" rel="noopener">Broncode en handleiding</a></footer>
<div id="msg" class="hide" role="status" aria-live="polite" onclick="this.className='hide'"></div>
<script>
const $=id=>document.getElementById(id),val=id=>$(id).value,show=(id,on)=>$(id).classList.toggle('hide',!on);
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const all=(q,root)=>[...(root||document).querySelectorAll(q)];
const _busy={};
let _last=null,_cfg={},_statusReq=null,_pollTimer=null,_fails=0,_waiting=false,_usedAt=Date.now(),_msgTimer=null,_testing=false,_fav='';
['pointerdown','keydown'].forEach(e=>addEventListener(e,()=>{_usedAt=Date.now();},{passive:true}));
// Every request ends: with an answer or with a clear error
async function api(url,opt={},ms=15000){
  const ctl=new AbortController(),t=setTimeout(()=>ctl.abort(),ms);
  try{
    const r=await fetch(url,{credentials:'same-origin',...opt,signal:ctl.signal});
    const txt=await r.text();
    let d={};try{d=JSON.parse(txt);}catch{if(r.ok)throw new Error('kapot');}
    return {ok:r.ok,status:r.status,d};
  }catch(e){
    throw new Error(e.name==='AbortError'?'Het bordje antwoordt niet op tijd. Probeer het zo opnieuw.'
      :e.message==='kapot'?'Het antwoord van het bordje is niet compleet ontvangen. Probeer het opnieuw.'
      :'Geen verbinding met het bordje. Controleer of je op hetzelfde netwerk zit.');
  }finally{clearTimeout(t);}
}
const post=(url,obj,ms)=>api(url,obj===undefined?{method:'POST'}:{method:'POST',headers:{'Content-Type':'application/json'},body:typeof obj==='string'?obj:JSON.stringify(obj)},ms);
// Runs one action at a time per key: a double click does nothing
async function once(key,fn){
  if(_busy[key])return;
  const ev=window.event,b=ev&&(ev.submitter||ev.currentTarget),btn=b&&b.tagName==='BUTTON'?b:null;
  _busy[key]=true;if(btn)btn.disabled=true;
  try{await fn();}catch(e){msg(e.message||'Actie mislukt','bad');}
  finally{_busy[key]=false;if(btn)btn.disabled=false;}
}
// 409: the device is sending a measurement. Try again for a while instead of failing.
async function whenIdle(call,note){
  for(let i=0;;i++){
    const r=await call();
    if(r.status!==409||i>=12)return r;
    if(note)note(r.d.error||'Even wachten...');
    await sleep(3000);
  }
}
function msg(t,cls='ok',ms){const m=$('msg');m.textContent=t;m.className=cls;clearTimeout(_msgTimer);_msgTimer=setTimeout(()=>{m.className='hide';},ms||(cls==='bad'?15000:6000));}
const nl=(v,d)=>Number(v).toLocaleString('nl-NL',{minimumFractionDigits:d,maximumFractionDigits:d,useGrouping:false});
const utf8Len=t=>new TextEncoder().encode(t).length;
function fmtUp(s){const d=Math.floor(s/86400),h=Math.floor(s%86400/3600),m=Math.floor(s%3600/60);return d?`${d} d ${h} u`:h?`${h} u ${m} min`:m?`${m} min`:`${s} s`;}
// How long ago something happened, whether or not the clock was known at the time
function ago(ep,up){
  const s=ep>0&&_last.server_epoch>0?_last.server_epoch-ep:up>0?_last.uptime_sec-up:-1;
  return s<0?'':s<60?'net':fmtUp(s)+' geleden';
}

// --- Pages: #overzicht, #instellingen/wifi, ... ---
const PAGES=['overzicht','controle','instellingen','onderhoud'];
function route(){
  const [p,s]=location.hash.slice(1).split('/'),page=PAGES.includes(p)?p:'overzicht',sub=$('s-'+s)&&s;
  PAGES.forEach(x=>show('p-'+x,x===page));
  all('#tabs a').forEach(a=>a.toggleAttribute('aria-current',a.hash==='#'+page));
  $('set').classList.toggle('in',!!sub);
  all('.pages form').forEach(f=>f.classList.toggle('hide',f.id!=='s-'+(sub||'bordje')));
  all('#menu a').forEach(a=>a.toggleAttribute('aria-current',a.hash==='#instellingen/'+(sub||'bordje')));
  if(page==='controle')runCheck();
}
addEventListener('hashchange',()=>{route();scrollTo(0,0);});

// --- Settings: every field with data-c has the name of the setting as its id ---
const NAMES={wifi_password:'WiFi-wachtwoord',wifi2_password:'Reservewachtwoord',api_key:'Sleutel',hmac_secret:'Geheim'};
const fields=root=>all('[data-c]',root);
// By name: a visible password is an ordinary text field
const secret=el=>/_(password|key|secret)$/.test(el.id);
function put(el){
  const v=_cfg[el.id];
  if(el.type==='checkbox')el.checked=!!v;
  else if(secret(el))el.value='';
  else el.value=v===undefined?'':el.dataset.mul?Math.round(v/el.dataset.mul*1000)/1000:String(v);
}
function get(el){
  if(el.type==='checkbox')return el.checked;
  if('bool' in el.dataset)return el.value==='true';
  if(el.type==='number'||'num' in el.dataset)return el.dataset.mul?Math.round(el.value*el.dataset.mul):Number(el.value);
  return secret(el)?el.value:el.value.trim();
}
// What differs from the device; hidden fields do not count
function changes(form){
  const out={};
  fields(form).forEach(el=>{
    if(el.closest('[data-if].hide')||(!secret(el)&&!(el.id in _cfg)))return;
    const v=get(el),old=secret(el)?'':_cfg[el.id];
    if(v!==old)out[el.id]=v;
  });
  return out;
}
function on(rule){
  const m=rule.match(/^(\w+)([=!]?)(.*)$/),el=$(m[1]);
  return !m[2]?el.checked:(el.value===m[3])===(m[2]==='=');
}
function sync(){
  all('[data-if]').forEach(e=>e.classList.toggle('hide',!on(e.dataset.if)));
  all('.pages form').forEach(f=>{
    const dirty=Object.keys(changes(f)).length>0;
    $('menu').querySelector(`[href$="${f.id.slice(2)}"]`).classList.toggle('dirty',dirty);
  });
  sensors();wiring();
}
// With `only`, just the fields that were saved are refreshed: input elsewhere on the page stays
async function loadCfg(only){
  let r;try{r=await api('/api/config');}catch{return false;}
  if(!r.ok)return false;
  _cfg=r.d;
  sensors();
  fields().forEach(el=>{if(!only||only.includes(el.id))put(el);});
  all('[data-show]').forEach(b=>{b.checked=false;reveal(b);});
  all('[data-secret]').forEach(e=>{
    const k=e.dataset.secret;e.textContent=_cfg[k+'_set']?'Ingesteld en verborgen. Leeg laten om niets te wijzigen. ':'Niet ingesteld.';
    if(!_cfg[k+'_set'])return;
    const b=document.createElement('button');b.type='button';b.className='lnk';b.textContent='Wissen';
    b.onclick=()=>{if(confirm(`${NAMES[k]} wissen?`))saveCfg({['clear_'+k]:true});};
    e.append(b);
  });
  const c=_cfg,text={bordje:c.device_name,sensor:`${(c.sensor_type||'').toUpperCase()}, elke ${fmtUp(c.interval_sec||0)}`,wifi:c.wifi_ssid||'Niet ingesteld',
    server:c.api_enabled?c.api_host:'Uit',toegang:c.admin_user};
  all('#menu a').forEach(a=>{a.lastElementChild.textContent=text[a.hash.split('/')[1]]||'';});
  sync();
  return true;
}
const reveal=b=>{$(b.dataset.show).type=b.checked?'text':'password';};
all('[data-show]').forEach(b=>b.addEventListener('change',()=>reveal(b)));
function saveCfg(obj,force){return once('save',async()=>{
  const r=await post('/api/config'+(force?'?wifi_force=1':''),obj);
  if(!r.ok)throw new Error(r.d.error||'Opslaan mislukt; de vorige instellingen blijven actief');
  msg(r.d.message||'Opgeslagen');
  // Keep the new WiFi fields on screen until the test has shown whether they work
  await loadCfg(Object.keys(obj).concat(Object.keys(NAMES).filter(k=>obj['clear_'+k])).filter(k=>!r.d.wifi_test||!/^wifi_(ssid|pass)/.test(k)));
  if(r.d.wifi_test){_testing=true;closeTest('');}
  setTimeout(poll,600);
});}
function wifiError(ssid,pwd){
  if(utf8Len(ssid)>32)return 'De WiFi-naam is te lang (maximaal 32 bytes; é of een emoji telt voor meer).';
  const n=utf8Len(pwd);
  return pwd&&!(n>=8&&n<=63)&&!/^[0-9a-f]{64}$/i.test(pwd)?'Een WiFi-wachtwoord heeft 8 tot 63 tekens. Laat het leeg bij een open netwerk.':'';
}
function saveForm(form){
  const bad=fields(form).find(el=>!el.closest('[data-if].hide')&&!el.checkValidity());
  if(bad){
    if(bad.closest('details'))bad.closest('details').open=true;
    bad.focus();
    msg(`${form.querySelector(`label[for=${bad.id}]`).textContent}: ${bad.min?`vul een getal in van ${bad.min} tot en met ${bad.max}`:'dit veld mag niet leeg zijn'}.`,'bad');
    return;
  }
  const c=changes(form);
  if(!Object.keys(c).length){msg('Er is niets gewijzigd.');return;}
  if(c.api_enabled&&!val('api_host').trim()){msg('Vul het adres van je server in.','bad');return;}
  for(const n of ['wifi','wifi2']){
    const s=n+'_ssid',p=n+'_password',ssid=val(s).trim(),pwd=val(p);
    if(!(s in c)&&!(p in c)&&!c[n+'_enabled'])continue;
    const err=wifiError(ssid,pwd)||(n==='wifi2'&&!ssid?'Vul de naam van het reservenetwerk in.':'');
    if(err){msg(err,'bad');return;}
    if(!ssid&&!confirm('WiFi uitschakelen? Het bordje is daarna alleen via zijn eigen hotspot bereikbaar.'))return;
    if(ssid&&s in c&&!pwd&&!confirm(`"${ssid}" zonder wachtwoord gebruiken? Dat kan alleen bij een open netwerk.`))return;
    if(s in c)c[p]=pwd;
  }
  saveCfg(c);
}
function forceWifi(){
  const ssid=val('wifi_ssid').trim();
  if(!confirm(`"${ssid}" opslaan zonder werkende test? Doe dit alleen als het netwerk nu niet in de buurt is. Zonder verbinding opent het bordje na een halve minuut zijn hotspot.`))return;
  saveCfg({wifi_ssid:ssid,wifi_password:val('wifi_password')},true);
}
// A pasted address fills in all the fields
function splitUrl(){
  let u;try{u=new URL(val('api_host').trim());}catch{return;}
  if(!/^https?:$/.test(u.protocol)||!u.hostname)return;
  const s=u.protocol==='https:';
  $('api_host').value=u.hostname;$('api_https').value=String(s);$('api_port').value=u.port||(s?443:80);
  if(u.pathname!=='/')$('api_path').value=u.pathname+u.search;
  sync();
}
all('form').forEach(f=>f.addEventListener('submit',e=>{e.preventDefault();saveForm(f);}));
all('form').forEach(f=>{f.noValidate=true;['input','change'].forEach(e=>f.addEventListener(e,sync));});

// --- Sensor: which wire goes where ---
const D8={16:'D0',5:'D1',4:'D2',0:'D3',2:'D4',14:'D5',12:'D6',13:'D7',15:'D8'};
const PINNOTE={'esp8266-nodemcu':'Gebruik geen GPIO6 tot en met 11.','esp32':'Gebruik geen GPIO6 tot en met 11 of 34 tot en met 39.','esp32-s3':'Gebruik geen GPIO19, 20 of 26 tot en met 37.'};
function wiring(){
  const hw=_last&&_last.hardware_type,pin=id=>{const g=val(id);return hw==='esp8266-nodemcu'&&D8[g]?`${D8[g]} (GPIO${g})`:`GPIO${g||'?'}`;};
  const R='#c8342a',Y='#d39a1a',K='#555',B='#2f6fc4',t=val('sensor_type');
  const w=t==='bmp280'?[[R,'VCC','3V3'],[K,'GND','GND'],[B,'SDA',pin('i2c_sda_pin')],[Y,'SCL',pin('i2c_scl_pin')]]
    :t==='dht22'?[[R,'+ (pootje 1)','3V3'],[Y,'out (pootje 2)',pin('onewire_pin')],[K,'− (pootje 4)','GND']]
    :[[R,'Rood','3V3'],[Y,'Geel of wit',pin('onewire_pin')],[K,'Zwart','GND']];
  $('wires').replaceChildren(...w.map(([c,a,b])=>{
    const tr=document.createElement('tr'),i=document.createElement('i');i.style.background=c;
    tr.insertCell().append(i,a);tr.insertCell().textContent=b;return tr;
  }));
  $('wireNote').textContent=t==='bmp280'?'Het adres (0x76 of 0x77) wordt vanzelf gevonden.':t==='dht22'?'Een losse sensor met 4 pootjes heeft een weerstand van 10 kΩ nodig tussen 3V3 en out.':'Plaats een weerstand van 4,7 kΩ tussen 3V3 en de datadraad. Gebruik 3V3, geen 5V.';
  $('pinNote').textContent=PINNOTE[hw]||'';
}
// Sensor 1 is the first one on the wire that was not chosen as the second
function sensors(){
  const sel=$('sensor2_id'),cur=sel.value,found=((_last&&_last.sensors_found)||'').split(' ').filter(Boolean),saved=_cfg.sensor2_id||'';
  const ids=[...new Set(found.concat(saved||[]))],now=found.find(x=>x!==saved);
  const text=x=>x+(!found.includes(x)?' (niet gevonden)':x===now?found.length>1?' (nu sensor 1, wisselt om)':' (is sensor 1)':'');
  if(sel.options.length!==ids.length+1||ids.some((x,i)=>sel.options[i+1].text!==text(x))){
    sel.replaceChildren(new Option('Geen',''),...ids.map(x=>{const o=new Option(text(x),x);o.disabled=x===now&&found.length<2;return o;}));
    sel.value=cur;if(sel.selectedIndex<0)sel.value=saved;
  }
  $('sensor1Id').textContent=found.find(x=>x!==sel.value)||'niet gevonden';
  $('secondNote').textContent=found.length>1||saved?'Weet je niet welke dit is? Kies er een, kijk op het overzicht en houd de sensor in je hand. Bij een andere keuze begint de grafiek opnieuw.'
    :'Sluit een tweede DS18B20 aan op dezelfde drie draden. Na de volgende meting kun je hem hier kiezen.';
}

// --- Status ---
function showOffline(txt){$('offline').textContent=txt;show('offline',txt);}
// At most one status request at a time; every caller gets the running one
function loadStatus(){
  return _statusReq||(_statusReq=fetchStatus().finally(()=>{_statusReq=null;}));
}
async function fetchStatus(){
  let r;
  try{r=await api('/api/status'+(Date.now()-_usedAt<60000?'?active=1':''),{},12000);}
  catch(e){
    if(++_fails>=2&&!_waiting)showOffline(_testing
      ?'Het bordje probeert het andere WiFi-netwerk en is daar misschien al. Het nieuwe adres staat in je router. Lukt het niet, dan komt het bordje hier vanzelf terug.'
      :e.message+' Deze pagina blijft het proberen; je invoer blijft staan.');
    return false;
  }
  if(!r.ok){
    if(!_waiting)showOffline(r.status===401?'Je bent niet meer ingelogd. Herlaad de pagina om opnieuw in te loggen.':(r.d.error||'Status ophalen mislukt'));
    return false;
  }
  _fails=0;showOffline('');
  renderStatus(r.d);
  return true;
}
async function poll(){
  clearTimeout(_pollTimer);
  if(!_waiting&&!document.hidden&&await loadStatus())await loadHist();
  clearTimeout(_pollTimer);
  _pollTimer=setTimeout(poll,(_fails||_testing)?3000:10000);
}
document.addEventListener('visibilitychange',()=>{if(!document.hidden&&_last)poll();});
const _reasons={2:'aanmelding verlopen',4:'te lang stil',6:'niet aangemeld',7:'niet verbonden',15:'wachtwoord geweigerd',200:'signaal van router kwijt',201:'netwerk niet gevonden',202:'aanmelden mislukt',203:'router weigert verbinding',204:'wachtwoord geweigerd',205:'verbinden mislukt'};
const _failTxt={none:'-',not_found:'netwerk niet gevonden',auth_failed:'wachtwoord geweigerd',no_ip:'geen IP-adres gekregen',timeout:'geen antwoord van de router',lost:'verbinding verbroken'};
const _phases={not_configured:'Geen WiFi ingesteld',connecting:'Verbinden',waiting_ip:'Wacht op IP-adres',connected:'Verbonden',lost:'Verbinding verbroken; opnieuw verbinden',setup_ap:'Eigen hotspot, WiFi nog niet ingesteld',fallback_ap:'Nood-hotspot actief',ap_session:'Beheer via hotspot; WiFi-pogingen wachten even',reconnecting:'Nieuwe WiFi-poging, hotspot blijft aan',testing:'Nieuwe WiFi-instellingen testen',restoring:'Vorige WiFi-instellingen herstellen'};
// Remembers which failed test the user has seen; a new test shows its own result
function closeTest(id){sessionStorage.setItem('otn_closed',id);}
function renderNet(d){
  const hot=d.reached_via==='hotspot',ip=`http://${d.ip}/`;
  let t='',cls='',force=false;
  const wasTesting=_testing;
  _testing=d.wifi_test==='running';if(_testing)closeTest('');
  if(_testing)t='De nieuwe WiFi-instellingen worden geprobeerd. Dit duurt hooguit een halve minuut...';
  else if(d.wifi_test==='failed'&&String(d.wifi_test_id)!==sessionStorage.getItem('otn_closed')&&(d.wifi_test_restored||!d.wifi_connected)){
    cls='bad';force=!!d.wifi_test_restored&&!!val('wifi_ssid')&&(val('wifi_ssid')!==(_cfg.wifi_ssid||'')||!!val('wifi_password'));
    t=`De nieuwe WiFi-instellingen werken niet: ${_failTxt[d.wifi_test_fail]||'onbekende reden'}. `+(d.wifi_test_restored?'De vorige instellingen zijn weer actief.':'Controleer naam en wachtwoord; de hotspot blijft beschikbaar.');
  }else if(d.wifi_test==='ok'&&!d.wifi_test_stored){cls='bad';t='De nieuwe WiFi-instellingen werken, maar konden niet worden opgeslagen. Na een herstart gelden de oude weer.';}
  else if(hot&&d.wifi_connected){cls='ok';t=`WiFi werkt. Verbind je telefoon of computer weer met je eigen netwerk en open ${ip}`+(d.ap_closing_sec?` De hotspot sluit over ongeveer ${d.ap_closing_sec} s.`:'');}
  else if(hot)t=d.ap_reason==='setup'?'Je beheert dit bordje via zijn eigen hotspot. Stel bij Instellingen je WiFi in.'
    :`Je beheert dit bordje via de nood-hotspot, want de WiFi is onbereikbaar (${_failTxt[d.wifi_last_fail]||'-'}).`+(d.wifi_next_retry_sec?` Volgende poging over ${d.wifi_next_retry_sec} s.`:'');
  if(wasTesting&&d.wifi_test==='ok'){msg(`WiFi werkt en is opgeslagen. Adres: ${ip}`,'ok');loadCfg(['wifi_ssid','wifi_password']);}
  $('netInfoTxt').textContent=t;$('netInfo').className='info '+cls+(t?'':' hide');
  show('btnForceWifi',force);show('btnCloseTest',cls==='bad'&&d.wifi_test_restored);
}
const signal=r=>`${r>=-65?'Goed':r>=-78?'Redelijk':'Zwak'} signaal`;
const exact=r=>`${r} dBm, ${Math.max(0,Math.min(100,2*(r+100)))}%`;
// The three links between the thermometer and the server: [mark, name, text, small text, settings page,
// exact value behind the first words of the small text]
function links(d){
  const c=_cfg,type=(d.sensor_type||'').toUpperCase();
  const sensor=!d.sensor_ok?['bad',d.has_reading||d.temp_errors?`Geen meting: ${d.sensor_status||'onbekend'}`:'Nog geen meting','Controleer de draden, de soort en de pin.','sensor']
    :['ok',`${type} meet`,d.temp_errors?`${d.temp_errors} van ${d.valid_reads+d.temp_errors} metingen mislukt`:''];
  if(d.sensor_ok&&d.sensor2_status&&d.temp2_c===undefined)sensor.splice(0,4,'warn','Tweede sensor geeft geen meting',d.sensor2_status,'sensor');
  const wifi=d.wifi_connected?[d.rssi<-78?'warn':'ok',d.wifi_spare?`Op het reservenetwerk ${c.wifi2_ssid||''}`:`Verbonden met ${c.wifi_ssid||'WiFi'}`,`${signal(d.rssi)}, ${d.ip}${d.rssi<-78?'. Hang het bordje dichter bij de router.':''}`,'',exact(d.rssi)]
    :[c.wifi_ssid?'bad':'off',c.wifi_ssid?'Niet verbonden':'Nog niet ingesteld',c.wifi_ssid?_failTxt[d.wifi_last_fail]||'':'','wifi'];
  const sent=ago(d.last_send_epoch,d.last_send_uptime),wait=d.buffer_enabled&&d.buffer_count?`${d.buffer_count} metingen wachten`:'';
  const server=!c.api_enabled?['off','Nog niet ingesteld','Metingen blijven op dit bordje.','server']
    :d.last_tx_error?['bad',d.last_tx_error,[sent&&`Laatst gelukt: ${sent}`,wait].filter(Boolean).join(', '),'server']
    :!d.ntp_synced&&d.wifi_connected?['warn','De klok loopt nog niet gelijk','Zonder juiste tijd werkt HTTPS niet. Het bordje heeft internet nodig.']
    :sent?['ok',`Laatste meting ${sent} ontvangen`,wait]:['off','Nog niets verzonden',''];
  return [['Sensor',...sensor],['WiFi',...wifi],['Server',...server]];
}
const MARK={ok:'✓',warn:'!',bad:'✕',off:'–'};
function drawLinks(box,rows){
  $(box).replaceChildren(...rows.map(([name,mark,text,small,page,tip])=>{
    const li=document.createElement('li'),m=document.createElement('span'),b=document.createElement('b'),t=document.createElement('div');
    m.className='mark '+mark;m.textContent=MARK[mark]||'…';b.textContent=name;t.textContent=text;
    if(small||page){
      const s=document.createElement('small');s.textContent=small?small+' ':'';
      if(tip){const q=document.createElement('abbr');q.title=tip;q.textContent=small.split(',')[0];s.replaceChildren(q,small.slice(q.textContent.length)+' ');}
      if(page){const a=document.createElement('a');a.href='#instellingen/'+page;a.textContent='Instellen';s.append(a);}
      t.append(s);
    }
    li.append(m,b,t);return li;
  }));
}
function renderStatus(d){
  _last=d;
  renderNet(d);
  const name=d.device_name||'OpenTempNode',chain=links(d),marks=chain.map(x=>x[1]);
  $('hdrName').textContent=name;
  const worst=marks.includes('bad')?'bad':marks.includes('warn')?'warn':'ok';
  $('hdrMeta').textContent=worst==='ok'?(marks.includes('off')?'Nog niet volledig ingesteld':'Alles werkt'):chain.find(x=>x[1]===worst).slice(0,3).filter((x,i)=>i!==1).join(': ');
  $('hdrMeta').className=worst;
  document.title=`${d.has_reading?nl(d.temp_c,1)+'° ':''}${name}`;
  const fav={ok:'1f6f43',warn:'b87400',bad:'b0271d'}[worst];
  if(fav!==_fav){_fav=fav;$('favicon').href=`data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'%3E%3Ccircle cx='8' cy='8' r='7' fill='%23${fav}'/%3E%3C/svg%3E`;}
  drawLinks('chain',chain);
  $('ftrVer').textContent=`OpenTempNode ${d.firmware_version||''}`.trim();

  $('sTempLbl').textContent=d.has_reading&&d.reading_stale?'Laatste meting (verouderd)':'Temperatuur';
  $('sTemp').textContent=d.has_reading?nl(d.temp_c,1)+' °C':'-';
  $('sWhen').textContent=d.has_reading?[ago(d.last_read_epoch,d.last_read_uptime).replace(/^net$/,'net gemeten'),$('sWhen').dataset.trend].filter(Boolean).join(', '):'';
  $('sNext').textContent=d.next_measurement_sec?`Volgende meting over ${fmtUp(d.next_measurement_sec)}`:'';
  const two=d.temp2_c!==undefined?['Tweede sensor',nl(d.temp2_c,1)+' °C']:d.has_humidity?d.has_pressure?['Vocht en luchtdruk',nl(d.humidity_pct,0)+' %, '+nl(d.pressure_hpa,0)+' hPa']:['Vocht',nl(d.humidity_pct,0)+' %']:d.has_pressure?['Luchtdruk',nl(d.pressure_hpa,0)+' hPa']:['',''];
  $('sSecondLbl').textContent=two[0];$('sSecond').textContent=two[1];
  const off=Number(d.temp_offset_c||0);
  $('calNow').textContent=d.has_reading?`Nu gemeten: ${nl(d.raw_temp_c??d.temp_c,2)} °C${off?`, getoond als ${nl(d.temp_c,2)} °C`:''}.`:'';
  $('mdnsNow').textContent=d.mdns_name?`Nu: http://${d.mdns_name}/.`:'';
  all('[data-has]').forEach(e=>{const k=e.dataset.has,no=k[0]==='!';e.classList.toggle('hide',!!d[no?k.slice(1):k]===no);});
  all('[data-acc]').forEach(e=>{e.textContent=d.server_accepts&e.dataset.acc?'Je server verwerkt dit.':'Het bordje wacht tot je server meldt dat hij dit verwerkt.';});
  sensors();wiring();

  const can=d.ota_supported!==false&&d.ota_update_available&&d.ota_can_install;
  show('updBanner',d.ota_update_available);
  $('updBannerTxt').textContent=`Er is een update: ${d.ota_latest_version}.`;
  show('btnInstallOta',can);
  $('mCurFw').textContent=d.firmware_version||'-';
  if(!_busy.ota)$('mOta').textContent=d.ota_update_available?`${d.ota_latest_version} beschikbaar`:d.ota_message||'Nog niet gecontroleerd';
  const bin={'esp8266-nodemcu':'esp8266-nodemcu','esp32':'esp32dev','esp32-s3':'esp32s3'}[d.hardware_type],file=bin?`opentempnode-${bin}.bin`:'';
  if($('otaBinName').textContent!==file&&file){
    $('otaBinName').textContent=file;
    $('otaLinks').replaceChildren(...['stable','beta'].flatMap((k,i)=>{const a=document.createElement('a');a.href=`https://laav.github.io/OpenTempNode/${k}/${file}`;a.textContent=i?'nieuwste bèta':'nieuwste stabiele';return i?[' of ',a]:['Download de ',a];}));
  }
  $('yLog').textContent=(d.logs||[]).map(l=>`${l.ep>0?new Date(l.ep*1000).toLocaleTimeString('nl-NL'):l.up+'s'} ${l.lvl==='INF'?'':l.lvl==='ERR'?'FOUT ':'let op '}${l.msg}`).reverse().join('\n')||'Geen meldingen';
  show('prevLog',d.prev_log);$('yPrevLog').textContent=d.prev_log||'';
  facts(d);
}
function facts(d){
  const yes=v=>v?'ja':'nee',minMax=(a,b,u,n)=>`${nl(a,n)} / ${nl(b,n)} ${u}`;
  const when=(ep,up)=>ep>0?new Date(ep*1000).toLocaleString('nl-NL'):up>0?`na ${fmtUp(up)}`:'nog niet';
  const rows=[
    ['Bordje',`${d.hardware_type}, ${d.partition}`],['Chipnummer / MAC',`${d.chip_id} / ${d.mac}`],
    ['Aan sinds',`${fmtUp(d.uptime_sec)} (${d.reset_reason})`],
    ['Terug naar vorige versie',`${d.hw_rollback?'vanzelf':'alleen via USB'}${d.ota_pending_verify?', update wordt gecontroleerd':''}${d.ota_rolled_back?', laatste update teruggedraaid':''}`],
    ['Vrij geheugen',`${d.free_heap} B (laagst ${d.min_free_heap??d.free_heap})`],['Grootste vrije blok',`${d.max_alloc} B (laagst ${d.min_max_alloc??d.max_alloc}), ${d.heap_frag}% versnipperd`],
    ['Sensor',`${(d.sensor_type||'').toUpperCase()} ${d.sensor_addr||''}`],
    ['Laagst / hoogst sinds start',d.has_reading?minMax(d.temp_min,d.temp_max,'°C',1):'-'],
    d.has_humidity&&['Vocht laagst / hoogst',minMax(d.humidity_min,d.humidity_max,'%',0)],
    d.has_pressure&&['Luchtdruk laagst / hoogst',minMax(d.pressure_min_hpa,d.pressure_max_hpa,'hPa',1)],
    ['Metingen',`${d.valid_reads} gelukt, ${d.temp_errors} mislukt, ${d.missed_measurements||0} overgeslagen`],['Volgende meting',`over ${fmtUp(d.next_measurement_sec||0)}`],
    ['Verzonden',`${d.tx_ok} gelukt, ${d.tx_fail} mislukt`],['Laatst gelukt',when(d.last_send_epoch,d.last_send_uptime)],['Laatst mislukt',when(d.last_fail_epoch,d.last_fail_uptime)],
    ['Antwoord van de server',d.last_http_status?`${d.last_http_status}${d.last_tls?', TLS':''}`:'-'],
    d.buffer_enabled&&['Bewaard',`${d.buffer_count||0} van ${d.buffer_capacity||0}, ${d.buffer_dropped||0} vervallen, ${d.buffer_without_time||0} zonder tijd`],
    ['Klok',{synced:'gelijk',failed:'gelijkzetten mislukt'}[d.ntp_status]||(d.ntp_synced?'gelijk':'nog niet gelijk')],
    ['WiFi',`${_phases[d.wifi_phase]||d.wifi_phase||'-'}, kanaal ${d.wifi_channel||'-'}`],d.wifi_connected&&['WiFi-signaal',exact(d.rssi)],
    ['WiFi-storingen',`${d.wifi_disconnects||0} keer verbroken, ${d.wifi_attempts||0} pogingen`],
    ['Laatste onderbreking',`${when(d.last_wifi_disconnect_epoch,d.last_wifi_disconnect_uptime)}${d.wifi_disconnect_reason?`: ${_reasons[d.wifi_disconnect_reason]||'overig'} (${d.wifi_disconnect_reason})`:''}`],
    d.wifi_outage_sec&&['Nu zonder WiFi',fmtUp(d.wifi_outage_sec)],
    ['Hotspot',d.ap_active?`${d.ap_ssid} (${d.ap_ip}), ${d.ap_clients||0} verbonden`:'uit'],['Eigen DNS-servers',yes(d.dns_external)],
    d.debug_mode&&['Reset-info',d.reset_info||'-'],d.debug_mode&&['Vorige stop',d.prev_stop||'-'],
  ].filter(Boolean);
  $('facts').replaceChildren(...rows.map(([a,b])=>{const tr=document.createElement('tr');tr.insertCell().textContent=a;tr.insertCell().textContent=b;return tr;}));
}

// --- Installation check ---
let _checking=false;
async function runCheck(){
  if(_checking)return;
  _checking=true;$('btnCheck').disabled=true;show('checkEnd',false);
  const rows=[['Sensor','','Meten...'],['WiFi','','Wacht'],['Server','','Wacht']];
  const set=(i,...row)=>{rows[i]=[rows[i][0],...row];drawLinks('checks',rows);};
  try{
    set(0,'','Meten...');
    let bad=null;
    try{const r=await post('/api/sensor/read');if(!r.ok)bad=r.d.error;}catch(e){bad=e.message;}
    if(!_cfg.device_id)await loadCfg();
    if(!await loadStatus()||bad){set(0,'bad','Controle niet gelukt',bad||'Geen verbinding met het bordje.');return;}
    let d=_last;
    if(d.sensor_ok){
      const n=(d.sensors_found||'').split(' ').length;
      set(0,'ok',`${(d.sensor_type||'').toUpperCase()} meet ${nl(d.temp_c,1)} °C`,n>1&&!_cfg.sensor2_id?`Er zitten ${n} sensoren op de draad. Je kunt een tweede kiezen.`:'',n>1&&!_cfg.sensor2_id?'sensor':'');
    }else set(0,'bad',`Geen meting: ${d.sensor_status||'onbekend'}`,'Klopt de soort sensor en de pin? Zitten de draden vast en is er een weerstand geplaatst?','sensor');
    set(1,'','Even kijken...');
    for(let i=0;i<20&&(d.wifi_test==='running'||(!d.wifi_connected&&_cfg.wifi_ssid));i++){await sleep(2000);await loadStatus();d=_last;}
    set(1,...links(d)[1].slice(1));
    if(!_cfg.api_enabled)set(2,'off','Nog niet ingesteld','Vul het adres van je server in om metingen te versturen.','server');
    else if(!d.wifi_connected)set(2,'off','Overgeslagen','Eerst moet de WiFi werken.');
    else{
      for(let i=0;i<15&&!d.ntp_synced;i++){set(2,'','Wachten op de juiste tijd...');await sleep(2000);await loadStatus();d=_last;}
      set(2,'','Testmeting versturen...');
      const s=await sendTest();
      set(2,s.ok?'ok':'bad',s.ok?'De server heeft een testmeting ontvangen':s.message||'Testmeting mislukt',s.ok?'':d.ntp_synced?'Controleer adres, pad en sleutel.':'De klok loopt niet gelijk. Heeft het netwerk internet?',s.ok?'':'server');
    }
    const m=rows.map(r=>r[1]);
    $('checkEnd').textContent=m.includes('bad')?'Nog niet klaar. Los het punt met een kruisje op en controleer opnieuw.':m.includes('off')?'Wat is ingesteld, werkt.':'Alles werkt.';
    show('checkEnd',true);
  }catch(e){msg(e.message,'bad');}
  finally{_checking=false;$('btnCheck').disabled=false;}
}
async function sendTest(){
  const r=await post('/api/test-send');
  if(!r.ok&&r.status!==409)throw new Error(r.d.error||'Testmeting starten mislukt');
  for(const end=Date.now()+150000;Date.now()<end;){
    await sleep(1000);
    let s;try{s=await api('/api/test-send/status');}catch{continue;}
    if(s.ok&&!s.d.pending&&s.d.done)return s.d;
  }
  throw new Error('Geen resultaat ontvangen; bekijk de meldingen bij Onderhoud.');
}
function testSend(){return once('test',async()=>{
  if(Object.keys(changes($('s-server'))).length)throw new Error('Sla eerst je wijzigingen op.');
  msg('Testmeting versturen...','ok',150000);
  const s=await sendTest();
  msg(s.message||(s.ok?'Testmeting ontvangen':'Testmeting mislukt'),s.ok?'ok':'bad');
  await loadStatus();
});}

// --- Course of the measurements ---
const _hSel={what:0,span:0};
const _hKinds={temp:{name:'Temperatuur',unit:'°C',dec:1,min:2},humidity:{name:'Luchtvochtigheid',unit:'%',dec:0,min:10},pressure:{name:'Luchtdruk',unit:'hPa',dec:1,min:4},temperature_2:{name:'Tweede sensor',unit:'°C',dec:1,min:2}};
const HOUR=3600000;
let _hist=null,_histKey='',_histAt=0,_hView=null,_hCur=-1;
// Only asks for the course again when it can have changed: it is larger than the status
async function loadHist(){
  const d=_last,key=`${d.sensor_type} ${d.valid_reads}`,age=Date.now()-_histAt;
  if(_hist&&_hist.pts.length&&_hist.type===d.sensor_type&&d.uptime_sec>=_hist.up&&(key===_histKey?age<300000:age<60000))return;
  let r;try{r=await api('/api/history');}catch{return;}
  if(!r.ok)return;
  _histAt=Date.now();_histKey=key;
  const h=r.d,slot=(h.slot_sec||900)*1000,n=(h.temp_centi||[]).length,cur=_histAt-(h.current_slot_age_sec||0)*1000;
  const at=i=>cur-(n-1-i)*slot;
  _hist={type:d.sensor_type,up:d.uptime_sec,slot,second:h.second||'',week:h.capacity*slot>24*HOUR,
    // A line may bridge one missed quarter, or the measuring interval when that is longer
    gap:Math.max(2.5*slot,2.5*(h.interval_sec||0)*1000),
    pts:(h.temp_centi||[]).map((t,i)=>({from:at(i),t:Math.min(at(i)+slot/2,(at(i)+Math.min(at(i)+slot,_histAt))/2),temp:t===null?null:t/100,second:h.second_deci&&h.second_deci[i]!=null?h.second_deci[i]/10:null})).filter(p=>p.temp!==null)};
  renderHist();
}
function setHist(k,v){_hSel[k]=v;_hCur=-1;renderHist();}
// Degrees per hour over the last two hours; null when there is too little to go on
function trend(pts,now){
  const p=pts.filter(x=>x.t>now-2.1*HOUR);
  if(p.length<3||p[p.length-1].t-p[0].t<0.7*HOUR||now-p[p.length-1].t>0.75*HOUR)return null;
  const mt=p.reduce((a,x)=>a+x.t,0)/p.length,mv=p.reduce((a,x)=>a+x.temp,0)/p.length;
  return p.reduce((a,x)=>a+(x.t-mt)*(x.temp-mv),0)/p.reduce((a,x)=>a+(x.t-mt)**2,0)*HOUR;
}
function renderHist(){
  const h=_hist;if(!h)return;
  const tr=trend(h.pts,_histAt);
  $('sWhen').dataset.trend=tr===null?'':Math.abs(tr)<0.2?'blijft gelijk':`${tr>0?'stijgt':'daalt'} ${nl(Math.abs(tr),1)} °C per uur`;
  if(_last)renderStatus(_last);
  if(!h.second)_hSel.what=0;
  if(!h.week)_hSel.span=0;
  show('hWhat',h.second);show('hSpan',h.week);
  if(h.second)$('hSecond').textContent=_hKinds[h.second].name;
  [['hWhat','what'],['hSpan','span']].forEach(([id,k])=>[...$(id).children].forEach((b,i)=>b.setAttribute('aria-pressed',String(_hSel[k]===i))));
  const kind=_hKinds[_hSel.what?h.second:'temp'],span=(_hSel.span?168:24)*HOUR,now=_histAt;
  const pts=h.pts.map(p=>({t:p.t,from:p.from,v:_hSel.what?p.second:p.temp})).filter(p=>p.v!==null&&p.t>=now-span);
  $('hTitle').textContent=`${kind.name}, laatste ${_hSel.span?'7 dagen':'24 uur'}`;
  const none=!pts.length;
  show('hEmpty',none);show('hPlot',!none);show('hFoot',h.pts.length);
  const vs=pts.map(p=>p.v),lo=Math.min(...vs),hi=Math.max(...vs);
  $('hStat').textContent='';
  if(none){_hView=null;return;}
  [['Laagste',lo],['Gemiddeld',vs.reduce((a,b)=>a+b,0)/vs.length],['Hoogste',hi]].forEach(([n,v])=>{
    const o=document.createElement('span'),b=document.createElement('b');
    b.textContent=`${nl(v,kind.dec)} ${kind.unit}`;o.append(n+' ',b);$('hStat').append(o,' ');
  });
  _hView={pts,kind,lo,hi,now,gap:h.gap,slot:h.slot,
    // The first hours fill the width too, instead of a sliver at the right edge
    from:Math.max(now-span,Math.min(now-2*HOUR,pts[0].t-h.slot/2))};
  drawHist();
}
function svg(tag,attrs,parent){
  const e=document.createElementNS('http://www.w3.org/2000/svg',tag);
  for(const k in attrs)e.setAttribute(k,attrs[k]);
  if(parent)parent.append(e);return e;
}
function timeTicks(from,to,width){
  const max=Math.max(2,Math.floor(width/72)),hours=(to-from)/HOUR,out=[];
  const step=[1,2,3,4,6,12,24,48].find(x=>hours/x<=max)||48;
  const d=new Date(from);d.setHours(0,0,0,0);
  // By calendar day and hour, so that a clock change does not shift the labels
  for(let day=0;;day+=Math.max(1,step/24)){
    const base=new Date(d);base.setDate(d.getDate()+day);if(base>to)break;
    for(let hr=0;hr<24;hr+=step){const x=new Date(base);x.setHours(hr);if(x>=from&&x<=to)out.push(x);}
  }
  return out.map(x=>({t:+x,label:x.getHours()||hours<=24?x.toLocaleTimeString('nl-NL',{hour:'2-digit',minute:'2-digit'}):x.toLocaleDateString('nl-NL',{weekday:'short',day:'numeric'})}));
}
function drawHist(){
  const v=_hView,box=$('hPlot'),W=box.clientWidth,H=box.clientHeight;
  if(!v||!W)return;  // Tab is hidden; the size observer draws it later
  box.textContent='';
  const mid=(v.lo+v.hi)/2,half=Math.max(v.hi-v.lo,v.kind.min)/2;
  const step=[.5,1,2,5,10,20,50].find(x=>2*half/x<=4)||100;
  let y0=Math.floor((mid-half)/step+1e-9)*step,y1=Math.ceil((mid+half)/step-1e-9)*step;
  if(v.kind.unit==='%'){y0=Math.max(0,y0);y1=Math.min(100,y1);}
  const L=v.kind.unit==='hPa'?42:34,R=8,T=8,B=24;
  const X=t=>L+(t-v.from)/(v.now-v.from)*(W-L-R),Y=n=>T+(y1-n)/(y1-y0)*(H-T-B);
  const g=svg('svg',{viewBox:`0 0 ${W} ${H}`,'aria-hidden':'true'},box);
  for(let n=y0;n<=y1+1e-9;n+=step){
    svg('line',{x1:L,x2:W-R,y1:Y(n),y2:Y(n),stroke:'var(--bdr-s)'},g);
    svg('text',{x:L-8,y:Y(n)+4,'text-anchor':'end'},g).textContent=nl(n,step<1?1:0)+(v.kind.unit==='hPa'?'':v.kind.unit==='%'?'%':'°');
  }
  timeTicks(v.from,v.now,W-L-R).forEach(k=>{
    const x=X(k.t);if(x<L+14||x>W-R-14)return;
    svg('line',{x1:x,x2:x,y1:H-B,y2:H-B+4,stroke:'var(--bdr)'},g);
    svg('text',{x,y:H-5,'text-anchor':'middle'},g).textContent=k.label;
  });
  let path='';
  v.pts.forEach((p,i)=>{
    const a=v.pts[i-1],b=v.pts[i+1],joined=a&&p.t-a.t<=v.gap,next=b&&b.t-p.t<=v.gap;
    path+=`${joined?'L':'M'}${X(p.t).toFixed(1)} ${Y(p.v).toFixed(1)}`;
    if(!joined&&!next)svg('circle',{cx:X(p.t),cy:Y(p.v),r:2.5,fill:'var(--pri)'},g);
  });
  svg('path',{d:path,fill:'none',stroke:'var(--pri)','stroke-width':2,'stroke-linejoin':'round','stroke-linecap':'round'},g);
  const line=svg('line',{y1:T,y2:H-B,stroke:'var(--mut)','stroke-width':1,visibility:'hidden'},g);
  const dot=svg('circle',{r:4.5,fill:'var(--pri)',stroke:'var(--card)','stroke-width':2},g);
  const tip=document.createElement('div');tip.className='h-tip hide';box.append(tip);
  const last=v.pts.length-1;
  v.mark=i=>{
    _hCur=i;const on=i>=0,p=v.pts[on?i:last],x=X(p.t);
    dot.setAttribute('cx',x);dot.setAttribute('cy',Y(p.v));
    line.setAttribute('x1',x);line.setAttribute('x2',x);line.setAttribute('visibility',on?'visible':'hidden');
    tip.classList.toggle('hide',!on);if(!on)return;
    const b=document.createElement('strong');b.textContent=`${nl(p.v,v.kind.dec)} ${v.kind.unit}`;
    const when=new Date(p.t);
    tip.replaceChildren(b,when.toLocaleString('nl-NL',{weekday:'short',hour:'2-digit',minute:'2-digit'}));
    // Next to the crosshair, on the side with room
    const w=tip.offsetWidth;tip.style.left=`${x+12+w>W?Math.max(0,x-12-w):x+12}px`;
    box.setAttribute('aria-label',`${tip.lastChild.textContent}: ${b.textContent}`);
  };
  v.near=x=>{let best=0;v.pts.forEach((p,i)=>{if(Math.abs(X(p.t)-x)<Math.abs(X(v.pts[best].t)-x))best=i;});return best;};
  box.setAttribute('aria-label',`${$('hTitle').textContent}. ${$('hStat').textContent.trim()}. Gebruik de pijltjestoetsen voor losse punten.`);
  v.mark(Math.min(_hCur,last));
}
{
  const box=$('hPlot'),mark=i=>{if(_hView&&_hView.mark)_hView.mark(i);};
  ['pointermove','pointerdown'].forEach(e=>box.addEventListener(e,ev=>{if(_hView&&_hView.near)mark(_hView.near(ev.clientX-box.getBoundingClientRect().left));}));
  ['pointerleave','blur'].forEach(e=>box.addEventListener(e,()=>mark(-1)));
  box.addEventListener('keydown',ev=>{
    const n=_hView?_hView.pts.length:0,c=_hCur<0?n-1:_hCur;
    const to={ArrowLeft:Math.max(0,c-1),ArrowRight:Math.min(n-1,c+1),Home:0,End:n-1,Escape:-1}[ev.key];
    if(to===undefined||!n)return;
    ev.preventDefault();mark(to);
  });
  let w=0;
  if(window.ResizeObserver)new ResizeObserver(()=>{if(box.clientWidth!==w){w=box.clientWidth;drawHist();}}).observe(box);
}

// --- Maintenance ---
function download(name,text,type='application/json'){
  const a=document.createElement('a');
  a.href=URL.createObjectURL(new Blob([text],{type}));
  a.download=name;document.body.appendChild(a);a.click();a.remove();
  setTimeout(()=>URL.revokeObjectURL(a.href),1000);
}
function exportConfig(){return once('export',async()=>{
  const r=await api('/api/config/export');
  if(!r.ok)throw new Error(r.d.error||'Downloaden mislukt');
  download('opentempnode-config.json',JSON.stringify(r.d,null,2));
});}
function exportDiag(){return once('diag',async()=>{
  if(!await loadStatus())throw new Error('Diagnose ophalen mislukt');
  const d=_last,out={};
  // Only named fields leave the device, so a new status field cannot leak by accident
  ('hardware_type firmware_version uptime_sec reset_reason config_warning partition free_heap max_alloc min_free_heap min_max_alloc heap_frag ntp_status wifi_connected wifi_spare wifi_phase wifi_mode wifi_channel wifi_dhcp wifi_attempts wifi_last_fail wifi_disconnect_reason wifi_disconnects wifi_outage_sec wifi_next_retry_sec wifi_test wifi_test_fail rssi reached_via ap_active ap_reason ap_clients ap_uptime_sec ap_start_failures dns_external sensor_type sensor_ok sensor_status sensor2_status valid_reads temp_errors reading_age_sec next_measurement_sec missed_measurements server_accepts tx_busy tx_background tx_ok tx_fail last_http_status last_error_kind last_error_permanent retry_delay_sec api_reachability tls_status last_mfln buffer_enabled buffer_count buffer_capacity buffer_dropped buffer_without_time ota_update_available ota_channel ota_message ota_pending_verify ota_rolled_back').split(' ').forEach(k=>{if(k in d)out[k]=d[k];});
  const hide=[d.device_name,d.device_id,d.chip_id,d.ap_ssid,d.mdns_name,_cfg.wifi_ssid,_cfg.wifi2_ssid,_cfg.api_host,_cfg.admin_user==='admin'?'':_cfg.admin_user,...(d.sensors_found||'').split(' ')].filter(x=>x&&x.length>2);
  const clean=t=>hide.reduce((x,h)=>x.split(h).join('***'),String(t)).replace(/\b\d{1,3}(\.\d{1,3}){3}\b/g,'x.x.x.x').replace(/\b([0-9a-f]{2}:){5}[0-9a-f]{2}\b/gi,'xx:xx');
  ['config_warning','ota_message'].forEach(k=>{if(out[k])out[k]=clean(out[k]);});
  out.log=(d.logs||[]).map(l=>`${l.up}s ${l.lvl} ${clean(l.msg)}`);
  download('opentempnode-diagnose.json',JSON.stringify(out,null,2));
});}
function importConfig(){return once('import',async()=>{
  const f=$('cfgFile').files[0];
  if(!f)throw new Error('Kies eerst een .json-bestand.');
  if(f.size>3072)throw new Error('Dit bestand is te groot voor een reservekopie van de instellingen.');
  if(!confirm('De instellingen van dit bordje vervangen door die uit het bestand?'))return;
  const r=await post('/api/config/import',await f.text());
  if(!r.ok)throw new Error(r.d.error||'Terugzetten mislukt');
  msg(r.d.message);
  await loadCfg();
  if(r.d.wifi_test){_testing=true;closeTest('');}
  setTimeout(poll,600);
});}
function doPost(url){return once(url,async()=>{
  const r=await post(url);
  if(!r.ok)throw new Error(r.d.error||'Actie mislukt');
  if(url==='/api/reboot'){await waitForRestart(false);return;}
  if(url==='/api/factory-reset'){
    _waiting=true;
    showOffline(`Alles is gewist. Verbind over een halve minuut met het WiFi-netwerk ${_last?_last.ap_ssid:'van het bordje'} en open http://192.168.4.1/`);
    return;
  }
  await loadStatus();
  msg(url==='/api/sensor/read'?(_last.sensor_ok?`Gemeten: ${nl(_last.temp_c,2)} °C`:`Geen meting: ${_last.sensor_status}`):r.d.message,url==='/api/sensor/read'&&!_last.sensor_ok?'bad':'ok');
});}
// Success is only reported once the restarted device answers again
async function waitForRestart(update){
  const oldUp=_last?_last.uptime_sec:0,oldFw=_last?_last.firmware_version:'',start=Date.now();
  _waiting=true;
  try{
    while(Date.now()-start<240000){
      showOffline('Het bordje herstart. Deze pagina gaat vanzelf verder...');
      await sleep(3000);
      let r;try{r=await api('/api/status',{},8000);}catch{continue;}
      if(!r.ok||r.d.uptime_sec>=oldUp+(Date.now()-start)/1000-5)continue;
      const fw=r.d.firmware_version;
      if(!update){showOffline('');renderStatus(r.d);msg('Het bordje is weer bereikbaar','ok');return;}
      const bad=r.d.ota_rolled_back||fw===oldFw;
      const t=r.d.ota_rolled_back?`De update startte niet goed en is teruggedraaid naar ${fw}`:(fw===oldFw?`Het bordje is terug met dezelfde versie (${fw})`:`Bijgewerkt van ${oldFw} naar ${fw}`);
      try{sessionStorage.setItem('otn_toast',JSON.stringify({t,cls:bad?'bad':'ok'}));}catch{}
      location.reload();
      return;
    }
    msg('Het bordje is na vier minuten nog niet terug op dit adres. Kijk in je router of het een ander adres heeft, of zoek de hotspot van het bordje.','bad');
  }finally{_waiting=false;_fails=0;poll();}
}
function fillNet(name,ssidId,pwdId){
  if(ssidId==='wifi2_ssid')$('wifi2_enabled').checked=true;
  $(ssidId).value=name;$(pwdId).value='';sync();$(pwdId).focus();
}
// On the settings page the same list serves both networks
function pickNet(name){
  const box=$('netPick'),t=document.createElement('div');
  t.textContent=`"${name}" gebruiken als:`;
  box.replaceChildren(t,...[['Gewone WiFi','wifi'],['Reserve','wifi2']].map(([text,id])=>{
    const b=document.createElement('button');b.type='button';b.className='btn';b.textContent=text;
    b.onclick=()=>{show('netPick',false);fillNet(name,id+'_ssid',id+'_password');};
    return b;
  }));
  show('netPick',true);box.scrollIntoView({block:'nearest'});box.querySelector('button').focus();
}
function scanInto(boxId,ssidId,pwdId){return once('scan',async()=>{
  show('netPick',false);
  const box=$(boxId),note=t=>{box.textContent='';const n=document.createElement('div');n.className='hint';n.textContent=t;box.appendChild(n);};
  note('Netwerken zoeken... Dit duurt een paar seconden.');
  try{
    let r=await api('/api/wifi/scan?v=2&refresh=1');
    // The radio leaves its channel during a scan, so a request may fail in between
    for(const end=Date.now()+45000;r.ok&&r.d.status==='running'&&Date.now()<end;){
      await sleep(1500);
      try{r=await api('/api/wifi/scan?v=2',{},6000);}catch{}
    }
    if(!r.ok){note(r.d.error||'Zoeken mislukt');return;}
    if(r.d.status!=='done'){note('Zoeken naar netwerken is mislukt. Probeer het nog eens.');return;}
    if(!r.d.networks.length){note('Geen netwerken gevonden. Staat het bordje te ver van de router? Het ondersteunt alleen 2,4 GHz. Een verborgen netwerk kun je zelf intypen.');return;}
    box.textContent='';
    r.d.networks.forEach(n=>{
      const b=document.createElement('button');b.className='btn';b.type='button';
      b.textContent=`${n.ssid} (${signal(n.rssi).split(' ')[0].toLowerCase()}${n.encrypted?'':', open'})`;
      b.title=`${exact(n.rssi)} • ${n.security} • kanaal ${n.channel}`;
      b.onclick=()=>ssidId?fillNet(n.ssid,ssidId,pwdId):pickNet(n.ssid);
      box.appendChild(b);
    });
  }catch(e){note(e.message);}
});}
function checkUpdate(){return once('ota',async()=>{
  const out=$('mOta');out.textContent='Controleren...';
  try{
    const r=await whenIdle(()=>api('/api/ota/check',{},180000),t=>{out.textContent=t;});
    if(!r.ok)msg(r.d.error||'Controle mislukt','bad');
  }catch(e){msg(e.message,'bad');}
  _busy.ota=false;
  await loadStatus();
});}
function installOta(){
  if(!confirm(`${_last.ota_latest_version} installeren? Het bordje controleert de handtekening en herstart daarna.`))return;
  return once('ota',async()=>{
    msg('De update wordt gedownload en geïnstalleerd. Laat het bordje aan staan...','ok',900000);
    _waiting=true;
    let r;
    try{r=await whenIdle(()=>post('/api/ota/install',undefined,900000));}
    finally{_waiting=false;}
    if(!r.ok)throw new Error('Installeren mislukt: '+(r.d.error||'onbekende fout')+'. De huidige versie blijft actief.');
    await waitForRestart(true);
  });
}
function uploadOta(){return once('ota',async()=>{
  const f=$('otaFile').files[0],want=$('otaBinName').textContent;
  if(!f)throw new Error('Kies eerst een bestand.');
  const name=f.name.toLowerCase();
  if((name.includes('merged')||!name.includes(want.slice(13,-4)))&&!confirm(`"${f.name}" lijkt niet het juiste bestand voor dit bordje (${want}). Toch installeren?`))return;
  // Also refreshes the login, so that a large upload is not refused at the end
  if(!await loadStatus())throw new Error('Geen verbinding met het bordje; upload niet gestart.');
  _waiting=true;
  try{await sendFirmware(f);}finally{_waiting=false;$('otaPct').textContent='';}
  await waitForRestart(true);
});}
function sendFirmware(f){return new Promise((ok,fail)=>{
  const keep=' De huidige versie blijft actief.',fd=new FormData();fd.append('firmware',f);
  const xhr=new XMLHttpRequest();
  xhr.open('POST','/api/ota/upload',true);xhr.timeout=900000;
  xhr.upload.onprogress=p=>{if(p.lengthComputable)$('otaPct').textContent=p.loaded<p.total?'Upload: '+Math.round(p.loaded/p.total*100)+'%':'Handtekening controleren...';};
  xhr.onload=()=>{let d={};try{d=JSON.parse(xhr.responseText);}catch{}xhr.status===200?ok():fail(new Error('Update mislukt: '+(d.error||'HTTP '+xhr.status)+'.'+keep));};
  xhr.onerror=()=>fail(new Error('De verbinding viel weg tijdens het uploaden.'+keep));
  xhr.ontimeout=()=>fail(new Error('Het uploaden duurde te lang.'+keep));
  xhr.onabort=()=>fail(new Error('Het uploaden is afgebroken.'+keep));
  xhr.send(fd);
});}

// --- First start ---
function submitSetup(){return once('setup',async()=>{
  const p=val('setup_pwd'),ssid=val('setup_ssid').trim(),wp=val('setup_wifi_pwd'),name=val('setup_name').trim();
  if(utf8Len(name)>64)throw new Error('De naam is te lang.');
  const err=ssid?wifiError(ssid,wp):'';
  if(err)throw new Error(err);
  if(utf8Len(p)<8||utf8Len(p)>64)throw new Error('Kies een beheerwachtwoord van 8 tot 64 tekens.');
  if(p!==val('setup_pwd2'))throw new Error('De twee beheerwachtwoorden zijn niet gelijk.');
  const r=await post('/api/setup',{admin_password:p,...(name&&{device_name:name}),...(ssid&&{wifi_ssid:ssid,wifi_password:wp})});
  if(!r.ok)throw new Error(r.d.error||'Opslaan mislukt');
  show('btnSetup',false);show('btnSetupNext',true);
  $('setupDone').textContent=`Opgeslagen.${ssid?' Het bordje probeert nu je WiFi.':''} Log zo in als admin; daarna volgt de controle. Verschijnt er geen inlogvenster? Open dan je gewone browser en ga naar ${location.origin}/`;
  $('setupDone').className='note ok';
});}
async function initApp(){
  let s;
  for(;;){
    try{
      const r=await api('/api/setup/status',{},8000);
      if(!r.ok){showOffline(r.d.error||'Laden mislukt');return;}
      s=r.d;showOffline('');break;
    }catch(e){showOffline(e.message+' Deze pagina blijft het proberen.');await sleep(3000);}
  }
  $('hdrName').textContent=document.title=s.device_name||'OpenTempNode';
  $('ftrVer').textContent=`OpenTempNode ${s.firmware_version||''}`.trim();
  if(s.needs_admin_password){
    $('hdrMeta').textContent='Nog niet ingesteld';
    show('p-setup',true);
    if(!/^OpenTempNode-/.test(s.device_name||''))$('setup_name').value=s.device_name||'';
    $('setupSensor').textContent=s.sensor_ok?`De sensor werkt: ${nl(s.temp_c,1)} °C.`:`Nog geen meting van de sensor (${(s.sensor_type||'ds18b20').toUpperCase()}). Heb je een andere soort of pin? Die kies je na het inloggen.`;
    $('setupSensor').className='note'+(s.sensor_ok?' ok':'');show('setupSensor',s.sensor_ok!==undefined);
    if(!s.needs_wifi){$('setupWifiHint').textContent=`Nu ingesteld: ${s.wifi_ssid}. Vul alleen iets in om te wisselen.`;show('setupWifiHint',true);}
    return;
  }
  try{
    const t=JSON.parse(sessionStorage.getItem('otn_toast'));sessionStorage.removeItem('otn_toast');
    if(t)msg(t.t,t.cls);
  }catch{}
  while(!await loadCfg()){await loadStatus();await sleep(3000);}
  show('tabs',true);
  route();
  poll();
}
initApp();
</script>
</body>
</html>
)HTML";

}  // namespace web
}  // namespace otn