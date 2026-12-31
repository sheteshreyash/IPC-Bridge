'use strict';
const $ = id => document.getElementById(id);
const colors = ['#59e2bf','#8eb1ff','#ff8a82'];
const channels = Array(6).fill(true);
let historyRows = [], frozen = null, span = 10000, selected = -1, mode = '';
let cameraKey = '';
let azimuth = -.58, elevation = .62, drag = null;
const clamp = (v, lo, hi) => Math.min(hi, Math.max(lo, v));
const fmt = v => v.toLocaleString('en-US');
const axes = ['X','Y','Z'];
const fields = 'host_ns,seq,ts_us,ax_mg,ay_mg,az_mg,gx_mdps,gy_mdps,gz_mdps';

for (let i=0; i<6; i++) {
  const button = document.createElement('button');
  button.style.setProperty('--axis',colors[i%3]);
  button.setAttribute('aria-pressed',true);
  button.title = 'Toggle '+axes[i%3]+' trace';
  button.innerHTML = axes[i%3]+' <span id="val'+i+'">—</span>';
  button.onclick = () => {
    channels[i] = !channels[i];
    button.setAttribute('aria-pressed',channels[i]);
    draw();
  };
  $(i<3?'aKeys':'gKeys').append(button);
}

// Project a fixed sensor board and measured vector. Only the camera orbits.
function board(row) {
  const c=Math.cos(azimuth), s=Math.sin(azimuth);
  const u=Math.sin(elevation), v=Math.cos(elevation);
  function point([x,y,z=0]) {
    return [200 + c*x - s*y, 165 + u*(s*x+c*y) - v*z];
  }
  const xy = p => point(p).map(n=>n.toFixed(2)).join(',');
  const line = (a,b,color,width=1) =>
    '<polyline points="'+xy(a)+' '+xy(b)+'" stroke="'+color+'" stroke-width="'+width+'" fill="none" stroke-linecap="round"/>';
  const plate = (x,y,w,h,z,fill,stroke='none',r=2) =>
    '<rect transform="matrix('+[c,u*s,-s,u*c,200,165-v*z].join(' ')+')" x="'+x+'" y="'+y+'" width="'+w+'" height="'+h+'" rx="'+r+'" fill="'+fill+'" stroke="'+stroke+'"/>';
  const camera = azimuth+','+elevation;
  if (camera!==cameraKey) {
    cameraKey=camera;
    let html = '';
    for (const radius of [99,139]) {
      html+='<ellipse cx="200" cy="165" rx="'+radius+'" ry="'+radius*u+'" stroke="#436079" stroke-dasharray="3 5" fill="none"/>';
    }
    for (let i=0;i<60;i++) {
      const a=i*Math.PI/30;
      const tick = r => [r*Math.cos(a), r*Math.sin(a)];
      html+=line(tick(134), tick(i%5?139:144),i%5?'#385164':'#7393aa');
    }
    html+=plate(-78,-54,156,108,-10,'#06151e','#34606c',8);
    html+=plate(-78,-54,156,108,-4,'#07484e','#39938d',8);
    html+=plate(-78,-54,156,108,0,'url(#pcb)','#63ddc2',8);
    for(let i=0;i<10;i++){
      const x=-63+i*14;
      for(const sign of [-1,1]){
        html+=line([x,sign*40],[x*.45,sign*15],'#339690');
        html+=plate(x-4,sign*41-4,8,8,1,'#e7b961','#ffe4a5',4);
        html+=plate(x-2,sign*41-2,4,4,1,'#0b3641','none',2);
      }
    }
    for (let i=0;i<6;i++) {
      html+=plate(37,(i-3)*9,13,5,2,'#b6c3c6');
      html+=plate(40,(i-3)*9,7,5,3,'#776452');
      html+=plate(-55,(i-3)*9,17,6,2,'#0d2632','#63908f');
    }
    html+=plate(-26,-25,52,50,2,'#06101b');
    html+=plate(-26,-25,52,50,9,'#1e2b39','#607d8b',4);
    html+=plate(-21,-20,5,5,10,'#aabac6');
    const vectors=[[118,0,0],[0,118,0],[0,0,122]];
    vectors.forEach((p,i)=>{
      html+=line([0,0,10],p,colors[i],1.7);
      const [x,y]=point(p.map(n=>n*1.13));
      html+='<text x="'+x+'" y="'+(y+4)+'" text-anchor="middle" fill="'+colors[i]+'" font-family="monospace" font-size="14">'+axes[i]+'</text>';
    });
    $('geometry').innerHTML=html;
  }
  let html = '';
  if(row){
    const a=row.slice(5,8).map(x=>x/1000);
    const magnitude=Math.hypot(...a);
    $('norm').textContent=magnitude.toFixed(3);
    const tip=a.map(x=>x*Math.min(115,134/Math.max(magnitude,.001)));
    tip[2]+=10;
    const origin=[0,0,10];
    const [x,y]=point(tip),[ox,oy]=point(origin);
    const angle=Math.atan2(y-oy,x-ox)*180/Math.PI;
    html+=line(origin,tip,'#0b131c',7)+line(origin,tip,'#ffd279',4);
    if(Math.hypot(y-oy,x-ox)>10){
      html+='<path transform="translate('+x+' '+y+') rotate('+angle+')" d="M6 0 L-9 -7 L-6 0 L-9 7Z" fill="#ffd279"/>';
    }
    html+='<circle cx="'+ox+'" cy="'+oy+'" r="5" fill="#ffd279" stroke="#142232" stroke-width="2"/>';
  } else $('norm').textContent='—';
  $('vector').innerHTML=html;
}

function orbit(a,e){
  azimuth=a; elevation=clamp(e,.14,1.45);
  draw();
}
$('board').onpointerdown=e=>{
  $('board').setPointerCapture(e.pointerId);
  drag=[e.clientX,e.clientY,azimuth,elevation];
};
$('board').onpointermove=e=>{
  if(drag) orbit(drag[2]+(e.clientX-drag[0])/100,drag[3]+(e.clientY-drag[1])/100);
};
$('board').onlostpointercapture=()=>{drag=null;};
$('board').onkeydown=e=>{
  const step={ArrowUp:[0,.1],ArrowDown:[0,-.1],ArrowLeft:[-.1,0],ArrowRight:[.1,0]}[e.key];
  if(step){e.preventDefault(); orbit(azimuth+step[0],elevation+step[1]);}
};
$('reset').onclick=()=>orbit(-.58,.62);

function windowRows(){
  const rows=frozen||historyRows;
  if(!rows.length) return [];
  const start=rows[rows.length-1][0]-span;
  return rows.slice(rows.findIndex(r=>r[0]>=start));
}

const left=51, right=10;
function chart(canvas,offset,rows,index){
  const ctx=canvas.getContext('2d');
  const w=canvas.clientWidth, h=canvas.clientHeight;
  const ratio=Math.min(devicePixelRatio||1,2);
  if(canvas.width!==Math.round(w*ratio)||canvas.height!==Math.round(h*ratio)){
    canvas.width=Math.round(w*ratio); canvas.height=Math.round(h*ratio);
  }
  ctx.setTransform(ratio,0,0,ratio,0,0);
  ctx.clearRect(0,0,w,h);
  const width=w-left-right, height=h-35, end=rows.length?rows[rows.length-1][0]:0;
  const x=r=>w-right+(r[0]-end)*width/span;
  let peak=offset?1:1.2;
  for(const row of rows) for(let j=offset;j<offset+3;j++){
    if(channels[j]) peak=Math.max(peak,Math.abs(row[5+j]/1000)*1.08);
  }
  const limit=[1,1.2,2,3,5,10,20,50,80,100,200,400,600].find(n=>n>=peak)||peak;
  const y=val=>9+height*(.5-val/(2*limit));
  ctx.font='11px monospace';
  ctx.strokeStyle='#26394b'; ctx.fillStyle='#92a7bb'; ctx.lineWidth=1;
  ctx.textAlign='right';
  for(let j=-2;j<=2;j++){
    const val=j*limit/2, t=y(val);
    ctx.beginPath();ctx.moveTo(left,t);ctx.lineTo(w-right,t);ctx.stroke();
    ctx.fillText(String(+val.toFixed(2)),left-9,t+4);
  }
  for(let j=0;j<=5;j++){
    const p=left+width*j/5;
    ctx.beginPath();ctx.moveTo(p,9);ctx.lineTo(p,9+height);ctx.stroke();
    ctx.textAlign=j===5?'right':j===0?'left':'center';
    ctx.fillText(+((j-5)*span/5000).toFixed(1)+'s',p,h-3);
  }
  if(!rows.length) return;
  const sample=rows[index];
  for(let j=offset;j<offset+3;j++){
    const val=(sample[5+j]/1000).toFixed(3);
    $('val'+j).textContent=val;
    if(!channels[j])continue;
    ctx.strokeStyle=ctx.fillStyle=colors[j%3];ctx.lineWidth=1.65;
    ctx.beginPath();
    rows.forEach((r,i)=>{
      const px=x(r),py=y(r[5+j]/1000);
      if(i===0||r[1])ctx.moveTo(px,py);else ctx.lineTo(px,py);
    });
    ctx.stroke();
    ctx.beginPath();ctx.arc(x(sample),y(+val),3.5,0,2*Math.PI);ctx.fill();
  }
  ctx.setLineDash([3,4]);ctx.lineWidth=1;
  for(const r of rows){
    if(!r[1] && r!==sample)continue;
    ctx.strokeStyle=r[1]?'#ffd279':'#758a9b';
    ctx.beginPath();ctx.moveTo(x(r),9);ctx.lineTo(x(r),height+9);ctx.stroke();
  }
  ctx.setLineDash([]);
}

function draw(){
  const rows=windowRows();
  const i=selected<0?rows.length-1:Math.min(selected,rows.length-1);
  const row=rows[i];
  chart($('accel'),0,rows,i);
  chart($('gyro'),3,rows,i);
  board(row);
  $('raw').innerHTML=(row?row.slice(3):Array(8).fill('—')).map(n=>'<td>'+n+'</td>').join('');
  $('cursor').max=Math.max(0,rows.length-1);
  $('cursor').value=Math.max(0,i);
  $('cursor').disabled=!frozen;
  $('pause').disabled=$('export').disabled=!row;
  $('which').textContent=row?(frozen?'Frozen':'Latest')+' · '+((row[0]-rows[rows.length-1][0])/1000).toFixed(3)+' s':'No samples';
  if(!row) for(let j=0;j<6;j++) $('val'+j).textContent='—';
}
function pause(){
  frozen=frozen?null:historyRows.slice();
  selected=-1;
  $('pause').textContent=frozen?'▶  Resume':'Ⅱ  Pause view';
  draw();
}
$('pause').onclick=pause;
$('cursor').oninput=e=>{selected=+e.target.value;draw();};
for(const button of document.querySelectorAll('[data-range]')){
  button.onclick=()=>{
    span=+button.dataset.range*1000;
    document.querySelectorAll('[data-range]').forEach(b=>b.setAttribute('aria-pressed',b===button));
    selected=-1;draw();
  };
}
for(const canvas of document.querySelectorAll('canvas')){
  canvas.onclick=e=>{
    if(!historyRows.length&&!frozen)return;
    if(!frozen)pause();
    const rows=windowRows();
    const target=rows[rows.length-1][0]-span*clamp((canvas.clientWidth-right-e.offsetX)/(canvas.clientWidth-right-left),0,1);
    selected=rows.reduce((best,r,i)=>Math.abs(r[0]-target)<Math.abs(rows[best][0]-target)?i:best,0);
    draw();
  };
}
$('export').onclick=()=>{
  const rows=windowRows();
  const csv=[fields,...rows.map(r=>r.slice(2).join(','))].join('\n')+'\n';
  const a=document.createElement('a');
  a.href=URL.createObjectURL(new Blob([csv],{type:'text/csv'}));
  a.download='ipc-'+mode.toLowerCase()+'-'+rows[0][3]+'-'+rows[rows.length-1][3]+'.csv';
  a.click();
  setTimeout(()=>URL.revokeObjectURL(a.href),10000);
};
window.addEventListener('resize',draw);

function receive(s){
  if(s.reset){
    historyRows=[];
    if(frozen){frozen=null;selected=-1;$('pause').textContent='Ⅱ  Pause view';}
  }
  historyRows=historyRows.concat(s.rows).slice(-3200);
  mode=s.mode;
  $('mode').textContent=mode==='Device'?'/dev/telem0':mode==='Demo'?'Synthetic demo':'CSV replay';
  $('mode').className=mode==='Device'?'tag device':'tag';
  const ok=s.state==='Streaming';
  $('state').className=ok?'ok':'warn';
  const status=s.state+(s.warmup?' · '+s.warmup+' warmup packets left':
    s.age!=null&&s.state!=='Finished'?' · last read '+s.age+' ms ago':'')+
    (frozen?' · view paused':'');
  if($('state').textContent!==status)$('state').textContent=status;
  $('event').textContent=s.event;
  for(const key of ['count','missing','wraps','breaks']){
    $(key).textContent=fmt(s[key]);
    $(key).className=s[key]&&['breaks','missing'].includes(key)?'warn':'';
  }
  $('hz').textContent=s.hz!=null&&(ok||s.state==='Finished')?s.hz.toFixed(2):'—';
  if(!frozen&&(s.rows.length||s.reset))draw();
}

// Opening index.html from disk is an explicitly synthetic, network-free preview.
function preview(){
  const start=performance.now();
  let seq=0;
  function tick(){
    const rows=[];
    const until=Math.floor((performance.now()-start)/10)+1001;
    seq=Math.max(seq,until-3200);
    for(;seq<until;seq++){
      const t=seq/100,r=.63*Math.sin(t*1.6),p=.47*Math.cos(t*2.1);
      const values=[-Math.sin(p),Math.sin(r)*Math.cos(p),Math.cos(r)*Math.cos(p),
        57.75*Math.cos(1.6*t),-56.55*Math.sin(2.1*t)*Math.cos(r),56.55*Math.sin(2.1*t)*Math.sin(r)];
      rows.push([seq*10,false,String(seq*1e7),seq,(seq*10000)>>>0,...values.map(x=>Math.round(x*1000))]);
    }
    receive({mode:'Demo',state:'Streaming',count:seq,missing:0,wraps:Math.floor((seq-1)*10000/2**32),
      breaks:0,hz:100,rows,event:'',reset:false});
  }
  tick();setInterval(tick,50);
}
draw();
if(location.protocol==='file:')preview();
else{
  const events=new EventSource('/events');
  let last=performance.now();
  events.onmessage=e=>{last=performance.now();receive(JSON.parse(e.data));};
  function disconnected(){
    $('state').textContent='Stream disconnected · last values held';
    $('state').className='warn';
    $('hz').textContent='—';
  }
  events.onerror=disconnected;
  setInterval(()=>{if(performance.now()-last>3000)disconnected();},1000);
}
