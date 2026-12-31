'use strict';

// Scalar-first, right-handed rotations. A camera change never touches sensor data.
const rotationMath=(()=>{
  function multiply([w,x,y,z],[a,b,c,d]){
    return [w*a-x*b-y*c-z*d,w*b+x*a+y*d-z*c,w*c-x*d+y*a+z*b,w*d+x*c-y*b+z*a];
  }
  function unit(q){
    const length=Math.hypot(...q);
    return q.map(v=>v/length);
  }
  function euler(r,p,y){
    const c=Math.cos,s=Math.sin;
    return multiply([c(y/2),0,0,s(y/2)],multiply([c(p/2),0,s(p/2),0],[c(r/2),s(r/2),0,0]));
  }
  const inverse=([w,x,y,z])=>[w,-x,-y,-z];
  // Base +X points forward and +Z points out of the top. Each signed pair
  // specifies a right-handed rotation from base coordinates to sensor axes.
  const mounts=new Map();
  function axis(v){
    const i=v.findIndex(x=>Math.abs(x)>.99);
    return (v[i]<0?'-':'+')+'XYZ'[i];
  }
  const quarter=Math.PI/2;
  for(const [r,p] of [[0,0],[2,0],[1,0],[-1,0],[0,1],[0,-1]]){
    const tilt=euler(r*quarter,p*quarter,0);
    for(let i=0;i<4;i++){
      const q=multiply(tilt,euler(0,0,i*quarter)), m=columns(q);
      mounts.set(axis(m[2])+axis(m[0]),q);
    }
  }
  function orientation(rotations,relative,mount){
    const body=q=>mount?multiply(q,mount):q;
    const q=body(rotations.slice(0,4));
    if(!relative)return unit(q);
    // Transform both poses before taking the difference, even for inverted mounts.
    return unit(multiply(inverse(body(rotations.slice(4))),q));
  }
  function angles(q){
    const [x,y,z]=columns(q);
    const horizontal=Math.hypot(x[0],x[1]);
    // At vertical pitch the split between yaw and roll is arbitrary. Use roll=0.
    const vertical=horizontal<1e-6;
    return [vertical?0:Math.atan2(y[2],z[2]),Math.atan2(-x[2],horizontal),
            vertical?Math.atan2(-y[0],y[1]):Math.atan2(x[1],x[0])].map(a=>a*180/Math.PI);
  }
  // q and -q represent the same rotation. Take the short path around the wrap.
  function blend(from,to,t){
    const sign=from.reduce((sum,v,i)=>sum+v*to[i],0)<0?-1:1;
    return unit(from.map((v,i)=>v*(1-t)+sign*to[i]*t));
  }
  function columns([w,x,y,z]){
    return [
      [1-2*(y*y+z*z),2*(x*y+w*z),2*(x*z-w*y)],
      [2*(x*y-w*z),1-2*(x*x+z*z),2*(y*z+w*x)],
      [2*(x*z+w*y),2*(y*z-w*x),1-2*(x*x+y*y)]
    ];
  }
  return {euler,multiply,columns,orientation,blend,angles,mounts};
})();

const displayPose=(()=>{
  const el=id=>document.getElementById(id);
  const attr=(id,key,value)=>el(id).setAttribute(key,value);
  const names=['roll','pitch','yaw'];
  const signed=value=>(+value.toFixed(1)>0?'+':'')+(+value.toFixed(1)).toFixed(1)+'°';
  const {multiply,columns,euler,orientation,blend,angles,mounts}=rotationMath;
  const canvas=el('solid'),stage=el('stage');
  const home=[-.45,.9];
  let [az,elev]=home;
  let kind='board',showAxes=true,drag=null,renderer=null,lastCamera='';
  let lastRotation=null,target=null,startPose=null,previousKey='',anim=0;
  let relative=false,mount=null,cache=new WeakMap(),redraw=null;
  function projected(pose){
    if(!pose || !pose[4])return null;
    if(!cache.has(pose)){
      const q=orientation(pose[4],relative,mount);
      cache.set(pose,{q,rpy:angles(q),epoch:pose[2]});
    }
    return cache.get(pose);
  }
  const point=([x,y,z],m,s=1)=>[0,1].map(i=>
    (i===1?-1:1)*s*(x*m[0][i]+y*m[1][i]+z*m[2][i]));
  function grid(camera){
    if(lastCamera===az+','+elev)return;
    lastCamera=az+','+elev;
    let path='';
    for(let i=-600;i<=600;i+=36){
      for(const swap of [true,false]){
        const xy=t=>point(swap?[t,i,-150]:[i,t,-150],camera);
        path+='M'+xy(-600)+'L'+xy(600);
      }
    }
    el('grid').innerHTML='<path d="'+path+'" fill="none" stroke="#6592b1" stroke-opacity=".32"/>';
  }

  function axes(matrix){
    let html='';
    // The overlay is a projected sensor triad, independent of the PCB mounting offset.
    for(const i of [0,1,2].sort((a,b)=>matrix[a][2]-matrix[b][2])){
      const [dx,dy,dz]=matrix[i],color='#'+imuModel.shades[i];
      const x=dx*172,y=-dy*172,angle=Math.atan2(y,x)*180/Math.PI;
      const len=Math.hypot(x,y),d=Math.max(25,len+15);
      html+='<g transform="rotate('+angle+')" fill="'+color+'">'+
        '<path d="M0 0H'+len+'" stroke="#0b1628" stroke-opacity=".55" stroke-width="5"/>'+
        '<path d="M0 0H'+len+'" stroke="'+color+'" stroke-width="2.5" '+
        (dz<-.02?'stroke-dasharray="6 4"':'')+'/>'+
        '<path d="M'+len+' 0l-11 -5v10Z"/>'+
        '<g transform="translate('+d+' 0) rotate('+(-angle)+')">'+
        '<circle r="12" fill="#081421" stroke="'+color+'"/>'+
        '<text y="5" text-anchor="middle">'+'XYZ'[i]+'</text></g></g>';
    }
    return html+'<circle r="4.5" fill="#fff" stroke="#132737" stroke-width="2"/>';
  }

  function wireframe(m,scale){
    let result='';
    for(let i=0;i<8;i++){
      const sizes=kind==='base'?[12.5,8.5,.7]:[8,8,8];
      const xyz=sizes.map((v,j)=>i&(1<<j)?v:-v);
      for(let j=0;j<3;j++){
        if(xyz[j]>0)continue;
        const tip=xyz.slice();
        tip[j]=8;
        result+='<path d="M'+point(xyz,m,scale)+'L'+point(tip,m,scale)+
                '" stroke="#'+imuModel.shades[j]+'" stroke-width="2"/>';
      }
    }
    return result;
  }

  function render(){
    if(!lastRotation)return;
    const camera=euler(elev-Math.PI/2,0,az);
    grid(columns(camera));
    const rotation=multiply(camera,lastRotation);
    const sensor=columns(rotation);
    const offset=kind==='board'?Number(el('mount').value||0):0;
    const model=columns(multiply(rotation,euler(0,0,offset*Math.PI/180)));
    const ratio=Math.min(2,window.devicePixelRatio||1);
    const width=Math.round(canvas.clientWidth*ratio),height=Math.round(canvas.clientHeight*ratio);
    if(!width||!height)return;
    if(canvas.width!==width||canvas.height!==height){
      canvas.width=width;
      canvas.height=height;
    }
    const scale=kind==='cube'?13:11.35;
    const viewportWidth=Math.max(408,Math.min(720,408*width/height));
    attr('overlay','viewBox',(-viewportWidth/2)+' -204 '+viewportWidth+' 408');
    if(renderer)renderer(kind,model,scale*Math.min(width/viewportWidth,height/408));
    el('wire').innerHTML=renderer?'':wireframe(sensor,scale);
    el('triad').innerHTML=showAxes?axes(sensor):'';
  }

  function init(){
    try {renderer=imuModel.renderer(canvas);}
    catch(err){renderer=null; console.warn('Using wireframe',err);}
    el('pcbView').disabled=!renderer;
    el('pcbView').textContent=renderer?'Board':'WebGL unavailable';
    if(!renderer && kind==='board')kind='cube';
    selectShape();
    render();
  }
  canvas.onwebglcontextlost=e=>{e.preventDefault();renderer=null;init();};
  canvas.onwebglcontextrestored=init;
  init();

  function orbit(a,e){
    az=a;elev=Math.min(Math.PI/2,Math.max(-Math.PI/2,e));
    render();
  }
  stage.onpointerdown=e=>{
    stage.setPointerCapture(e.pointerId);
    drag=[e.clientX,e.clientY,az,elev];
  };
  stage.onpointermove=e=>{
    if(drag)orbit(drag[2]+(e.clientX-drag[0])/145,drag[3]+(e.clientY-drag[1])/145);
  };
  stage.onlostpointercapture=()=>{drag=null;};
  stage.onkeydown=e=>{
    const step={ArrowUp:[0,.1],ArrowDown:[0,-.1],ArrowLeft:[-.1,0],ArrowRight:[.1,0]}[e.key];
    if(step){e.preventDefault();orbit(az+step[0],elev+step[1]);}
  };
  el('home').onclick=()=>orbit(...home);
  el('showAxes').onclick=()=>{
    showAxes=!showAxes;
    attr('showAxes','aria-pressed',showAxes);
    render();
  };
  function selectShape(){
    attr('pcbView','aria-pressed',kind==='board');
    attr('baseView','aria-pressed',kind==='base');
    attr('cubeView','aria-pressed',kind==='cube');
    el('mountLabel').hidden=kind!=='board';
    el('alignment').hidden=kind!=='base';
  }
  function selectFrame(){
    relative=el('frame').value==='relative';
    mount=kind==='base'?mounts.get(el('topAxis').value+el('frontAxis').value):null;
    el('angleTitle').textContent=(kind==='base'?'Base':'IMU')+(relative?' · Relative zero':' · Gravity');
    cache=new WeakMap();
    previousKey='';
    if(redraw)redraw();
  }
  function selectTop(){
    const front=el('frontAxis'),previous=front.value;
    const top=el('topAxis').value||'+Z';
    const allowed=['+X','-X','+Y','-Y','+Z','-Z'].filter(a=>a[1]!==top[1]);
    front.innerHTML=allowed.map(a=>'<option>'+a+'</option>').join('');
    front.value=allowed.includes(previous)?previous:allowed[0];
    selectFrame();
  }
  for(const shape of ['pcb','cube','base']){
    el(shape+'View').onclick=()=>{
      kind=shape==='pcb'?'board':shape;
      selectShape();
      selectFrame();
    };
  }
  el('mount').onchange=render;
  el('frame').onchange=selectFrame;
  el('frontAxis').onchange=selectFrame;
  el('topAxis').onchange=selectTop;
  selectTop();

  function setPose(q,key,smooth){
    if(anim)window.cancelAnimationFrame(anim);
    anim=0;
    if(!q){
      previousKey='';lastRotation=null;
      canvas.hidden=true;
      el('triad').innerHTML=el('wire').innerHTML='';
      return;
    }
    canvas.hidden=false;
    target=q;
    if(smooth && previousKey===key && lastRotation && window.requestAnimationFrame){
      startPose=lastRotation;
      const start=performance.now();
      function frame(now){
        const t=Math.min(1,Math.max(0,(now-start)/45));
        lastRotation=blend(startPose,target,t);
        render();
        anim=t<1?window.requestAnimationFrame(frame):0;
      }
      anim=window.requestAnimationFrame(frame);
    }else{
      lastRotation=target;
      render();
    }
    previousKey=key;
  }

  function trace(rows, field, span) {
    let d = '', prev = null;
    if (!rows.length) return d;
    const end=rows[rows.length-1][0];
    // Preserve breaks and suppress the vertical jump through ±180 degrees.
    let lastX=-2;
    for (const row of rows) {
      const pose=projected(row[11]);
      if (!pose) { prev=null; continue; }
      const x=160*(1+(row[0]-end)/span), a=pose.rpy[field];
      const y=23-a*(field===1?22/90:22/180);
      const split=!prev || row[1] || pose.epoch!==prev.epoch || Math.abs(a-prev.rpy[field])>180;
      if (split || x-lastX>=.8 || row===rows[rows.length-1]) {
        d+=(split?'M':'L')+x.toFixed(1)+' '+y.toFixed(1);
        lastX=x;
      }
      prev=pose;
    }
    return d;
  }

  return function display(rows, i, span, goal, status, frozen, mode) {
    redraw=()=>display(rows,i,span,goal,status,frozen,mode);
    const row=rows[i];
    const [state,quiet,epoch]=row?row[11]:[0,0,0];
    const pose=row && projected(row[11]);
    const stale=!frozen && !['Streaming','Finished'].includes(status);
    const valid=pose && !stale;
    const example=mode==='Demo';
    const locked=state===2;
    const label=frozen?'FROZEN':status==='Finished'?'REPLAY ENDED':mode==='Device'?'JETSON':mode.toUpperCase();
    el('cover').hidden=!!valid;
    setPose(valid?pose.q:null,mode+epoch,!frozen && status==='Streaming' && !!row && !row[1]);
    el('cover').textContent=stale?status+' · no live orientation':'Hold the IMU still for the first estimate';
    el('epoch').textContent=valid?'Ref '+epoch:'—';
    el('method').textContent=(example?'Simulated motion':'Six-axis Mahony')+' · Local yaw can drift';
    el('quiet').max=goal*1000;
    el('quiet').value=stale?0:quiet;
    el('refState').textContent=stale?'No current estimate':locked?'Reference locked':state?'Provisional zero':'Settling';
    el('refTime').textContent=stale?'—':(quiet/1000).toFixed(1)+' / '+goal+' s';
    el('refHint').textContent=stale?'Check the data stream.':locked?
      'Move the IMU. Later pauses preserve this zero.':
      'Keep the IMU still. Motion restarts the timer.';
    names.forEach((name,j)=>{
      el(name).textContent=valid?signed(pose.rpy[j]):'—';
      attr(name+'Trace','d',trace(rows,j,span));
    });
    el('poseStatus').textContent=!valid?'':frozen||status==='Finished'?label:'Drag to orbit';
  };
})();
