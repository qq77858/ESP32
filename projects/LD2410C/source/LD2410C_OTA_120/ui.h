#pragma once
static const char PAGE[] PROGMEM = R"HTML(
<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>人体存在雷达</title><style>
:root{font-family:system-ui,sans-serif;color:#162033;background:#f3f5f8}*{box-sizing:border-box}body{max-width:720px;margin:auto;padding:24px 16px}h1{font-size:24px;margin:0}h2{font-size:18px;margin:0 0 14px}header{display:flex;justify-content:space-between;align-items:center;margin-bottom:20px}small{color:#667085}section{background:#fff;border:1px solid #e0e4eb;padding:20px;margin-bottom:14px;border-radius:12px}#presence{font-size:30px;font-weight:700;margin:8px 0 14px}.meters{display:grid;grid-template-columns:1fr 1fr;gap:12px}.metric{background:#f4f6f8;padding:12px;border-radius:8px}.metric b{display:block;font-size:23px;margin-top:5px}label{display:block;margin:10px 0 4px}input{width:100%;padding:10px;border:1px solid #c9d0db;border-radius:6px}button{font:inherit;background:#164eae;color:white;border:0;padding:10px 16px;border-radius:8px;margin-top:12px;cursor:pointer}button.secondary{background:#e9edf3;color:#162033}button:disabled{opacity:.5}progress{width:100%;margin-top:10px}.muted{color:#667085;font-size:13px;overflow-wrap:anywhere}.ok{color:#067647}.warn{color:#b54708}
</style><header><div><h1>人体存在雷达</h1><small id="device">正在连接…</small></div><small id="version"></small></header>
<section><h2>实时检测</h2><p><a href="/radar">打开 3D 雷达视图 →</a></p><div id="presence">等待数据</div><div class="meters">
<div class="metric"><small>运动距离</small><b id="moving">--</b><small id="me"></small></div>
<div class="metric"><small>静止距离</small><b id="stationary">--</b><small id="se"></small></div></div><p class="muted" id="stats"></p></section>
<section><h2>雷达蓝牙</h2><p id="bleState">查询中</p>
<button id="bleOn">开启蓝牙</button> <button id="bleOff" class="secondary">关闭蓝牙</button>
<p id="bleMsg" role="status" class="muted"></p><p class="muted">仅控制 LD2410C 的蓝牙；雷达将短暂重启，Wi-Fi 管理不受影响。状态为本设备最后一次成功设置，并非读取雷达实际开关。</p></section>
<section><h2>网络设置</h2><p id="network">查询中</p><form id="wifi"><label for="ssid">Wi-Fi 名称（2.4 GHz）</label><input id="ssid" required maxlength="32"><label for="pw">Wi-Fi 密码</label><input id="pw" type="password" maxlength="63" autocomplete="new-password"><button>保存并连接</button></form><button id="clear" class="secondary">清除 Wi-Fi 配置</button><p id="netmsg" class="muted"></p></section>
<section><h2>固件升级</h2><p class="muted">选择 OTA 应用 BIN（非 merged 完整烧录镜像）。升级成功后设备自动重启。勿断电。</p><input id="file" type="file" accept=".bin"><button id="update">上传并升级</button><progress id="progress" value="0" max="100"></progress><p id="otamsg" role="status"></p></section>
<script>
const $=id=>document.getElementById(id), token="__TOKEN__", h={'X-OTA-Token':token};let busy=false,lastVersion='';
const txt=(id,v)=>$(id).textContent=v;let bleBusy=false,bleRequest=false;
async function poll(){if(busy)return;try{
const r=await fetch('/api/status',{cache:'no-store'});if(!r.ok)throw Error('HTTP '+r.status);const d=await r.json();lastVersion=d.version;
bleBusy=d.radar_bluetooth_busy;
$('bleOn').disabled=$('bleOff').disabled=bleBusy||bleRequest||!d.connected;
$('update').disabled=bleBusy||busy;
txt('bleState',d.radar_bluetooth_last_setting===null?'当前状态未知（可直接设置）':'最近成功设置：'+(d.radar_bluetooth_last_setting?'开启':'关闭'));
if(bleBusy)txt('bleMsg','正在下发配置并等待雷达重启…');
else if(d.radar_bluetooth_result==='success')txt('bleMsg','配置成功，雷达已恢复数据上报。');
else if(d.radar_bluetooth_result==='failed')txt('bleMsg','配置未确认：'+d.radar_bluetooth_error+'，请确认雷达连接后重试。');
txt('device',d.device);txt('version','v'+d.version);
txt('presence',!d.connected?'雷达未连接':d.present===null?'状态未知':d.present?'检测到人体':'无人');$('presence').className=d.connected?'ok':'warn';
txt('moving',d.connected?d.moving_cm+' cm':'--');txt('stationary',d.connected?d.static_cm+' cm':'--');
txt('me',d.connected?'能量 '+d.moving_energy+'/100':'');txt('se',d.connected?'能量 '+d.static_energy+'/100':'');
txt('stats','有效帧 '+d.valid_reports+' · UART 字节 '+d.uart_bytes+' · 丢弃字节 '+d.discarded_bytes);
txt('network',d.lan?'局域网地址：'+d.ip+(d.ap?'（配网热点在连接稳定后关闭，或处于手动恢复模式）':''):'未连接局域网'+(d.ap?'；配网热点已开启':''));
if(d.lan&&d.ap){let a=document.createElement('a');a.href='http://'+d.ip+'/';a.textContent=' 在局域网中打开';$('network').append(a);}
}catch(e){txt('network','设备暂不可达，请等待重连。');}}
async function setBLE(enabled){
if(bleRequest||bleBusy)return;
bleRequest=true;$('bleOn').disabled=$('bleOff').disabled=true;
txt('bleMsg','正在发送配置…');
try{let r=await fetch('/api/radar/bluetooth',{method:'POST',headers:h,body:new URLSearchParams({enabled:enabled?'1':'0'})});
if(r.status===202){bleBusy=true;txt('bleMsg','指令已提交，等待雷达应答和重启。');}
else txt('bleMsg','请求未接受：'+await r.text());
}catch(e){txt('bleMsg','请求异常，请查看最新状态。');}
finally{bleRequest=false;poll();}
}
$('bleOn').onclick=()=>setBLE(true);$('bleOff').onclick=()=>setBLE(false);
$('wifi').onsubmit=async e=>{e.preventDefault();try{let r=await fetch('/api/wifi',{method:'POST',headers:h,body:new URLSearchParams({ssid:$('ssid').value,password:$('pw').value})});txt('netmsg',r.ok?'配置已保存，请等待联网并查看上方 IP。':await r.text());if(r.ok)$('pw').value='';}catch(e){txt('netmsg','请求失败，请重新连接设备');}};
$('clear').onclick=async()=>{if(!confirm('清除已保存 Wi-Fi 并重新进入配网？'))return;try{let r=await fetch('/api/clear-wifi',{method:'POST',headers:h});txt('netmsg',r.ok?'请重新连接设备配网热点。':await r.text());}catch(e){txt('netmsg','请重新连接设备热点');}};
$('update').onclick=()=>{if(bleBusy)return;const f=$('file').files[0];if(!f||!f.name.toLowerCase().endsWith('.bin')){txt('otamsg','请选择 OTA BIN 文件');return;}if(!confirm('确认升级？设备可能短暂离线。'))return;
busy=true;$('update').disabled=true;let x=new XMLHttpRequest();x.open('POST','/api/ota');x.setRequestHeader('X-OTA-Token',token);x.setRequestHeader('X-Firmware-Size',f.size);
x.upload.onprogress=e=>{if(e.lengthComputable)$('progress').value=100*e.loaded/e.total;};
x.onload=()=>{txt('otamsg',x.status===200?'升级成功，等待自动重启。约 20 秒后重新打开本页面。':'升级失败：'+x.responseText);if(x.status!==200){busy=false;$('update').disabled=false;}else setTimeout(()=>location.reload(),25000);};
x.onerror=()=>{txt('otamsg','连接中断，请重新打开设备页面确认当前版本。');busy=false;$('update').disabled=false;};
let form=new FormData();form.append('firmware',f);x.send(form);};
poll();setInterval(poll,1000);
</script></html>
)HTML";
