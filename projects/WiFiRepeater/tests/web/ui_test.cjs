const fs=require('fs'), vm=require('vm'), assert=require('assert/strict');
const path=require('path');
const rootSource=path.join(__dirname,'../../source/WiFiRepeater/WebUi.cpp');
const sourceFile=fs.existsSync(rootSource)?rootSource:path.join(__dirname,'../../source/WebUi.cpp');
const source=fs.readFileSync(sourceFile,'utf8');
const canonical=source.split('R"WEB(')[1].split(')WEB"')[0];
const compressedHeader=fs.readFileSync(path.join(path.dirname(sourceFile),'WebPageGzip.h'),'utf8');
const array=compressedHeader.split('WEB_PAGE_GZIP[] PROGMEM = {')[1].split('};')[0];
const gzipBytes=Buffer.from(Array.from(array.matchAll(/0x([a-f0-9]{2})/gi),match=>parseInt(match[1],16)));
const html=require('zlib').gunzipSync(gzipBytes).toString('utf8');
assert.equal(html,canonical,'decoded gzip must byte-for-byte preserve canonical HTML');
const js=html.split('<script>')[1].split('</script>')[0];
assert(html.includes('lang="zh-CN"'));
assert(!/<script[^>]+src=|<link[^>]+href=|<iframe/i.test(html));
let elements=new Map(),tabs;
class El {
  constructor(tag){this.tag=tag;this.textContent='';this.value='';this.checked=false;this.disabled=false;this.children=[];this.dataset={};this.handlers={};this.attrs={};this.files=[];this.hidden=false;}
  append(...xs){this.children.push(...xs);}
  appendChild(x){this.children.push(x);return x;}
  replaceChildren(...xs){this.children=xs;}
  setAttribute(k,v){this.attrs[k]=v;}
  addEventListener(k,v){this.handlers[k]=v;}
  focus(){}
  get childElementCount(){return this.children.length;}
  async event(k,e={}){assert(this.handlers[k], k+' missing');await this.handlers[k]({preventDefault(){},...e});}
}
function resetElements(){elements=new Map();
for(const m of html.matchAll(/\bid="([a-zA-Z][\w-]+)"/g)) {
  assert(!elements.has(m[1]),'duplicate HTML id '+m[1]);
  elements.set(m[1],new El('unknown'));
}
tabs=['overview','wifi','ap','security','ota'].map(x=>{let el=elements.get('tab-'+x);el.dataset.panel=x;return el;});
}
resetElements();
const $=id=>{assert(elements.has(id),'Missing HTML id '+id);return elements.get(id);};
const malicious='<img src=x onerror=alert(1)>';
const normal={ap:true,apSsid:'repeater',apIp:'192.168.4.1',apClients:2,lan:true,ssid:malicious,ip:'192.168.0.17',gateway:'192.168.0.1',dns:'192.168.0.1',rssi:-60,naptAvailable:true,naptActive:true,subnetConflict:false,lastError:'',dnsReady:true,leaseRenewRequired:true,storageReady:true,txPowerRequestedDbm:null,txPowerDbm:20,txPowerError:''};
let live=normal,requests=[],scans=0,throwStatus=false,lastXhr,passwordMode='ok',reloadCount=0,connectMode='ok';
let scanResponses=[];
const scanFixture={scanning:false,queued:false,networks:[{ssid:malicious,secure:true,rssi:-50,channel:6},{ssid:'unknown-open',secure:false,rssi:-65,channel:9}],error:''};
let clientsFixture={available:true,ipAvailable:true,count:2,clients:[{mac:"11:22:33:44:55:66",ip:"192.168.4.8",rssi:-54},{mac:"aa:bb:cc:dd:ee:ff",ip:null,rssi:null}],error:""};
function networkButtons(el){return [...(el.tag==='button'&&el.dataset.networkAction? [el]:[]),...el.children.flatMap(c=>networkButtons(c))];}
const document={getElementById:$,createElement:tag=>new El(tag),querySelectorAll:q=>q==='button[data-panel]'?tabs:q==='button[data-network-action]'?[...networkButtons($('profileList')),...networkButtons($('scanList'))]:[]};
const mockFetch=async(path,opts)=>{
  const body=opts.body?Object.fromEntries(opts.body.entries()):null;
  requests.push({path,headers:opts.headers,method:opts.method,body});
  if(path==='/api/status'&&throwStatus)throw Error('network down');
  if(path==='/api/profiles/connect'&&connectMode==='missing')return {ok:false,status:409,json:async()=>({ok:false,error:'profile_not_found'})};
  if(path==='/api/profiles/connect'&&connectMode==='rate')return {ok:false,status:429,json:async()=>({ok:false,error:'rate_limited'})};
  if(path==='/api/admin-password'){
    if(passwordMode==='transport-lost')throw Error('unknown delivery result');
    if(passwordMode==='forbidden')return {ok:false,status:403,json:async()=>({ok:false,error:'rejected'})};
    if(passwordMode==='storage')return {ok:false,status:503,json:async()=>({ok:false,error:'not saved'})};
  }
  let data={ok:true};
  if(path==='/api/session')data={csrfToken:'sessionToken'};
  if(path==='/api/status')data=live;
  if(path==='/api/clients')data=clientsFixture;
  if(path==='/api/profiles'&&opts.method==='GET')data={profiles:[{ssid:malicious}]};
  if(path==='/api/scan'){scans++;data=scanResponses.shift()||scanFixture;}
  return {ok:true,status:200,json:async()=>data};
};
class MockFormData {
  append(k,v,name){this.file={k,v,name};}
}
class MockXHR {
  constructor(){this.headers={};this.upload={};lastXhr=this;}
  open(method,path){this.method=method;this.path=path;}
  setRequestHeader(k,v){this.headers[k]=v;}
  send(body){this.body=body;}
}
function newPage(){resetElements();const fresh=vm.createContext({document,console,fetch:mockFetch,confirm:()=>true,TextEncoder,URLSearchParams,AbortController,setTimeout,clearTimeout,setInterval:()=>0,FormData:MockFormData,XMLHttpRequest:MockXHR,location:{reload:()=>{reloadCount++;}}});vm.runInContext(js,fresh);return fresh;}
let ctx=newPage();
const flush=()=>new Promise(res=>setImmediate(res));
(async()=>{
  await flush();await flush();
  assert.equal($('connectionStatus').textContent,'管理已连接');
  assert.equal($('lanSsid').textContent,malicious);
  const currentRow=$('profileList').children[0];
  const currentButton=currentRow.children[1].children[0];
  assert.equal(currentButton.textContent,'已连接');assert.equal(currentButton.disabled,true);
  const reqBeforeCurrent=requests.length;await currentButton.event('click');assert.equal(requests.length,reqBeforeCurrent);
  vm.runInContext('setBusy(true);setBusy(false)',ctx);assert.equal(currentButton.disabled,true);
  await vm.runInContext('refreshStatus()',ctx);
  assert.equal($('profileList').children[0],currentRow,'unchanged status polling must preserve current DOM');
  assert.equal($('natState').textContent,'已启用');
  assert.equal($('clients').textContent,'2 台');
  assert.match($('dnsReady').textContent,/已配置并校验/);
  assert.match($('leaseRenewRequired').textContent,/建议终端重连/);
  assert.equal($('storageReady').textContent,'可用');
  assert.match($('txPowerRequested').textContent,/未设置/);
  assert.equal($('txPowerCurrent').textContent,'20 dBm');
  assert.equal($('overviewPower').textContent,'20 dBm');
  assert.equal($('rssi').textContent,'-60 dBm');
  live={...normal,txPowerRequestedDbm:20,txPowerDbm:18,txPowerError:'driver_limited'};
  await vm.runInContext('refreshStatus()',ctx);
  assert.equal($('txPowerRequested').textContent,'20 dBm');
  assert.equal($('txPowerCurrent').textContent,'18 dBm');
  assert.match($('txPowerMessage').textContent,/低于请求值/);
  live={...normal,txPowerRequestedDbm:18,txPowerDbm:null,txPowerError:'driver_read_failed'};
  await vm.runInContext('refreshStatus()',ctx);assert.equal($('txPowerCurrent').textContent,'未取得');
  assert.match($('txPowerMessage').textContent,/读取失败，不能确认/);
  $('powerChoice').value='30';await $('txPowerForm').event('submit');assert(!requests.some(r=>r.path==='/api/tx-power'));
  $('powerChoice').value='15';await $('txPowerForm').event('submit');
  const tx=requests.find(r=>r.path==='/api/tx-power');assert.equal(tx.headers['X-CSRF-Token'],'sessionToken');
  assert.equal(tx.method,'POST');assert.deepEqual(tx.body,{dbm:'15'});
  assert.match($('notice').textContent,/功率请求已保存/);
  assert.equal($('clientList').children.length,2);
  assert.equal($('clientList').children[0].children[0].children[0].textContent,'11:22:33:44:55:66');
  assert.equal($('clientList').children[0].children[0].children[1].textContent,'IP：192.168.4.8 · RSSI：-54 dBm');
  assert.equal($('clientList').children[1].children[0].children[1].textContent,'IP：未取得 · RSSI：未知');
  clientsFixture={available:true,ipAvailable:false,count:1,clients:[{mac:malicious,ip:'10.99.99.99',rssi:-60}],error:'DHCP query failed'};
  await $('refreshClients').event('click');
  assert.equal($('clientList').children[0].children[0].children[0].textContent,malicious);
  assert.equal($('clientList').children[0].children[0].children[1].textContent,'IP：未取得 · RSSI：-60 dBm');
  assert.match($('clientListStatus').textContent,/DHCP IP 映射未取得/);
  assert.match($('clientListStatus').textContent,/DHCP query failed/);
  clientsFixture={available:false,ipAvailable:false,count:0,clients:[],error:'AP down'};
  await $('refreshClients').event('click');assert.match($('clientListStatus').textContent,/AP down/);
  clientsFixture={available:true,ipAvailable:true,count:0,clients:[],error:''};
  await $('refreshClients').event('click');assert.match($('clientListStatus').textContent,/设备报告 0 台/);

  assert.equal($('profileList').children[0].children[0].children[0].textContent,malicious);
  assert(!source.includes('.innerHTML'));
  live={...normal,naptAvailable:false,naptActive:false};
  await vm.runInContext('refreshStatus()',ctx);
  assert.equal($('natState').textContent,'不可用');
  live={...normal,subnetConflict:true,naptActive:false};
  await vm.runInContext('refreshStatus()',ctx);
  assert.equal($('natState').textContent,'未启用');
  live={...normal,lan:false,ssid:'',naptActive:false,lastError:'upstream_connection_timeout',connectionState:'retry_wait',connectingSsid:'home-wifi',retryInMs:1600};
  await vm.runInContext('refreshStatus()',ctx);
  assert.equal($('lanState').textContent,'等待重连');
  assert.match($('wifiUpstreamStatus').textContent,/home-wifi.*2 秒后再试/);
  assert.match($('networkError').textContent,/连接超时/);
  live={...live,lastError:'connecting',connectionState:'connecting'};
  await vm.runInContext('refreshStatus()',ctx);
  assert.equal($('lanState').textContent,'连接中');
  assert.match($('wifiUpstreamStatus').textContent,/正在连接.*home-wifi/);
  live={...live,connectionState:'scan_wait'};
  await vm.runInContext('refreshStatus()',ctx);
  assert.equal($('lanState').textContent,'扫描中');
  assert.match($('wifiUpstreamStatus').textContent,/扫描结束后将继续自动连接/);
  throwStatus=true;await vm.runInContext('refreshStatus()',ctx);
  assert.equal($('natState').textContent,'状态未知');assert.equal($('lanState').textContent,'状态未知');throwStatus=false;
  // Queued request and legacy network_busy are polled without a sticky raw error banner.
  scanResponses=[{scanning:true,queued:true,networks:[],error:''},{scanning:false,networks:[],error:'network_busy'},scanFixture];
  const scanPromise=$('scan').event('click');await flush();
  assert.equal($('scan').disabled,true);assert.match($('scanStatus').textContent,/排队/);
  await scanPromise;assert.equal(scans,3);assert.equal(requests.find(r=>r.path==='/api/scan').headers['X-CSRF-Token'],'sessionToken');
  assert.equal($('scan').disabled,false);assert.match($('scanStatus').textContent,/扫描结束/);
  assert.doesNotMatch($('notice').textContent,/network_busy/);
  const scanItem=$('scanList').children[0];assert.equal(scanItem.children[0].children[0].textContent,malicious);
  const selects=()=>requests.filter(r=>r.path==='/api/profiles/connect');
  const profilesSaved=()=>requests.filter(r=>r.path==='/api/profiles'&&r.method==='POST');
  const beforeSelect=selects().length;
  assert.equal(scanItem.children[1].textContent,'连接');
  await scanItem.children[1].event('click');
  assert.equal(selects().length,beforeSelect+1);assert.deepEqual(selects().at(-1).body,{ssid:malicious});assert.equal(selects().at(-1).headers['X-CSRF-Token'],'sessionToken');
  assert.equal(profilesSaved().length,0);assert.equal($('profilePass').value,'');
  assert.match($('notice').textContent,/已请求连接/);
  await flush();await flush();
  // Saved-row connection command also sends only SSID, never replaces password.
  const savedConnect=$('profileList').children[0].children[1].children[0];
  await savedConnect.event('click');assert.equal(selects().length,beforeSelect+2);assert.deepEqual(selects().at(-1).body,{ssid:malicious});
  connectMode='missing';await savedConnect.event('click');assert.match($('notice').textContent,/不在保存列表/);
  connectMode='rate';await savedConnect.event('click');assert.match($('notice').textContent,/请求过于频繁/);
  connectMode='ok';await flush();await flush();
  // Unknown/open network only prefills form; no automatic send or credential replacement.
  const unknown=$('scanList').children[1];assert.equal(unknown.children[1].textContent,'使用');
  const countBeforeUnknown=requests.length;await unknown.children[1].event('click');
  assert.equal(requests.length,countBeforeUnknown);assert.equal($('profileSsid').value,'unknown-open');assert.equal($('openNetwork').checked,true);
  $('openNetwork').checked=false;await $('openNetwork').event('change');
  scanResponses=[{scanning:false,queued:false,networks:[],error:'scan_failed'}];
  await $('scan').event('click');assert.match($('scanStatus').textContent,/扫描未完成.*上次扫描结果/);
  assert.doesNotMatch($('notice').textContent,/scan_failed/);
  await $('scan').event('click');assert.match($('scanStatus').textContent,/扫描结束/);
  assert.doesNotMatch($('scanStatus').textContent,/上次扫描结果|scan_failed/);

  $('profileSsid').value='上级WiFi';$('profilePass').value='short';await $('profileForm').event('submit');
  assert(!requests.some(r=>r.path==='/api/profiles'&&r.method==='POST'));
  $('profilePass').value='12345678';await $('profileForm').event('submit');
  let profile=requests.find(r=>r.path==='/api/profiles'&&r.method==='POST');
  assert.equal(profile.body.ssid,'上级WiFi');assert.equal(profile.headers['X-CSRF-Token'],'sessionToken');assert.equal($('profilePass').value,'');
  $('newApSsid').value='新热点';$('newApPass').value='12345678';await $('apForm').event('submit');
  let ap=requests.find(r=>r.path==='/api/ap'&&r.method==='POST');assert.equal(ap.body.ssid,'新热点');assert.equal($('newApPass').value,'');
  const file={name:'firmware.bin',size:1000};$('firmware').files=[file];$('otaCheck').checked=true;
  await $('otaForm').event('submit');
  assert.equal(lastXhr.headers['X-CSRF-Token'],'sessionToken');
  assert.equal(lastXhr.headers['X-Firmware-Size'],'1000');
  assert.equal(lastXhr.body.file.k,'firmware');
  lastXhr.upload.onprogress({lengthComputable:true,loaded:60,total:100});assert.equal($('otaProgress').value,60);
  lastXhr.upload.onload();assert.match($('otaResult').textContent,/等待设备校验/);
  lastXhr.onerror();assert.match($('otaResult').textContent,/结果未知/);assert.equal($('upload').disabled,true);
  // Independent page lifetime after OTA; password current/repeat validation, failure, success and ambiguous outcomes.
  ctx=newPage();await flush();await flush();
  const fill=(current,replacement,repeat)=>{$('adminCurrent').value=current;$('adminReplacement').value=replacement;$('adminRepeat').value=repeat;};
  fill('old_dummy','new_dummy','wrong_dummy');
  const countAdmin=()=>requests.filter(r=>r.path==='/api/admin-password').length;
  const before=countAdmin();await $('adminForm').event('submit');assert.equal(countAdmin(),before);
  assert.equal($('adminRepeat').value,'');
  fill('old_dummy','bad"dummy','bad"dummy');await $('adminForm').event('submit');assert.equal(countAdmin(),before);
  passwordMode='forbidden';fill('old_dummy','new_dummy','new_dummy');await $('adminForm').event('submit');
  assert.equal(countAdmin(),before+1);assert.match($('notice').textContent,/校验未通过/);assert.equal($('adminCurrent').value,'');
  assert.equal($('adminReplacement').value,'');assert.equal($('saveAdminPassword').disabled,false);
  passwordMode='ok';fill('old_dummy','new_dummy','new_dummy');await $('adminForm').event('submit');
  const req=requests.filter(r=>r.path==='/api/admin-password').at(-1);
  assert.deepEqual(req.body,{current:'old_dummy',replacement:'new_dummy'});
  assert.equal(req.headers['X-CSRF-Token'],'sessionToken');assert.equal(req.method,'POST');
  assert.equal($('reauthPanel').hidden,false);assert.equal($('adminForm').hidden,true);assert.equal($('adminCurrent').value,'');
  assert.equal($('adminReplacement').value,'');assert.equal($('adminRepeat').value,'');
  assert.equal($('saveTxPower').disabled,true);assert.equal($('saveAdminPassword').disabled,true);
  assert.equal($('upload').disabled,true);assert.equal(vm.runInContext('state.token',ctx),'');
  assert.match($('reauthMessage').textContent,/密码已修改/);
  assert.equal($('reauthMessage').textContent.includes('new_dummy'),false);
  const reqsAfter=requests.length;await vm.runInContext('refreshStatus()',ctx);assert.equal(requests.length,reqsAfter);
  await $('reauth').event('click');assert.equal(reloadCount,1);
  ctx=newPage();await flush();await flush();passwordMode='transport-lost';
  fill('old_dummy','new_dummy','new_dummy');await $('adminForm').event('submit');
  assert.match($('reauthMessage').textContent,/结果不能确认/);assert.equal(vm.runInContext('state.token',ctx),'');
  assert.equal($('saveAdminPassword').disabled,true);assert.equal($('adminReplacement').value,'');
  ctx=newPage();await flush();await flush();passwordMode='storage';
  fill('old_dummy','new_dummy','new_dummy');await $('adminForm').event('submit');
  assert.match($('reauthMessage').textContent,/暂未确认密码保存/);assert.equal(vm.runInContext('state.token',ctx),'');
  console.log('PASS gzip-decoded web UI VM: live status, DHCP/DNS/NVS flags, real client records and unavailable IP, NAT unavailable/conflict/offline, power limits/status, admin password form/reauth/unknown outcome, text-only SSID, queued scan/busy recovery, saved credential-only connect, unknown scan no mutation, error/retry status, form validation, authenticated POST, firmware size/field/token, OTA progress/uncertainty');
})().catch(e=>{console.error(e);process.exitCode=1;});
