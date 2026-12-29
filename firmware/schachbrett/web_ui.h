// Webseite des Bretts (liegt im Flash des ESP32)
#pragma once
#include <pgmspace.h>

static const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="de"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Schachbrett</title>
<style>
:root{--bg:#15171a;--card:#1f2328;--tx:#e8e8e8;--mu:#8b949e;--ac:#4ade80;--bl:#38bdf8;--rd:#f87171}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--tx);font:16px system-ui,sans-serif}
main{max-width:980px;margin:auto;padding:12px;display:grid;gap:12px;grid-template-columns:1fr}
@media(min-width:820px){main{grid-template-columns:minmax(320px,440px) 1fr}}
.card{background:var(--card);border-radius:12px;padding:14px}
h2{margin:0 0 10px;font-size:15px;color:var(--mu);font-weight:600;text-transform:uppercase;letter-spacing:.05em}
#board{display:grid;grid-template-columns:repeat(8,1fr);aspect-ratio:1;border-radius:6px;overflow:hidden}
#board div{display:flex;align-items:center;justify-content:center;font-size:clamp(20px,6.5vw,40px);position:relative;line-height:1}
.l{background:#d9c8a5;color:#111}.d{background:#9b7653;color:#111}
#board div.w{color:#fff;text-shadow:0 0 2px #000,0 0 2px #000}
#board div.ok::after{content:"";position:absolute;right:3px;top:3px;width:8px;height:8px;border-radius:50%;background:var(--ac)}
#board div.miss{box-shadow:inset 0 0 0 4px var(--bl)}
#board div.extra{box-shadow:inset 0 0 0 4px var(--rd)}
#board div.last{outline:3px solid #facc15;outline-offset:-3px}
.row{display:flex;justify-content:space-between;align-items:center;gap:8px}
.time{font:600 30px ui-monospace,monospace}.act{color:var(--ac)}
button{background:#2d333b;color:var(--tx);border:0;border-radius:8px;padding:10px 14px;font:inherit;cursor:pointer}
button.p{background:var(--ac);color:#06220f;font-weight:600}button.r{background:#7f1d1d}button:disabled{opacity:.4}
.g{display:flex;justify-content:space-between;align-items:center;padding:10px 0;border-top:1px solid #2d333b;gap:8px}
.mu{color:var(--mu);font-size:14px}.msg{min-height:1.4em;color:#facc15}
select,input{background:#2d333b;color:var(--tx);border:0;border-radius:8px;padding:9px;font:inherit}
.leg{display:flex;gap:12px;flex-wrap:wrap;font-size:13px;color:var(--mu);margin-top:8px}
.leg i{display:inline-block;width:12px;height:12px;border-radius:3px;vertical-align:-1px;margin-right:4px}
</style></head><body><main>
<div class="card"><div id="board"></div>
<div class="leg"><span><i style="background:var(--bl)"></i>hier hinstellen</span>
<span><i style="background:var(--rd)"></i>wegnehmen</span><span><i style="background:var(--ac)"></i>stimmt</span>
<span><i style="background:#facc15"></i>letzter Zug</span></div></div>
<div style="display:grid;gap:12px;align-content:start">
<div class="card"><h2 id="stt">Status</h2>
<div class="row"><span id="opp">-</span><span class="time" id="to">--:--</span></div>
<div class="row"><span>Du</span><span class="time" id="tm">--:--</span></div>
<p class="msg" id="msg"></p>
<div id="promo" style="display:none;margin-bottom:10px"><div class="mu" style="margin-bottom:6px">Umwandeln in:</div>
<div class="row" style="flex-wrap:wrap;justify-content:flex-start"><button class="p" data-p="q">&#9819; Dame</button><button data-p="r">&#9820; Turm</button><button data-p="b">&#9821; L&auml;ufer</button><button data-p="n">&#9822; Springer</button></div></div>
<div class="row"><button class="p" id="ok">OK / Zug senden</button>
<button id="leave">Menue</button><button class="r" id="res">Aufgeben</button></div></div>
<div class="card" id="gcard"><h2>Meine Partien</h2><div id="games" class="mu">Lade...</div>
<button id="rel" style="margin-top:8px">Aktualisieren</button></div>
<div class="card"><h2>Gegen echte Gegner</h2>
<div class="row" style="flex-wrap:wrap;justify-content:flex-start">
<label>Name des Gegners <input id="pu" size="14" autocapitalize="off"></label>
<label>Zeit <select id="pt"><option value="10,0">10+0</option><option value="10,5" selected>10+5</option><option value="15,10">15+10</option><option value="30,0">30+0</option></select></label>
<button class="p" id="pg">Gegner suchen</button></div></div>
<div class="card"><h2>Neue Partie gegen Stockfish</h2>
<div class="row" style="flex-wrap:wrap;justify-content:flex-start">
<label>Stufe <select id="lv"><option>1</option><option>2</option><option selected>3</option><option>4</option><option>5</option><option>6</option><option>7</option><option>8</option></select></label>
<label>Zeit <select id="lim"><option value="0">ohne Uhr</option><option value="600">10 min</option><option value="900" selected>15 min</option><option value="1800">30 min</option></select></label>
<label>+Sek <select id="inc"><option>0</option><option selected>10</option><option>15</option></select></label>
<label>Farbe <select id="col"><option value="random">zufaellig</option><option value="white">Weiss</option><option value="black">Schwarz</option></select></label>
<button class="p" id="nw">Starten</button></div></div>
</div></main>
<script>
const $=id=>document.getElementById(id);
const G={K:'♚',Q:'♛',R:'♜',B:'♝',N:'♞',P:'♟'};
const SN={idle:'Bereit',loading:'Lade Partie...',setup:'Figuren aufstellen',play:'Partie laeuft',over:'Partie beendet'};
let S={},sq=[];
function mk(){const b=$('board');b.innerHTML='';sq=[];for(let i=0;i<64;i++){const d=document.createElement('div');b.appendChild(d);sq.push(d);}}
function fmt(ms){if(ms>=2e9)return 'ohne Uhr';ms=Math.max(0,Math.floor(ms/1000));const h=Math.floor(ms/3600),m=Math.floor(ms%3600/60),s=ms%60;
 return (h?h+':'+String(m).padStart(2,'0'):String(m).padStart(2,'0'))+':'+String(s).padStart(2,'0');}
function draw(){const b=S.board||'.'.repeat(64),o=S.occ||'0'.repeat(64),wh=S.white!==false;
 const lm=(S.last||'');const ls=lm.length>=4?[(lm.charCodeAt(1)-49)*8+lm.charCodeAt(0)-97,(lm.charCodeAt(3)-49)*8+lm.charCodeAt(2)-97]:[];
 for(let k=0;k<64;k++){const r=Math.floor(k/8),c=k%8;const rank=wh?7-r:r,file=wh?c:7-c,i=rank*8+file;
  const p=b[i],occ=o[i]==='1',d=sq[k];d.className=((rank+file)%2?'l':'d')+(p!=='.'&&p===p.toUpperCase()?' w':'');
  d.textContent=p==='.'?'':G[p.toUpperCase()];
  if(S.state==='setup'||S.state==='play'){if(p!=='.'&&occ)d.classList.add('ok');else if(p!=='.')d.classList.add('miss');else if(occ)d.classList.add('extra');}
  if(ls.includes(i))d.classList.add('last');}}
let clk={t:0,w:0,b:0};
function tick(){const st=S.state;if(!st)return;const dt=Date.now()-clk.t;
 let w=S.wt,b=S.bt;if(S.run){if(S.turnW)w-=dt;else b-=dt;}
 const me=S.white!==false;$('tm').textContent=fmt(me?w:b);$('to').textContent=fmt(me?b:w);
 const mine=(S.turnW===me);$('tm').classList.toggle('act',S.run&&mine);$('to').classList.toggle('act',S.run&&!mine);}
async function poll(){try{const r=await fetch('/api/status');S=await r.json();clk.t=Date.now();
 $('stt').textContent=(SN[S.state]||'')+(S.ip?'  ('+S.ip+')':'');$('opp').textContent=S.opp||'Gegner';
 $('msg').textContent=S.msg||'';$('promo').style.display=S.promo?'block':'none';$('ok').disabled=!(S.state==='setup'||S.state==='play'||S.state==='over');
 $('res').disabled=S.state!=='play';$('leave').disabled=false;
 $('gcard').style.opacity=(S.state==='idle'||S.state==='over')?1:.5;draw();tick();}catch(e){$('msg').textContent='Keine Verbindung zum Brett';}
 setTimeout(poll,600);}
async function post(u,q){const r=await fetch(u+(q?'?'+new URLSearchParams(q):''),{method:'POST'});return r.text();}
async function games(){$('games').textContent='Lade...';try{const r=await fetch('/api/games');const j=await r.json();
 if(j.error){$('games').textContent='Fehler: '+j.error;return;}
 if(!j.length){$('games').textContent='Keine laufenden Partien.';return;}
 $('games').innerHTML='';j.forEach(g=>{const d=document.createElement('div');d.className='g';
  const t=document.createElement('div');t.innerHTML='<b></b><div class="mu"></div>';
  t.firstChild.textContent='gegen '+g.opp+(g.rating?' ('+g.rating+')':'');
  t.lastChild.textContent=g.speed+(g.rated?' gewertet':' ungewertet')+' - '+(g.color==='white'?'Weiss':'Schwarz')+' - '+(g.myTurn?'du bist dran':'Gegner am Zug')+(g.secs?' - '+fmt(g.secs*1000):'');
  const bt=document.createElement('button');bt.className='p';bt.textContent=g.ok?'Laden':'nicht moeglich';bt.disabled=!g.ok;
  bt.onclick=async()=>{$('msg').textContent='Lade...';await post('/api/load',{id:g.id});};
  d.appendChild(t);d.appendChild(bt);$('games').appendChild(d);});}catch(e){$('games').textContent='Fehler beim Laden';}}
document.querySelectorAll('#promo button').forEach(x=>x.onclick=()=>post('/api/promote',{p:x.dataset.p}));
$('ok').onclick=()=>post('/api/confirm');$('leave').onclick=()=>post('/api/leave');
$('res').onclick=()=>{if(confirm('Wirklich aufgeben?'))post('/api/resign');};
$('rel').onclick=games;
$('pg').onclick=async()=>{const [time,inc]=$('pt').value.split(',');$('msg').textContent=await post('/api/pair',{user:$('pu').value,time,inc});};
$('nw').onclick=async()=>{$('msg').textContent='Erstelle Partie...';const t=await post('/api/new',{level:$('lv').value,limit:$('lim').value,inc:$('inc').value,color:$('col').value});
 try{const j=JSON.parse(t);if(j.id){await post('/api/load',{id:j.id});return;}$('msg').textContent=j.error||t;}catch(e){$('msg').textContent=t;}};
mk();poll();games();setInterval(()=>{if(S.state==='idle')games();},15000);setInterval(tick,250);
</script></body></html>)HTML";
