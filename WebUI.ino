/*
  Settings web page, served by the clock itself at http://wordclock.local
  Changes are applied straight away and saved on the clock.
*/

WebServer server(80);
String wifiNewSsid, wifiNewPass;
bool wifiPending = false, forgetPending = false;
uint32_t wifiPendingAt = 0;

const char PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Word Clock</title>
<style>
:root{--bg:#14161a;--card:#1d2026;--line:#2c3038;--text:#ebe8e4;--mute:#9aa0a8;--acc:#ffaa5a}
*{box-sizing:border-box}
body{margin:0;font:16px/1.4 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--text)}
main{max-width:560px;margin:0 auto;padding:16px 16px 72px}
h1{font-size:24px;margin:10px 0 2px;letter-spacing:.02em}
.sub{color:var(--mute);font-size:14px;margin-bottom:8px}
section{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:6px 16px 14px;margin:14px 0}
h2{font-size:13px;text-transform:uppercase;letter-spacing:.08em;color:var(--mute);margin:12px 0 4px}
.row{display:flex;align-items:center;justify-content:space-between;gap:12px;padding:10px 0;border-top:1px solid var(--line)}
h2+.row{border-top:0}
.row>label,.row>span{flex:1}
.hint{display:block;color:var(--mute);font-size:13px}
input[type=range]{width:50%;accent-color:var(--acc)}
select,input[type=text],input[type=password]{background:#111317;color:var(--text);border:1px solid var(--line);border-radius:8px;padding:8px;font:inherit;max-width:100%}
input[type=color]{width:52px;height:34px;border:1px solid var(--line);border-radius:8px;background:none;padding:2px}
input[type=checkbox]{width:22px;height:22px;accent-color:var(--acc)}
button{background:#2a2e36;color:var(--text);border:1px solid var(--line);border-radius:8px;padding:9px 13px;font:inherit;cursor:pointer}
button:active{transform:scale(.97)}
button.primary{background:var(--acc);color:#221404;border-color:var(--acc);font-weight:600}
button.danger{color:#ff8f85}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(150px,1fr));gap:8px;margin-top:10px}
.bar{display:flex;gap:8px;margin-top:8px;flex-wrap:wrap}
.chips{display:flex;flex-wrap:wrap;gap:8px;padding:10px 0}
.chip{background:#2a2e36;border-radius:999px;padding:5px 6px 5px 12px;display:flex;align-items:center;gap:4px}
.chip button{padding:0 7px;border:0;background:none;color:var(--mute);font-size:18px;line-height:1}
.net{display:flex;justify-content:space-between;width:100%;text-align:left;margin-top:6px}
.stack{display:flex;flex-direction:column;gap:8px;padding:10px 0}
.msg{background:#2a2e36;border-left:3px solid var(--acc);padding:10px 12px;border-radius:6px;margin-top:10px;font-size:14px}
details summary{cursor:pointer;color:var(--mute);padding:10px 0;border-top:1px solid var(--line)}
#toast{position:fixed;left:50%;bottom:22px;transform:translateX(-50%);background:#30343d;padding:10px 18px;border-radius:999px;opacity:0;transition:opacity .25s;pointer-events:none}
#toast.show{opacity:1}
</style></head><body><main>
<h1>Word Clock</h1>
<div class="sub" id="status">Connecting to the clock…</div>
<div class="msg" id="noTime" style="display:none">The clock doesn't know the time (no internet).
 <div class="bar"><button class="primary" onclick="setTime()">Set it to this phone's time</button></div></div>

<section><h2>Display</h2>
<div class="row"><label for="brightness">Brightness</label><input type="range" id="brightness" min="5" max="255"></div>
<div class="row"><label for="colTime">Time colour</label><input type="color" id="colTime"></div>
<div class="row"><label for="colDate">Date colour</label><input type="color" id="colDate"></div>
<div class="row"><label for="colGreeting">Greeting colour</label><input type="color" id="colGreeting"></div>
<div class="row"><label for="showGreeting">Show “Good morning / Good night”<span class="hint">Good morning from midnight to noon, Good from noon to sunset, Good night from sunset to midnight</span></label><input type="checkbox" id="showGreeting"></div>
<div class="row"><span>Your location<span class="hint" id="sunNow"></span><span class="hint">Used for the sunset time. Find yours by searching “latitude longitude” plus your town.</span></span>
 <span style="flex:0;display:flex;gap:6px"><input type="text" id="lat" inputmode="decimal" placeholder="Latitude" size="7"><input type="text" id="lon" inputmode="decimal" placeholder="Longitude" size="7"></span></div>
<div class="row"><label for="minuteDots">Show exact minutes<span class="hint">The words show the 5-minute step; 1 to 4 letters of GOOD light up for each extra minute (8:37 = twenty five to nine + G O)</span></label><input type="checkbox" id="minuteDots"></div>
<div class="row"><label for="colMinute">Minute letters colour</label><input type="color" id="colMinute"></div>
<div class="row"><label for="showDate">Show weekday and date</label><input type="checkbox" id="showDate"></div>
<div class="row"><label for="rotate">Rotate picture</label>
 <select id="rotate"><option value="0">None</option><option value="90">90° clockwise</option><option value="180">180°</option><option value="270">90° anticlockwise</option></select></div>
<div class="row"><span>Test pattern<span class="hint">Red should run along the top, left to right, then green down the left side</span></span><button onclick="act('test')">Show</button></div>
<div class="row"><span>Find the right way round<span class="hint">Each press tries the next of the 8 possible orientations and shows the test pattern. Stop when it looks right; it's saved.</span></span><button class="primary" id="oriBtn" onclick="nextOri()">Try next</button></div>
<details><summary>Panel wiring (advanced)</summary>
 <div class="row"><label for="startRight">Mirror left / right</label><input type="checkbox" id="startRight"></div>
 <div class="row"><label for="startBottom">Flip top / bottom</label><input type="checkbox" id="startBottom"></div>
 <div class="row"><label for="serpentine">Rows zig-zag (most panels)</label><input type="checkbox" id="serpentine"></div>
 <div class="row"><label for="columnMajor">LEDs run in columns</label><input type="checkbox" id="columnMajor"></div>
</details>
</section>

<section><h2>Animations</h2>
<div class="row"><label for="everyMin">Play an animation</label>
 <select id="everyMin"><option value="0">Never</option><option value="1">Every 5 to 15 minutes (at random)</option><option value="15">Every 15 minutes</option><option value="30">Every 30 minutes</option><option value="60">Every hour</option><option value="120">Every 2 hours</option></select></div>
<div class="row"><label for="animSecs">Length <span class="hint" id="secsVal"></span></label><input type="range" id="animSecs" min="3" max="30"></div>
<div class="row"><span>Quiet hours<span class="hint">No animations in this window. Pick the same hour twice for none.</span></span>
 <span style="flex:0;white-space:nowrap"><select id="quietFrom"></select> to <select id="quietTo"></select></span></div>
<div class="row"><label for="demo">Play all of them when the clock powers up</label><input type="checkbox" id="demo"></div>
<div class="hint" id="animNow" style="padding:8px 0 0"></div>
<div class="grid" id="anims"></div>
<div class="bar"><button onclick="act('demo')">Play all</button><button onclick="act('stop')">Stop</button></div>
</section>

<section><h2>Birthdays</h2>
<div class="hint" style="padding-top:6px">The cake animation plays all day on these dates.</div>
<div class="chips" id="bdays"></div>
<div class="bar"><select id="bMonth"></select><select id="bDay"></select><button onclick="addBday()">Add birthday</button></div>
</section>

<section><h2>Time</h2>
<div class="stack"><select id="tzSel" onchange="tzChanged()"></select>
<input type="text" id="tzCustom" placeholder="POSIX time zone, e.g. EST5EDT,M3.2.0,M11.1.0" style="display:none" onchange="save(['tz'])"></div>
<div class="row"><span>Set the time from this device<span class="hint">Only needed when the clock has no internet. It corrects itself once it's back online.</span></span><button onclick="setTime()">Set time</button></div>
<div class="row"><label for="syncWarn">Warn when the time may be off<span class="hint">One dim red LED lights in the top-right corner if the clock hasn't had internet time (or a time from a phone or a DS3231 module) for 12 hours.</span></label><input type="checkbox" id="syncWarn"></div>
<div class="hint" id="rtcNow" style="padding:6px 0"></div>
</section>

<section><h2>Wi-Fi</h2>
<div class="row"><span id="wifiNow">…</span><button onclick="scan()">Change network</button></div>
<div id="wifiBox" style="display:none">
 <div id="nets"><span class="hint">Looking for networks…</span></div>
 <div class="stack">
  <input type="text" id="ssid" placeholder="Network name" autocapitalize="none" autocomplete="off">
  <input type="password" id="pass" placeholder="Password" autocomplete="new-password">
  <button class="primary" onclick="joinWifi()">Connect the clock to this network</button>
 </div>
</div>
<div id="wifiMsg"></div>
<details><summary>Start over</summary>
 <div class="row"><span>Forget Wi-Fi<span class="hint">The clock opens its “WordClock-Setup” hotspot again so you can set it up from scratch.</span></span><button class="danger" onclick="forget()">Forget</button></div>
</details>
</section>
</main><div id="toast"></div>
<script>
const $=id=>document.getElementById(id);
const FIELDS=['lat','lon','brightness','colTime','colDate','colGreeting','showGreeting','minuteDots','colMinute','showDate','rotate','serpentine','startRight','startBottom','columnMajor','everyMin','animSecs','quietFrom','quietTo','demo','syncWarn'];
const MONTHS=['January','February','March','April','May','June','July','August','September','October','November','December'];
const TZS=[['Eastern (Toronto, Montreal, New York)','EST5EDT,M3.2.0,M11.1.0'],['Atlantic (Halifax)','AST4ADT,M3.2.0,M11.1.0'],
 ['Newfoundland (St. John\'s)','NST3:30NDT,M3.2.0,M11.1.0'],['Central (Winnipeg, Chicago)','CST6CDT,M3.2.0,M11.1.0'],
 ['Saskatchewan (Regina)','CST6'],['Mountain (Calgary, Edmonton, Denver)','MST7MDT,M3.2.0,M11.1.0'],
 ['Pacific (Vancouver, Los Angeles)','PST8PDT,M3.2.0,M11.1.0'],['Jamaica','EST5'],['UK (London)','GMT0BST,M3.5.0/1,M10.5.0'],
 ['Central Europe (Paris, Berlin)','CET-1CEST,M3.5.0,M10.5.0/3']];
let S=null,saveT;
function toast(m){const t=$('toast');t.textContent=m;t.classList.add('show');clearTimeout(t.h);t.h=setTimeout(()=>t.classList.remove('show'),1800)}
async function post(u,d){const r=await fetch(u,{method:'POST',body:new URLSearchParams(d||{})});if(!r.ok)throw new Error(await r.text());return r}
function opt(sel,v,txt){const o=document.createElement('option');o.value=v;o.textContent=txt;sel.appendChild(o)}
function hourName(h){return h==0?'12 am':h<12?h+' am':h==12?'12 pm':(h-12)+' pm'}
for(const id of ['quietFrom','quietTo'])for(let h=0;h<24;h++)opt($(id),h,hourName(h));
MONTHS.forEach((m,i)=>opt($('bMonth'),i+1,m));for(let d=1;d<=31;d++)opt($('bDay'),d,d);
TZS.forEach(([n,v])=>opt($('tzSel'),v,n));opt($('tzSel'),'custom','Other (type it in)');

function fill(){
 for(const f of FIELDS){const e=$(f);if(e.type=='checkbox')e.checked=!!S[f];else e.value=S[f]}
 $('secsVal').textContent=S.animSecs+' seconds';
 const known=TZS.some(t=>t[1]==S.tz);$('tzSel').value=known?S.tz:'custom';$('tzCustom').value=S.tz;$('tzCustom').style.display=known?'none':'';
 renderBdays();
 const g=$('anims');g.innerHTML='';
 S.anims.forEach((n,i)=>{const b=document.createElement('button');b.textContent=n;b.onclick=()=>post('/api/play',{i}).then(()=>toast('Playing '+n));g.appendChild(b)});
}
function showStatus(s){
 $('sunNow').textContent=s.sunrise?'Today: sunrise '+s.sunrise+', sunset '+s.sunset:'No sunrise or sunset at this location today';
 $('status').textContent=s.time+(s.online?' · '+s.ip:' · offline')+(s.lastSync?' · internet time synced '+s.lastSync:' · not synced with internet time yet');
 $('rtcNow').textContent='Battery clock module (DS3231): '+({ok:'fitted, keeping time',unset:'fitted, waiting for its first time',none:'not fitted (optional)'}[s.rtc]||'unknown');
 $('noTime').style.display=s.timeSet?'none':'';
 if(s.online){
  const bars=s.rssi>-55?'excellent':s.rssi>-67?'good':s.rssi>-78?'fair':'weak';
  $('wifiNow').innerHTML='Connected to <b></b><span class="hint">Signal '+bars+' ('+s.rssi+' dBm)</span>';
  $('wifiNow').querySelector('b').textContent=s.ssid;
 }else $('wifiNow').innerHTML='Not connected<span class="hint">The clock is running on its own hotspot, WordClock-Setup, and tries your Wi-Fi again every few minutes.</span>';
 let a=s.lastAnim?'Last automatic animation: '+s.lastAnim+' at '+s.lastAnimTime+'.':'No automatic animation yet since the clock started.';
 if(s.nextAnimMin>=0)a+=' Next in about '+s.nextAnimMin+' min'+(s.quietNow?' (quiet hours now, so it will be skipped)':'')+'.';
 $('animNow').textContent=a;
}
function setTime(){post('/api/settime',{epoch:Math.round(Date.now()/1000)}).then(()=>{toast('Time set');setTimeout(()=>refresh(false),500)}).catch(e=>toast(e.message))}
function renderBdays(){
 const c=$('bdays');c.innerHTML='';
 if(!S.bdays.length)c.innerHTML='<span class="hint">No birthdays yet.</span>';
 S.bdays.forEach((b,i)=>{const d=document.createElement('span');d.className='chip';d.textContent=MONTHS[b[0]-1]+' '+b[1];
  const x=document.createElement('button');x.textContent='×';x.title='Remove';x.onclick=()=>{S.bdays.splice(i,1);renderBdays();save(['bdays'])};d.appendChild(x);c.appendChild(d)});
}
function addBday(){
 if(S.bdays.length>=12){toast('That\'s the maximum of 12');return}
 const m=+$('bMonth').value,d=+$('bDay').value;
 if(S.bdays.some(b=>b[0]==m&&b[1]==d)){toast('Already on the list');return}
 S.bdays.push([m,d]);renderBdays();save(['bdays']);
}
function tzChanged(){const v=$('tzSel').value;$('tzCustom').style.display=v=='custom'?'':'none';if(v!='custom')save(['tz'])}
function collect(){
 const d={};for(const f of FIELDS){const e=$(f);d[f]=e.type=='checkbox'?(e.checked?1:0):e.value}
 d.bdays=S.bdays.map(b=>b[0]+'-'+b[1]).join(',');
 d.tz=$('tzSel').value=='custom'?$('tzCustom').value.trim():$('tzSel').value;
 return d;
}
const dirty=new Set();   // send only what changed, so an old open copy of this page can't undo newer settings
function save(keys){keys.forEach(k=>dirty.add(k));clearTimeout(saveT);saveT=setTimeout(()=>{
 const all=collect(),d={};dirty.forEach(k=>d[k]=all[k]);dirty.clear();
 post('/api/settings',d).then(()=>toast('Saved')).catch(e=>toast('Couldn\'t save: '+e.message))},300)}
for(const f of FIELDS){const e=$(f);e.addEventListener(e.type=='range'||e.type=='color'?'input':'change',()=>{if(f=='animSecs')$('secsVal').textContent=e.value+' seconds';save([f]);if(f=='lat'||f=='lon')setTimeout(()=>refresh(false),1200)})}
let ori=-1;
function nextOri(){
 ori=(ori+1)%8;
 $('rotate').value=[0,90,180,270][ori%4];$('startRight').checked=ori>=4;
 clearTimeout(saveT);
 post('/api/settings',{rotate:$('rotate').value,startRight:$('startRight').checked?1:0}).then(()=>post('/api/test')).then(()=>{
  $('oriBtn').textContent='Try next ('+(ori+1)+' of 8)';toast('Orientation '+(ori+1)+' of 8');
 }).catch(e=>toast(e.message));
}
function act(a){post('/api/'+a).then(()=>toast({test:'Showing test pattern',demo:'Playing all animations',stop:'Stopped'}[a]))}

async function scan(){
 $('wifiBox').style.display='';$('nets').innerHTML='<span class="hint">Looking for networks…</span>';
 try{const l=await (await fetch('/api/scan')).json();const n=$('nets');n.innerHTML='';
  if(!l.length)n.innerHTML='<span class="hint">No networks found. You can type the name below.</span>';
  l.forEach(w=>{const b=document.createElement('button');b.className='net';
   b.innerHTML='<span></span><span class="hint">'+(w.lock?'🔒 ':'')+w.rssi+' dBm</span>';b.firstChild.textContent=w.ssid;
   b.onclick=()=>{$('ssid').value=w.ssid;$('pass').value='';$('pass').focus()};n.appendChild(b)});
 }catch(e){$('nets').innerHTML='<span class="hint">Scan failed. Type the network name below.</span>'}
}
function joinWifi(){
 const ssid=$('ssid').value.trim();if(!ssid){toast('Pick or type a network');return}
 post('/api/wifi',{ssid,pass:$('pass').value}).then(()=>{
  $('wifiMsg').innerHTML='<div class="msg">The clock is joining <b></b> and will restart. Connect this phone or computer to the same network, then open <b>http://wordclock.local</b> again in about a minute.<br><br>If the password was wrong, the clock goes back to the network it was on before.</div>';
  $('wifiMsg').querySelector('b').textContent=ssid;$('wifiBox').style.display='none';
 }).catch(e=>toast(e.message));
}
function forget(){
 if(!confirm('Forget the Wi-Fi? The clock will stop keeping time until you set it up again from its WordClock-Setup hotspot.'))return;
 post('/api/forget').then(()=>{$('wifiMsg').innerHTML='<div class="msg">Done. On your phone, join the Wi-Fi network <b>WordClock-Setup</b> and choose your home network there.</div>'});
}
async function refresh(first){
 try{const s=await (await fetch('/api/state')).json();showStatus(s);if(first){S=s;fill()}}
 catch(e){$('status').textContent='Can\'t reach the clock right now…';if(first)setTimeout(()=>refresh(true),3000)}
}
refresh(true);setInterval(()=>refresh(false),20000);
</script></body></html>)HTML";

String jsonStr(const String& s) {
  String o = "\"";
  for (unsigned i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
    else o += c;
  }
  return o + "\"";
}
String hexCol(uint32_t c) { char b[8]; snprintf(b, sizeof b, "#%06lX", (unsigned long)(c & 0xFFFFFF)); return String(b); }
const char* jsonBool(bool b) { return b ? "true" : "false"; }

void handleState() {
  struct tm t; char tb[48] = "Time not set yet";
  if (getLocalTime(&t, 10)) strftime(tb, sizeof tb, "%A %B %d, %I:%M %p", &t);
  String j; j.reserve(1600);
  bool online = WiFi.status() == WL_CONNECTED;
  j += "{\"time\":" + jsonStr(tb);
  j += ",\"timeSet\":" + String(jsonBool(timeKnown())) + ",\"online\":" + jsonBool(online);
  j += ",\"ssid\":" + jsonStr(online ? WiFi.SSID() : String(""));
  j += ",\"ip\":" + jsonStr(online ? WiFi.localIP().toString() : WiFi.softAPIP().toString());
  j += ",\"rssi\":" + String(online ? WiFi.RSSI() : 0);
  if (lastAnimName) {
    struct tm la; localtime_r(&lastAnimAt, &la); char b[16]; strftime(b, sizeof b, "%I:%M %p", &la);
    j += ",\"lastAnim\":" + jsonStr(lastAnimName) + ",\"lastAnimTime\":" + jsonStr(b[0] == '0' ? b + 1 : b);
  }
  long nextMin = (nextAnimAt && timeKnown()) ? max(0L, (long)(nextAnimAt - time(nullptr) + 59) / 60) : -1;
  j += ",\"nextAnimMin\":" + String(nextMin);
  j += ",\"uptimeMin\":" + String(millis() / 60000) + ",\"syncAgeMin\":" + String(msSinceGood() / 60000);
  j += ",\"syncWarn\":" + String(jsonBool(cfg.syncWarn)) + ",\"warnOn\":" + jsonBool(cfg.syncWarn && msSinceGood() > WARN_AFTER_MS);
  j += ",\"rtc\":" + jsonStr(!rtcFound ? "none" : rtcTimeOk ? "ok" : "unset");
  if (lastSyncAt) {
    struct tm ls; localtime_r(&lastSyncAt, &ls); char b[16]; strftime(b, sizeof b, "%I:%M %p", &ls);
    j += ",\"lastSync\":" + jsonStr(b[0] == '0' ? b + 1 : b);
  }
  j += ",\"quietNow\":" + String(jsonBool(getLocalTime(&t, 10) && isQuietHour(t.tm_hour)));
  j += ",\"brightness\":" + String(cfg.brightness);
  j += ",\"colTime\":\"" + hexCol(cfg.colTime) + "\",\"colDate\":\"" + hexCol(cfg.colDate) + "\",\"colGreeting\":\"" + hexCol(cfg.colGreeting) + "\"";
  j += ",\"minuteDots\":" + String(jsonBool(cfg.minuteDots)) + ",\"colMinute\":\"" + hexCol(cfg.colMinute) + "\"";
  j += ",\"showGreeting\":" + String(jsonBool(cfg.showGreeting)) + ",\"showDate\":" + jsonBool(cfg.showDate);
  j += ",\"rotate\":" + String(cfg.rotate);
  j += ",\"serpentine\":" + String(jsonBool(cfg.serpentine)) + ",\"startRight\":" + jsonBool(cfg.startRight);
  j += ",\"startBottom\":" + String(jsonBool(cfg.startBottom)) + ",\"columnMajor\":" + jsonBool(cfg.columnMajor);
  j += ",\"everyMin\":" + String(cfg.everyMin) + ",\"animSecs\":" + String(cfg.animSecs);
  j += ",\"quietFrom\":" + String(cfg.quietFrom) + ",\"quietTo\":" + String(cfg.quietTo);
  j += ",\"demo\":" + String(jsonBool(cfg.demo));
  j += ",\"tz\":" + jsonStr(cfg.tz);
  j += ",\"lat\":" + String(cfg.lat, 4) + ",\"lon\":" + String(cfg.lon, 4);
  int rise, set;
  if (getLocalTime(&t, 10) && sunTimes(t, rise, set)) {
    char b[40];
    snprintf(b, sizeof b, "\"%d:%02d am\"", rise / 60 == 0 ? 12 : rise / 60 % 12, rise % 60);   // sunrise is always am
    j += ",\"sunrise\":" + String(b);
    int sh = set / 60 % 12; if (sh == 0) sh = 12;
    snprintf(b, sizeof b, "\"%d:%02d %s\"", sh, set % 60, set >= 720 ? "pm" : "am");
    j += ",\"sunset\":" + String(b);
  }
  j += ",\"bdays\":[";
  for (int i = 0; i < cfg.nBdays; i++) j += String(i ? "," : "") + "[" + cfg.bdays[i][0] + "," + cfg.bdays[i][1] + "]";
  j += "],\"anims\":[";
  for (int i = 0; i < NUM_ANIMS; i++) j += String(i ? "," : "") + jsonStr(ALL_NAMES[i]);
  j += "]}";
  server.send(200, "application/json", j);
}

uint32_t parseCol(const String& s, uint32_t fallback) {
  if (s.length() != 7 || s[0] != '#') return fallback;
  return strtoul(s.c_str() + 1, nullptr, 16);
}
bool argBool(const char* k) { String v = server.arg(k); return v == "1" || v == "true" || v == "on"; }

void handleSettings() {
  if (server.hasArg("brightness"))  cfg.brightness = constrain(server.arg("brightness").toInt(), 1, 255);
  if (server.hasArg("colTime"))     cfg.colTime = parseCol(server.arg("colTime"), cfg.colTime);
  if (server.hasArg("colDate"))     cfg.colDate = parseCol(server.arg("colDate"), cfg.colDate);
  if (server.hasArg("colGreeting")) cfg.colGreeting = parseCol(server.arg("colGreeting"), cfg.colGreeting);
  if (server.hasArg("showGreeting")) cfg.showGreeting = argBool("showGreeting");
  if (server.hasArg("minuteDots"))  cfg.minuteDots = argBool("minuteDots");
  if (server.hasArg("colMinute"))   cfg.colMinute = parseCol(server.arg("colMinute"), cfg.colMinute);
  if (server.hasArg("showDate"))    cfg.showDate = argBool("showDate");
  if (server.hasArg("rotate")) { int r = server.arg("rotate").toInt(); if (r == 0 || r == 90 || r == 180 || r == 270) cfg.rotate = r; }
  if (server.hasArg("serpentine"))  cfg.serpentine = argBool("serpentine");
  if (server.hasArg("startRight"))  cfg.startRight = argBool("startRight");
  if (server.hasArg("startBottom")) cfg.startBottom = argBool("startBottom");
  if (server.hasArg("columnMajor")) cfg.columnMajor = argBool("columnMajor");
  if (server.hasArg("everyMin"))    cfg.everyMin = constrain(server.arg("everyMin").toInt(), 0, 1440);
  if (server.hasArg("animSecs"))    cfg.animSecs = constrain(server.arg("animSecs").toInt(), 2, 60);
  if (server.hasArg("quietFrom"))   cfg.quietFrom = constrain(server.arg("quietFrom").toInt(), 0, 23);
  if (server.hasArg("quietTo"))     cfg.quietTo = constrain(server.arg("quietTo").toInt(), 0, 23);
  if (server.hasArg("demo"))        cfg.demo = argBool("demo");
  if (server.hasArg("syncWarn"))    cfg.syncWarn = argBool("syncWarn");
  if (server.hasArg("bdays")) {     // "4-28,1-14"
    String s = server.arg("bdays") + ",";
    cfg.nBdays = 0;
    int start = 0;
    for (int i = 0; i < (int)s.length() && cfg.nBdays < 12; i++) if (s[i] == ',') {
      int m = 0, d = 0;
      if (sscanf(s.substring(start, i).c_str(), "%d-%d", &m, &d) == 2 && m >= 1 && m <= 12 && d >= 1 && d <= 31) {
        cfg.bdays[cfg.nBdays][0] = m; cfg.bdays[cfg.nBdays][1] = d; cfg.nBdays++;
      }
      start = i + 1;
    }
  }
  if (server.hasArg("lat")) { float v = server.arg("lat").toFloat(); if (v >= -90 && v <= 90) cfg.lat = v; }
  if (server.hasArg("lon")) { float v = server.arg("lon").toFloat(); if (v >= -180 && v <= 180) cfg.lon = v; }
  if (server.hasArg("tz")) {
    String tz = server.arg("tz"); tz.trim();
    if (tz.length() > 0 && tz.length() < sizeof(cfg.tz)) {
      strcpy(cfg.tz, tz.c_str());
      setenv("TZ", cfg.tz, 1); tzset();
    }
  }
  strip.setBrightness(cfg.brightness);
  saveConfig();
  needRedraw = true;
  server.send(200, "text/plain", "ok");
}

void handleScan() {
  int n = WiFi.scanNetworks();
  int idx[40]; int m = 0;
  for (int i = 0; i < n && m < 40; i++) {
    if (WiFi.SSID(i).length() == 0) continue;
    bool dup = false;
    for (int k = 0; k < m; k++) if (WiFi.SSID(idx[k]) == WiFi.SSID(i)) { dup = true; if (WiFi.RSSI(i) > WiFi.RSSI(idx[k])) idx[k] = i; }
    if (!dup) idx[m++] = i;
  }
  for (int a = 0; a < m; a++) for (int b = a + 1; b < m; b++)   // strongest first
    if (WiFi.RSSI(idx[b]) > WiFi.RSSI(idx[a])) { int t = idx[a]; idx[a] = idx[b]; idx[b] = t; }
  String j = "[";
  for (int k = 0; k < m; k++) {
    int i = idx[k];
    j += String(k ? "," : "") + "{\"ssid\":" + jsonStr(WiFi.SSID(i)) + ",\"rssi\":" + WiFi.RSSI(i)
       + ",\"lock\":" + jsonBool(WiFi.encryptionType(i) != WIFI_AUTH_OPEN) + "}";
  }
  j += "]";
  WiFi.scanDelete();
  server.send(200, "application/json", j);
}

void handleWifi() {
  String ssid = server.arg("ssid"); ssid.trim();
  if (ssid.length() == 0 || ssid.length() > 32) { server.send(400, "text/plain", "Network name missing"); return; }
  wifiNewSsid = ssid; wifiNewPass = server.arg("pass");
  wifiPending = true; wifiPendingAt = millis();
  server.send(200, "text/plain", "ok");
}

void handleForget() {
  forgetPending = true; wifiPendingAt = millis();
  server.send(200, "text/plain", "ok");
}

// Runs a moment after the page asked, so the page gets its answer first.
void applyWifiChange() {
  if (forgetPending) {
    forgetPending = false;
    Serial.println("Forgetting Wi-Fi, restarting into setup hotspot");
    WiFiManager wm; wm.resetSettings();
    delay(300); ESP.restart();
  }
  wifiPending = false;
  String oldSsid = WiFi.SSID(), oldPass = WiFi.psk();
  showSetupMode();
  Serial.printf("Joining Wi-Fi \"%s\"...\n", wifiNewSsid.c_str());
  WiFi.disconnect(); delay(200);
  WiFi.begin(wifiNewSsid.c_str(), wifiNewPass.c_str());          // saved on the clock if it works
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(200);
  if (WiFi.status() != WL_CONNECTED) {
    Serial.printf("Couldn't join, going back to \"%s\"\n", oldSsid.c_str());
    WiFi.disconnect(); delay(200);
    WiFi.begin(oldSsid.c_str(), oldPass.c_str());
    t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(200);
  }
  delay(300);
  ESP.restart();
}

void webPoll() {
  server.handleClient();
  if ((wifiPending || forgetPending) && millis() - wifiPendingAt > 1500) applyWifiChange();
}

void webBegin() {
  server.on("/", HTTP_GET, []() { server.send(200, "text/html", PAGE); });
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/api/settings", HTTP_POST, handleSettings);
  server.on("/api/play", HTTP_POST, []() { pendingAnim = server.arg("i").toInt(); animAbort = true; server.send(200, "text/plain", "ok"); });
  server.on("/api/demo", HTTP_POST, []() { pendingAnim = -2; animAbort = true; server.send(200, "text/plain", "ok"); });
  server.on("/api/test", HTTP_POST, []() { pendingAnim = -3; animAbort = true; server.send(200, "text/plain", "ok"); });
  server.on("/api/stop", HTTP_POST, []() { pendingAnim = -1; animAbort = true; needRedraw = true; server.send(200, "text/plain", "ok"); });
  server.on("/api/settime", HTTP_POST, []() {      // the phone's clock, in seconds since 1970 (UTC)
    long long e = atoll(server.arg("epoch").c_str());
    if (e < 1700000000LL) { server.send(400, "text/plain", "Bad time"); return; }
    struct timeval tv = { (time_t)e, 0 }; settimeofday(&tv, nullptr);
    Serial.println("Time set from the settings page");
    markTimeGood();                                 // counts as a good time: clears the warning LED
    rtcSavePending = true;
    needRedraw = true; server.send(200, "text/plain", "ok");
  });
  server.on("/api/resync", HTTP_POST, []() { sntp_restart(); server.send(200, "text/plain", "ok"); });   // fetch internet time now
  server.on("/api/scan", HTTP_GET, handleScan);
  server.on("/api/wifi", HTTP_POST, handleWifi);
  server.on("/api/forget", HTTP_POST, handleForget);
  server.onNotFound([]() { server.sendHeader("Location", "/"); server.send(302, "text/plain", ""); });
  server.begin();
  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
}
