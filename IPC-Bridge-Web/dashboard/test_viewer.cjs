// Headless DOM smoke test with no browser or network dependency.
const fs = require('node:fs'), vm = require('node:vm'), assert = require('node:assert/strict');
const elements = {};
const noop = () => {};
const ctx = new Proxy({}, {get: () => noop});
let tick, link, modelMatrix, count;
const gl = new Proxy({
  isContextLost:()=>false, getShaderParameter:()=>true, getProgramParameter:()=>true,
  bufferData:(_,data)=>assert(data.every(Number.isFinite)),
  uniformMatrix3fv:(_,transpose,matrix)=>{modelMatrix=matrix;},
  drawArrays:(_,first,n)=>{count=n;}
}, {get:(target,key)=>target[key]||noop});
function makeNode(id) {
  return elements[id] = {id, style:{setProperty:noop}, clientWidth:590, clientHeight:180,
    getContext:type=>type==="webgl"?gl:ctx, setAttribute(key, value){this[key]=value;}, append:noop, click:noop};
}
const markup = fs.readFileSync('index.html','utf8');
for(const [_,id] of markup.matchAll(/id="(\w+)"/g)) makeNode(id);
for(let i=0;i<6;i++) makeNode('val'+i);
elements.topAxis.value='+Z';
elements.frame.value='gravity';
const ranges = [2,10,30].map(range=>({...makeNode('range'+range),dataset:{range}}));
Object.assign(globalThis, {devicePixelRatio:2, window:{addEventListener:noop}, location:{protocol:'file:'},
  document:{getElementById:id=>elements[id], createElement:id=>link=makeNode(id),
    querySelectorAll:key=>key==='canvas'?[elements.accel,elements.gyro]:ranges},
  setInterval:f=>tick=f, setTimeout:noop});
for (const script of ['model.js','viewer.js','app.js']) vm.runInThisContext(fs.readFileSync(script,'utf8'));
assert.equal(elements.mode.textContent,'Synthetic demo');
assert.equal(elements.cover.hidden,true);
assert.match(elements.pitch.textContent,/°$/);
assert(modelMatrix.every(Number.isFinite));
assert(count>10000);
const first=modelMatrix;
elements.cubeView.onclick();
assert.equal(count,180);
elements.pcbView.onclick();
assert.deepEqual(modelMatrix,first);
elements.mount.value=90;
elements.mount.onchange();
assert.notDeepEqual(modelMatrix,first);
elements.showAxes.onclick();
assert.equal(elements.triad.innerHTML,'');
elements.showAxes.onclick();
assert.match(elements.triad.innerHTML,/>Z<\/text>/);
elements.mount.value=0;
elements.stage.onkeydown({key:'ArrowLeft',preventDefault:noop});
assert.notDeepEqual(modelMatrix,first);
elements.home.onclick();
assert.deepEqual(modelMatrix,first);
const {euler,blend,columns,orientation}=rotationMath;
const inverted=euler(Math.PI,0,0);
const both=[...inverted,...inverted];
assert.equal(columns(orientation(both,false))[2][2],-1);
assert.equal(columns(orientation(both,true))[2][2],1);
const mid=blend(euler(0,0,3.12),euler(0,0,-3.12),.5);
assert(Math.abs(mid[3])>.999);
assert(Math.abs(columns(euler(0,0,Math.PI/2))[0][1]-1)<1e-6);
// All 24 right-angle mounts should report the same physical base pose.
// Construct the sensor orientation independently from the signed axis labels.
const {mounts,angles,multiply}=rotationMath;
assert.equal(mounts.size,24);
function close(a,b){
  assert.equal(a.length,b.length);
  a.forEach((v,i)=>assert(Math.abs(v-b[i])<1e-5, v+' vs '+b[i]));
}
function basis(label){
  return Array.from('XYZ',name=>name===label[1]?(label[0]==='+'?1:-1):0);
}
const start=euler(.31,-.2,.75),delta=euler(.22,-.47,.92);
for(const [labels,q] of mounts){
  const m=columns(q);
  close(m[0],basis(labels.slice(2)));
  close(m[2],basis(labels.slice(0,2)));
  const inv=[q[0],-q[1],-q[2],-q[3]];
  const initial=multiply(start,inv);
  const moved=multiply(multiply(start,delta),inv);
  const input=[...moved,...initial];
  close(angles(orientation(input,false,q)),angles(multiply(start,delta)));
  close(angles(orientation(input,true,q)),[.22,-.47,.92].map(x=>x*180/Math.PI));
}
for(const pitch of [Math.PI/2,-Math.PI/2]){
  const q=euler(.3,pitch,.4);
  const fromNumbers=euler(...angles(q).map(x=>x*Math.PI/180));
  close(columns(fromNumbers).flat(),columns(q).flat());
}
elements.diagnostics.open = true;
elements.diagnostics.ontoggle();
assert.equal(elements.norm.textContent,'1.000');
elements.accel.onclick({offsetX:250});
assert(!elements.cursor.disabled);
const old = elements.raw.innerHTML;
tick();
assert.equal(elements.raw.innerHTML,old);
elements.cursor.oninput({target:{value:4}});
assert.notEqual(elements.raw.innerHTML,old);
elements.pause.onclick();
assert(elements.cursor.disabled);
const sample=[0,false,'123456',5,1000,0,0,1000,0,0,0,[1,1200,1,[0,0,0],both]];
const data={mode:'Device',state:'Streaming',settle:90,reset:true,count:1,rows:[sample],
  breaks:0,wraps:0,missing:0,event:'',hz:100};
receive(data);
assert.equal(elements.pitch.textContent,'0.0°');
assert.equal(elements.roll.textContent,'+180.0°');
const gravityTrace=elements.rollTrace.d;
elements.baseView.onclick();
assert.equal(elements.alignment.hidden,false);
elements.topAxis.value='-Z';
elements.topAxis.onchange();
assert.equal(elements.frontAxis.value,'+X');
assert.equal(elements.roll.textContent,'0.0°');
assert.equal(elements.angleTitle.textContent,'Base · Gravity');
assert.notEqual(elements.rollTrace.d,gravityTrace);
elements.frontAxis.value='+Y';
elements.frontAxis.onchange();
assert.equal(elements.yaw.textContent,'-90.0°');
elements.pcbView.onclick();
assert.equal(elements.alignment.hidden,true);
assert.equal(elements.rollTrace.d,gravityTrace);
const mounted=modelMatrix;
elements.frame.value='relative';
elements.frame.onchange();
assert.notDeepEqual(modelMatrix,mounted);
assert.equal(elements.angleTitle.textContent,'IMU · Relative zero');
assert.equal(elements.roll.textContent,'0.0°');
assert.notEqual(elements.rollTrace.d,gravityTrace);
elements.frame.value='gravity';
elements.frame.onchange();
assert.deepEqual(modelMatrix,mounted);
assert.equal(elements.refState.textContent,'Provisional zero');
assert.equal(elements.quiet.value,1200);
assert(!elements.raw.innerHTML.includes('180.0°'));
elements.export.onclick();
assert.equal(link.download,'ipc-device-5-5.csv');
receive({...data,reset:false,state:'Stale',rows:[]});
assert.equal(elements.cover.hidden,false);
assert.equal(elements.roll.textContent,'—');
assert.equal(elements.quiet.value,0);
assert.equal(elements.solid.hidden,true);
elements.solid.getContext=()=>null;
elements.solid.onwebglcontextlost({preventDefault:noop});
receive(data);
assert.equal(elements.pcbView.disabled,true);
assert.match(elements.wire.innerHTML,/path/);
console.log('PASS 24 base mounts, vertical pitch, frame-matched angles and traces, WebGL calls, frames, axes, cube, fallback, synthetic view, diagnostics, pause, scrub, resume, angles, export and stale state');
