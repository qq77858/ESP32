#include "WebUi.h"
#include "WrNetwork.h"
#include "Security.h"
#include "Ota.h"
#include <Arduino.h>
#include "WebEncoding.h"
#include "WebPageGzip.h"
#include <miniz.h>
#include <esp_rom_crc.h>
#include <stdlib.h>

namespace wr {
namespace {

// Canonical uncompressed HTML for generation and tests, never linked into the firmware.
#if 0
const char PAGE[] PROGMEM = R"WEB(
<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="color-scheme" content="light">
<title>Wi-Fi 中继器 · 管理</title>
<style>
:root{font-family:system-ui,"Microsoft YaHei","PingFang SC","Noto Sans SC",sans-serif;color:#162332;background:#f4f7fa;font-size:16px;line-height:1.5}
*{box-sizing:border-box}body{margin:0}.shell{max-width:1080px;margin:auto;padding:20px clamp(12px,4vw,32px) 36px}
header{display:flex;align-items:center;justify-content:space-between;gap:12px;padding:18px 0 21px}h1,h2,h3,p{margin:0}
h1{font-size:clamp(22px,4vw,30px);line-height:1.25;font-weight:700;letter-spacing:-.025em}header small{display:block;color:#61778a;margin-top:5px}
.brand{display:flex;align-items:center;gap:11px}.icon{background:#1368a8;color:#fff;font-size:23px;font-weight:750;width:45px;height:45px;border-radius:12px;display:grid;place-items:center;flex-shrink:0}
nav{display:flex;gap:6px;border-bottom:1px solid #d7e2eb;overflow:auto;margin-bottom:18px;scrollbar-width:thin}
nav button{flex:1;white-space:nowrap;background:transparent;color:#4d6275;border:0;border-radius:9px 9px 0 0;padding:12px 10px;min-height:45px}
nav button[aria-selected=true]{background:#e2f0fa;box-shadow:inset 0 -3px #1368a8;color:#0c4d82}
button,input,select{font:inherit}button{border:1px solid #ccd9e5;border-radius:8px;padding:10px 13px;background:#fff;color:#153855;font-weight:600;cursor:pointer;min-height:44px}
button.primary{background:#1368a8;color:#fff;border-color:#1368a8}button.secondary{color:#0d5790}
button.danger{color:#ad3535;border-color:#e8bec0}button:disabled{opacity:.5;cursor:not-allowed}button:focus-visible,input:focus-visible,select:focus-visible{outline:3px solid #8fc6ed;outline-offset:2px}
.grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:14px}.card{background:#fff;border:1px solid #dbe4eb;border-radius:13px;padding:18px 20px;min-width:0}.full{grid-column:1/-1}
.kicker{color:#51667b;font-size:13px;font-weight:650}.value{font-size:25px;font-weight:700;margin-top:7px;overflow-wrap:anywhere}
.detail{color:#53677a;margin-top:5px;font-size:14px;overflow-wrap:anywhere}.card h2{font-size:18px;margin-bottom:12px}.card h3{font-size:15px;margin-bottom:8px}
.badge{padding:6px 11px;border-radius:999px;display:inline-block;white-space:normal;font-size:13px;background:#e6edf4;color:#314b62}
.badge.ok{background:#e0f4e9;color:#15653e}.badge.warn{background:#fff1cf;color:#78530d}.badge.error{background:#fde8e8;color:#9b3131}
.row{display:flex;justify-content:space-between;align-items:center;flex-wrap:wrap;gap:10px;margin:.5rem 0}.label{color:#53677a}
.status{padding:12px 14px;border-radius:9px;background:#edf5fc;border:1px solid #c7ddec;margin:0 0 15px;color:#254967;overflow-wrap:anywhere;white-space:pre-line}
.status.error{background:#fff0f0;border-color:#e9baba;color:#942d35}.status.ok{background:#e8f7ef;border-color:#bedfca;color:#20623e}
form label{display:block;font-weight:600;margin-top:12px;color:#314b62}
input[type=text],input[type=password],input[type=file],select{display:block;width:100%;margin-top:5px;border:1px solid #b9cbd9;padding:11px 12px;border-radius:8px;background:#fff;min-height:44px}
input[type=checkbox]{width:18px;height:18px;margin-right:6px;vertical-align:middle}
form .actions{margin-top:18px;display:flex;gap:9px;flex-wrap:wrap}.small{font-size:13px;color:#627588;margin-top:9px;overflow-wrap:anywhere}
.stack{list-style:none;padding:0;margin:8px 0;display:grid;gap:8px}.stack li{display:flex;gap:12px;justify-content:space-between;align-items:center;border-top:1px solid #e4ebf0;padding:11px 0}
.stack li div,.stack li span{min-width:0;overflow-wrap:anywhere}.stack li .ssid{font-weight:600}.stack li button{flex-shrink:0}.network-actions{display:flex;gap:6px;flex-wrap:wrap;justify-content:flex-end;flex:0 0 auto;max-width:55%}.stack li .network-actions button{max-width:none}
progress{width:100%;height:14px;margin:12px 0;accent-color:#1368a8}footer{font-size:12px;color:#63778b;text-align:center;margin-top:22px}
[hidden]{display:none!important}@media(max-width:620px){header{align-items:start}header .badge{max-width:34%;font-size:12px}nav button{flex:0 0 auto;padding:12px 12px}.grid{grid-template-columns:1fr}.card{padding:16px}.stack li{gap:8px}.stack li button{max-width:40%;white-space:normal}.value{font-size:23px}}
</style>
</head>
<body>
<main class="shell">
<header>
  <div class="brand"><div class="icon" aria-hidden="true">W</div><div><h1>Wi-Fi 中继器</h1><small>ESP32-S3 · 本地管理</small></div></div>
  <span class="badge" id="connectionStatus">检查设备中</span>
</header>
<nav role="tablist" aria-label="管理功能">
  <button type="button" role="tab" aria-selected="true" aria-controls="overview" id="tab-overview" data-panel="overview">概览</button>
  <button type="button" role="tab" aria-selected="false" aria-controls="wifi" id="tab-wifi" data-panel="wifi">上级 Wi-Fi</button>
  <button type="button" role="tab" aria-selected="false" aria-controls="ap" id="tab-ap" data-panel="ap">中继热点</button>
  <button type="button" role="tab" aria-selected="false" aria-controls="security" id="tab-security" data-panel="security">安全设置</button>
  <button type="button" role="tab" aria-selected="false" aria-controls="ota" id="tab-ota" data-panel="ota">固件升级</button>
</nav>
<div id="notice" class="status" role="status" aria-live="polite">正在连接管理接口…</div>

<section id="overview" role="tabpanel" aria-labelledby="tab-overview">
  <div class="grid">
    <article class="card"><div class="kicker">上级 Wi-Fi</div><div class="value" id="lanState">—</div><p class="detail" id="lanSsid">—</p></article>
    <article class="card"><div class="kicker">网络地址转换 (NAPT)</div><div class="value" id="natState">—</div><p class="detail" id="natDetail">—</p></article>
    <article class="card"><div class="kicker">本机热点</div><div class="value" id="apState">—</div><p class="detail" id="apSsid">—</p></article>
    <article class="card"><div class="kicker">当前连接设备</div><div class="value" id="clients">—</div><p class="detail">热点关联的终端数量，不代表互联网可达性。</p></article>
    <article class="card full">
      <h2>网络详情</h2>
      <div class="row"><span class="label">上级 IP 地址</span><span id="lanIp">—</span></div>
      <div class="row"><span class="label">网关</span><span id="gateway">—</span></div>
      <div class="row"><span class="label">DNS</span><span id="dns">—</span></div>
      <div class="row"><span class="label">信号 (RSSI)</span><span id="rssi">—</span></div>
      <div class="row"><span class="label">Wi-Fi 发射功率上限（驱动）</span><span id="overviewPower">—</span></div>
      <div class="row"><span class="label">热点网关</span><span id="apIp">—</span></div>
      <div class="row"><span class="label">热点 DNS 配置</span><span id="dnsReady">—</span></div>
      <div class="row"><span class="label">终端 DHCP 租约</span><span id="leaseRenewRequired">—</span></div>
      <div class="row"><span class="label">配置存储</span><span id="storageReady">—</span></div>
      <div class="row"><span class="label">最近网络状态</span><span id="networkError">—</span></div>
      <p class="small">NAPT 启用仅表示设备配置了 IPv4 转发，不证明外网可达、吞吐量或所有协议兼容。断开上级网络后，通过热点地址仍可管理设备。</p>
    </article>
    <article class="card full">
      <div class="row"><h2>热点连接设备</h2><button type="button" class="secondary" id="refreshClients">刷新列表</button></div>
      <p class="small">仅展示设备实际报告的关联终端。MAC 用于区分当前终端；IP 未分配或不可查询时显示未取得，信号值未知时不估算。列表不是外网接入或流量统计。</p>
      <p class="small" id="clientListStatus">等待读取连接设备…</p>
      <ul class="stack" id="clientList"></ul>
    </article>
  </div>
</section>
<section id="wifi" role="tabpanel" aria-labelledby="tab-wifi" hidden>
  <div class="grid">
    <article class="card">
      <div class="row"><h2>附近网络</h2><button type="button" class="secondary" id="scan">扫描</button></div>
      <p class="small">仅显示本设备扫描到的无线网络。扫描可能短暂影响转发；自动重连期间扫描可能需要等待。</p>
      <p class="detail" id="wifiUpstreamStatus">等待设备报告上级网络状态。</p>
      <p class="small" id="scanStatus">点击扫描查找网络，也能手动填写隐藏的 SSID。</p>
      <ul class="stack" id="scanList"></ul>
    </article>
    <article class="card">
      <h2>添加或更新上级网络</h2>
      <form id="profileForm">
        <label for="profileSsid">SSID</label><input type="text" id="profileSsid" maxlength="32" autocomplete="off" spellcheck="false" required>
        <label for="profilePass">Wi-Fi 密码</label><input type="password" id="profilePass" maxlength="63" autocomplete="new-password" required>
        <label><input type="checkbox" id="openNetwork">开放网络（无密码）</label>
        <p class="small">同名配置会被更新。密码不会回显；保存后尝试重新连接，当前局域网会话可能中断。</p>
        <div class="actions"><button class="primary" type="submit" id="saveProfile">保存网络</button></div>
      </form>
    </article>
    <article class="card full"><h2>已保存网络</h2><p class="small">设备会自动尝试已保存的网络。点击“连接”可立即请求使用已保存的密码；切换可能暂时中断转发。移除配置会停止使用该网络。</p><ul class="stack" id="profileList"></ul></article>
  </div>
</section>
<section id="ap" role="tabpanel" aria-labelledby="tab-ap" hidden>
  <article class="card">
    <h2>中继热点设置</h2>
    <p class="detail">当前热点：<strong id="currentAp">—</strong>；管理地址：<strong id="currentApIp">—</strong></p>
    <form id="apForm">
      <label for="newApSsid">热点名称 (SSID)</label><input type="text" id="newApSsid" maxlength="32" autocomplete="off" spellcheck="false" required>
      <label for="newApPass">新热点密码</label><input type="password" id="newApPass" minlength="8" maxlength="63" autocomplete="new-password" required>
      <p class="small">密码需 8～63 位可打印 ASCII 字符。保存前记住新名称与密码，保存后手机可能掉线，请重新连接新热点；热点地址可能随子网冲突处理而变化。管理账号密码不随热点密码变更。</p>
      <div class="actions"><button class="primary" type="submit" id="saveAp">更新热点设置</button></div>
    </form>
  </article>
  <article class="card" style="margin-top:14px">
    <h2>Wi-Fi 发射功率</h2>
    <div class="row"><span class="label">已保存的请求值</span><span id="txPowerRequested">—</span></div>
    <div class="row"><span class="label">驱动报告的上限</span><span id="txPowerCurrent">—</span></div>
    <p class="detail" id="txPowerMessage">等待设备报告功率设置。</p>
    <form id="txPowerForm" method="post" action="/api/tx-power">
      <label for="powerChoice">发射功率上限 (dBm)</label>
      <select id="powerChoice" required>
        <option value="">请选择功率上限</option>
        <option value="11">11 dBm</option><option value="15">15 dBm</option>
        <option value="18">18 dBm</option><option value="20">20 dBm</option>
      </select>
      <p class="small">这是 Wi-Fi 射频的配置上限，可能影响中继热点和上级连接。驱动可能依据法规、信道及硬件能力限制实际功率；它不是实测辐射功率，也不是当前 RSSI。调低可能使本次管理连接或上级网络中断。</p>
      <div class="actions"><button class="primary" id="saveTxPower" type="submit" disabled>保存功率设置</button></div>
    </form>
  </article>
</section>
<section id="security" role="tabpanel" aria-labelledby="tab-security" hidden>
  <article class="card">
    <h2>Web 管理员密码</h2>
    <p class="detail">登录账号保持不变。修改仅影响 Web 管理登录，不会改动中继热点密码和已保存的上级 Wi-Fi 密码。</p>
    <form id="adminForm" method="post" action="/api/admin-password" autocomplete="off">
      <label for="adminCurrent">当前管理员密码</label><input type="password" id="adminCurrent" maxlength="63" autocomplete="current-password" required>
      <label for="adminReplacement">新管理员密码</label><input type="password" id="adminReplacement" minlength="8" maxlength="63" autocomplete="new-password" required>
      <label for="adminRepeat">再次输入新密码</label><input type="password" id="adminRepeat" minlength="8" maxlength="63" autocomplete="new-password" required>
      <p class="small">新密码需 8～63 位可打印 ASCII 字符，不能包含双引号和反斜杠。请使用独立的、足够强的管理员密码。管理网页使用本地 HTTP，密码未经 TLS 加密，只能在可信本地网络中使用。</p>
      <div class="actions"><button class="primary" id="saveAdminPassword" type="submit" disabled>修改管理员密码</button></div>
    </form>
    <div id="reauthPanel" hidden>
      <p class="detail" id="reauthMessage" role="status" aria-live="polite"></p>
      <div class="row"><button type="button" id="reauth">重新打开并登录</button></div>
    </div>
  </article>
</section>
<section id="ota" role="tabpanel" aria-labelledby="tab-ota" hidden>
  <article class="card">
    <h2>Web OTA 固件升级</h2>
    <p class="detail">仅选择适用于本 ESP32-S3 与现有分区布局的 <strong>OTA 应用 BIN</strong>。不要选择 factory、合并烧录包或其他芯片镜像。</p>
    <form id="otaForm">
      <label for="firmware">选择 OTA 固件</label><input type="file" id="firmware" accept=".bin,application/octet-stream" required>
      <p class="small" id="fileInfo">应用分区上限：1,310,720 字节。</p>
      <label><input type="checkbox" id="otaCheck" required>已核对适用的芯片、应用镜像、分区和备份；将保持供电、不关闭浏览器。</label>
      <div class="actions"><button class="primary" id="upload" type="submit">验证并上传升级</button></div>
    </form>
    <progress id="otaProgress" value="0" max="100" hidden></progress>
    <p class="detail" id="otaResult" role="status" aria-live="polite"></p>
    <p class="small">上传百分比是浏览器传输进度，不代表固件已验证或成功启动。设备确认验证后可能重启。若连接中断，不要立即重试；先等待并检查当前设备及固件版本。</p>
  </article>
</section>
<footer>独立中继固件 · 仅使用设备内置资源 · 管理页面仅供可信本地网络使用</footer>
</main>
<script>
"use strict";
const $=id=>document.getElementById(id);
const state={token:"",busy:false,scanPending:false,clientsPending:false,snapshot:null,apPrefilled:false,powerPrefilled:false,reauthRequired:false,savedProfiles:[],scanResults:null};
const dash="—";
function put(id,value){$(id).textContent=value===null||value===undefined||value===""?dash:String(value);}
function notice(message,kind=""){const el=$("notice");el.textContent=message;el.className="status"+(kind?" "+kind:"");}
function connection(message,kind=""){const el=$("connectionStatus");el.textContent=message;el.className="badge"+(kind?" "+kind:"");}
function button(label,cls,cb){const b=document.createElement("button");b.type="button";b.className=cls;b.textContent=label;b.addEventListener("click",cb);return b;}
function empty(list,text){list.replaceChildren();const li=document.createElement("li");li.textContent=text;list.appendChild(li);}
function fitSsid(ssid){return typeof ssid==="string"&&new TextEncoder().encode(ssid).length>=1&&new TextEncoder().encode(ssid).length<=32&&!/[\u0000-\u001f\u007f]/.test(ssid);}
function fitPass(password,open){return open?password==="":/^[\x20-\x7e]{8,63}$/.test(password);}
function setBusy(b){state.busy=b;for(const id of ["saveProfile","saveAp","saveTxPower","saveAdminPassword","upload"])$(id).disabled=b||!state.token;$("scan").disabled=b||state.scanPending||!state.token;$("refreshClients").disabled=b||state.clientsPending||!state.token;document.querySelectorAll("button[data-network-action]").forEach(el=>el.disabled=b||!state.token||el.dataset.current==="1");}
function activate(panel){for(const tab of document.querySelectorAll("button[data-panel]")){const on=tab.dataset.panel===panel;tab.setAttribute("aria-selected",String(on));tab.tabIndex=on?0:-1;$(tab.dataset.panel).hidden=!on;}if(panel==="wifi"&&state.token)refreshProfiles().catch(report);if(panel==="overview"&&state.token)refreshClients();}
for(const tab of document.querySelectorAll("button[data-panel]")){tab.addEventListener("click",()=>activate(tab.dataset.panel));tab.addEventListener("keydown",e=>{if(!["ArrowLeft","ArrowRight","Home","End"].includes(e.key))return;const tabs=Array.from(document.querySelectorAll("button[data-panel]"));let i=tabs.indexOf(tab);i=e.key==="Home"?0:e.key==="End"?tabs.length-1:(i+(e.key==="ArrowRight"?1:-1)+tabs.length)%tabs.length;e.preventDefault();activate(tabs[i].dataset.panel);tabs[i].focus();});}

async function api(path,options={}){
  const guarded=!!options.guarded;
  const headers={Accept:"application/json"};
  if(guarded){if(!state.token)throw Error("管理会话未就绪，请重新打开管理页面。");headers["X-CSRF-Token"]=state.token;}
  const opts={cache:"no-store",credentials:"same-origin",headers,method:options.method||"GET"};
  if(options.body)opts.body=new URLSearchParams(options.body);
  const controller=new AbortController();const timer=setTimeout(()=>controller.abort(),12000);opts.signal=controller.signal;
  try{
    const r=await fetch(path,opts);
    let data;try{data=await r.json();}catch(_){throw Error("设备返回非 JSON 响应 (HTTP "+r.status+")");}
    if(!r.ok||data.ok===false){const failure=Error(typeof data.error==="string"?data.error:"请求失败 (HTTP "+r.status+")");failure.httpStatus=r.status;failure.serverRejected=true;throw failure;}
    return data;
  }finally{clearTimeout(timer);}
}
const networkMessages={
  connecting:"正在尝试连接上级 Wi-Fi，请稍候。",upstream_disconnected:"上级 Wi-Fi 已断开，设备将自动尝试已保存的网络。",upstream_connection_lost:"上级 Wi-Fi 已断开，设备将自动尝试已保存的网络。",upstream_no_ssid:"本次未发现目标网络，设备将继续尝试其他已保存网络。",upstream_connect_failed:"本次连接失败，设备将继续尝试已保存的网络。",station_cancel_failed:"正在等待无线模块释放旧连接，请稍候。",upstream_ssid_mismatch:"设备关联的网络与当前目标不一致，正在重新选择已保存网络。",upstream_connection_timeout:"上级 Wi-Fi 连接超时，设备将继续尝试已保存的网络。",no_upstream_profile:"尚未保存上级 Wi-Fi，请添加网络。",network_busy:"无线模块正在连接或应用设置，扫描暂时需要等待。",scan_failed:"扫描未完成，请稍后重试。",scan_start_failed:"暂时无法启动扫描，请稍后重试。",napt_unavailable:"当前固件未提供可用的 NAPT。",napt_disable_failed:"无法安全关闭转发，正在等待恢复。",napt_enable_failed:"无法启用转发，正在等待恢复。",ap_lost:"本机热点连接异常，正在等待恢复。",ap_start_failed:"本机热点启动失败，正在等待恢复。",invalid_upstream_mask:"上级网络子网掩码无效，无法转发。",subnet_conflict_no_safe_route:"检测到子网冲突，未找到安全的热点地址。",upstream_lost_during_ap_readdress:"调整热点地址时上级 Wi-Fi 已断开。",upstream_gateway_or_dns_missing:"上级网络未提供网关或 DNS，无法启用转发。",dhcp_dns_setup_failed:"无法设置热点 DHCP/DNS，正在等待恢复。",invalid_saved_config:"保存的网络配置无效。",storage_error:"保存网络配置失败。",storage_unavailable:"设备配置存储不可用。",profile_not_found:"该网络已不在保存列表，请刷新后重试。"
};
function networkMessage(code){return typeof code==="string"&&Object.prototype.hasOwnProperty.call(networkMessages,code)?networkMessages[code]:null;}
function friendlyError(e){if(!e||!e.message)return "操作失败，请检查设备连接。";const known=networkMessage(e.message);if(known)return known;if(e.httpStatus===401)return "管理员登录已失效，请重新打开页面登录。";if(e.httpStatus===403)return "管理会话校验未通过，请重新打开页面登录。";if(e.httpStatus===429)return "请求过于频繁，请稍候再试。";if(e.httpStatus===503)return "设备暂时无法处理请求，请稍候再试。";if(e.name==="AbortError")return "设备响应超时，请先确认实际连接状态再试。";return e.message;}
function report(e){notice(friendlyError(e),"error");}
function upstreamDetail(s){
  const target=typeof s.connectingSsid==="string"&&s.connectingSsid?"“"+s.connectingSsid+"”":"已保存网络";
  const retry=typeof s.retryInMs==="number"&&s.retryInMs>0?"（约 "+Math.ceil(s.retryInMs/1000)+" 秒后再试）":"";
  if(s.lan===true)return "当前已连接："+(s.ssid||"未知 SSID")+(s.connectionState==="switch_pending"?"；等待切换至"+target:"");
  switch(s.connectionState){
    case "connecting":return "正在连接"+target+"，请稍候。";
    case "switch_pending":return "已请求切换至"+target+"，等待设备处理。";
    case "scan_wait":return "无线模块正在扫描，扫描结束后将继续自动连接。";
    case "retry_wait":return "等待自动尝试"+target+retry+"。";
    case "no_profile":return "尚未保存上级 Wi-Fi，请添加网络。";
    case "ap_unavailable":return "本机热点尚未就绪，暂无法连接上级 Wi-Fi。";
    default:return networkMessage(s.lastError)||"当前上级 Wi-Fi 未连接。";
  }
}
function render(s){
  const prior=state.snapshot;state.snapshot=s;
  const upstreamMessage=networkMessage(s.lastError);
  put("lanState",s.lan===true?"已连接":s.connectionState==="connecting"||(!s.connectionState&&s.lastError==="connecting")?"连接中":s.connectionState==="retry_wait"?"等待重连":s.connectionState==="scan_wait"?"扫描中":s.connectionState==="switch_pending"?"等待切换":s.lan===false?"未连接":"状态未知");
  put("lanSsid",s.lan===true?s.ssid:s.lan===false?upstreamDetail(s):dash);
  put("wifiUpstreamStatus",upstreamDetail(s));
  if(!prior||prior.lan!==s.lan||prior.ssid!==s.ssid){renderProfileRows();renderScanRows();}
  put("apState",s.ap===true?"已开启":s.ap===false?"未开启":"状态未知");
  put("apSsid",s.apSsid);put("currentAp",s.apSsid);
  put("clients",Number.isInteger(s.apClients)&&s.apClients>=0?s.apClients+" 台":dash);
  put("lanIp",s.lan===true?s.ip:dash);put("gateway",s.lan===true?s.gateway:dash);put("dns",s.lan===true?s.dns:dash);
  put("rssi",s.lan===true&&typeof s.rssi==="number"?s.rssi+" dBm":dash);
  put("apIp",s.ap===true?s.apIp:dash);put("currentApIp",s.ap===true?s.apIp:dash);
  let nat="状态未知",desc="等待设备返回转发状态。";
  if(s.naptAvailable===false){nat="不可用";desc="当前工具链或固件未提供可用的 NAPT。配置热点不会证明网络可转发。";}
  else if(s.subnetConflict===true){nat="未启用";desc="检测到子网冲突，需要处理后才能启用转发。";}
  else if(s.naptActive===true&&s.lan===true){nat="已启用";desc="上级连接及 NAPT 已启用，互联网仍需实测。";}
  else if(s.naptAvailable===true){nat="未启用";desc=s.lan===false?"等待连接上级 Wi-Fi。":"当前未报告转发已启用。";}
  put("natState",nat);put("natDetail",desc);put("networkError",upstreamMessage||(s.lastError?"设备报告："+s.lastError:"无报告错误"));
  put("dnsReady",s.dnsReady===true?"已配置并校验（非外网测试）":s.dnsReady===false?"未确认就绪":"未报告");
  put("leaseRenewRequired",s.leaseRenewRequired===true?"建议终端重连热点以更新租约":s.leaseRenewRequired===false?"无续租提示":"未报告");
  put("storageReady",s.storageReady===true?"可用":s.storageReady===false?"不可用":"未报告");
  const requested=typeof s.txPowerRequestedDbm==="number"&&Number.isFinite(s.txPowerRequestedDbm)?s.txPowerRequestedDbm:null;
  const current=typeof s.txPowerDbm==="number"&&Number.isFinite(s.txPowerDbm)?s.txPowerDbm:null;
  put("txPowerRequested",requested===null?(s.txPowerRequestedDbm===null?"未设置；沿用驱动默认":"未报告"):requested+" dBm");
  put("txPowerCurrent",current===null?"未取得":current+" dBm");
  put("overviewPower",current===null?"未取得":current+" dBm");
  if(typeof s.txPowerError==="string"&&s.txPowerError){
    const messages={pending_apply:"功率请求已保存，等待驱动应用及读取。",driver_limited:"驱动报告的上限低于请求值；可能受法规、信道或硬件限制。",above_requested:"驱动报告上限高于请求值，尚未确认符合所请求的限制。",driver_set_failed:"驱动未能应用功率请求。",driver_read_failed:"驱动上限读取失败，不能确认已应用。",country_read_failed:"读取地区法规约束失败，功率应用状态未确认。",storage_error:"保存功率配置失败。",storage_unavailable:"配置存储不可用，功率请求未保存。",invalid_saved_tx_power:"保存的功率配置无效。",invalid_tx_power:"功率请求无效。"};
    put("txPowerMessage",Object.prototype.hasOwnProperty.call(messages,s.txPowerError)?messages[s.txPowerError]:"设备报告错误："+s.txPowerError);
  }
  else if(current===null)put("txPowerMessage","驱动当前配置上限未取得，不估算实际功率。");
  else if(requested!==null&&current!==requested)put("txPowerMessage","请求值和驱动报告上限不同；实际功率仍受硬件和法规限制。");
  else put("txPowerMessage","显示的是驱动报告的配置上限，并非实测功率。");
  if(!state.powerPrefilled){if([11,15,18,20].includes(requested))$("powerChoice").value=String(requested);state.powerPrefilled=true;}
  if(!state.apPrefilled&&typeof s.apSsid==="string"){$("newApSsid").value=s.apSsid;state.apPrefilled=true;}
  connection("管理已连接","ok");
}
async function refreshStatus(){if(state.busy||!state.token||state.reauthRequired)return;try{const data=await api("/api/status");if(!state.reauthRequired)render(data);}catch(_){if(state.reauthRequired)return;connection("管理连接中断","error");put("lanState","状态未知");put("natState","状态未知");put("natDetail","实时状态无法读取。");put("apState","状态未知");for(const id of ["lanSsid","apSsid","clients","lanIp","gateway","dns","apIp","currentAp","currentApIp","rssi","networkError","dnsReady","leaseRenewRequired","storageReady","overviewPower","txPowerRequested","txPowerCurrent"])put(id,dash);put("txPowerMessage","管理连接中断，功率状态未知。");put("wifiUpstreamStatus","管理连接中断，上级状态未知。");state.snapshot=null;renderProfileRows();renderScanRows();empty($("clientList"),"当前管理连接中断，终端列表已清空。");put("clientListStatus","连接中断，列表状态未知。");}}
async function refreshClients(){
  if(state.busy||state.clientsPending||!state.token)return;
  state.clientsPending=true;setBusy(state.busy);
  put("clientListStatus","读取设备报告中…");
  const list=$("clientList");
  try{
    const data=await api("/api/clients");
    if(state.reauthRequired)return;
    list.replaceChildren();
    const reason=typeof data.error==="string"?data.error:"";
    if(data.available!==true){
      empty(list,"设备未能提供关联终端信息。");
      put("clientListStatus",reason||"终端查询不可用；状态未知。");return;
    }
    if(!Array.isArray(data.clients))throw Error("终端列表格式未知。");
    let shown=0;
    for(const c of data.clients){
      if(!c||typeof c!=="object")continue;
      const li=document.createElement("li"),identity=document.createElement("div"),mac=document.createElement("div"),detail=document.createElement("div");
      mac.className="ssid";
      mac.textContent=typeof c.mac==="string"&&c.mac?c.mac:"MAC 未取得";
      detail.className="small";
      detail.textContent="IP："+(data.ipAvailable===true&&typeof c.ip==="string"&&c.ip?c.ip:"未取得")+" · RSSI："+(typeof c.rssi==="number"&&Number.isFinite(c.rssi)?c.rssi+" dBm":"未知");
      identity.append(mac,detail);li.appendChild(identity);list.appendChild(li);shown++;
    }
    if(!shown)empty(list,data.clients.length?"设备返回未知终端记录。":"当前没有设备报告已关联的终端。");
    const count=Number.isInteger(data.count)&&data.count>=0?data.count:null;
    let summary=count!==null?"设备报告 "+count+" 台关联终端。":shown?"设备返回 "+shown+" 条终端记录。":"读取完成。";
    if(count!==null&&count!==shown)summary+=" 可显示 "+shown+" 条，记录可能不完整。";
    if(data.ipAvailable!==true)summary+=" DHCP IP 映射未取得；MAC 与信号仍按设备原始报告展示。";
    if(reason)summary+=" "+reason;
    put("clientListStatus",summary);
  }catch(e){if(!state.reauthRequired){empty(list,"无法取得终端列表。");put("clientListStatus",e&&e.message?e.message:"列表获取失败。");}}
  finally{state.clientsPending=false;setBusy(state.busy);}
}
$("refreshClients").addEventListener("click",refreshClients);
function listNetworkItem(ssid,desc,action){const li=document.createElement("li");const text=document.createElement("div");const name=document.createElement("span");name.className="ssid";name.textContent=ssid||"（隐藏网络）";text.appendChild(name);if(desc){const detail=document.createElement("div");detail.className="small";detail.textContent=desc;text.appendChild(detail);}li.append(text,action);return li;}
function isCurrent(ssid){return !!(state.snapshot&&state.snapshot.lan===true&&state.snapshot.ssid===ssid);}
function networkButton(label,cls,cb,current=false){const b=button(label,cls,cb);b.dataset.networkAction="1";if(current)b.dataset.current="1";b.disabled=state.busy||!state.token||current;return b;}
async function connectSaved(ssid){
  if(state.busy||!state.token||state.reauthRequired||isCurrent(ssid)||!state.savedProfiles.includes(ssid))return;
  await mutate("/api/profiles/connect",{ssid},"已请求连接“"+ssid+"”，使用已保存的密码。请查看上级 Wi-Fi 状态确认连接结果；管理连接可能短暂中断。");
}
function renderProfileRows(){
  const list=$("profileList");list.replaceChildren();
  if(!state.savedProfiles.length){empty(list,"尚未保存上级网络，或列表暂未取得。");return;}
  for(const ssid of state.savedProfiles){
    const actions=document.createElement("div");actions.className="network-actions";
    const current=isCurrent(ssid);const connect=networkButton(current?"已连接":"连接","secondary",()=>connectSaved(ssid),current);
    const del=networkButton("移除","danger",async()=>{if(state.busy||!state.token||!confirm("移除该配置："+ssid+"？可能中断上级网络连接。"))return;await mutate("/api/profiles/remove",{ssid},"网络配置已移除；设备将重新连接。");});
    actions.append(connect,del);list.appendChild(listNetworkItem(ssid,isCurrent(ssid)?"已连接 · 已保存":"已保存",actions));
  }
}
async function refreshProfiles(){
  const data=await api("/api/profiles");if(state.reauthRequired)return;
  const items=Array.isArray(data.profiles)?data.profiles:[];
  state.savedProfiles=items.filter(item=>item&&fitSsid(item.ssid)).map(item=>item.ssid);
  renderProfileRows();renderScanRows();
}
function renderScanRows(){
  if(state.scanResults===null)return;
  const list=$("scanList");list.replaceChildren();
  for(const n of state.scanResults){if(!n||!fitSsid(n.ssid))continue;
    const saved=state.savedProfiles.includes(n.ssid);
    const current=isCurrent(n.ssid);const choose=networkButton(saved?(current?"已连接":"连接"):"使用","secondary",()=>{
      if(state.busy||!state.token||state.reauthRequired)return;
      if(state.savedProfiles.includes(n.ssid))return connectSaved(n.ssid);
      $("profileSsid").value=n.ssid;$("openNetwork").checked=n.secure===false;$("profilePass").value="";toggleOpen();$("profileSsid").focus();
    },saved&&current);
    const desc=(typeof n.rssi==="number"?n.rssi+" dBm":"信号未知")+" · "+(n.secure===true?"加密":n.secure===false?"开放":"安全状态未知")+(Number.isInteger(n.channel)?" · 信道 "+n.channel:"")+(isCurrent(n.ssid)?" · 已连接":saved?" · 已保存":"");
    list.appendChild(listNetworkItem(n.ssid,desc,choose));
  }
  if(!list.childElementCount)empty(list,"未找到可显示的 SSID，可手动输入。");
}
async function scan(){
  if(state.busy||state.scanPending||!state.token)return;
  state.scanPending=true;$("scan").disabled=true;put("scanStatus","扫描中…");
  const deadline=Date.now()+40000;
  try{
    let data;
    do{
      if(state.reauthRequired)return;
      if(state.busy){put("scanStatus","当前正在处理其他操作；可稍后再次查看扫描结果。");return;}
      data=await api("/api/scan",{guarded:true});if(state.reauthRequired)return;
      if(state.busy){put("scanStatus","当前正在处理其他操作；可稍后再次查看扫描结果。");return;}
      if(!data.scanning&&data.error!=="network_busy")break;
      put("scanStatus",data.queued===true?"扫描请求已排队，等待当前连接尝试结束…":data.error==="network_busy"?networkMessages.network_busy:"扫描中…");
      await new Promise(resolve=>setTimeout(resolve,1200));
    }while(Date.now()<deadline);
    if(data.error==="network_busy")throw Error("无线模块暂时繁忙，请稍后再次扫描；自动连接仍由设备处理。");
    if(data.scanning)throw Error("扫描未结束，请稍后再试。");
    if(data.error)throw Error(String(data.error));
    state.scanResults=Array.isArray(data.networks)?data.networks:[];renderScanRows();
    put("scanStatus","扫描结束；已保存网络可直接连接，其他网络可填写密码后保存。");
  }catch(e){if(!state.reauthRequired)put("scanStatus",friendlyError(e)+(state.scanResults!==null?" 以下是上次扫描结果。":""));}
  finally{state.scanPending=false;setBusy(state.busy);}
}
function toggleOpen(){const open=$("openNetwork").checked;const pass=$("profilePass");pass.disabled=open;pass.required=!open;if(open)pass.value="";}
$("openNetwork").addEventListener("change",toggleOpen);
$("scan").addEventListener("click",scan);
async function mutate(path,body,success){
  if(state.busy)return false;
  setBusy(true);
  try{await api(path,{method:"POST",body,guarded:true});notice(success,"ok");return true;}
  catch(e){report(e);return false;}finally{setBusy(false);if(path.startsWith("/api/profiles"))refreshProfiles().catch(()=>{});refreshStatus();}
}
$("profileForm").addEventListener("submit",async e=>{e.preventDefault();const ssid=$("profileSsid").value;const open=$("openNetwork").checked;const password=open?"":$("profilePass").value;if(!fitSsid(ssid)||!fitPass(password,open)){notice("SSID 需 1～32 字节。加密网络密码需 8～63 位可打印 ASCII 字符。","error");return;}if(await mutate("/api/profiles",{ssid,password},"配置已保存，设备将连接上级 Wi-Fi；管理连接可能短暂中断。"))$("profilePass").value="";});
$("apForm").addEventListener("submit",async e=>{e.preventDefault();const ssid=$("newApSsid").value,password=$("newApPass").value;if(!fitSsid(ssid)||!fitPass(password,false)){notice("请填写有效 SSID (1～32 字节) 和 8～63 位可打印 ASCII 密码。","error");return;}if(!confirm("应用新热点设置会使设备重新配置热点。请确认已记住新名称与密码。"))return;if(await mutate("/api/ap",{ssid,password},"新热点配置已保存。若当前连接中断，请重新连接“"+ssid+"”，再访问热点管理地址。"))$("newApPass").value="";});
$("txPowerForm").addEventListener("submit",async e=>{
  e.preventDefault();if(state.busy||!state.token)return;
  const dbm=$("powerChoice").value;
  if(!["11","15","18","20"].includes(dbm)){notice("请选择 11、15、18 或 20 dBm。","error");return;}
  if(!confirm("保存发射功率配置后，当前管理连接可能中断。确认修改？"))return;
  await mutate("/api/tx-power",{dbm},"功率请求已保存，请查看设备当前报告的驱动上限；不代表实际发射功率。");
});
function clearAdminInputs(){for(const id of ["adminCurrent","adminReplacement","adminRepeat"])$(id).value="";}
function adminPasswordFits(p){return /^[\x20-\x7e]{8,63}$/.test(p)&&!/["\\]/.test(p);}
function lockForReauth(message,kind){
  state.reauthRequired=true;state.token="";state.snapshot=null;clearAdminInputs();
  $("profilePass").value="";$("newApPass").value="";
  $("adminForm").hidden=true;$("reauthPanel").hidden=false;
  put("reauthMessage",message);notice(message,kind);connection("需要重新登录","warn");
  for(const panel of ["overview","wifi","ap","ota"])$(panel).hidden=true;
  $("security").hidden=false;
  for(const tab of document.querySelectorAll("button[data-panel]")){tab.disabled=true;tab.setAttribute("aria-selected",String(tab.dataset.panel==="security"));}
  setBusy(true);
}
$("reauth").addEventListener("click",()=>location.reload());
$("adminForm").addEventListener("submit",async e=>{
  e.preventDefault();if(state.busy||!state.token||state.reauthRequired)return;
  const current=$("adminCurrent").value,replacement=$("adminReplacement").value;
  if(!current||current.length>63||!adminPasswordFits(replacement)||replacement!==$("adminRepeat").value){clearAdminInputs();notice("请填写当前密码、符合规则的新密码及一致的重复密码。","error");return;}
  if(!confirm("确认修改管理员密码？成功后旧登录会失效；热点和上级 Wi-Fi 密码不变。")){clearAdminInputs();return;}
  setBusy(true);
  try{
    const result=await api("/api/admin-password",{method:"POST",body:{current,replacement},guarded:true});
    if(!result||result.ok!==true){lockForReauth("设备响应无法确认。请重新登录核对当前密码，勿立即重试。","error");return;}
    lockForReauth("管理员密码已修改。旧管理会话已失效，请重新打开页面并使用新密码登录；若浏览器自动发送旧凭据，使用新登录窗口或清除旧凭据。","ok");
  }catch(e){
    if(e&&e.serverRejected){
      const code=e.httpStatus;
      if(code===401){lockForReauth("管理员登录已失效，请重新打开页面登录。","error");}
      else if(code===403){notice("密码验证或会话校验未通过，请核对当前密码或重新登录。","error");}
      else if(code===400){notice("新密码或请求不符合要求。","error");}
      else if(code===409){notice("OTA 正在进行，暂不允许修改管理员密码。","error");}
      else if(code===503){lockForReauth("设备暂未确认密码保存。请先重新登录；若持续失败，安全重启设备后核对当前密码，不要连续重试。","error");}
      else {lockForReauth("设备异常响应，密码变更结果未知。请重新登录确认，不要连续重试。","error");}
    }else lockForReauth("设备连接中断或响应未知，密码变更结果不能确认。请重新登录核对，不要连续重试。","error");
  }finally{clearAdminInputs();if(!state.reauthRequired)setBusy(false);}
});
const maxImage=1310720;
function imageOk(file){return file&&typeof file.name==="string"&&/\.bin$/i.test(file.name)&&file.size>0&&file.size<=maxImage;}
$("firmware").addEventListener("change",()=>{const f=$("firmware").files[0];put("fileInfo",f?f.name+" · "+f.size.toLocaleString()+" 字节"+(imageOk(f)?"":" · 文件类型/容量不符合要求"):"应用分区上限："+maxImage.toLocaleString()+" 字节。");$("otaCheck").checked=false;});
$("otaForm").addEventListener("submit",e=>{
  e.preventDefault();if(state.busy||!state.token)return;
  const file=$("firmware").files[0];if(!imageOk(file)||!$("otaCheck").checked){notice("请先核对 OTA BIN 文件与大小并勾选确认。","error");return;}
  if(!confirm("确定上传所选 OTA 应用镜像？设备验证通过后将重启。"))return;
  setBusy(true);$("otaProgress").hidden=false;$("otaProgress").value=0;put("otaResult","开始上传，保持设备供电。");
  notice("OTA 正在上传。请不要中断连接或再次提交。");
  const body=new FormData();body.append("firmware",file,file.name);
  const xhr=new XMLHttpRequest();xhr.open("POST","/api/ota");xhr.timeout=180000;xhr.setRequestHeader("X-CSRF-Token",state.token);xhr.setRequestHeader("X-Firmware-Size",String(file.size));
  const ambiguous=()=>{put("otaResult","连接中断或响应超时；结果未知。请等待设备并确认当前版本，不要立即重传。");notice("OTA 结果未确认。","error");connection("等待人工核对","warn");setBusy(true);};
  xhr.upload.onprogress=ev=>{if(ev.lengthComputable)$("otaProgress").value=Math.floor(ev.loaded*100/ev.total);};
  xhr.upload.onload=()=>put("otaResult","传输结束，正在等待设备校验。");
  xhr.onerror=ambiguous;xhr.ontimeout=ambiguous;xhr.onabort=ambiguous;
  xhr.onload=()=>{let result;try{result=JSON.parse(xhr.responseText);}catch(_){ambiguous();return;}
    if(xhr.status>=200&&xhr.status<300&&result&&result.ok===true){$("otaProgress").value=100;put("otaResult","设备报告镜像验证通过，准备重启。等待重启后，重新登录并检查实际运行状态。");notice("镜像验证已通过，启动结果仍需确认。","ok");connection("等待设备重启","warn");setBusy(true);}
    else{put("otaResult",result&&typeof result.error==="string"?result.error:"升级请求失败 (HTTP "+xhr.status+")");notice("设备拒绝或未完成升级，请检查固件。","error");setBusy(false);}
  };
  xhr.send(body);
});
async function initialize(){
  setBusy(false);
  try{const session=await api("/api/session");if(typeof session.csrfToken!=="string"||!session.csrfToken)throw Error("设备未返回有效会话令牌。");state.token=session.csrfToken;setBusy(false);notice("管理页面已连接。");await refreshStatus();await refreshProfiles();await refreshClients();}
  catch(e){report(e);connection("尚未连接","error");}
}
setInterval(refreshStatus,5000);
initialize();
</script>
</body>
</html>
)WEB";
#endif

void headers(WebServer& server, bool html=false) {
    server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate");
    server.sendHeader("Pragma", "no-cache");
    server.sendHeader("X-Content-Type-Options", "nosniff");
    server.sendHeader("X-Frame-Options", "DENY");
    server.sendHeader("Referrer-Policy", "no-referrer");
    if (html)
        server.sendHeader("Content-Security-Policy", "default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; img-src 'self'; form-action 'self'; frame-ancestors 'none'; base-uri 'none'");
}

// Serve exactly the compiled gzip page if the requester accepts it. Otherwise
// inflate the immutable embedded stream into an exact-size temporary heap buffer.
// Both buffers are on heap: a tinfl_decompressor can exceed the Arduino loop stack.
void servePage(WebServer& server) {
    headers(server,true);
    server.sendHeader("Vary","Accept-Encoding");
    const String accept=server.header("Accept-Encoding");
    const PageEncoding selected=selectPageEncoding(accept.c_str());
    if(selected==PageEncoding::NotAcceptable){
        server.send(406,"text/plain; charset=utf-8","");
        return;
    }
    if(selected==PageEncoding::Gzip){
        server.sendHeader("Content-Encoding","gzip");
        server.send_P(200,"text/html; charset=utf-8",
                      reinterpret_cast<PGM_P>(WEB_PAGE_GZIP),sizeof(WEB_PAGE_GZIP));
        return;
    }
    // No raw HTML copy in flash. IDF ROM supports raw DEFLATE. Avoid
    // tinfl_decompress_mem_to_mem's large stack local on Arduino.
    uint8_t* plain=static_cast<uint8_t*>(malloc(WEB_PAGE_HTML_SIZE));
    tinfl_decompressor* decoder=static_cast<tinfl_decompressor*>(malloc(sizeof(tinfl_decompressor)));
    if(!plain||!decoder){
        free(decoder);
        free(plain);
        server.sendHeader("Retry-After","1");
        server.send(503,"text/plain; charset=utf-8","Insufficient memory for uncompressed page; retry or use a gzip-capable client.");
        return;
    }
    tinfl_init(decoder);
    size_t compressed=WEB_PAGE_DEFLATE_SIZE, expanded=WEB_PAGE_HTML_SIZE;
    const tinfl_status rc=tinfl_decompress(decoder,WEB_PAGE_GZIP+10,&compressed,plain,plain,&expanded,
                                           TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    free(decoder);
    if(rc!=TINFL_STATUS_DONE||compressed!=WEB_PAGE_DEFLATE_SIZE||expanded!=WEB_PAGE_HTML_SIZE||
       esp_rom_crc32_le(0,plain,uint32_t(expanded))!=WEB_PAGE_CRC32){
        free(plain);
        server.send(500,"text/plain; charset=utf-8","Embedded page integrity check failed.");
        return;
    }
    server.setContentLength(WEB_PAGE_HTML_SIZE);
    server.send(200,"text/html; charset=utf-8","");
    server.sendContent(reinterpret_cast<const char*>(plain),expanded);
    free(plain);
}

void json(WebServer& server,int status,const String& body) {
    headers(server);
    server.send(status,"application/json; charset=utf-8",body);
}

String escapeJson(const String& src) {
    String dst;
    dst.reserve(src.length()+8);
    static const char hex[]="0123456789abcdef";
    for (size_t i=0;i<src.length();++i) {
      const unsigned char c=src[i];
      if (c=='"' || c=='\\') { dst+='\\'; dst+=char(c); }
      else if(c<0x20){ dst+="\\u00"; dst+=hex[c>>4]; dst+=hex[c&15]; }
      else dst+=char(c);
    }
    return dst;
}

void error(WebServer& server,int status,const char* message){
    json(server,status,String("{\"ok\":false,\"error\":\"")+escapeJson(String(message))+"\"}");
}

bool exactArgument(WebServer& server,const char* name,String& value) {
    int found=0;
    for(int i=0;i<server.args();++i) {
        if(server.argName(i)==name){value=server.arg(i);++found;}
    }
    return found==1;
}

bool validSsid(const String& ssid){
    if(ssid.length()<1||ssid.length()>32)return false;
    for(size_t i=0;i<ssid.length();++i){const unsigned char c=ssid[i];if(c<32||c==127)return false;}
    return true;
}
bool validPassword(const String& pass,bool allowOpen){
    if(allowOpen&&pass.length()==0)return true;
    if(pass.length()<8||pass.length()>63)return false;
    for(size_t i=0;i<pass.length();++i){const unsigned char c=pass[i];if(c<32||c>126)return false;}
    return true;
}

bool guardMutation(WebServer& server,Security& security,Ota& ota) {
  if(!security.require(server,true))return false;
  if(ota.busy()){ error(server,409,"OTA 正在进行，暂不允许修改配置。"); return false; }
  return true;
}
}

void registerWebRoutes(WebServer& server,Network& network,Security& security,Ota& ota){
    // Captures refer to caller-owned persistent firmware globals, not temporaries.
    server.on("/",HTTP_GET,[&server,&security](){
        if(!security.require(server))return;
        servePage(server);
    });
    server.on("/api/session",HTTP_GET,[&server,&security](){
        if(!security.require(server))return;
        const String body=String("{\"ok\":true,\"csrfToken\":\"")+escapeJson(security.csrfToken())+"\"}";
        json(server,200,body);
    });
    server.on("/api/status",HTTP_GET,[&server,&network,&security](){
        if(!security.require(server))return;
        json(server,200,network.statusJson());
    });
    server.on("/api/clients",HTTP_GET,[&server,&network,&security](){
        if(!security.require(server))return;
        json(server,200,network.clientsJson());
    });
    server.on("/api/profiles",HTTP_GET,[&server,&network,&security](){
        if(!security.require(server))return;
        json(server,200,network.profilesJson());
    });
    // GET serves asynchronous scan status and may start scan; require CSRF even on read.
    server.on("/api/scan",HTTP_GET,[&server,&network,&security,&ota](){
        if(!guardMutation(server,security,ota))return;
        json(server,200,network.scanJson());
    });
    server.on("/api/profiles",HTTP_POST,[&server,&network,&security,&ota](){
        if(!guardMutation(server,security,ota))return;
        String ssid,pass;
        if(server.args()!=2||!exactArgument(server,"ssid",ssid)||!exactArgument(server,"password",pass)||!validSsid(ssid)||!validPassword(pass,true)){
            error(server,400,"SSID 或密码参数无效。");return;
        }
        if(!network.upsertProfile(ssid,pass)){error(server,409,"配置未保存；请检查容量或输入参数。");return;}
        json(server,200,"{\"ok\":true}");
    });
    server.on("/api/profiles/connect",HTTP_POST,[&server,&network,&security,&ota](){
        if(!guardMutation(server,security,ota))return;
        String ssid;
        if(server.args()!=1||!exactArgument(server,"ssid",ssid)||!validSsid(ssid)){
            error(server,400,"SSID 参数无效。");return;
        }
        if(!network.connectProfile(ssid)){error(server,409,"未找到该已保存网络。");return;}
        json(server,200,"{\"ok\":true}");
    });
    server.on("/api/profiles/remove",HTTP_POST,[&server,&network,&security,&ota](){
        if(!guardMutation(server,security,ota))return;
        String ssid;
        if(server.args()!=1||!exactArgument(server,"ssid",ssid)||!validSsid(ssid)){
            error(server,400,"SSID 参数无效。");return;
        }
        if(!network.removeProfile(ssid)){error(server,409,"配置未移除。");return;}
        json(server,200,"{\"ok\":true}");
    });
    server.on("/api/ap",HTTP_POST,[&server,&network,&security,&ota](){
        if(!guardMutation(server,security,ota))return;
        String ssid,pass;
        if(server.args()!=2||!exactArgument(server,"ssid",ssid)||!exactArgument(server,"password",pass)||!validSsid(ssid)||!validPassword(pass,false)){
            error(server,400,"SSID 或热点密码参数无效。");return;
        }
        if(!network.setAp(ssid,pass)){error(server,409,"热点配置未保存。");return;}
        json(server,200,"{\"ok\":true}");
    });
    server.on("/api/tx-power",HTTP_POST,[&server,&network,&security,&ota](){
        if(!guardMutation(server,security,ota))return;
        String value;
        if(server.args()!=1||!exactArgument(server,"dbm",value)){
            error(server,400,"功率参数无效。");return;
        }
        int dbm=0;
        if(value=="11") dbm=11; else if(value=="15")dbm=15;
        else if(value=="18")dbm=18; else if(value=="20")dbm=20;
        else{error(server,400,"功率上限仅支持 11、15、18 或 20 dBm。");return;}
        if(!network.setTxPower(dbm)){error(server,409,"未能确认功率请求保存；请查看设备报告状态。");return;}
        json(server,200,"{\"ok\":true}");
    });
    server.on("/api/admin-password",HTTP_POST,[&server,&network,&security,&ota](){
        if(!guardMutation(server,security,ota))return;
        if(!network.apConfigStored()){error(server,503,"热点配置存储未确认，暂不修改管理密码，以免重启时热点密码改变。");return;}
        String current,replacement;
        if(server.args()!=2||!exactArgument(server,"current",current)||!exactArgument(server,"replacement",replacement)||current.length()==0||current.length()>63||!validPassword(replacement,false)){
            error(server,400,"密码参数无效。");return;
        }
        for(size_t i=0;i<replacement.length();++i){
            if(replacement[i]=='"'||replacement[i]=='\\'){error(server,400,"新密码格式不符合要求。");return;}
        }
        switch(security.changePassword(current,replacement)){
          case PasswordChangeResult::OK: json(server,200,"{\"ok\":true}");return;
          case PasswordChangeResult::INVALID: error(server,400,"新密码格式不符合要求。");return;
          case PasswordChangeResult::AUTH_FAILED: error(server,403,"密码验证未通过。");return;
          case PasswordChangeResult::STORAGE:
          case PasswordChangeResult::NOT_READY: error(server,503,"暂未确认密码保存，请检查设备存储状态。");return;
        }
        error(server,503,"暂未确认密码保存。");
    });
    ota.registerRoutes(server,security);
    server.onNotFound([&server,&security](){
        if(!security.require(server))return;
        error(server,404,"路径不存在或请求方法无效。");
    });
}

} // namespace wr
