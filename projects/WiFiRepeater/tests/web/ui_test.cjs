const fs=require('fs'), vm=require('vm'), assert=require('assert/strict');
const source=fs.readFileSync(require('path').join(__dirname,'../../source/WiFiRepeater/WebUi.cpp'),'utf8');
const html=source.split('R"WEB(')[1].split(')WEB"')[0];
const js=html.split('<script>')[1].split('</script>')[0];
assert(html.includes('lang="zh-CN"'));
assert(!/<script[^>]+src=|<link[^>]+href=|<iframe/i.test(html));
const elements=new Map();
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
for(const m of html.matchAll(/\bid="([a-zA-Z][\w-]+)"/g)) {
  assert(!elements.has(m[1]),'duplicate HTML id '+m[1]);
  elements.set(m[1],new El('unknown'));
}
const $=id=>{assert(elements.has(id),'Missing HTML id '+id);return elements.get(id);};
const tabs=['overview','wifi','ap','ota'].map(x=>{let el=$('tab-'+x);el.dataset.panel=x;return el;});
const malicious='<img src=x onerror=alert(1)>';
const normal={ap:true,apSsid:'repeater',apIp:'192.168.4.1',apClients:2,lan:true,ssid:malicious,ip:'192.168.0.17',gateway:'192.168.0.1',dns:'192.168.0.1',rssi:-60,naptAvailable:true,naptActive:true,subnetConflict:false,lastError:'',dnsReady:true,leaseRenewRequired:true,storageReady:true};
let live=normal,requests=[],scans=0,throwStatus=false,lastXhr;
let clientsFixture={available:true,ipAvailable:true,count:2,clients:[{mac:"11:22:33:44:55:66",ip:"192.168.4.8",rssi:-54},{mac:"aa:bb:cc:dd:ee:ff",ip:null,rssi:null}],error:""};
const document={getElementById:$,createElement:tag=>new El(tag),querySelectorAll:q=>q==='button[data-panel]'?tabs:[]};
const mockFetch=async(path,opts)=>{
  const body=opts.body?Object.fromEntries(opts.body.entries()):null;
  requests.push({path,headers:opts.headers,method:opts.method,body});
  if(path==='/api/status'&&throwStatus)throw Error('network down');
  let data={ok:true};
  if(path==='/api/session')data={csrfToken:'sessionToken'};
  if(path==='/api/status')data=live;
  if(path==='/api/clients')data=clientsFixture;
  if(path==='/api/profiles'&&opts.method==='GET')data={profiles:[{ssid:malicious}]};
  if(path==='/api/scan'){scans++;data={scanning:false,networks:[{ssid:malicious,secure:true,rssi:-50,channel:6}]};}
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
const ctx=vm.createContext({document,console,fetch:mockFetch,confirm:()=>true,TextEncoder,URLSearchParams,AbortController,setTimeout,clearTimeout,setInterval:()=>0,FormData:MockFormData,XMLHttpRequest:MockXHR});
vm.runInContext(js,ctx);
const flush=()=>new Promise(res=>setImmediate(res));
(async()=>{
  await flush();await flush();
  assert.equal($('connectionStatus').textContent,'设备已连接');
  assert.equal($('lanSsid').textContent,malicious);
  assert.equal($('natState').textContent,'已启用');
  assert.equal($('clients').textContent,'2 台');
  assert.match($('dnsReady').textContent,/已配置并校验/);
  assert.match($('leaseRenewRequired').textContent,/建议终端重连/);
  assert.equal($('storageReady').textContent,'可用');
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
  throwStatus=true;await vm.runInContext('refreshStatus()',ctx);
  assert.equal($('natState').textContent,'状态未知');assert.equal($('lanState').textContent,'状态未知');throwStatus=false;
  await $('scan').event('click');assert.equal(scans,1);assert.equal(requests.find(r=>r.path==='/api/scan').headers['X-CSRF-Token'],'sessionToken');
  const scanItem=$('scanList').children[0];assert.equal(scanItem.children[0].children[0].textContent,malicious);
  await scanItem.children[1].event('click');assert.equal($('profileSsid').value,malicious);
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
  console.log('PASS web UI VM: live status, DHCP/DNS/NVS flags, real client records and unavailable IP, NAT unavailable/conflict/offline, text-only SSID, scan guard, form validation, authenticated POST, firmware size/field/token, OTA progress/uncertainty');
})().catch(e=>{console.error(e);process.exitCode=1;});
