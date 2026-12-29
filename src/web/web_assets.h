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
<link id="favicon" rel="icon" type="image/svg+xml" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'%3E%3Crect width='16' height='16' rx='3' fill='%23b45309'/%3E%3C/svg%3E">
<style>
:root{color-scheme:light;--bg:#eef2f6;--card:#fff;--card2:#f6f8fb;--fg:#14202e;--mut:#526275;--pri:#0b5ed7;--pri-h:#094db3;--pri-bg:#eaf2ff;--ok:#157347;--ok-bg:#e7f5ee;--ok-bdr:#a6d8be;--bad:#b42318;--bad-bg:#fef0f0;--bad-bdr:#f4b7b4;--warn:#b45309;--warn-bg:#fff6e6;--warn-bdr:#f5cf86;--info:#075985;--info-bg:#e8f5fd;--info-bdr:#a6d6f5;--bdr:#d6dfe9;--bdr-s:#e6ecf2;--hdr1:#0b4b99;--hdr2:#0b5ed7;--shd:0 1px 2px rgba(16,24,40,.05),0 1px 3px rgba(16,24,40,.06);--pre-bg:#111827;--pre-fg:#e5e7eb;--rad:10px;--hl-bg:#edf4ff;--hl-bdr:#0b5ed7;--msg-ok-bg:#e7f5ee;--msg-ok-fg:#0f5132;--msg-bad-bg:#fef0f0;--msg-bad-fg:#842029;--msg-info-bg:#e8f5fd;--msg-info-fg:#055160}
@media(prefers-color-scheme:dark){:root:not([data-theme="light"]){color-scheme:dark;--bg:#0c1219;--card:#141c26;--card2:#192330;--fg:#e7edf4;--mut:#95a4b8;--pri:#4c8dff;--pri-h:#3b7cf0;--pri-bg:#16253b;--ok:#3fb97a;--ok-bg:#132b20;--ok-bdr:#22543d;--bad:#f27474;--bad-bg:#33181a;--bad-bdr:#63292d;--warn:#f0a848;--warn-bg:#332613;--warn-bdr:#614720;--info:#60b8f0;--info-bg:#12293a;--info-bdr:#214d6c;--bdr:#273445;--bdr-s:#1f2a38;--hdr1:#0f1d33;--hdr2:#163158;--shd:0 1px 3px rgba(0,0,0,.35);--pre-bg:#0a0f16;--pre-fg:#dbe4ee;--hl-bg:#15243b;--hl-bdr:#4c8dff;--msg-ok-bg:#132b20;--msg-ok-fg:#9be0bc;--msg-bad-bg:#33181a;--msg-bad-fg:#f7b0b0;--msg-info-bg:#12293a;--msg-info-fg:#9fd4f5}}
:root[data-theme="dark"]{color-scheme:dark;--bg:#0c1219;--card:#141c26;--card2:#192330;--fg:#e7edf4;--mut:#95a4b8;--pri:#4c8dff;--pri-h:#3b7cf0;--pri-bg:#16253b;--ok:#3fb97a;--ok-bg:#132b20;--ok-bdr:#22543d;--bad:#f27474;--bad-bg:#33181a;--bad-bdr:#63292d;--warn:#f0a848;--warn-bg:#332613;--warn-bdr:#614720;--info:#60b8f0;--info-bg:#12293a;--info-bdr:#214d6c;--bdr:#273445;--bdr-s:#1f2a38;--hdr1:#0f1d33;--hdr2:#163158;--shd:0 1px 3px rgba(0,0,0,.35);--pre-bg:#0a0f16;--pre-fg:#dbe4ee;--hl-bg:#15243b;--hl-bdr:#4c8dff;--msg-ok-bg:#132b20;--msg-ok-fg:#9be0bc;--msg-bad-bg:#33181a;--msg-bad-fg:#f7b0b0;--msg-info-bg:#12293a;--msg-info-fg:#9fd4f5}
*{box-sizing:border-box}
button{font-family:inherit}
html,body{margin:0;padding:0;overflow-x:hidden}
body{font-family:system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--fg);font-size:14.5px;line-height:1.45}
header{background:linear-gradient(135deg,var(--hdr1),var(--hdr2));color:#fff;border-bottom:1px solid rgba(255,255,255,.1)}
.hdr-in{max-width:960px;margin:0 auto;padding:14px 18px;display:flex;align-items:center;justify-content:space-between;gap:12px}
.brand{display:flex;align-items:center;gap:11px;min-width:0}
.brand-ico{width:36px;height:36px;border-radius:9px;background:rgba(255,255,255,.14);border:1px solid rgba(255,255,255,.22);display:flex;align-items:center;justify-content:center;flex-shrink:0}
.brand-txt{min-width:0}
header h1{margin:0;font-size:1.12rem;font-weight:700;letter-spacing:-.01em;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
header small{display:block;font-size:.78rem;opacity:.88;font-variant-numeric:tabular-nums;word-break:break-word}
header small span{white-space:nowrap}
.hdr-ctl{display:flex;align-items:stretch;height:34px;flex-shrink:0;border:1px solid rgba(255,255,255,.24);border-radius:999px;background:rgba(255,255,255,.12);overflow:hidden}
.hdr-stat{display:flex;align-items:center;gap:8px;padding:0 12px 0 13px;font-size:.8rem;font-weight:600;white-space:nowrap}
.hdr-stat::before{content:"";width:8px;height:8px;border-radius:50%;background:#cbd5e1}
.hdr-stat.s-ok::before{background:#4ade80}.hdr-stat.s-warn::before{background:#fbbf24}.hdr-stat.s-bad::before{background:#ff8a80}
.theme-btn{display:flex;align-items:center;padding:0 12px 0 11px;background:none;color:#fff;border:0;border-left:1px solid rgba(255,255,255,.24);cursor:pointer;transition:background .12s}
.theme-btn:hover{background:rgba(255,255,255,.14)}
.theme-btn svg{width:16px;height:16px;fill:none;stroke:currentColor;stroke-width:2;stroke-linecap:round;stroke-linejoin:round}
.nav-wrap{background:var(--card);border-bottom:1px solid var(--bdr);position:sticky;top:0;z-index:20}
nav{display:flex;gap:2px;max-width:960px;margin:0 auto;padding:0 16px;overflow-x:auto;scrollbar-width:none}
nav::-webkit-scrollbar{display:none}
nav button{background:none;border:0;border-bottom:2.5px solid transparent;padding:12px 14px;color:var(--mut);font-size:.87rem;font-weight:600;cursor:pointer;white-space:nowrap;transition:color .12s,border-color .12s,background .12s}
nav button:hover{color:var(--fg);background:var(--card2)}
nav button.act{color:var(--pri);border-bottom-color:var(--pri)}
main{max-width:960px;margin:0 auto 42px;padding:18px 16px}
.card{background:var(--card);border:1px solid var(--bdr);border-radius:var(--rad);padding:18px;margin-bottom:14px;box-shadow:var(--shd)}
.card h2{margin:0 0 8px;font-size:1.18rem;font-weight:700;letter-spacing:-.01em}
.card h3{margin:0 0 12px;font-size:.98rem;font-weight:700;color:var(--fg);display:flex;align-items:center;gap:8px;padding-bottom:10px;border-bottom:1px solid var(--bdr-s)}
.sub-h{margin:16px 0 4px;padding-top:14px;border-top:1px solid var(--bdr-s);font-size:.76rem;font-weight:700;text-transform:uppercase;letter-spacing:.05em;color:var(--mut)}
.grid{display:grid;grid-template-columns:1.25fr 1fr 1fr 1fr;gap:12px}
.kpi{background:var(--card);border:1px solid var(--bdr);border-radius:var(--rad);padding:15px 16px;box-shadow:var(--shd);display:flex;flex-direction:column;justify-content:space-between;min-height:92px}
.kpi-hero{background:linear-gradient(var(--pri),var(--pri)) top/100% 3px no-repeat,linear-gradient(180deg,var(--pri-bg) 0%,var(--card) 58%)}
.kpi label{display:block;font-size:.74rem;font-weight:700;text-transform:uppercase;letter-spacing:.04em;color:var(--mut);margin-bottom:8px}
.kpi strong{font-size:1.28rem;font-weight:700;font-variant-numeric:tabular-nums;letter-spacing:-.02em;color:var(--fg);line-height:1.15;word-break:break-word}
.kpi-hero strong{font-size:1.95rem;color:var(--pri)}
.row{display:grid;grid-template-columns:1fr 1fr;gap:12px}
label.f{display:block;margin:10px 0 4px;font-size:.82rem;font-weight:600;color:var(--fg)}
input,select{width:100%;padding:9px 11px;min-height:40px;border:1px solid var(--bdr);border-radius:7px;background:var(--card2);color:var(--fg);font-size:.9rem;font-family:inherit;outline:none;transition:border-color .12s,box-shadow .12s}
input:focus,select:focus{border-color:var(--pri);box-shadow:0 0 0 3px var(--pri-bg);background:var(--card)}
input:disabled,select:disabled{opacity:.5;cursor:not-allowed}
input[type=file]{padding:5px;min-height:40px;cursor:pointer}
input::file-selector-button{margin-right:10px;padding:6px 12px;border:1px solid var(--bdr);border-radius:6px;background:var(--card);color:var(--fg);font:600 .82rem system-ui,sans-serif;cursor:pointer}
input[type=checkbox]{width:17px;height:17px;min-height:auto;margin:0 8px 0 0;accent-color:var(--pri);flex-shrink:0;cursor:pointer}
.chk{display:flex;align-items:center;margin:10px 0;font-size:.89rem;font-weight:500;cursor:pointer}
.api-box{margin:16px 0 12px;padding:13px 15px;border:1.5px solid var(--hl-bdr);border-radius:9px;background:var(--hl-bg)}
.api-box h4{margin:0 0 4px;font-size:.76rem;text-transform:uppercase;letter-spacing:.05em;color:var(--pri);font-weight:700}
.api-box .chk{margin:5px 0 3px;font-weight:700;font-size:.93rem}
.btn-bar{display:flex;flex-wrap:wrap;gap:8px;margin-top:14px;padding-top:12px;border-top:1px solid var(--bdr-s)}
.btn{background:var(--pri);color:#fff;border:1px solid transparent;border-radius:7px;padding:9px 15px;min-height:38px;font-size:.86rem;font-weight:600;cursor:pointer;font-family:inherit;line-height:1.15;transition:background .12s,transform .06s}
.btn:hover:not(:disabled){background:var(--pri-h)}
.btn:active:not(:disabled){transform:translateY(1px)}
.btn:disabled{opacity:.48;cursor:not-allowed}
.btn.sec{background:var(--card2);color:var(--fg);border-color:var(--bdr)}
.btn.sec:hover:not(:disabled){background:var(--bdr-s)}
.btn.bad{background:var(--bad-bg);color:var(--bad);border-color:var(--bad-bdr)}
.btn.bad:hover:not(:disabled){background:var(--bad);color:#fff;border-color:var(--bad)}
.btn.ok{background:var(--ok);color:#fff}
.btn.ok:hover:not(:disabled){filter:brightness(.93)}
.btn:focus-visible{outline:2px solid var(--pri);outline-offset:2px}
nav button:focus-visible{outline:2px solid var(--pri);outline-offset:-3px}
.theme-btn:focus-visible{outline:2px solid #fff;outline-offset:-4px;border-radius:999px}
.pill{display:inline-flex;align-items:center;padding:2px 9px;border-radius:999px;font-size:.78rem;font-weight:700;border:1px solid transparent}
.pill-ok{background:var(--ok-bg);color:var(--ok);border-color:var(--ok-bdr)}
.pill-bad{background:var(--bad-bg);color:var(--bad);border-color:var(--bad-bdr)}
.pill-warn{background:var(--warn-bg);color:var(--warn);border-color:var(--warn-bdr)}
.pill-mut{background:var(--card2);color:var(--mut);border-color:var(--bdr)}
.hide{display:none!important}
.msg{padding:11px 14px;border-radius:8px;margin-bottom:14px;font-size:.89rem;font-weight:500;border:1px solid transparent;display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:10px}
.msg.ok{background:var(--msg-ok-bg);color:var(--msg-ok-fg);border-color:var(--ok-bdr)}
.msg.bad{background:var(--msg-bad-bg);color:var(--msg-bad-fg);border-color:var(--bad-bdr)}
.msg.info{background:var(--msg-info-bg);color:var(--msg-info-fg);border-color:var(--info-bdr)}
#toast{position:fixed;top:16px;right:16px;padding:12px 18px;border-radius:9px;font-size:.89rem;font-weight:600;box-shadow:0 12px 30px rgba(0,0,0,.28);z-index:9999;max-width:min(420px,calc(100vw - 32px));text-align:left;border:1px solid rgba(255,255,255,.2)}
#toast.ok{background:#157347;color:#fff}#toast.bad{background:#b42318;color:#fff}#toast.info{background:#0b5ed7;color:#fff}
pre{background:var(--pre-bg);color:var(--pre-fg);padding:12px 14px;border-radius:8px;border:1px solid var(--bdr);overflow:auto;font-size:.79rem;line-height:1.5;max-height:260px;margin:0;font-family:ui-monospace,SFMono-Regular,Consolas,monospace}
table{width:100%;border-collapse:collapse;font-size:.88rem}
td{padding:9px 0;border-bottom:1px solid var(--bdr-s);vertical-align:middle;word-break:break-word}
tr:last-child td{border-bottom:0}
td:first-child{color:var(--mut);width:44%;padding-right:12px;font-weight:500}
td:last-child{font-variant-numeric:tabular-nums;font-weight:600;text-align:right}
.hint{font-size:.79rem;color:var(--mut);margin-top:4px;line-height:1.45}
.scan-grid{display:flex;flex-wrap:wrap;gap:6px;margin-top:10px}
.scan-grid .btn{margin:0;font-size:.8rem;padding:6px 11px;min-height:34px}
.bin-box{background:var(--card2);border:1px solid var(--bdr-s);border-radius:8px;padding:10px 12px;margin-bottom:10px;font-size:.82rem;line-height:1.55;color:var(--mut)}
.bin-box strong{color:var(--fg)}
.upd-out:not(:empty){margin-top:10px;padding:9px 12px;border-radius:7px;background:var(--card2);border:1px solid var(--bdr);color:var(--fg)}
.svg-wrap{background:#f8fafc;border:1px solid var(--bdr);border-radius:8px;padding:10px;display:flex;justify-content:center}
.note-box{margin-top:10px;padding:9px 12px;border-radius:7px;background:var(--warn-bg);border:1px solid var(--warn-bdr);color:var(--warn);font-size:.82rem;line-height:1.45}
.danger-card{border-color:var(--bad-bdr)}
.danger-card h3{color:var(--bad)}
code{background:var(--card2);border:1px solid var(--bdr-s);padding:1px 5px;border-radius:4px;font-size:.88em;font-family:ui-monospace,SFMono-Regular,Consolas,monospace}
a{color:var(--pri);text-decoration:none}a:hover{text-decoration:underline}
.btn-wrap-plain .btn{margin:0}
.kpi-gap{margin-bottom:14px}
.tbl-card .btn-bar{margin-top:6px;padding-top:12px;border-top:0}
.no-bdr td{border-bottom:0!important}
.fw-sum{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:10px;padding:11px 13px;background:var(--card2);border:1px solid var(--bdr-s);border-radius:8px;margin-bottom:12px}
.fw-sum div label{display:block;font-size:.7rem;font-weight:700;text-transform:uppercase;letter-spacing:.04em;color:var(--mut);margin-bottom:2px}
.fw-sum div strong{font-size:.9rem;font-variant-numeric:tabular-nums}
details.adv{margin-top:10px;border:1px solid var(--bdr-s);border-radius:8px;background:var(--card2);padding:8px 12px}
details.adv summary{cursor:pointer;font-size:.82rem;font-weight:600;color:var(--mut);user-select:none}
details.adv[open] summary{margin-bottom:8px;color:var(--fg)}
.upload-row{display:flex;gap:10px;align-items:center;flex-wrap:wrap}
.upload-row input[type=file]{flex:1 1 240px}
.upload-row .btn{margin:0;flex-shrink:0}
.help-pins{display:grid;grid-template-columns:repeat(auto-fit,minmax(130px,1fr));gap:8px;margin-top:10px}
.help-pin{padding:8px 10px;border:1px solid var(--bdr-s);border-radius:7px;background:var(--card2)}
.help-pin label{display:block;font-size:.7rem;font-weight:700;text-transform:uppercase;color:var(--mut);margin-bottom:2px}
.help-pin strong{font-size:.86rem;font-family:ui-monospace,SFMono-Regular,Consolas,monospace}
.faq-list{margin:0;padding-left:18px;font-size:.86rem;line-height:1.6}
.faq-list li{margin-bottom:5px}
.site-ftr{max-width:960px;margin:0 auto 28px;padding:12px 16px 0;border-top:1px solid var(--bdr);display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:6px 14px;font-size:.78rem;color:var(--mut)}
.site-ftr a{color:var(--mut);font-weight:500}.site-ftr a:hover{color:var(--pri)}
.cal-adv{margin-top:12px}
.hero-row{display:flex;align-items:baseline;flex-wrap:wrap;gap:0 12px}
.trend{margin:0;font-weight:600}
.h-head{display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:8px 12px;margin-bottom:10px}
.card .h-head h3{margin:0;padding:0;border:0}
.h-ctl{display:flex;flex-wrap:wrap;gap:8px}
.seg{display:inline-flex;border:1px solid var(--bdr);border-radius:7px;overflow:hidden}
.seg button{background:var(--card);color:var(--mut);border:0;padding:6px 12px;min-height:32px;font-size:.8rem;font-weight:600;cursor:pointer}
.seg button+button{border-left:1px solid var(--bdr)}
.seg button:hover{color:var(--fg)}
.seg button[aria-pressed=true]{background:var(--card2);color:var(--fg)}
.seg button:focus-visible{outline:2px solid var(--pri);outline-offset:-2px}
.plot{position:relative;height:190px;touch-action:pan-y}
.plot:focus-visible{outline:2px solid var(--pri);outline-offset:4px;border-radius:4px}
.plot svg{display:block;width:100%;height:100%;overflow:visible}
.plot text{font-size:11.5px;fill:var(--mut);font-variant-numeric:tabular-nums}
.h-tip{position:absolute;top:0;padding:5px 9px;border:1px solid var(--bdr);border-radius:7px;background:var(--card);box-shadow:var(--shd);font-size:.78rem;color:var(--mut);white-space:nowrap;pointer-events:none}
.h-tip strong{display:block;font-size:.92rem;color:var(--fg);font-variant-numeric:tabular-nums}
.h-foot{display:flex;justify-content:space-between;align-items:center;flex-wrap:wrap;gap:4px 14px;margin-top:10px;font-size:.83rem;color:var(--mut);font-variant-numeric:tabular-nums}
.h-foot b{color:var(--fg);font-weight:600}
.h-foot span span{margin-right:14px;white-space:nowrap}
.lnk{background:none;border:0;padding:4px 0;color:var(--pri);font-size:.83rem;font-weight:500;cursor:pointer}
.lnk:hover{text-decoration:underline}
.lnk:focus-visible{outline:2px solid var(--pri);outline-offset:2px;border-radius:3px}
.card-tight{margin-bottom:14px}
@media(max-width:780px){.grid{grid-template-columns:1fr 1fr}.kpi-hero strong{font-size:1.75rem}}
@media(max-width:600px){
  .hdr-in{padding:12px 14px}
  main{padding:14px 12px}
  nav{padding:0 12px}
  .card{padding:14px}
  .row{grid-template-columns:1fr;gap:4px}
  td:first-child{width:46%}
  td:last-child{text-align:right}
  .btn{min-height:42px}
  input,select{min-height:42px;font-size:.95rem}
  .btn-bar .btn{flex:1 1 auto;text-align:center}
}
@media(max-width:480px){
  .grid{grid-template-columns:1fr}
  .kpi{min-height:auto;flex-direction:row;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:4px 10px}
  .kpi label{margin-bottom:0}
  .kpi-hero{flex-direction:column;align-items:flex-start}
  .kpi-hero strong{font-size:1.55rem}
  td:first-child,td:last-child{display:block;width:100%;text-align:left;padding:2px 0}
  tr{display:block;padding:7px 0;border-bottom:1px solid var(--bdr-s)}
  tr:last-child{border-bottom:0}
  td{border-bottom:0}
  .btn-bar .btn{width:100%}
}
</style>
<script>try{const t=localStorage.getItem('otn_theme');if(t==='dark'||t==='light')document.documentElement.setAttribute('data-theme',t);}catch{}</script>
</head>
<body>
<header>
  <div class="hdr-in">
    <div class="brand">
      <div class="brand-ico" aria-hidden="true">
        <svg viewBox="0 0 24 24" width="20" height="20" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M14 14.76V3.5a2.5 2.5 0 0 0-5 0v11.26a4.5 4.5 0 1 0 5 0z"/></svg>
      </div>
      <div class="brand-txt">
        <h1 id="hdrName">OpenTempNode</h1>
        <small id="hdrMeta">Laden...</small>
      </div>
    </div>
    <div class="hdr-ctl">
      <span id="hdrBadge" class="hdr-stat" role="status">Laden</span>
      <button id="btnTheme" class="theme-btn" type="button" onclick="toggleTheme()"><svg viewBox="0 0 24 24" aria-hidden="true"><path id="themeIco"/></svg></button>
    </div>
  </div>
</header>
<div class="nav-wrap">
  <nav id="tabs">
    <button class="act" data-t="status">Status</button>
    <button data-t="wifi">Netwerk</button>
    <button data-t="api">Sensor &amp; API</button>
    <button data-t="sys">Systeem</button>
    <button data-t="maint">Onderhoud</button>
    <button data-t="help">Hulp</button>
  </nav>
</div>
<main>
  <div id="offline" class="msg bad hide" role="alert"></div>
  <div id="netInfo" class="msg info hide"><span id="netInfoTxt"></span><button id="btnForceWifi" class="btn sec hide" type="button" onclick="forceWifi()">Toch opslaan</button><button id="btnCloseTest" class="btn sec hide" type="button" onclick="closeTest(_last.wifi_test_id);renderNet(_last)">Sluiten</button></div>
  <div id="msg" class="msg hide"></div>
  <section id="tab-setup" class="hide">
    <div class="card">
      <h2>Eerste keer instellen</h2>
      <p class="hint" style="font-size:.9rem;margin-bottom:14px">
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

      <div id="setupWifiBox" style="margin-top:14px;padding-top:12px;border-top:1px solid var(--bdr-s)">
        <h3 style="border-bottom:0;padding-bottom:4px;margin-bottom:4px">Jouw WiFi-netwerk</h3>
        <p id="setupWifiHint" class="hint" style="font-size:.86rem;margin:0 0 10px"></p>
        <button class="btn sec" type="button" onclick="scanSetupWifi()">Netwerken scannen</button>
        <div id="setupScanList" class="scan-grid"></div>
        <div class="row">
          <div>
            <label class="f" for="setup_ssid">WiFi-naam (SSID)</label>
            <input id="setup_ssid" maxlength="32" placeholder="Naam van jouw WiFi">
          </div>
          <div>
            <label class="f" for="setup_wifi_pwd">WiFi-wachtwoord</label>
            <input id="setup_wifi_pwd" type="password" maxlength="64" autocomplete="off" placeholder="Leeg bij open WiFi">
          </div>
        </div>
      </div>

      <div class="btn-bar">
        <button id="btnSetup" class="btn ok" type="button" onclick="submitSetup()">Opslaan &amp; starten</button>
        <button id="btnSetupReload" class="btn hide" type="button" onclick="location.reload()">Doorgaan naar inloggen</button>
      </div>
      <div id="setupDone" class="note-box hide"></div>
    </div>
  </section>

  <div id="updBanner" class="msg info hide">
    <span id="updBannerTxt"></span>
    <button class="btn ok" style="min-height:32px;padding:6px 12px" onclick="installOta()">OK &ndash; installeer</button>
  </div>

  <section id="tab-status">
    <div class="grid kpi-gap">
      <div class="kpi kpi-hero"><label id="sTempLbl">Actuele temperatuur</label><div class="hero-row"><strong id="sTemp">-</strong><span id="sTrend" class="hint trend hide"></span></div><span id="sTempCal" class="hint hide" style="margin-top:4px;font-size:.73rem"></span></div>
      <div class="kpi"><label>Min / Max sinds start</label><strong id="sMinMax">-</strong></div>
      <div class="kpi"><label>Geldige metingen</label><strong id="sCount">0</strong></div>
      <div class="kpi"><label>WiFi signaal (RSSI)</label><strong id="sRssi">-</strong></div>
    </div>
    <div class="card">
      <div class="h-head">
        <h3 id="hTitle">Temperatuurverloop</h3>
        <div class="h-ctl">
          <div id="hWhat" class="seg hide" role="group" aria-label="Meetwaarde"><button type="button" onclick="setHist('what',0)">Temperatuur</button><button type="button" id="hSecond" onclick="setHist('what',1)">-</button></div>
          <div id="hSpan" class="seg hide" role="group" aria-label="Periode"><button type="button" onclick="setHist('span',0)">24 uur</button><button type="button" onclick="setHist('span',1)">7 dagen</button></div>
        </div>
      </div>
      <div id="hEmpty" class="hint">Het verloop verschijnt hier na de eerste metingen.</div>
      <div id="hPlot" class="plot hide" tabindex="0" role="img"></div>
      <div id="hFoot" class="h-foot hide"><span id="hStat"></span><button class="lnk" type="button" onclick="exportCsv()">Downloaden als CSV</button></div>
    </div>
    <div class="card tbl-card">
      <h3>Meet- &amp; verzendstatus</h3>
      <table>
        <tr><td>Sensorstatus</td><td id="sSensor">-</td></tr>
        <tr><td>Sensortype / adres</td><td id="sOw">-</td></tr>
        <tr id="rowHum" class="hide"><td>Luchtvochtigheid (DHT22)</td><td id="sHum">-</td></tr>
        <tr id="rowPres" class="hide"><td>Luchtdruk (BMP280)</td><td id="sPres">-</td></tr>
        <tr><td>Laatste geldige meting</td><td id="sLastRead">-</td></tr>
        <tr><td>Laatste succesvolle verzending</td><td id="sLastSend">-</td></tr>
        <tr id="rowLastFail" class="hide"><td>Laatste mislukte verzending</td><td id="sLastFail">-</td></tr>
        <tr><td>Laatste API HTTP-code</td><td id="sHttp">-</td></tr>
        <tr><td>Verzonden / Mislukt</td><td id="sTxStats">-</td></tr>
        <tr id="rowBuf" class="hide"><td>Meetbuffer</td><td id="sBuf">-</td></tr>
        <tr id="rowFwUpd" class="no-bdr"><td>Firmware-update</td><td id="sOta">-</td></tr>
        <tr id="rowErr" class="hide"><td>Laatste foutmelding</td><td id="sErr">-</td></tr>
      </table>
      <div class="btn-bar">
        <button class="btn" onclick="doPost('/api/sensor/read','Meting uitgevoerd')">Nu meten</button>
        <button class="btn ok" onclick="runTestSend()">Test API-verzending</button>
      </div>
    </div>
    <div class="card">
      <h3>Verbindingen</h3>
      <table>
        <tr><td>WiFi</td><td id="cmWifi">-</td></tr>
        <tr><td>IP-adres</td><td id="cmIp">-</td></tr>
        <tr><td>Tijd (NTP)</td><td id="cmNtp">-</td></tr>
        <tr><td>API-server</td><td id="cmApi">-</td></tr>
        <tr class="no-bdr"><td>TLS-beveiliging</td><td id="cmTls">-</td></tr>
      </table>
    </div>
  </section>

  <section id="tab-wifi" class="hide">
    <div class="card tbl-card">
      <h3>Huidige verbinding</h3>
      <table>
        <tr><td>Status</td><td id="wStatus">-</td></tr>
        <tr><td>IP-adres</td><td id="wIp">-</td></tr>
        <tr><td>Signaalsterkte (RSSI)</td><td id="wRssi">-</td></tr>
        <tr><td>Onderbrekingen</td><td id="wDisc">0</td></tr>
        <tr><td>Laatste verbinding</td><td id="wLastConn">-</td></tr>
        <tr><td>Laatste onderbreking</td><td id="wLastDisc">-</td></tr>
        <tr><td>Tijd (NTP)</td><td id="wNtp">-</td></tr>
        <tr class="no-bdr"><td>Noodnetwerk (hotspot)</td><td id="wAp">-</td></tr>
      </table>
      <div class="btn-bar">
        <button class="btn sec" onclick="scanWifi()">Netwerken scannen</button>
      </div>
      <div id="scanList" class="scan-grid"></div>
    </div>
    <div class="card">
      <h3>WiFi-instellingen</h3>
      <div class="row">
        <div>
          <label class="f" for="wifi_ssid">Netwerknaam (SSID)</label>
          <input id="wifi_ssid" maxlength="32">
        </div>
        <div>
          <label class="f" for="wifi_password">WiFi-wachtwoord</label>
          <input id="wifi_password" type="password" maxlength="64" autocomplete="off" placeholder="Leeg laten om huidige te behouden">
          <div class="hint" id="wifiPwdHint"></div>
        </div>
      </div>
      <div id="wifiTxPowerWrap" class="hide" style="margin-top:4px">
        <div class="row">
          <div>
            <label class="f" for="wifi_tx_power">Zendvermogen (TX-power, ESP32)</label>
            <select id="wifi_tx_power">
              <option value="0">Standaard (maximaal, 19.5 dBm)</option>
              <option value="17">17 dBm (licht verlaagd)</option>
              <option value="15">15 dBm (lager piekverbruik)</option>
              <option value="13">13 dBm (aanbevolen bij zwakke adapter)</option>
              <option value="11">11 dBm (laag)</option>
              <option value="8">8.5 dBm (zeer laag, dichtbij router)</option>
            </select>
            <div class="hint">Verlagen helpt op ESP32-bordjes die bij piekbelasting via een 5V-adapter instabiel worden.</div>
          </div>
          <div></div>
        </div>
      </div>
      <div class="btn-bar">
        <button class="btn" onclick="saveWifi()">Testen en opslaan</button>
        <button class="btn bad" onclick="if(confirm('WiFi-wachtwoord wissen (bijv. voor een open netwerk)?'))saveCfg({clear_wifi_password:true})">WiFi-wachtwoord wissen</button>
      </div>
      <div class="hint">Nieuwe WiFi-gegevens worden eerst geprobeerd. Werken ze niet, dan gaat het apparaat terug naar het huidige netwerk.</div>
    </div>
    <div class="card">
      <h3>Reserve-WiFi</h3>
      <label class="chk"><input type="checkbox" id="wifi2_enabled" onchange="toggleSpare()"> Een tweede netwerk gebruiken als het gewone wegvalt</label>
      <div id="spareBox">
        <div class="row">
          <div><label class="f" for="wifi2_ssid">Netwerknaam (SSID)</label><input id="wifi2_ssid" maxlength="32"></div>
          <div><label class="f" for="wifi2_password">WiFi-wachtwoord</label><input id="wifi2_password" type="password" maxlength="64" autocomplete="off" placeholder="Leeg laten om huidige te behouden"><div class="hint" id="wifi2PwdHint"></div></div>
        </div>
      </div>
      <div class="hint">Op het reservenetwerk kijkt het apparaat na 10 minuten, en daarna steeds minder vaak, of het gewone netwerk terug is. De verbinding is dan even weg. De gegevens worden bij het opslaan niet getest: zet je router een keer uit om te zien of het werkt.</div>
      <div class="btn-bar"><button class="btn" onclick="saveSpare()">Reserve-WiFi opslaan</button></div>
    </div>
    <div class="card">
      <h3>DNS-servers</h3>
      <label class="chk"><input type="checkbox" id="dns_external" onchange="toggleDns()"> Alleen externe DNS-servers gebruiken (niet die van de router)</label>
      <div id="dnsRow" class="row">
        <div><label class="f" for="dns_server_1">DNS-server 1</label><input id="dns_server_1" maxlength="15" inputmode="decimal" placeholder="9.9.9.9"></div>
        <div><label class="f" for="dns_server_2">DNS-server 2 (optioneel)</label><input id="dns_server_2" maxlength="15" inputmode="decimal" placeholder="149.112.112.112"></div>
      </div>
      <div class="hint">Standaard ingevuld: Quad9. Namen die alleen je router kent (zoals <code>server.lan</code>) werken dan niet meer; gebruik daarvoor een IP-adres. Blokkeert je netwerk externe DNS, dan zijn de API en de tijdserver onbereikbaar. Deze webinterface blijft altijd werken.</div>
      <div class="btn-bar"><button class="btn" onclick="saveDns()">DNS opslaan</button></div>
    </div>
    <div id="mdnsCard" class="card hide">
      <h3>Naam op je netwerk</h3>
      <label class="chk"><input type="checkbox" id="mdns_enabled"> Bereikbaar via een vaste naam (mDNS)</label>
      <div class="hint"><span id="mdnsNow"></span> Handig als het IP-adres wisselt. De naam komt van de apparaatnaam en is zichtbaar voor iedereen op hetzelfde netwerk; inloggen blijft verplicht.</div>
      <div class="btn-bar"><button class="btn" onclick="saveCfg({mdns_enabled:$('mdns_enabled').checked})">Opslaan</button></div>
    </div>
  </section>

  <section id="tab-api" class="hide">
    <div class="card">
      <h3>Apparaat &amp; sensor</h3>
      <div class="row">
        <div>
          <label class="f" for="device_name">Apparaatnaam</label>
          <input id="device_name" maxlength="64">
        </div>
        <div>
          <label class="f" for="device_id">Unieke Identifier (device_id)</label>
          <input id="device_id" maxlength="48">
          <div class="hint">Standaard het chip-id; alleen wijzigen om een bestaand ID over te nemen.</div>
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
      <details class="adv cal-adv">
        <summary>Sensorcalibratie (optioneel)</summary>
        <div class="row">
          <div>
            <label class="f" for="temp_offset_c">Temperatuurcorrectie (&deg;C, -10..+10)</label>
            <input id="temp_offset_c" type="number" step="0.1" min="-10" max="10" value="0">
          </div>
          <div id="calHumWrap" class="hide">
            <label class="f" for="hum_offset_pct">Luchtvochtigheidscorrectie (%, -20..+20)</label>
            <input id="hum_offset_pct" type="number" step="0.1" min="-20" max="20" value="0">
          </div>
          <div id="calPresWrap" class="hide">
            <label class="f" for="pres_offset_hpa">Luchtdrukcorrectie (hPa, -50..+50)</label>
            <input id="pres_offset_hpa" type="number" step="0.1" min="-50" max="50" value="0">
          </div>
        </div>
        <div id="calPreview" class="hint" style="margin-top:6px">Wordt alleen toegepast op geldige metingen vóór API-verzending.</div>
      </details>
    </div>
    <div class="card">
      <h3>Server &amp; beveiliging</h3>
      <div class="api-box" style="margin-top:0">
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
      <div id="httpCredWarn" class="note-box hide">Let op: HTTP verstuurt API-key/tokens onversleuteld. Gebruik bij voorkeur HTTPS of alleen <code>hmac_only</code> op een vertrouwd lokaal netwerk.</div>
      <div class="row">
        <div><label class="f" for="api_host">Serveradres (domein of IP)</label><input id="api_host" maxlength="128" placeholder="bijv. domein.nl"></div>
        <div><label class="f" for="api_path">API-pad</label><input id="api_path" maxlength="128" placeholder="/includes/public/meting.inc.php"></div>
      </div>
      <div class="row">
        <div><label class="f" for="timeout_sec">HTTP time-out (sec)</label><input id="timeout_sec" type="number" min="3" max="60"></div>
        <div></div>
      </div>
      <label class="chk"><input type="checkbox" id="buffer_enabled"> Metingen bewaren bij een storing en later nazenden</label>
      <div class="hint">Zet dit alleen aan als je server het veld <code>measured_at</code> verwerkt; anders krijgen oude metingen de ontvangsttijd. De buffer staat in het werkgeheugen en gaat verloren bij stroomuitval.</div>
      <div class="sub-h">Authenticatie</div>
      <div class="row">
        <div>
          <label class="f" for="api_key">API-key (optioneel)</label>
          <input id="api_key" type="password" maxlength="128" placeholder="Leeg laten om huidige te behouden">
          <div class="hint" id="apiKeyHint"></div>
        </div>
        <div>
          <label class="f" for="auth_mode">Authenticatiemodus</label>
          <select id="auth_mode" onchange="toggleAuthMode()">
            <option value="bearer">Bearer / X-API-Key (standaard, compatibel)</option>
            <option value="hmac_only">Alleen HMAC-SHA256 (geen sleutel in header)</option>
          </select>
        </div>
      </div>
      <div class="row">
        <div>
          <label class="f" for="hmac_secret">HMAC-secret (optioneel, apart)</label>
          <input id="hmac_secret" type="password" maxlength="128" placeholder="Leeg laten om huidige te behouden">
          <div class="hint" id="hmacSecretHint"></div>
        </div>
        <div></div>
      </div>
      <div id="hmacChkRow"><label class="chk"><input type="checkbox" id="api_hmac"> Verzend extra HMAC-SHA256 handtekening (X-Signature)</label></div>
      <div class="btn-bar">
        <button class="btn" onclick="saveApi()">Instellingen opslaan</button>
        <button class="btn bad" onclick="if(confirm('API-key wissen?'))saveCfg({clear_api_key:true})">API-key wissen</button>
        <button class="btn bad" onclick="if(confirm('HMAC-secret wissen?'))saveCfg({clear_hmac_secret:true})">HMAC-secret wissen</button>
      </div>
    </div>
    <div class="card">
      <h3>Extra's</h3>
      <label class="chk"><input type="checkbox" id="limits_enabled" onchange="toggleLimits()"> Direct melden aan de server bij te koud of te warm</label>
      <div id="limitsBox">
        <div class="row">
          <div><label class="f" for="limit_min_c">Ondergrens (&deg;C)</label><input id="limit_min_c" type="number" step="0.5" min="-40" max="85"></div>
          <div><label class="f" for="limit_max_c">Bovengrens (&deg;C)</label><input id="limit_max_c" type="number" step="0.5" min="-40" max="85"></div>
        </div>
      </div>
      <div class="hint">Het apparaat meet dan elke minuut en stuurt bij het passeren van een grens meteen een gewone meting, zonder op het meetinterval te wachten. Ook als de temperatuur weer normaal is. Een waarschuwing versturen doet je server.</div>
      <label class="chk" style="margin-top:16px"><input type="checkbox" id="reading_api_enabled"> Uitlezen door Home Assistant of een eigen script toestaan</label>
      <div class="hint">De laatste meting staat dan op <code>/api/reading</code>, met dezelfde inlog als deze pagina. Er verschijnt niets vanzelf in Home Assistant. <a href="https://github.com/Laav/OpenTempNode/blob/main/docs/home-assistant.md" target="_blank" rel="noopener">Voorbeeld en uitleg</a>.</div>
      <label class="chk" style="margin-top:16px"><input type="checkbox" id="health_enabled"> Gezondheid van het bordje meesturen naar de server</label>
      <div class="hint">Vrij geheugen, reden van de laatste herstart en aantallen storingen gaan mee met elke meting. Bij een kapotte sensor komt er een bericht zonder meting. Zet dit pas aan als je server het <a href="https://github.com/Laav/OpenTempNode/blob/main/docs/portal-koppeling.md" target="_blank" rel="noopener">verwerkt</a>.</div>
      <div class="btn-bar"><button class="btn" onclick="saveExtras()">Extra's opslaan</button></div>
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
        <tr><td>Meetschema</td><td id="ySched">-</td></tr>
        <tr><td>Uptime</td><td id="yUp">-</td></tr>
        <tr><td>Vrij geheugen (heap)</td><td id="yHeap">-</td></tr>
        <tr><td>Heap fragmentatie</td><td id="yFrag">-</td></tr>
        <tr><td>Reset-reden</td><td id="yReset">-</td></tr>
        <tr id="rowResetInfo" class="hide"><td>Reset-info (epc1)</td><td id="yResetInfo" style="word-break:break-all;font-family:monospace;font-size:.8rem">-</td></tr>
        <tr id="rowPrevStop" class="hide"><td>Vorige stop (RTC)</td><td id="yPrevStop">-</td></tr>
        <tr><td>NTP gesynchroniseerd</td><td id="yNtp">-</td></tr>
      </table>
    </div>
    <div class="card tbl-card">
      <h3>Netwerkdiagnose</h3>
      <table>
        <tr><td>Toestand</td><td id="nPhase">-</td></tr>
        <tr><td>Radio / kanaal</td><td id="nRadio">-</td></tr>
        <tr><td>IP-adres via DHCP</td><td id="nDhcp">-</td></tr>
        <tr><td>Verbindingspogingen</td><td id="nTries">-</td></tr>
        <tr><td>Reden laatste onderbreking</td><td id="nReason">-</td></tr>
        <tr><td>Duur huidige storing</td><td id="nOut">-</td></tr>
        <tr><td>Hotspot</td><td id="nAp">-</td></tr>
        <tr class="no-bdr"><td>DNS / verzenden</td><td id="nTx">-</td></tr>
      </table>
      <div class="btn-bar"><button class="btn sec" type="button" onclick="exportDiag()">Diagnose downloaden</button></div>
      <div class="hint">Het bestand bevat geen wachtwoorden, sleutels, netwerknamen of adressen.</div>
    </div>
    <div class="card">
      <h3>Recente meldingen</h3>
      <div id="yDebugNote" class="note-box hide" style="margin:0 0 10px"><strong>BETA DEBUG actief:</strong> uitgebreide sensor-, netwerk- en heap-logging.</div>
      <pre id="yLog">Laden...</pre>
      <div class="hint" style="margin-top:6px">Toont maximaal de laatste 10 meldingen met bordtijd (<code>HH:MM:SS</code>) zodra NTP actief is; daarvóór uptime in seconden. <code>(3x)</code>: dezelfde melding kwam drie keer voor.</div>
      <div id="yPrevLogWrap" class="hide" style="margin-top:12px">
        <div class="hint" style="margin-bottom:5px"><strong>Opgeslagen log vóór laatste TX/herstart:</strong></div>
        <pre id="yPrevLog"></pre>
      </div>
    </div>
    <div class="card">
      <h3>Over OpenTempNode</h3>
      <p class="hint" style="font-size:.86rem;line-height:1.55;margin:0">
        Compacte open-source firmware (MIT) voor DS18B20-, DHT22- en BMP280-sensoren op ESP8266, ESP32 en ESP32-S3.
        Ontwikkeld voor betrouwbare, zelfstandige werking met strikte HTTPS/TLS-validatie en ondertekende updates.
        Met dank aan Sensor.Community, OneWireNg, DHTesp, ArduinoJson en ESP Web Tools.
      </p>
    </div>
  </section>

  <section id="tab-maint" class="hide">
    <div class="card">
      <h3>Firmware-update</h3>
      <div class="fw-sum">
        <div><label>Geïnstalleerde versie</label><strong id="mCurFw">-</strong></div>
        <div><label>Status</label><strong id="mOtaStat">-</strong></div>
        <div><label>Kanaal</label><strong id="mOtaChan">-</strong></div>
      </div>
      <label class="chk"><input type="checkbox" id="ota_check_enabled" onchange="toggleOtaDays()"> Automatisch zoeken naar updates (alleen melden, nooit automatisch installeren)</label>
      <div class="row">
        <div><label class="f" for="ota_check_days">Controle-interval (1&ndash;93 dagen)</label><input id="ota_check_days" type="number" min="1" max="93"></div>
        <div><label class="f" for="ota_channel">Updatekanaal</label>
          <select id="ota_channel">
            <option value="stable">Stable (aanbevolen)</option>
            <option value="beta">Beta (testversies)</option>
          </select>
        </div>
      </div>
      <div id="portalUpdWrap">
        <label class="chk"><input type="checkbox" id="portal_updates_enabled"> Updates uitvoeren die de server klaarzet</label>
        <div class="hint">De server kiest het moment; het apparaat installeert alleen ondertekende firmware uit het updatekanaal hierboven en herstart daarna.<span id="portalUpdRisk"> Dit bordje kan niet vanzelf terug naar de vorige versie: start een update niet, dan is USB nodig.</span></div>
      </div>
      <details class="adv">
        <summary>Geavanceerde update-instellingen</summary>
        <label class="f" for="ota_manifest_url">OTA manifest basis-URL (https://...)</label>
        <input id="ota_manifest_url" maxlength="192" placeholder="bijv. https://domein.nl/ota">
        <div class="hint">Bij een basis-URL wordt automatisch <code>/stable-v2.json</code> of <code>/beta-v2.json</code> gebruikt. Het manifest moet ondertekend zijn met een sleutel die deze firmware vertrouwt.</div>
        <label class="chk"><input type="checkbox" id="ota_report_header"> <span>Stuur header <code>X-Update-Available</code> mee naar API (standaard uit)</span></label>
      </details>
      <div class="btn-bar">
        <button class="btn" onclick="saveOta()">Instellingen opslaan</button>
        <button class="btn sec" onclick="checkUpdate()">Nu controleren</button>
        <button class="btn ok hide" id="btnInstallOta" onclick="installOta()">Installeer update</button>
      </div>
      <div id="updOut" class="hint upd-out"></div>
    </div>
    <div id="otaUploadCard" class="card">
      <h3>Handmatig bijwerken (.bin)</h3>
      <div id="otaBinInfo" class="bin-box">
        Benodigd bestand voor dit bordje: <strong id="otaBinName">-</strong><br>
        <a href="https://github.com/Laav/OpenTempNode/releases" target="_blank" rel="noopener">Alle releases op GitHub</a>
        <span id="otaDirectLinks"></span>
        <div class="hint">Alleen ondertekende firmware (OTN-1.5.3 of nieuwer) wordt geaccepteerd. Een oudere versie terugzetten kan via USB.</div>
      </div>
      <form id="otaForm" onsubmit="return uploadOta(event)">
        <label class="f" for="otaFile">Kies firmwarebestand (.bin)</label>
        <div class="upload-row">
          <input type="file" id="otaFile" accept=".bin" required>
          <button class="btn" id="btnUploadOta" type="submit">Uploaden &amp; bijwerken</button>
        </div>
      </form>
      <div id="otaNoSupport" class="note-box hide">Dit bordje ondersteunt geen zelfstandige firmware-update (OTA). Controleren op nieuwe versies blijft beschikbaar; updaten gaat via USB.</div>
      <div id="otaAdminReq" class="note-box hide">Let op: stel eerst een admin-wachtwoord in onder <em>Webinterface beveiliging</em> om OTA-updates, firmware-upload (.bin) en de manifest-URL te gebruiken.</div>
      <div id="otaPct" class="hint"></div>
    </div>
    <div class="card">
      <h3>Beheertoegang</h3>
      <div class="row">
        <div><label class="f" for="admin_user">Gebruikersnaam</label><input id="admin_user" maxlength="32"></div>
        <div><label class="f" for="admin_password">Nieuw admin-wachtwoord</label><input id="admin_password" type="password" maxlength="64" placeholder="Leeg laten om te behouden"></div>
      </div>
      <div class="hint" id="admHint"></div>
      <div class="btn-bar">
        <button class="btn" onclick="saveCfg({admin_user:val('admin_user'),admin_password:val('admin_password')})">Beveiliging opslaan</button>
      </div>
      <div class="hint" style="margin-top:8px">Een beheerwachtwoord is verplicht. Wachtwoord vergeten? Sluit het bordje aan via USB en kies op de flasherpagina <em>Erase device</em>.</div>
    </div>
    <div class="card">
      <h3>Configuratie back-up (export &amp; import)</h3>
      <p class="hint" style="margin:0 0 10px">
        Exporteert veilige gebruikersinstellingen als JSON (versie <code>config_version: 1</code>).
        Wachtwoorden, API-keys en HMAC-secrets worden <strong>nooit</strong> geëxporteerd en blijven bij import behouden.
      </p>
      <div class="btn-bar" style="border-top:0;padding-top:0;margin-top:0">
        <button class="btn sec" type="button" onclick="exportConfig()">Configuratie downloaden</button>
      </div>
      <div style="margin-top:12px;padding-top:12px;border-top:1px solid var(--bdr-s)">
        <label class="f" for="cfgFile" style="margin-top:0">Configuratie importeren (.json)</label>
        <div class="upload-row">
          <input type="file" id="cfgFile" accept=".json,application/json">
          <button class="btn" type="button" onclick="importConfig()">Importeren</button>
        </div>
        <div id="cfgImpOut" class="hint" style="margin-top:6px"></div>
      </div>
    </div>
    <div class="card danger-card">
      <h3>Apparaatbeheer</h3>
      <div class="btn-bar" style="border-top:0;padding-top:0;margin-top:0">
        <button class="btn sec" onclick="if(confirm('Apparaat herstarten?'))doPost('/api/reboot','Herstarten gestart')">Herstart apparaat</button>
        <button class="btn bad" onclick="if(confirm('Alle instellingen wissen en terug naar fabrieksinstellingen?'))doPost('/api/factory-reset','Fabrieksinstellingen hersteld')">Fabrieksinstellingen herstellen</button>
      </div>
    </div>
  </section>

  <section id="tab-help" class="hide">
    <div class="card">
      <h3>Bord &amp; pinnen</h3>
      <div class="row" style="align-items:end">
        <div>
          <label class="f" for="helpBoard" style="margin-top:0">Kies jouw bordje (automatisch geselecteerd)</label>
          <select id="helpBoard" onchange="window._helpUserPicked=true;updateHelpBoard()">
            <option value="esp8266-nodemcu">ESP8266 (NodeMCU / D1 mini)</option>
            <option value="esp32">ESP32 (WROOM-32 / DevKit)</option>
            <option value="esp32-s3">ESP32-S3 (DevKitC-1 / S3 Mini)</option>
          </select>
        </div>
        <div class="hint" id="helpBoardNote" style="margin-bottom:8px"></div>
      </div>
      <div class="help-pins">
        <div class="help-pin"><label>Voeding / Massa</label><strong>3V3 &bull; GND</strong></div>
        <div class="help-pin"><label>DS18B20 / DHT22</label><strong id="hpOw">D7 (GPIO13)</strong></div>
        <div class="help-pin"><label>BMP280 SDA</label><strong id="hpSda">D2 (GPIO4)</strong></div>
        <div class="help-pin"><label>BMP280 SCL</label><strong id="hpScl">D1 (GPIO5)</strong></div>
        <div class="help-pin"><label>Firmware (.bin)</label><strong id="hpBin">esp8266-nodemcu</strong></div>
      </div>
      <div class="note-box" id="helpAvoid" style="margin-top:10px"></div>
    </div>

    <div class="card">
      <h3>1. DS18B20 (temperatuur, 1-Wire)</h3>
      <div class="row" style="align-items:center">
        <div class="svg-wrap">
          <svg viewBox="0 0 268 112" width="100%" style="max-width:268px" aria-label="DS18B20 aansluitschema">
            <rect x="10" y="18" width="76" height="58" rx="6" fill="#2b3440"/>
            <text x="48" y="45" fill="#fff" font-size="11" text-anchor="middle" font-family="sans-serif">DS18B20</text>
            <text x="48" y="60" fill="#9fb0c3" font-size="9" text-anchor="middle" font-family="sans-serif">TO-92 / kabel</text>
            <line x1="86" y1="28" x2="180" y2="28" stroke="#dc3545" stroke-width="2.5"/>
            <line x1="86" y1="47" x2="180" y2="47" stroke="#d97706" stroke-width="2.5"/>
            <line x1="86" y1="66" x2="180" y2="66" stroke="#475569" stroke-width="2.5"/>
            <line x1="133" y1="28" x2="133" y2="33" stroke="#0f62fe" stroke-width="2"/>
            <rect x="126" y="33" width="14" height="9" rx="2" fill="#e2e8f0" stroke="#0f62fe" stroke-width="1.5"/>
            <line x1="133" y1="42" x2="133" y2="47" stroke="#0f62fe" stroke-width="2"/>
            <text x="144" y="40" fill="#0f62fe" font-size="8.5" font-family="sans-serif">4.7k&Omega;</text>
            <rect x="180" y="16" width="78" height="62" rx="6" fill="#eef2f6" stroke="#94a3b8"/>
            <text x="187" y="32" fill="#dc3545" font-size="10" font-weight="bold" font-family="sans-serif">3V3</text>
            <text id="svgDsData" x="187" y="51" fill="#b45309" font-size="10" font-weight="bold" font-family="sans-serif">D7 (G13)</text>
            <text x="187" y="70" fill="#334155" font-size="10" font-weight="bold" font-family="sans-serif">GND</text>
            <text x="134" y="99" fill="#5f6b7a" font-size="9" text-anchor="middle" font-family="sans-serif">Rood = 3V3 &bull; Geel/Wit = Data &bull; Zwart = GND</text>
          </svg>
        </div>
        <div>
          <p style="margin:0 0 6px;font-size:.91rem"><strong>Herkenning:</strong> kleine zwarte halfronde transistor (3 pootjes) óf waterdichte stalen probe aan een 3-aderige kabel.</p>
          <p class="hint" style="font-size:.85rem">Standaardpin: <strong id="txtDsPin">D7 (GPIO13)</strong>. Plaats een 4,7 k&Omega; weerstand tussen <code>3V3</code> en <code>DATA</code> (gebruik altijd <strong>3V3</strong>, nooit 5V).</p>
          <p class="hint" style="font-size:.82rem">Krijg je <code>-127 °C</code> of <code>Sensor niet gevonden</code>? Controleer voeding, massa en de 4,7 k&Omega; pull-up.</p>
        </div>
      </div>
    </div>

    <div class="card">
      <h3>2. DHT22 / AM2302 (temperatuur + luchtvochtigheid)</h3>
      <div class="row" style="align-items:center">
        <div class="svg-wrap">
          <svg viewBox="0 0 268 112" width="100%" style="max-width:268px" aria-label="DHT22 aansluitschema">
            <rect x="10" y="14" width="76" height="66" rx="6" fill="#f8fafc" stroke="#94a3b8" stroke-width="1.5"/>
            <line x1="22" y1="26" x2="74" y2="26" stroke="#cbd5e1" stroke-width="3"/>
            <line x1="22" y1="35" x2="74" y2="35" stroke="#cbd5e1" stroke-width="3"/>
            <line x1="22" y1="44" x2="74" y2="44" stroke="#cbd5e1" stroke-width="3"/>
            <text x="48" y="65" fill="#334155" font-size="11" font-weight="bold" text-anchor="middle" font-family="sans-serif">DHT22</text>
            <line x1="86" y1="28" x2="180" y2="28" stroke="#dc3545" stroke-width="2.5"/>
            <line x1="86" y1="47" x2="180" y2="47" stroke="#d97706" stroke-width="2.5"/>
            <line x1="86" y1="66" x2="180" y2="66" stroke="#475569" stroke-width="2.5"/>
            <rect x="180" y="16" width="78" height="62" rx="6" fill="#eef2f6" stroke="#94a3b8"/>
            <text x="187" y="32" fill="#dc3545" font-size="10" font-weight="bold" font-family="sans-serif">3V3</text>
            <text id="svgDhtData" x="187" y="51" fill="#b45309" font-size="10" font-weight="bold" font-family="sans-serif">D7 (G13)</text>
            <text x="187" y="70" fill="#334155" font-size="10" font-weight="bold" font-family="sans-serif">GND</text>
            <text x="134" y="99" fill="#5f6b7a" font-size="9" text-anchor="middle" font-family="sans-serif">Pin 1: VCC &bull; Pin 2: DATA &bull; Pin 4: GND (pin 3 leeg)</text>
          </svg>
        </div>
        <div>
          <p style="margin:0 0 6px;font-size:.91rem"><strong>Herkenning:</strong> witte geribbelde behuizing met 4 pootjes (of 3 pinnen op een printje: <code>+</code>, <code>out</code>, <code>-</code>).</p>
          <p class="hint" style="font-size:.85rem">Standaardpin: <strong id="txtDhtPin">D7 (GPIO13)</strong>. Kies in <em>Sensor &amp; API</em> sensortype <code>DHT22</code>. Bij een losse 4-pins sensor is vaak een 10 k&Omega; pull-up nodig tussen <code>3V3</code> en <code>DATA</code>.</p>
        </div>
      </div>
    </div>

    <div class="card">
      <h3>3. BMP280 (temperatuur + luchtdruk, I2C)</h3>
      <div class="row" style="align-items:center">
        <div class="svg-wrap">
          <svg viewBox="0 0 268 122" width="100%" style="max-width:268px" aria-label="BMP280 aansluitschema">
            <rect x="10" y="14" width="76" height="76" rx="6" fill="#4c1d95"/>
            <rect x="36" y="32" width="18" height="18" rx="2" fill="#cbd5e1"/>
            <text x="48" y="74" fill="#fff" font-size="11" font-weight="bold" text-anchor="middle" font-family="sans-serif">BMP280</text>
            <line x1="86" y1="24" x2="180" y2="24" stroke="#dc3545" stroke-width="2.5"/>
            <line x1="86" y1="42" x2="180" y2="42" stroke="#475569" stroke-width="2.5"/>
            <line x1="86" y1="60" x2="180" y2="60" stroke="#0f62fe" stroke-width="2.5"/>
            <line x1="86" y1="78" x2="180" y2="78" stroke="#198754" stroke-width="2.5"/>
            <rect x="180" y="12" width="78" height="78" rx="6" fill="#eef2f6" stroke="#94a3b8"/>
            <text x="187" y="28" fill="#dc3545" font-size="10" font-weight="bold" font-family="sans-serif">3V3</text>
            <text x="187" y="46" fill="#334155" font-size="10" font-weight="bold" font-family="sans-serif">GND</text>
            <text id="svgBmpSda" x="187" y="64" fill="#0f62fe" font-size="10" font-weight="bold" font-family="sans-serif">D2 (SDA)</text>
            <text id="svgBmpScl" x="187" y="82" fill="#198754" font-size="10" font-weight="bold" font-family="sans-serif">D1 (SCL)</text>
            <text id="svgBmpCap" x="134" y="109" fill="#5f6b7a" font-size="9" text-anchor="middle" font-family="sans-serif">VCC &bull; GND &bull; SDA (GPIO4) &bull; SCL (GPIO5)</text>
          </svg>
        </div>
        <div>
          <p style="margin:0 0 6px;font-size:.91rem"><strong>Herkenning:</strong> klein paars of blauw printplaatje met een zilveren metalen chipje (met gaatje) en 4 of 6 pinnen.</p>
          <p class="hint" style="font-size:.85rem">I2C-pinnen: <strong id="txtBmpPins">SDA = D2 (GPIO4), SCL = D1 (GPIO5)</strong>. Adres <code>0x76</code> of <code>0x77</code> wordt automatisch gevonden. Kies in <em>Sensor &amp; API</em> sensortype <code>BMP280</code>.</p>
        </div>
      </div>
    </div>

    <div class="card">
      <h3>Veelgestelde vragen</h3>
      <ul class="faq-list">
        <li><strong>Temperatuurverloop:</strong> elk punt in de grafiek is het gemiddelde over een kwartier. Het verloop staat in het werkgeheugen: een update of geplande herstart overleeft het, stroomuitval niet.</li>
        <li><strong>Bordje terugvinden op het netwerk:</strong> het meldt zich bij de router met de apparaatnaam. Een netwerkscanner of de apparatenlijst van je router toont die naam meestal bij het IP-adres.</li>
        <li><strong>Juiste firmware-update kiezen:</strong> gebruik bij handmatige upload op het tabblad <em>Onderhoud</em> altijd exact het bestand voor jouw bord (<code>opentempnode-esp8266-nodemcu.bin</code>, <code>opentempnode-esp32dev.bin</code> of <code>opentempnode-esp32s3.bin</code>) &mdash; nooit een <code>-merged.bin</code> (die is alleen voor eerste USB-installatie).</li>
        <li><strong>HTTPS werkt niet:</strong> controleer op <em>Systeem</em> of <strong>NTP gesynchroniseerd</strong> op <em>Ja</em> staat (de sensor heeft internettoegang nodig op poort UDP 123).</li>
        <li><strong>Andere pin gebruiken:</strong> gebruik je een andere GPIO-pin dan standaard? Pas die dan aan onder <em>Sensor &amp; API</em>; ongeldige flash- of bootpinnen worden automatisch geweigerd.</li>
        <li><strong>Tijdelijk WiFi-wachtwoord opzoeken:</strong> dit wachtwoord staat om veiligheidsredenen nooit in deze webinterface. Sluit het bordje via USB aan, open de <strong>OpenTempNode Firmware Flasher</strong> in <strong>Microsoft Edge</strong> en klik op <strong>Toon WiFi-wachtwoord</strong>.</li>
      </ul>
    </div>
  </section>
</main>
<footer class="site-ftr">
  <span id="ftrTime">Pagina geladen: -</span>
  <span><span id="ftrVer">OpenTempNode</span> &bull; <a href="https://github.com/Laav/OpenTempNode" target="_blank" rel="noopener">GitHub</a> &bull; <a href="https://github.com/Laav/OpenTempNode/releases" target="_blank" rel="noopener">Releases</a> &bull; MIT</span>
</footer>
<div id="toast" class="hide" role="status" aria-live="polite"></div>
<script>
const $=id=>document.getElementById(id),val=id=>$(id).value;
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const _busy={};
let _last=null,_statusReq=null,_pollTimer=null,_fails=0,_waiting=false,_usedAt=Date.now(),_savedSsid='',_savedSsid2='',_msgTimer=null,_testing=false;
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
    throw new Error(e.name==='AbortError'?'Het apparaat antwoordt niet op tijd. Probeer het zo opnieuw.'
      :e.message==='kapot'?'Het antwoord van het apparaat is niet compleet ontvangen. Probeer het opnieuw.'
      :'Geen verbinding met het apparaat. Controleer of je op hetzelfde netwerk zit.');
  }finally{clearTimeout(t);}
}
const post=(url,obj,ms)=>api(url,obj===undefined?{method:'POST'}:{method:'POST',headers:{'Content-Type':'application/json'},body:typeof obj==='string'?obj:JSON.stringify(obj)},ms);
// Runs one action at a time per key: a double click does nothing
async function once(key,fn){
  if(_busy[key])return;
  const ev=window.event,b=ev&&(ev.submitter||ev.currentTarget),btn=b&&b.tagName==='BUTTON'?b:null;
  _busy[key]=true;if(btn)btn.disabled=true;
  try{await fn();}catch(e){msg(e.message||'Actie mislukt','bad');}
  finally{_busy[key]=false;if(btn)btn.disabled=false;updateOtaAdminUi();}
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
const utf8Len=t=>new TextEncoder().encode(t).length;
function wifiError(ssid,pwd){
  if(utf8Len(ssid)>32)return 'De WiFi-naam is te lang (maximaal 32 bytes; é of een emoji telt voor meer).';
  const n=utf8Len(pwd);
  if(pwd&&!(n>=8&&n<=63)&&!/^[0-9a-f]{64}$/i.test(pwd))return 'Een WiFi-wachtwoord heeft 8 tot 63 tekens. Laat het leeg bij een open netwerk.';
  return '';
}
function toggleLimits(){$('limitsBox').classList.toggle('hide',!$('limits_enabled').checked);}
function toggleSpare(){$('spareBox').classList.toggle('hide',!$('wifi2_enabled').checked);}
function toggleDns(){$('dnsRow').classList.toggle('hide',!$('dns_external').checked);}
let _toastTimer=null,_curTab='status',_curFav='',_pageLoadedAt='';
function setFavicon(hex){
  if(_curFav===hex)return;_curFav=hex;
  const el=$('favicon');if(!el)return;
  el.href=`data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'%3E%3Crect width='16' height='16' rx='3' fill='%23${hex}'/%3E%3C/svg%3E`;
}
function setPageTitle(name){
  const n=(name||'').trim();
  document.title=n?`${n} - OpenTempNode`:'OpenTempNode';
}
function showToast(t,cls='ok',ms=4500){
  const el=$('toast');if(!el)return;
  el.textContent=t;el.className=cls;
  if(_toastTimer)clearTimeout(_toastTimer);
  _toastTimer=setTimeout(()=>el.classList.add('hide'),ms);
}
function msg(t,cls='ok'){const m=$('msg');m.textContent=t;m.className='msg '+cls;showToast(t,cls,5000);clearTimeout(_msgTimer);_msgTimer=setTimeout(()=>m.classList.add('hide'),cls==='bad'?15000:7000);}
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
  $('themeIco').setAttribute('d',dark?'M12 8a4 4 0 1 0 0 8 4 4 0 0 0 0-8zM12 2v2M12 20v2M2 12h2M20 12h2M4.9 4.9l1.4 1.4M17.7 17.7l1.4 1.4M4.9 19.1l1.4-1.4M17.7 6.3l1.4-1.4':'M21 12.8A9 9 0 1 1 11.2 3a7 7 0 0 0 9.8 9.8z');
  btn.title=dark?'Schakel naar lichte modus':'Schakel naar donkere modus';
  btn.setAttribute('aria-label',btn.title);
}
function toggleTheme(){
  const next=effectiveTheme()==='dark'?'light':'dark';
  document.documentElement.setAttribute('data-theme',next);
  try{localStorage.setItem('otn_theme',next);}catch{}
  syncThemeBtn();
}
function rssiPct(r){return Math.max(0,Math.min(100,Math.round(2*(r+100))));}
function fmtRssi(r){return `${r} dBm (${rssiPct(r)}%)`;}
const _helpPins={
  'esp8266-nodemcu':{ow:'D7 (GPIO13)',owSvg:'D7 (G13)',sda:'D2 (GPIO4)',sdaSvg:'D2 (SDA)',scl:'D1 (GPIO5)',sclSvg:'D1 (SCL)',cap:'VCC • GND • SDA (GPIO4) • SCL (GPIO5)',bin:'opentempnode-esp8266-nodemcu.bin',note:'Standaard voor NodeMCU v2/v3 en D1 mini (4 MB).',avoid:'Vermijd GPIO6–11 (flashgeheugen) en let op met boot-strapping pinnen GPIO0, GPIO2 en GPIO15.'},
  'esp32':{ow:'GPIO32',owSvg:'GPIO32',sda:'GPIO21',sdaSvg:'G21 (SDA)',scl:'GPIO22',sclSvg:'G22 (SCL)',cap:'VCC • GND • SDA (GPIO21) • SCL (GPIO22)',bin:'opentempnode-esp32dev.bin',note:'Standaard voor ESP32-WROOM-32 DevKit (dual-slot OTA met rollback).',avoid:'Vermijd GPIO6–11 (flashgeheugen) en GPIO34–39 (alleen input; ongeschikt voor DS18B20/DHT22).'},
  'esp32-s3':{ow:'GPIO4',owSvg:'GPIO4',sda:'GPIO8',sdaSvg:'G8 (SDA)',scl:'GPIO9',sclSvg:'G9 (SCL)',cap:'VCC • GND • SDA (GPIO8) • SCL (GPIO9)',bin:'opentempnode-esp32s3.bin',note:'Standaard voor ESP32-S3 DevKitC-1 / S3 Mini (native USB-C, rollback).',avoid:'Vermijd GPIO19/20 (native USB) en GPIO26–37 (flash/PSRAM op N8R2/N16R8).'}
};
function updateHelpBoard(){
  const sel=$('helpBoard');if(!sel)return;
  const p=_helpPins[sel.value]||_helpPins['esp8266-nodemcu'];
  $('hpOw').textContent=p.ow;$('hpSda').textContent=p.sda;$('hpScl').textContent=p.scl;$('hpBin').textContent=p.bin;
  $('helpBoardNote').textContent=p.note;$('helpAvoid').textContent=p.avoid;
  $('svgDsData').textContent=p.owSvg;$('svgDhtData').textContent=p.owSvg;
  $('svgBmpSda').textContent=p.sdaSvg;$('svgBmpScl').textContent=p.sclSvg;$('svgBmpCap').textContent=p.cap;
  $('txtDsPin').textContent=p.ow;$('txtDhtPin').textContent=p.ow;
  $('txtBmpPins').textContent=`SDA = ${p.sda}, SCL = ${p.scl}`;
}
// Wraps between the parts only, never inside a version or address
function setMeta(parts){
  const list=parts.filter(Boolean);
  $('hdrMeta').replaceChildren(...list.flatMap((t,i)=>{const sp=document.createElement('span');sp.textContent=t+(i<list.length-1?' •':'');return i?[' ',sp]:[sp];}));
}
function setPill(el,text,cls){el.textContent='';const sp=document.createElement('span');sp.className='pill '+cls;sp.textContent=text;el.appendChild(sp);}
function updateOtaAdminUi(){
  const otaOk=window._otaSupported!==false;
  const needAdm=window._admSet===false;
  $('otaBinInfo').classList.toggle('hide',!otaOk);
  $('otaForm').classList.toggle('hide',!otaOk);$('portalUpdWrap').classList.toggle('hide',!otaOk);
  $('portalUpdRisk').classList.toggle('hide',!_last||_last.hw_rollback!==false);
  $('otaFile').disabled=!otaOk||needAdm;$('btnUploadOta').disabled=!otaOk||needAdm;
  $('ota_manifest_url').disabled=needAdm;
  if(!otaOk){
    $('btnInstallOta').classList.add('hide');
    $('updBanner').classList.add('hide');
  }
  $('btnInstallOta').disabled=!otaOk||needAdm;
  $('otaNoSupport').classList.toggle('hide',otaOk);
  $('otaAdminReq').classList.toggle('hide',!otaOk||!needAdm);
}
function toggleAuthMode(){$('hmacChkRow').classList.toggle('hide',val('auth_mode')==='hmac_only');}
function toggleSensorPins(){
  const st=val('sensor_type');
  const isI2c=st==='bmp280';
  $('pinRowOw').classList.toggle('hide',isI2c);
  $('pinRowI2c').classList.toggle('hide',!isI2c);
  if($('calHumWrap'))$('calHumWrap').classList.toggle('hide',st!=='dht22');
  if($('calPresWrap'))$('calPresWrap').classList.toggle('hide',st!=='bmp280');
}
function showOffline(txt){$('offline').textContent=txt;$('offline').classList.toggle('hide',!txt);}
// At most one status request at a time; every caller gets the running one
function loadStatus(){
  return _statusReq||(_statusReq=fetchStatus().finally(()=>{_statusReq=null;}));
}
async function fetchStatus(){
  let r;
  try{r=await api('/api/status'+(Date.now()-_usedAt<60000?'?active=1':''),{},12000);}
  catch(e){
    if(++_fails>=2&&!_waiting)showOffline(_testing
      ?'Het apparaat probeert het andere WiFi-netwerk en is daar misschien al. Het nieuwe adres staat in je router. Lukt het niet, dan komt het apparaat hier vanzelf terug.'
      :e.message+' Deze pagina blijft het proberen; je invoer blijft staan.');
    return false;
  }
  if(!r.ok){
    if(!_waiting)showOffline(r.status===401?'Je bent niet meer ingelogd. Herlaad de pagina om opnieuw in te loggen.':(r.d.error||'Status ophalen mislukt'));
    return false;
  }
  if(_fails>=2&&!_waiting)showToast('Verbinding met het apparaat is hersteld','ok');
  _fails=0;showOffline('');
  _last=r.d;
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
const _failTxt={none:'-',not_found:'netwerk niet gevonden',auth_failed:'wachtwoord geweigerd',no_ip:'geen IP-adres gekregen (DHCP)',timeout:'geen antwoord van de router',lost:'verbinding verbroken'};
const _phases={not_configured:'Geen WiFi ingesteld',connecting:'Verbinden',waiting_ip:'Wacht op IP-adres',connected:'Verbonden',lost:'Verbinding verbroken; opnieuw verbinden',setup_ap:'Setup-hotspot actief',fallback_ap:'Nood-hotspot actief',ap_session:'Beheer via hotspot; WiFi-pogingen wachten even',reconnecting:'Nieuwe WiFi-poging, hotspot blijft aan',testing:'Nieuwe WiFi-instellingen testen',restoring:'Vorige WiFi-instellingen herstellen'};
// Remembers which failed test the user has seen; a new test shows its own result
function closeTest(id){sessionStorage.setItem('otn_closed',id);}
function renderNet(d){
  const hot=d.reached_via==='hotspot',ip=`http://${d.ip}/`;
  let t='',cls='info',force=false;
  const wasTesting=_testing;
  _testing=d.wifi_test==='running';if(_testing)closeTest('');
  if(_testing)t='De nieuwe WiFi-instellingen worden geprobeerd. Dit duurt hooguit een halve minuut...';
  else if(d.wifi_test==='failed'&&String(d.wifi_test_id)!==sessionStorage.getItem('otn_closed')&&(d.wifi_test_restored||!d.wifi_connected)){
    cls='bad';force=!!d.wifi_test_restored&&!!val('wifi_ssid')&&(val('wifi_ssid')!==_savedSsid||!!val('wifi_password'));
    t=`De nieuwe WiFi-instellingen werken niet: ${_failTxt[d.wifi_test_fail]||'onbekende reden'}. `+(d.wifi_test_restored?'De vorige instellingen zijn weer actief.':'Controleer naam en wachtwoord; de hotspot blijft beschikbaar.');
  }else if(d.wifi_test==='ok'&&!d.wifi_test_stored){cls='bad';t='De nieuwe WiFi-instellingen werken, maar konden niet worden opgeslagen. Na een herstart gelden de oude weer.';}
  else if(hot&&d.wifi_connected){cls='ok';t=`WiFi werkt. Verbind je telefoon of computer weer met je eigen netwerk en open ${ip}`+(d.ap_closing_sec?` De hotspot sluit over ongeveer ${d.ap_closing_sec} s.`:'');}
  else if(hot)t=d.ap_reason==='setup'?'Je beheert dit apparaat via de setup-hotspot. Stel op Netwerk je WiFi in.'
    :`Je beheert dit apparaat via de nood-hotspot, want de WiFi is onbereikbaar (${_failTxt[d.wifi_last_fail]||'-'}).`+(d.wifi_next_retry_sec?` Volgende poging over ${d.wifi_next_retry_sec} s.`:'');
  if(wasTesting&&d.wifi_test==='ok'){msg(`WiFi werkt en is opgeslagen. Adres: ${ip}`,'ok');loadCfg(['wifi_ssid','wifi_password']);}
  $('netInfoTxt').textContent=t;$('netInfo').className='msg '+cls+(t?'':' hide');
  $('btnForceWifi').classList.toggle('hide',!force);$('btnCloseTest').classList.toggle('hide',cls!=='bad'||!d.wifi_test_restored);
  $('nPhase').textContent=_phases[d.wifi_phase]||d.wifi_phase||'-';
  $('nRadio').textContent=`${({sta:'WiFi',ap:'hotspot',ap_sta:'WiFi + hotspot',off:'uit'})[d.wifi_mode]||'-'} • kanaal ${d.wifi_channel||'-'}`;
  $('nDhcp').textContent=({ok:'Ontvangen',waiting:'Wacht op router',none:'-'})[d.wifi_dhcp]||'-';
  $('nTries').textContent=`${d.wifi_attempts||0} • laatste fout: ${_failTxt[d.wifi_last_fail]||'-'}`+(d.wifi_next_retry_sec?` • volgende over ${d.wifi_next_retry_sec} s`:'');
  $('nReason').textContent=d.wifi_disconnect_reason?`${_reasons[d.wifi_disconnect_reason]||'overig'} (code ${d.wifi_disconnect_reason})`:'-';
  $('nOut').textContent=d.wifi_outage_sec?fmtUp(d.wifi_outage_sec):'Geen storing';
  $('nAp').textContent=(d.ap_active?`${d.ap_reason==='setup'?'Setup':'Nood'}-hotspot, ${fmtUp(d.ap_uptime_sec||0)} aan, ${d.ap_clients||0} verbonden`:'Uit')+(d.ap_start_failures?` • ${d.ap_start_failures} mislukte starts`:'');
  $('nTx').textContent=`DNS: ${d.dns_external?'extern':'router'} • ${d.tx_busy?'verzendt nu':(d.tx_background?'op de achtergrond':'om de beurt met de webinterface')}`;
}
function renderStatus(d){
  renderNet(d);
  const devName=d.device_name||'OpenTempNode';
  $('hdrName').textContent=devName;
  setPageTitle(devName);
  setMeta([d.hardware_type,d.firmware_version,d.debug_mode?'DEBUG':'',d.ip]);
  const b=$('hdrBadge');
  const apiErr=d.sensor_ok&&d.wifi_connected&&!!d.last_tx_error;
  const lim=({low:'Te koud',high:'Te warm'})[d.limit_state]||'';
  b.textContent=!d.sensor_ok?'Sensorfout':(!d.wifi_connected?'Geen WiFi':(apiErr?'API-fout':lim||'OK'));
  b.className='hdr-stat '+(!d.sensor_ok?'s-bad':((!d.wifi_connected||apiErr||lim)?'s-warn':'s-ok'));
  b.title=apiErr?d.last_tx_error:'';
  setFavicon(!d.sensor_ok?'b42318':((!d.wifi_connected||apiErr||lim)?'b45309':'157347'));
  if(!_pageLoadedAt){
    _pageLoadedAt=d.server_epoch>0?new Date(d.server_epoch*1000).toLocaleString('nl-NL'):('uptime '+fmtUp(d.uptime_sec||0));
    if($('ftrTime'))$('ftrTime').textContent='Pagina geladen: '+_pageLoadedAt;
  }
  if($('ftrVer'))$('ftrVer').textContent=`OpenTempNode ${d.firmware_version||''}`.trim();
  window._txPowSupported=!!d.wifi_tx_power_supported;
  if($('wifiTxPowerWrap'))$('wifiTxPowerWrap').classList.toggle('hide',!window._txPowSupported);
  $('sTemp').textContent=d.has_reading?nl(d.temp_c,2)+' °C':'-';
  if($('sTempLbl'))$('sTempLbl').textContent=(d.has_reading&&d.reading_stale)?'Laatste meting (verouderd)':'Actuele temperatuur';
  const tOff=Number(d.temp_offset_c||0);
  if(d.has_reading&&Math.abs(tOff)>=0.05){
    $('sTempCal').textContent=`Gemeten ${nl(d.raw_temp_c??d.temp_c,2)} °C (corr. ${tOff>0?'+':''}${nl(tOff,1)} °C)`;
    $('sTempCal').classList.remove('hide');
  }else{$('sTempCal').classList.add('hide');}
  if(d.has_reading&&$('calPreview')){
    $('calPreview').textContent=`Gemeten: ${nl(d.raw_temp_c??d.temp_c,2)} °C • Correctie: ${tOff>0?'+':''}${nl(tOff,1)} °C • Gecorrigeerd: ${nl(d.temp_c,2)} °C`;
  }
  $('sMinMax').textContent=d.has_reading?`${nl(d.temp_min,1)} / ${nl(d.temp_max,1)} °C`:'-';
  $('sCount').textContent=`${d.valid_reads} (${d.temp_errors} fouten)`;
  $('sRssi').textContent=d.wifi_connected?d.rssi+' dBm':'-';
  setPill($('sSensor'),d.sensor_status||'-',d.sensor_ok?(d.reading_stale?'pill-warn':'pill-ok'):'pill-bad');
  const st=(d.sensor_type||'ds18b20').toUpperCase();
  $('sOw').textContent=st==='BMP280'?`${st} • ${d.sensor_addr||'-'} (SDA ${d.i2c_sda_pin}/SCL ${d.i2c_scl_pin})`:`${st} • ${d.sensor_addr||'-'} (GPIO${d.onewire_pin})`;
  const showHum=(st==='DHT22'||!!d.has_humidity);
  const showPres=(st==='BMP280'||!!d.has_pressure);
  $('rowHum').classList.toggle('hide',!showHum);
  $('rowPres').classList.toggle('hide',!showPres);
  $('sHum').textContent=d.has_humidity?`${nl(d.humidity_pct,1)} % (min ${nl(d.humidity_min,1)} / max ${nl(d.humidity_max,1)} %)`:'-';
  $('sPres').textContent=d.has_pressure?`${nl(d.pressure_hpa,1)} hPa (min ${nl(d.pressure_min_hpa,1)} / max ${nl(d.pressure_max_hpa,1)})`:'-';
  $('sLastRead').textContent=fmtTime(d.last_read_epoch,d.last_read_uptime);
  $('sLastSend').textContent=fmtTime(d.last_send_epoch,d.last_send_uptime);
  const hasFail=(d.last_fail_epoch>0||d.last_fail_uptime>0);
  $('rowLastFail').classList.toggle('hide',!hasFail);
  if(hasFail)$('sLastFail').textContent=fmtTime(d.last_fail_epoch,d.last_fail_uptime);
  const nMap={synced:['Gesynchroniseerd','pill-ok'],failed:['Synchronisatie mislukt','pill-bad'],not_synced:['Nog niet gesynchroniseerd','pill-warn']};
  const nInfo=nMap[d.ntp_status]||(d.ntp_synced?nMap.synced:nMap.not_synced);
  setPill($('cmWifi'),d.wifi_connected?(d.wifi_spare?'Reserve-WiFi':'Verbonden'):(d.wifi_phase==='setup_ap'?'Niet ingesteld':(d.wifi_status||'Niet verbonden')),d.wifi_connected?'pill-ok':'pill-warn');
  setPill($('cmIp'),d.ip_ok?d.ip:'Niet beschikbaar',d.ip_ok?'pill-ok':'pill-mut');
  setPill($('cmNtp'),nInfo[0],nInfo[1]);
  const aMap={reachable:['Bereikbaar','pill-ok'],auth_error:['Authenticatiefout','pill-bad'],endpoint_error:['Endpointfout','pill-bad'],unreachable:['Niet bereikbaar','pill-bad'],unknown:['Nog niet gecontroleerd','pill-mut']};
  const aInfo=aMap[d.api_reachability]||aMap.unknown;
  setPill($('cmApi'),aInfo[0],aInfo[1]);
  const tMap={ok:['OK (geverifieerd)','pill-ok'],error:['Fout','pill-bad'],not_used:['Niet van toepassing (HTTP)','pill-mut'],unknown:['Nog niet gecontroleerd','pill-mut']};
  const tInfo=tMap[d.tls_status]||tMap.unknown;
  setPill($('cmTls'),tInfo[0],tInfo[1]);
  if(d.last_http_status){
    const hc=d.last_http_status;
    setPill($('sHttp'),hc+(d.last_tls?' (TLS'+(d.last_mfln?'+MFLN':'')+')':''),(hc>=200&&hc<300)?'pill-ok':'pill-bad');
  }else{$('sHttp').textContent='-';}
  $('sTxStats').textContent=`${d.tx_ok} / ${d.tx_fail}`;
  $('rowBuf').classList.toggle('hide',!d.buffer_enabled);
  $('sBuf').textContent=`${d.buffer_count||0} van ${d.buffer_capacity||0} wachtend • ${d.buffer_dropped||0} vervallen`+(d.buffer_without_time?` • ${d.buffer_without_time} nog zonder kloktijd`:'');
  if(d.ota_update_available){
    setPill($('sOta'),`Update beschikbaar: ${d.ota_latest_version} (${d.ota_channel})`,'pill-warn');
  }else{$('sOta').textContent=d.ota_message||'Geen controle uitgevoerd';}
  const errTxt=d.last_tx_error||d.last_log_error||'';
  $('rowErr').classList.toggle('hide',!errTxt);
  $('rowFwUpd').classList.toggle('no-bdr',!errTxt);
  $('sErr').textContent=errTxt||'-';
  $('mCurFw').textContent=d.firmware_version||'-';
  if(d.ota_update_available){
    setPill($('mOtaStat'),`Nieuw: ${d.ota_latest_version}`,'pill-warn');
  }else{setPill($('mOtaStat'),d.ota_message||'Nog niet gecontroleerd',d.ota_latest_version?'pill-ok':(d.ota_message?'pill-warn':'pill-mut'));}  // A failed check has no latest version
  $('mOtaChan').textContent=(d.ota_channel||'stable').toUpperCase();
  if(!window._helpUserPicked&&_helpPins[d.hardware_type]){
    $('helpBoard').value=d.hardware_type;
    updateHelpBoard();
  }
  window._otaSupported=d.ota_supported!==false;
  const showInstall=window._otaSupported&&d.ota_update_available&&d.ota_can_install;
  $('updBanner').classList.toggle('hide',!showInstall);
  $('updBannerTxt').textContent=`Nieuwe firmware beschikbaar: ${d.ota_latest_version} (${d.ota_channel}).`;
  $('btnInstallOta').classList.toggle('hide',!showInstall);
  updateOtaAdminUi();
  setPill($('wStatus'),d.wifi_status||'-',d.wifi_connected?'pill-ok':(d.ap_active?'pill-warn':'pill-mut'));
  $('mdnsCard').classList.toggle('hide',!d.mdns_supported);
  $('mdnsNow').textContent=d.mdns_name?`Nu: http://${d.mdns_name}/.`:'';
  $('wIp').textContent=d.ip;$('wRssi').textContent=d.wifi_connected?fmtRssi(d.rssi):'-';
  $('wDisc').textContent=d.wifi_disconnects??0;
  $('wLastConn').textContent=fmtTime(d.last_wifi_connect_epoch||0,d.last_wifi_connect_uptime||0);
  $('wLastDisc').textContent=fmtTime(d.last_wifi_disconnect_epoch||0,d.last_wifi_disconnect_uptime||0);
  setPill($('wNtp'),nInfo[0],nInfo[1]);
  $('wAp').textContent=d.ap_active?`${d.ap_ssid} (${d.ap_ip})`+(d.ap_closing_sec?` • sluit over ${d.ap_closing_sec} s`:''):'Uit';
  $('yFw').textContent=d.firmware_version;$('yHw').textContent=d.hardware_type;
  $('yId').textContent=`${d.chip_id} / ${d.mac}`;
  $('yPart').textContent=`${d.partition} (rollback: ${d.hw_rollback?'ja':'nee'})${d.ota_pending_verify?' • update wordt gecontroleerd':''}${d.ota_rolled_back?' • laatste update teruggedraaid':''}`;
  $('ySched').textContent=`Volgende meting over ${fmtUp(d.next_measurement_sec||0)} • ${d.missed_measurements||0} overgeslagen`;
  $('yUp').textContent=fmtUp(d.uptime_sec);
  const minFh=(d.min_free_heap!==undefined)?d.min_free_heap:d.free_heap;
  const minMb=(d.min_max_alloc!==undefined)?d.min_max_alloc:d.max_alloc;
  $('yHeap').textContent=`${d.free_heap} B (min ${minFh} B • max blok ${d.max_alloc} B / min ${minMb} B)`;
  if($('httpCredWarn'))$('httpCredWarn').classList.toggle('hide',!d.warn_plaintext_api_creds);
  $('yFrag').textContent=d.heap_frag+'%';
  $('yReset').textContent=d.reset_reason;
  const dbg=!!d.debug_mode;
  $('rowResetInfo').classList.toggle('hide',!dbg);
  $('rowPrevStop').classList.toggle('hide',!dbg);
  $('yResetInfo').textContent=d.reset_info||'-';
  $('yPrevStop').textContent=d.prev_stop||'-';
  $('yNtp').textContent=d.ntp_synced?'Ja':'Nee (vereist voor HTTPS)';
  $('yDebugNote').classList.toggle('hide',!dbg);
  const rawLogs=d.logs||[];
  const viewLogs=dbg?rawLogs:rawLogs.slice(-10);
  $('yLog').textContent=viewLogs.map(l=>{
    const stamp=(l.ep>0)?new Date(l.ep*1000).toLocaleTimeString('nl-NL'):(l.up+'s');
    return `[${stamp} ${l.lvl}] ${l.msg}`;
  }).join('\n')||'Geen meldingen';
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
// --- Course of the measurements ---
const nl=(v,d)=>Number(v).toLocaleString('nl-NL',{minimumFractionDigits:d,maximumFractionDigits:d,useGrouping:false});
const _hSel={what:0,span:0};
const _hKinds={temp:{name:'Temperatuur',unit:'°C',dec:1,min:2},humidity:{name:'Luchtvochtigheid',unit:'%',dec:0,min:10},pressure:{name:'Luchtdruk',unit:'hPa',dec:1,min:4}};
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
  const tr=trend(h.pts,_histAt),el=$('sTrend');
  el.classList.toggle('hide',tr===null);
  if(tr!==null)el.textContent=Math.abs(tr)<0.2?'→ stabiel':`${tr>0?'↗':'↘'} ${nl(Math.abs(tr),1)} °C per uur`;
  if(!h.second)_hSel.what=0;
  if(!h.week)_hSel.span=0;
  $('hWhat').classList.toggle('hide',!h.second);$('hSpan').classList.toggle('hide',!h.week);
  if(h.second)$('hSecond').textContent=_hKinds[h.second].name;
  [['hWhat','what'],['hSpan','span']].forEach(([id,k])=>[...$(id).children].forEach((b,i)=>b.setAttribute('aria-pressed',String(_hSel[k]===i))));
  const kind=_hKinds[_hSel.what?h.second:'temp'],span=(_hSel.span?168:24)*HOUR,now=_histAt;
  const pts=h.pts.map(p=>({t:p.t,from:p.from,v:_hSel.what?p.second:p.temp})).filter(p=>p.v!==null&&p.t>=now-span);
  $('hTitle').textContent=`${kind.name}, laatste ${_hSel.span?'7 dagen':'24 uur'}`;
  const none=!pts.length;
  $('hEmpty').classList.toggle('hide',!none);$('hPlot').classList.toggle('hide',none);$('hFoot').classList.toggle('hide',!h.pts.length);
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
function exportCsv(){
  const h=_hist;if(!h||!h.pts.length)return;
  const k=h.second&&_hKinds[h.second],two=n=>String(n).padStart(2,'0');
  const rows=h.pts.map(p=>{
    const d=new Date(p.from);
    return [`${d.getFullYear()}-${two(d.getMonth()+1)}-${two(d.getDate())} ${two(d.getHours())}:${two(d.getMinutes())}`,nl(p.temp,2)].concat(k?[p.second===null?'':nl(p.second,1)]:[]).join(';');
  });
  // Semicolons, decimal commas and a BOM: opens directly in a Dutch spreadsheet
  download('opentempnode-verloop.csv','\uFEFF'+['Begin kwartier;Temperatuur (°C)'+(k?`;${k.name} (${k.unit})`:'')].concat(rows).join('\r\n')+'\r\n','text/csv;charset=utf-8');
}
// With `only`, just the fields that were saved are refreshed: input elsewhere on the page stays
async function loadCfg(only){
  let r;try{r=await api('/api/config');}catch{return false;}
  if(!r.ok)return false;const c=r.d,want=k=>!only||only.includes(k);
  ['device_name','device_id','sensor_type','onewire_pin','i2c_sda_pin','i2c_scl_pin','temp_offset_c','hum_offset_pct','pres_offset_hpa','interval_sec','api_host','api_path','api_port','timeout_sec','auth_mode','wifi_ssid','wifi2_ssid','wifi_tx_power','admin_user','ota_manifest_url','ota_check_days','ota_channel','dns_server_1','dns_server_2','limit_min_c','limit_max_c'].forEach(k=>{if($(k)&&want(k))$(k).value=c[k]??'';});
  ['api_enabled','buffer_enabled','api_hmac','ota_check_enabled','ota_report_header','dns_external','mdns_enabled','limits_enabled','reading_api_enabled','wifi2_enabled','health_enabled','portal_updates_enabled'].forEach(k=>{if(want(k))$(k).checked=!!c[k];});
  if(want('api_https'))$('api_https').value=c.api_https?'true':'false';
  ['wifi_password','wifi2_password','api_key','hmac_secret','admin_password'].forEach(k=>{if(want(k))$(k).value='';});
  _savedSsid=c.wifi_ssid||'';_savedSsid2=c.wifi2_ssid||'';
  toggleOtaDays();toggleSensorPins();toggleAuthMode();toggleDns();toggleLimits();toggleSpare();
  $('wifi2PwdHint').textContent=c.wifi2_password_set?'Status: wachtwoord ingesteld (verborgen).':'Status: geen wachtwoord ingesteld.';
  $('wifiPwdHint').textContent=c.wifi_password_set?'Status: wachtwoord ingesteld (verborgen).':'Status: geen wachtwoord ingesteld.';
  $('apiKeyHint').textContent=c.api_key_set?'Status: API-key ingesteld (verborgen).':'Status: geen API-key ingesteld.';
  $('hmacSecretHint').textContent=c.hmac_secret_set?'Status: HMAC-secret ingesteld (verborgen).':'Status: geen apart HMAC-secret ingesteld (verplicht voor modus Alleen HMAC-SHA256).';
  $('admHint').textContent=c.admin_password_set?'Status: admin-wachtwoord actief.':'Status: geen admin-wachtwoord ingesteld (open lokale toegang).';
  window._admSet=!!c.admin_password_set;
  updateOtaAdminUi();
  return true;
}
function saveCfg(obj,force){return once('save',async()=>{
  const r=await post('/api/config'+(force?'?wifi_force=1':''),obj);
  if(!r.ok){msg(r.d.error||'Opslaan mislukt; de vorige instellingen blijven actief','bad');return;}
  msg(r.d.message||'Instellingen opgeslagen','ok');
  // Keep the new WiFi fields on screen until the test has shown whether they work
  await loadCfg(Object.keys(obj).filter(k=>!r.d.wifi_test||!k.startsWith('wifi_')));
  if(r.d.wifi_test){_testing=true;closeTest('');}
  setTimeout(poll,600);
});}
function saveWifi(){
  const ssid=val('wifi_ssid'),pwd=val('wifi_password'),err=wifiError(ssid,pwd);
  if(err){msg(err,'bad');return;}
  if(!ssid&&_savedSsid&&!confirm('WiFi uitschakelen? Het apparaat is daarna alleen via de eigen hotspot bereikbaar.'))return;
  if(ssid&&ssid!==_savedSsid&&!pwd&&!confirm(`"${ssid}" zonder wachtwoord gebruiken? Dat kan alleen bij een open netwerk.`))return;
  const p={wifi_ssid:ssid,wifi_password:pwd};
  if(window._txPowSupported)p.wifi_tx_power=Number(val('wifi_tx_power')||0);
  saveCfg(p);
}
function forceWifi(){
  const ssid=val('wifi_ssid'),pwd=val('wifi_password');
  if(!confirm(`"${ssid}" opslaan zonder werkende test? Doe dit alleen als het netwerk nu niet in de buurt is. Zonder verbinding opent het apparaat na een halve minuut de nood-hotspot.`))return;
  saveCfg({wifi_ssid:ssid,wifi_password:pwd},true);
}
function saveExtras(){
  const on=$('limits_enabled').checked,p={limits_enabled:on,reading_api_enabled:$('reading_api_enabled').checked,health_enabled:$('health_enabled').checked};
  if(on){
    if(!val('limit_min_c')||!val('limit_max_c')){msg('Vul een ondergrens en een bovengrens in.','bad');return;}
    p.limit_min_c=Number(val('limit_min_c'));p.limit_max_c=Number(val('limit_max_c'));
  }
  saveCfg(p);
}
function saveSpare(){
  const on=$('wifi2_enabled').checked,ssid=val('wifi2_ssid'),pwd=val('wifi2_password'),err=on?(ssid?wifiError(ssid,pwd):'Vul de naam van het reservenetwerk in.'):'';
  if(err){msg(err,'bad');return;}
  if(on&&ssid!==_savedSsid2&&!pwd&&!confirm(`"${ssid}" zonder wachtwoord gebruiken? Dat kan alleen bij een open netwerk.`))return;
  saveCfg(on?{wifi2_enabled:true,wifi2_ssid:ssid,wifi2_password:pwd}:{wifi2_enabled:false});
}
function saveDns(){saveCfg({dns_external:$('dns_external').checked,dns_server_1:val('dns_server_1').trim()||'9.9.9.9',dns_server_2:val('dns_server_2').trim()});}
function saveApi(){saveCfg({
  device_name:val('device_name'),device_id:val('device_id'),sensor_type:val('sensor_type'),
  onewire_pin:Number(val('onewire_pin')),i2c_sda_pin:Number(val('i2c_sda_pin')),i2c_scl_pin:Number(val('i2c_scl_pin')),
  temp_offset_c:Number(val('temp_offset_c')||0),hum_offset_pct:Number(val('hum_offset_pct')||0),pres_offset_hpa:Number(val('pres_offset_hpa')||0),
  interval_sec:Number(val('interval_sec')),api_enabled:$('api_enabled').checked,
  api_https:$('api_https').value==='true',api_port:Number(val('api_port')),
  api_host:val('api_host'),api_path:val('api_path'),timeout_sec:Number(val('timeout_sec')),
  api_key:val('api_key'),hmac_secret:val('hmac_secret'),auth_mode:val('auth_mode'),api_hmac:$('api_hmac').checked,
  buffer_enabled:$('buffer_enabled').checked
});}
function download(name,text,type='application/json'){
  const a=document.createElement('a');
  a.href=URL.createObjectURL(new Blob([text],{type}));
  a.download=name;document.body.appendChild(a);a.click();a.remove();
  setTimeout(()=>URL.revokeObjectURL(a.href),1000);
}
function exportConfig(){return once('export',async()=>{
  const r=await api('/api/config/export');
  if(!r.ok)throw new Error(r.d.error||'Exporteren mislukt');
  download('opentempnode-config.json',JSON.stringify(r.d,null,2));
  showToast('Configuratie gedownload (zonder wachtwoorden/sleutels)','ok',4500);
});}
function exportDiag(){return once('diag',async()=>{
  if(!await loadStatus())throw new Error('Diagnose ophalen mislukt');
  const d=_last,out={};
  // Only named fields leave the device, so a new status field cannot leak by accident
  ('hardware_type firmware_version uptime_sec reset_reason config_warning partition free_heap max_alloc min_free_heap min_max_alloc heap_frag ntp_status wifi_connected wifi_spare wifi_phase wifi_mode wifi_channel wifi_dhcp wifi_attempts wifi_last_fail wifi_disconnect_reason wifi_disconnects wifi_outage_sec wifi_next_retry_sec wifi_test wifi_test_fail rssi reached_via ap_active ap_reason ap_clients ap_uptime_sec ap_start_failures dns_external sensor_type sensor_ok sensor_status valid_reads temp_errors reading_age_sec next_measurement_sec missed_measurements limit_state tx_busy tx_background tx_ok tx_fail last_http_status last_error_kind last_error_permanent retry_delay_sec api_reachability tls_status last_mfln buffer_enabled buffer_count buffer_capacity buffer_dropped buffer_without_time ota_update_available ota_channel ota_message ota_pending_verify ota_rolled_back').split(' ').forEach(k=>{if(k in d)out[k]=d[k];});
  const hide=[d.device_name,d.device_id,d.chip_id,d.ap_ssid,d.mdns_name,_savedSsid,_savedSsid2,val('api_host')].filter(x=>x&&x.length>2);
  const clean=t=>hide.reduce((x,h)=>x.split(h).join('***'),String(t)).replace(/\b\d{1,3}(\.\d{1,3}){3}\b/g,'x.x.x.x').replace(/\b([0-9a-f]{2}:){5}[0-9a-f]{2}\b/gi,'xx:xx');
  ['config_warning','ota_message'].forEach(k=>{if(out[k])out[k]=clean(out[k]);});
  out.log=(d.logs||[]).map(l=>`${l.up}s ${l.lvl} ${clean(l.msg)}`);
  download('opentempnode-diagnose.json',JSON.stringify(out,null,2));
});}
function importConfig(){return once('import',async()=>{
  const f=$('cfgFile').files[0],out=$('cfgImpOut');
  if(!f)throw new Error('Kies eerst een .json-bestand');
  if(f.size>2048)throw new Error('Dit bestand is te groot voor een configuratie (max 2048 bytes)');
  if(!confirm('Huidige instellingen overschrijven met dit bestand? Wachtwoorden, API-keys en HMAC-secrets blijven behouden.'))return;
  const r=await post('/api/config/import',await f.text());
  out.textContent=r.ok?r.d.message:(r.d.error||'Import mislukt');
  msg(out.textContent,r.ok?'ok':'bad');
  if(!r.ok)return;
  await loadCfg();
  if(r.d.wifi_test){_testing=true;closeTest('');}
  setTimeout(poll,600);
});}
function saveOta(){saveCfg({
  ota_check_enabled:$('ota_check_enabled').checked,
  ota_check_days:Number(val('ota_check_days')),
  ota_channel:val('ota_channel'),
  ota_manifest_url:val('ota_manifest_url'),
  ota_report_header:$('ota_report_header').checked,
  portal_updates_enabled:$('portal_updates_enabled').checked
});}
function doPost(url,okMsg){return once(url,async()=>{
  const r=await post(url);
  msg(r.ok?(r.d.message||okMsg):(r.d.error||'Actie mislukt'),r.ok?'ok':'bad');
  if(r.ok&&url==='/api/reboot'){await waitForRestart(false);return;}
  if(r.ok&&url==='/api/factory-reset'){
    _waiting=true;
    showOffline(`Alles is gewist. Verbind over een halve minuut met het WiFi-netwerk ${_last?_last.ap_ssid:'van het apparaat'} en open http://192.168.4.1/`);
    return;
  }
  await loadStatus();
});}
// Success is only reported once the restarted device answers again
async function waitForRestart(update){
  const oldUp=_last?_last.uptime_sec:0,oldFw=_last?_last.firmware_version:'',start=Date.now();
  _waiting=true;
  try{
    while(Date.now()-start<240000){
      showOffline('Het apparaat herstart. Deze pagina gaat vanzelf verder...');
      await sleep(3000);
      let r;try{r=await api('/api/status',{},8000);}catch{continue;}
      if(!r.ok||r.d.uptime_sec>=oldUp+(Date.now()-start)/1000-5)continue;
      const fw=r.d.firmware_version;
      if(!update){showOffline('');_last=r.d;renderStatus(r.d);msg('Het apparaat is weer bereikbaar','ok');return;}
      const bad=r.d.ota_rolled_back||fw===oldFw;
      const t=r.d.ota_rolled_back?`De update startte niet goed en is teruggedraaid naar ${fw}`:(fw===oldFw?`Het apparaat is terug met dezelfde versie (${fw})`:`Bijgewerkt van ${oldFw} naar ${fw}`);
      try{sessionStorage.setItem('otn_toast',JSON.stringify({t,cls:bad?'bad':'ok'}));sessionStorage.setItem('otn_tab',_curTab);}catch{}
      location.reload();
      return;
    }
    msg('Het apparaat is na vier minuten nog niet terug op dit adres. Kijk in je router of het een ander adres heeft, of zoek de hotspot van het apparaat.','bad');
  }finally{_waiting=false;_fails=0;poll();}
}
function runTestSend(){return once('test',async()=>{
  const r=await post('/api/test-send');
  if(!r.ok)throw new Error(r.d.error||'Testverzending starten mislukt');
  showToast('Testverzending gestart...','info',120000);
  const end=Date.now()+150000;
  while(Date.now()<end){
    await sleep(1000);
    let s;try{s=await api('/api/test-send/status');}catch{continue;}
    if(s.ok&&!s.d.pending&&s.d.done){
      msg(s.d.message||(s.d.ok?'Testverzending geslaagd':'Testverzending mislukt'),s.d.ok?'ok':'bad');
      await loadStatus();
      return;
    }
  }
  throw new Error('Geen resultaat ontvangen; bekijk de meldingen op Systeem.');
});}
function scanInto(boxId,ssidId,pwdId){return once('scan',async()=>{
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
    if(!r.d.networks.length){note('Geen netwerken gevonden. Staat het apparaat te ver van de router? Het ondersteunt alleen 2,4 GHz. Een verborgen netwerk kun je zelf intypen.');return;}
    box.textContent='';
    r.d.networks.forEach(n=>{
      const b=document.createElement('button');b.className='btn sec';b.type='button';
      b.textContent=`${n.ssid} (${rssiPct(n.rssi)}%${n.encrypted?'':', open'})`;
      b.title=`${n.rssi} dBm • ${n.security} • kanaal ${n.channel}`;
      b.onclick=()=>{$(ssidId).value=n.ssid;$(pwdId).value='';$(pwdId).focus();};
      box.appendChild(b);
    });
  }catch(e){note(e.message);}
});}
function scanWifi(){return scanInto('scanList','wifi_ssid','wifi_password');}
function scanSetupWifi(){return scanInto('setupScanList','setup_ssid','setup_wifi_pwd');}
function checkUpdate(){return once('ota',async()=>{
  const out=$('updOut');out.textContent='Controleren...';
  try{
    const r=await whenIdle(()=>api('/api/ota/check',{},180000),t=>{out.textContent=t;});
    out.textContent=r.ok?`Huidig: ${r.d.current_version} • Laatste (${r.d.channel}): ${r.d.latest_version||'-'} — ${r.d.message||''}`:(r.d.error||'Controle mislukt');
  }catch(e){out.textContent=e.message;}
  await loadStatus();
});}
function installOta(){
  if(!confirm('Nieuwe firmware downloaden (digitale handtekening wordt gecontroleerd) en installeren? Het apparaat herstart daarna automatisch.'))return;
  return once('ota',async()=>{
    if(!_last)await loadStatus();
    msg('Firmware wordt gedownload en geïnstalleerd. Laat het apparaat aan staan...','info');
    _waiting=true;
    let r;
    try{r=await whenIdle(()=>post('/api/ota/install',undefined,900000));}
    finally{_waiting=false;}
    if(!r.ok)throw new Error('Installatie mislukt: '+(r.d.error||'onbekende fout')+'. De huidige versie blijft actief.');
    await waitForRestart(true);
  });
}
function uploadOta(e){
  e.preventDefault();const f=$('otaFile').files[0];if(!f)return false;
  const bn=($('otaBinName').textContent||'').trim();
  const fn=(f.name||'').toLowerCase();
  if(fn.includes('merged')||((bn.includes('esp32s3')&&!fn.includes('esp32s3'))||(bn.includes('esp32dev')&&!fn.includes('esp32dev'))||(bn.includes('esp8266')&&!fn.includes('esp8266')))){
    if(bn&&bn!=='-'&&!confirm(`Let op: "${f.name}" lijkt niet het juiste bestand voor dit bordje (verwacht: ${bn}). Toch uploaden?`))return false;
  }
  once('ota',async()=>{
    // Also refreshes the login, so that a large upload is not refused at the end
    if(!await loadStatus())throw new Error('Geen verbinding met het apparaat; upload niet gestart.');
    _waiting=true;
    try{await sendFirmware(f);}finally{_waiting=false;$('otaPct').textContent='';}
    await waitForRestart(true);
  });
  return false;
}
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
function toggleSetupPwd(){
  const t=$('setup_show_pwd').checked?'text':'password';
  $('setup_pwd').type=t;$('setup_pwd2').type=t;
}
function submitSetup(){return once('setup',async()=>{
  const p1=val('setup_pwd'),p2=val('setup_pwd2'),ssid=val('setup_ssid'),wp=val('setup_wifi_pwd');
  if(p1.length<8||utf8Len(p1)>64)throw new Error('Kies een beheerwachtwoord van 8 tot 64 tekens.');
  if(p1!==p2)throw new Error('De twee wachtwoorden zijn niet gelijk.');
  const err=ssid?wifiError(ssid,wp):'';
  if(err)throw new Error(err);
  const body={admin_password:p1};
  if(ssid){body.wifi_ssid=ssid;body.wifi_password=wp;}
  const r=await post('/api/setup',body);
  if(!r.ok)throw new Error(r.d.error||'Opslaan mislukt');
  $('btnSetup').classList.add('hide');
  $('btnSetupReload').classList.remove('hide');
  $('setupDone').textContent=(ssid?'Opgeslagen. Het apparaat probeert nu je WiFi. ':'Opgeslagen. ')+`Klik op de knop en log in als admin${ssid?' om te zien of het werkt en welk adres het apparaat heeft':''}. Verschijnt er geen inlogvenster? Open dan je gewone browser en ga naar ${location.origin}/`;
  $('setupDone').classList.remove('hide');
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
  const sn=s.device_name||'OpenTempNode';
  $('hdrName').textContent=sn;
  setPageTitle(sn);
  setMeta([s.hardware_type,s.firmware_version]);
  $('ftrVer').textContent=`OpenTempNode ${s.firmware_version||''}`.trim();
  if(s.needs_admin_password){
    $('hdrBadge').textContent='Instellen';
    $('hdrBadge').className='hdr-stat s-warn';
    setFavicon('b45309');
    $('tabs').classList.add('hide');
    document.querySelectorAll('main section').forEach(sec=>sec.classList.add('hide'));
    $('tab-setup').classList.remove('hide');
    $('setupWifiHint').textContent=s.needs_wifi
      ?'Kies hier meteen jouw lokale WiFi-netwerk (dan hoef je dat maar één keer in te vullen).'
      :`Jouw huidige WiFi-netwerk (${s.wifi_ssid||'ingesteld'}) blijft behouden. Vul alleen iets in als je wilt wisselen.`;
    return;
  }
  try{
    const savedTab=(location.hash||'').replace('#','')||sessionStorage.getItem('otn_tab')||'';
    if(savedTab){selectTab(savedTab);sessionStorage.removeItem('otn_tab');}
    const pendingToast=sessionStorage.getItem('otn_toast');
    if(pendingToast){
      sessionStorage.removeItem('otn_toast');
      const pt=JSON.parse(pendingToast);
      if(pt&&pt.t)msg(pt.t,pt.cls||'ok');
    }
  }catch{}
  while(!await loadCfg()){await loadStatus();await sleep(3000);}
  poll();
}
initApp();syncThemeBtn();updateHelpBoard();
if(window.matchMedia){const mq=window.matchMedia('(prefers-color-scheme:dark)');if(mq.addEventListener)mq.addEventListener('change',syncThemeBtn);}
</script>
</body>
</html>
)HTML";

}  // namespace web
}  // namespace otn