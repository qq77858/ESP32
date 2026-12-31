#include "WebUi.h"
#include "WrNetwork.h"
#include "Security.h"
#include "Ota.h"
#include <Arduino.h>

namespace wr {
namespace {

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
button,input{font:inherit}button{border:1px solid #ccd9e5;border-radius:8px;padding:10px 13px;background:#fff;color:#153855;font-weight:600;cursor:pointer;min-height:44px}
button.primary{background:#1368a8;color:#fff;border-color:#1368a8}button.secondary{color:#0d5790}
button.danger{color:#ad3535;border-color:#e8bec0}button:disabled{opacity:.5;cursor:not-allowed}button:focus-visible,input:focus-visible{outline:3px solid #8fc6ed;outline-offset:2px}
.grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:14px}.card{background:#fff;border:1px solid #dbe4eb;border-radius:13px;padding:18px 20px;min-width:0}.full{grid-column:1/-1}
.kicker{color:#51667b;font-size:13px;font-weight:650}.value{font-size:25px;font-weight:700;margin-top:7px;overflow-wrap:anywhere}
.detail{color:#53677a;margin-top:5px;font-size:14px;overflow-wrap:anywhere}.card h2{font-size:18px;margin-bottom:12px}.card h3{font-size:15px;margin-bottom:8px}
.badge{padding:6px 11px;border-radius:999px;display:inline-block;white-space:normal;font-size:13px;background:#e6edf4;color:#314b62}
.badge.ok{background:#e0f4e9;color:#15653e}.badge.warn{background:#fff1cf;color:#78530d}.badge.error{background:#fde8e8;color:#9b3131}
.row{display:flex;justify-content:space-between;align-items:center;flex-wrap:wrap;gap:10px;margin:.5rem 0}.label{color:#53677a}
.status{padding:12px 14px;border-radius:9px;background:#edf5fc;border:1px solid #c7ddec;margin:0 0 15px;color:#254967;overflow-wrap:anywhere;white-space:pre-line}
.status.error{background:#fff0f0;border-color:#e9baba;color:#942d35}.status.ok{background:#e8f7ef;border-color:#bedfca;color:#20623e}
form label{display:block;font-weight:600;margin-top:12px;color:#314b62}
input[type=text],input[type=password],input[type=file]{display:block;width:100%;margin-top:5px;border:1px solid #b9cbd9;padding:11px 12px;border-radius:8px;background:#fff;min-height:44px}
input[type=checkbox]{width:18px;height:18px;margin-right:6px;vertical-align:middle}
form .actions{margin-top:18px;display:flex;gap:9px;flex-wrap:wrap}.small{font-size:13px;color:#627588;margin-top:9px;overflow-wrap:anywhere}
.stack{list-style:none;padding:0;margin:8px 0;display:grid;gap:8px}.stack li{display:flex;gap:12px;justify-content:space-between;align-items:center;border-top:1px solid #e4ebf0;padding:11px 0}
.stack li div,.stack li span{min-width:0;overflow-wrap:anywhere}.stack li .ssid{font-weight:600}.stack li button{flex-shrink:0}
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
      <p class="small">仅显示本设备扫描到的无线网络。扫描可能短暂影响转发。</p>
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
    <article class="card full"><h2>已保存网络</h2><p class="small">只显示 SSID。移除正在使用的配置可能暂时中断转发。</p><ul class="stack" id="profileList"></ul></article>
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
const state={token:"",busy:false,scanPending:false,clientsPending:false,snapshot:null,apPrefilled:false};
const dash="—";
function put(id,value){$(id).textContent=value===null||value===undefined||value===""?dash:String(value);}
function notice(message,kind=""){const el=$("notice");el.textContent=message;el.className="status"+(kind?" "+kind:"");}
function connection(message,kind=""){const el=$("connectionStatus");el.textContent=message;el.className="badge"+(kind?" "+kind:"");}
function button(label,cls,cb){const b=document.createElement("button");b.type="button";b.className=cls;b.textContent=label;b.addEventListener("click",cb);return b;}
function empty(list,text){list.replaceChildren();const li=document.createElement("li");li.textContent=text;list.appendChild(li);}
function fitSsid(ssid){return typeof ssid==="string"&&new TextEncoder().encode(ssid).length>=1&&new TextEncoder().encode(ssid).length<=32&&!/[\u0000-\u001f\u007f]/.test(ssid);}
function fitPass(password,open){return open?password==="":/^[\x20-\x7e]{8,63}$/.test(password);}
function setBusy(b){state.busy=b;for(const id of ["scan","saveProfile","saveAp","upload"])$(id).disabled=b||!state.token;$("refreshClients").disabled=b||state.clientsPending||!state.token;document.querySelectorAll("button[data-delete]").forEach(el=>el.disabled=b||!state.token);}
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
    if(!r.ok||data.ok===false)throw Error(typeof data.error==="string"?data.error:"请求失败 (HTTP "+r.status+")");
    return data;
  }finally{clearTimeout(timer);}
}
function report(e){notice(e&&e.message?e.message:"操作失败，请检查设备连接。","error");}
function render(s){
  state.snapshot=s;
  put("lanState",s.lan===true?"已连接":s.lan===false?"未连接":"状态未知");
  put("lanSsid",s.ssid);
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
  put("natState",nat);put("natDetail",desc);put("networkError",s.lastError||"无报告错误");
  put("dnsReady",s.dnsReady===true?"已配置并校验（非外网测试）":s.dnsReady===false?"未确认就绪":"未报告");
  put("leaseRenewRequired",s.leaseRenewRequired===true?"建议终端重连热点以更新租约":s.leaseRenewRequired===false?"无续租提示":"未报告");
  put("storageReady",s.storageReady===true?"可用":s.storageReady===false?"不可用":"未报告");
  if(!state.apPrefilled&&typeof s.apSsid==="string"){$("newApSsid").value=s.apSsid;state.apPrefilled=true;}
  connection("设备已连接","ok");
}
async function refreshStatus(){if(state.busy)return;try{render(await api("/api/status"));}catch(_){connection("管理连接中断","error");put("lanState","状态未知");put("natState","状态未知");put("natDetail","实时状态无法读取。");put("apState","状态未知");for(const id of ["lanSsid","apSsid","clients","lanIp","gateway","dns","apIp","currentAp","currentApIp","rssi","networkError","dnsReady","leaseRenewRequired","storageReady"])put(id,dash);empty($("clientList"),"当前管理连接中断，终端列表已清空。");put("clientListStatus","连接中断，列表状态未知。");}}
async function refreshClients(){
  if(state.busy||state.clientsPending||!state.token)return;
  state.clientsPending=true;setBusy(state.busy);
  put("clientListStatus","读取设备报告中…");
  const list=$("clientList");
  try{
    const data=await api("/api/clients");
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
  }catch(e){empty(list,"无法取得终端列表。");put("clientListStatus",e&&e.message?e.message:"列表获取失败。");}
  finally{state.clientsPending=false;setBusy(state.busy);}
}
$("refreshClients").addEventListener("click",refreshClients);
function listNetworkItem(ssid,desc,action){const li=document.createElement("li");const text=document.createElement("div");const name=document.createElement("span");name.className="ssid";name.textContent=ssid||"（隐藏网络）";text.appendChild(name);if(desc){const detail=document.createElement("div");detail.className="small";detail.textContent=desc;text.appendChild(detail);}li.append(text,action);return li;}
async function refreshProfiles(){
  const data=await api("/api/profiles");const list=$("profileList");list.replaceChildren();
  const items=Array.isArray(data.profiles)?data.profiles:[];
  if(!items.length){empty(list,"尚未保存上级网络。");return;}
  items.forEach(item=>{if(!item||!fitSsid(item.ssid))return;const ssid=item.ssid;
    const del=button("移除","danger",async()=>{if(state.busy||!confirm("移除该配置：" + ssid + "？可能中断上级网络连接。"))return;await mutate("/api/profiles/remove",{ssid}, "网络配置已移除；设备将重新连接。");});
    del.dataset.delete="1";del.disabled=state.busy||!state.token;list.appendChild(listNetworkItem(ssid,"已保存",del));});
}
async function scan(){
  if(state.busy||state.scanPending||!state.token)return;
  state.scanPending=true;$("scan").disabled=true;put("scanStatus","扫描中…");
  const deadline=Date.now()+25000;
  try{
    let data;
    do{data=await api("/api/scan",{guarded:true});if(!data.scanning)break;await new Promise(resolve=>setTimeout(resolve,1200));}while(Date.now()<deadline);
    if(data.scanning)throw Error("扫描未结束，请稍后再试。");
    if(data.error)throw Error(String(data.error));
    const list=$("scanList");list.replaceChildren();const items=Array.isArray(data.networks)?data.networks:[];
    items.forEach(n=>{if(!n||!fitSsid(n.ssid))return;
      const choose=button("使用","secondary",()=>{$("profileSsid").value=n.ssid;$("openNetwork").checked=n.secure===false;$("profilePass").value="";toggleOpen();$("profileSsid").focus();});
      const desc=(typeof n.rssi==="number"?n.rssi+" dBm":"信号未知")+" · "+(n.secure===true?"加密":n.secure===false?"开放":"安全状态未知")+(Number.isInteger(n.channel)?" · 信道 "+n.channel:"");
      list.appendChild(listNetworkItem(n.ssid,desc,choose));});
    if(!list.childElementCount)empty(list,"未找到可显示的 SSID，可手动输入。");
    put("scanStatus",list.childElementCount?"扫描结束；可选择网络或手动配置。":"扫描结束。");
  }catch(e){put("scanStatus",e.message);report(e);}finally{state.scanPending=false;$("scan").disabled=state.busy||!state.token;}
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

void headers(WebServer& server, bool html=false) {
    server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate");
    server.sendHeader("Pragma", "no-cache");
    server.sendHeader("X-Content-Type-Options", "nosniff");
    server.sendHeader("X-Frame-Options", "DENY");
    server.sendHeader("Referrer-Policy", "no-referrer");
    if (html)
        server.sendHeader("Content-Security-Policy", "default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; img-src 'self'; form-action 'self'; frame-ancestors 'none'; base-uri 'none'");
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
  if(ota.busy()){ error(server,409,"OTA 正在进行，暂不允许修改网络配置。"); return false; }
  return true;
}
}

void registerWebRoutes(WebServer& server,Network& network,Security& security,Ota& ota){
    // Captures refer to caller-owned persistent firmware globals, not temporaries.
    server.on("/",HTTP_GET,[&server,&security](){
        if(!security.require(server))return;
        headers(server,true);
        server.send_P(200,"text/html; charset=utf-8",PAGE);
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
    ota.registerRoutes(server,security);
    server.onNotFound([&server,&security](){
        if(!security.require(server))return;
        error(server,404,"路径不存在或请求方法无效。");
    });
}

} // namespace wr
