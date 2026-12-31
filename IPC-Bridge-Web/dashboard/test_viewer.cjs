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
const sample=[0,false,'123456',5,1000,0,0,1000,0,0,0,[1,1200,1,[10,-8,179.9],both]];
const data={mode:'Device',state:'Streaming',settle:90,reset:true,count:1,rows:[sample],
  breaks:0,wraps:0,missing:0,event:'',hz:100};
receive(data);
assert.equal(elements.pitch.textContent,'-8.0°');
const mounted=modelMatrix;
elements.frame.value='relative';
elements.frame.onchange();
assert.notDeepEqual(modelMatrix,mounted);
elements.frame.value='gravity';
elements.frame.onchange();
assert.deepEqual(modelMatrix,mounted);
assert.equal(elements.refState.textContent,'Provisional zero');
assert.equal(elements.quiet.value,1200);
assert(!elements.raw.innerHTML.includes('179.9'));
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
console.log('PASS WebGL calls, frames, axes, cube, fallback, synthetic view, diagnostics, pause, scrub, resume, angles, export and stale state');
