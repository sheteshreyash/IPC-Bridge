'use strict';

// Orthographic solid geometry in nominal millimetres. The mesh stays on the client.
const imuModel = (() => {
  const vertex = `
    attribute vec3 position, normal, paint;
    attribute float material;
    uniform mat3 rotation;
    uniform vec2 scale;
    varying vec3 color;
    varying vec3 local;
    varying float surface;
    void main() {
      vec3 p = rotation * position;
      gl_Position = vec4(p.xy * scale, -p.z / 48.0, 1.0);
      vec3 n = normalize(rotation * normal);
      vec3 light = normalize(vec3(-.4,.65,1.0));
      vec3 halfV = normalize(light + vec3(0,0,1));
      float diffuse = .54 + .57 * max(0., dot(n,light)) + .15 * max(0., n.x);
      float specular = pow(max(dot(n,halfV),0.),22.);
      color = paint * diffuse + (material > .5 ? .42 : .06) * specular;
      local = position;
      surface = material;
    }`;
  const fragment = `
    precision mediump float;
    varying vec3 color;
    varying vec3 local;
    varying float surface;
    void main() {
      if (surface < -.5) {
        vec2 h = vec2(abs(local.x),local.y) - vec2(10.55,6.55);
        if (dot(h,h) < 1.27 * 1.27) discard;
        if (abs(local.x)<5.08 && abs(local.y-7.0)<.52) {
          float x=mod(local.x,2.54)-1.27;
          if (x*x+(local.y-7.0)*(local.y-7.0)<.23) discard;
        }
      }
      gl_FragColor = vec4(color,1.);
    }`;
  const ink='e5f5ff', gold='e5ad45', silver='b9c9d7', black='242d3b';
  const shades=['ff8485','57e0bf','87afff'];
  const tau=Math.PI*2;
  const ring=(r,x,y,n=32)=>Array.from({length:n},(_,i)=>
    [x+r*Math.cos(tau*i/n),y+r*Math.sin(tau*i/n)]);
  const square=(x,y,w,h)=>[[x-w/2,y-h/2],[x+w/2,y-h/2],[x+w/2,y+h/2],[x-w/2,y+h/2]];

  // Single-stroke silkscreen, drawn in board space so it can be occluded.
  const glyphs={
    '0':'010314445351401001','2':'030414445352020050','5':'54040252405000','6':'540400505202',
    '9':'005054040252','G':'540400505222','Y':'042254 2220','-':'0242','M':'0004225450',
    'P':'0004545202','U':'04005054','I':'0424 2420 0040','C':'54040050','S':'540402525000',
    'N':'00045054','D':'000434514000','L':'040050','A':'000114345150 0252','O':'0004545000',
    'E':'54040050 0242','V':'042054','R':'0004545202 2250','T':'0454 2420','B':'0004444202 42525000',
    'X':'0450 0054','Z':'04540050','+':'0242 2420','1':'032420 0040'
  };
  function mesh(kind) {
    const vertices=[];
    function quad(a,b,c,d,hex,shine=0) {
      const u=b.map((v,i)=>v-a[i]),v=d.map((x,i)=>x-a[i]);
      const cross=[u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]];
      const length=Math.hypot(...cross);
      const n=cross.map(x=>x/length);
      const rgb=hex.match(/../g).map(code=>parseInt(code,16)/255);
      for(const p of [a,b,c,a,c,d])vertices.push(...p,...n,...rgb,shine);
    }
    function prism(points,z,height,top,side=top,metal=0){
      const lo=points.map(p=>[...p,z]),hi=points.map(p=>[...p,z+height]);
      for(let i=0;i<points.length;i++){
        const j=(i+1)%points.length;
        quad(lo[i],lo[j],hi[j],hi[i],side,metal);
        if(i>0 && j!==0){
          quad(hi[0],hi[i],hi[j],hi[j],top,metal);
          quad(lo[0],lo[j],lo[i],lo[i],top,metal);
        }
      }
    }
    const box=(x,y,z,w,d,h,top,edge,shine)=>prism(square(x,y,w,d),z,h,top,edge,shine);
    function strip(x,y,u,v,z,width,paint,back=false){
      const k=width/(2*Math.hypot(x-u,y-v));
      if(!Number.isFinite(k))return;
      const a=(y-v)*k,b=(u-x)*k;
      const points=[[x-a,y-b,z],[u-a,v-b,z],[u+a,v+b,z],[x+a,y+b,z]];
      quad(...(back?points.reverse():points),paint);
    }
    function print(str,x,y,size,z,paint=ink,back=false){
      const scale=size/4,sign=back?-1:1;
      x-=sign*(str.length*7-2)*scale/2;
      for(const ch of str){
        for(const path of (glyphs[ch]||'').split(' ')){
          for(let i=2;i<path.length;i+=2){
            strip(x+sign*path[i-2]*scale,y+path[i-1]*scale,
                  x+sign*path[i]*scale,y+path[i+1]*scale,z,.65*scale,paint,back);
          }
        }
        x+=sign*7*scale;
      }
    }
    if(kind==='base'){
      // A generic mounting plate. Its red arrow marks the physical front (+X).
      box(0,0,-.7,25,17,1.4,'34546f','182f42');
      for(const x of [-10.8,10.8])for(const y of [-6.8,6.8]){
        prism(ring(.68,x,y,20),.7,.18,silver,'5e778c',1);
        strip(x-.38,y,x+.38,y,.9,.12,black);
      }
      for(const side of [-1,1]){
        const z=side*.73;
        strip(-3,0,9,0,z,.48,shades[0],side<0);
        for(const y of [-2.2,2.2])strip(6,y,9.2,0,z,.48,shades[0],side<0);
      }
      print('BASE',-6,3,1.24,.74);
      print('+X',8,-4,1,.74,shades[0]);
      return new Float32Array(vertices);
    }
    if(kind==='cube'){
      const base=square(0,0,15,15);
      function face(points,color){

        const inset=points.map(p=>p.map(k=>Math.abs(k)===7.5?k*.95:k));
        quad(...inset,'2a4159');
        for(let i=0;i<4;i++){
          const j=(i+1)%4;
          quad(points[i],points[j],inset[j],inset[i],color);
        }
      }
      // Non-overlapping faces keep the coloured rim crisp.
      for(let k=0;k<3;k++){
        for(const sign of [1,-1]){
          const pts=base.map(([x,y])=>{
            const p=[sign*7.501,x,sign*y];
            return [p[(3-k)%3],p[(4-k)%3],p[(5-k)%3]];
          });
          face(pts,shades[k]);
        }
      }
      return new Float32Array(vertices);
    }

    // Blue solder mask, rounded substrate, through holes, plated annuli.
    const outline=[];
    for(let i=0;i<4;i++){
      for(let j=0;j<=6;j++){
        const a=(i+j/6)*Math.PI/2;
        outline.push([(i===0||i===3?12.3:-12.3)+Math.cos(a),
                      (i<2?8.25:-8.25)+Math.sin(a)]);
      }
    }
    prism(outline,-.72,1.44,'2159ae','26568a',-1);
    function hole(x,y,r,w){
      const outer=ring(r+w,x,y),inner=ring(r,x,y);
      for(let i=0;i<inner.length;i++){
        const j=(i+1)%inner.length;
        for(const z of [.74,-.74]){
          const pts=[outer[i],outer[j],inner[j],inner[i]].map(p=>[...p,z]);
          quad(...(z<0?pts.reverse():pts),gold,1);
        }
        quad([...inner[j],-.73],[...inner[i],-.73],[...inner[i],.73],[...inner[j],.73],'997638',1);
      }
    }
    for(const x of [-10.55,10.55])hole(x,6.55,1.27,.42);
    for(let i=0;i<4;i++)hole((i-1.5)*2.54,7,.48,.37);

    const pins=['VCC','GND','SCL','SDA','EDA','ECL','ADO','INT','NCS','SYN'];
    for(let i=0;i<10;i++){
      const x=(i-4.5)*2.54;
      // Header on the component side, exposed solder on the reverse.
      box(x,-7.4,.72,2.38,2.28,1.65,'202735','151c28');
      box(x,-7.4,-1.38,.62,.62,7.15,gold,'c38b36',1);
      prism(ring(.92,x,-7.4,16),-.83,.11,gold, gold,1);
      prism(ring(.68,x,-7.4,12),-1.17,.34,silver,'90a2af',1);
      const tx=x*.67;
      strip(x,-6.32,tx,-3.1,.741,.16,'3173bc');
      strip(x,-6.32,x,-4,-.74,.14,'3578bd',true);
      strip(x,-4,tx,-2.4,-.74,.14,'3578bd',true);
      print(pins[i],x,-5.45,.42,-.78,ink,true);
      for(const z of [.75,-.75])strip(x,-6.16,x,-5.73,z,.18,ink,z<0);
    }
    // Copper runs, vias and a keyed package outline.
    for(let i=0;i<8;i++){
      const x=(i-3.5)*.84;
      strip(x,2,x*1.55,4.6,.745,.11,'3c82cf');
      strip(x*1.55,4.6,x*1.8,5.35,.745,.11,'3c82cf');
      prism(ring(.16,x*1.8,5.35,8),.75,.03,'91abbf');
    }
    for(const s of [-1,1]){
      strip(-3.5,s*3.5,3.5,s*3.5,.79,.1,ink);
      strip(s*3.5,-3.5,s*3.5,3.5,.79,.1,ink);
      for(let i=-2;i<=2;i++){
        box(i*1.08,3*s,.76,.54,.58,.15,silver,'6a859b',1);
        box(3*s,i*1.08,.76,.58,.54,.15,silver,'6a859b',1);
      }
    }
    box(0,0,.85,5.95,5.95,1.04,'242d3c','0f1622');
    box(0,0,1.9,5.8,5.8,.09,'303a4b');
    prism(ring(.24,-2.35,2.35,12),2,.04,'d8e3ed');
    print('MPU',0,.18,.86,2.04);
    print('9250',0,-1.24,.71,2.04,'b1c1cf');
    for(const s of [-1,1]){
      for(let i=0;i<4;i++){
        const x=s*5.34,y=i*1.83-2.85;
        box(x,y,.76,2.22,1.05,.42,silver,'88949e',1);
        box(x,y,1.16,1.35,1.07,.45,i%2?'bea274':'363e4d');
      }
    }
    for(let i=-1;i<=1;i++)box(-9.42,i*1.62,.8,4.28,.65,.31,silver,'8597a3',1);
    box(-9.42,0,.9,2.54,4.8,1.17,'202a36','0e1721');
    print('GY',9.46,.52,1.21,.8);
    print('92',9.46,-1.26,1.21,.8);
    print('GY-92',0,.8,1.86,-.8,ink,true);
    print('MPU 9250',0,-1.55,.94,-.8,ink,true);
    for(const z of [-.78,.78]){
      strip(-11.8,-4.3,11.8,-4.3,z,.09,ink,z<0);
      strip(-7.85,5.85,7.85,5.85,z,.09,ink,z<0);
      strip(-12.45,-4.3,-12.45,4.6,z,.09,ink,z<0);
      strip(12.45,-4.3,12.45,4.6,z,.09,ink,z<0);
    }
    return new Float32Array(vertices);
  }

  function renderer(canvas){
    const gl=canvas.getContext('webgl',{alpha:true,antialias:true});
    if(!gl || gl.isContextLost())return null;
    const program=gl.createProgram();
    for(const [type,text] of [[gl.VERTEX_SHADER,vertex],[gl.FRAGMENT_SHADER,fragment]]){
      const shader=gl.createShader(type);
      gl.shaderSource(shader,text);
      gl.compileShader(shader);
      if(!gl.getShaderParameter(shader,gl.COMPILE_STATUS))throw Error(gl.getShaderInfoLog(shader));
      gl.attachShader(program,shader);
    }
    gl.linkProgram(program);
    if(!gl.getProgramParameter(program,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(program));
    gl.useProgram(program);
    gl.enable(gl.DEPTH_TEST);
    const rotation=gl.getUniformLocation(program,'rotation'),scale=gl.getUniformLocation(program,'scale');
    const models={};
    for(const kind of ['board','cube','base']){
      const data=mesh(kind),buffer=gl.createBuffer();
      gl.bindBuffer(gl.ARRAY_BUFFER,buffer);
      gl.bufferData(gl.ARRAY_BUFFER,data,gl.STATIC_DRAW);
      models[kind]={buffer,count:data.length/10};
    }
    const attrs=['position','normal','paint','material'].map(name=>gl.getAttribLocation(program,name));
    return (kind,columns,pixels)=>{
      const w=canvas.width,h=canvas.height;
      gl.viewport(0,0,w,h);
      gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
      gl.bindBuffer(gl.ARRAY_BUFFER,models[kind].buffer);
      attrs.forEach((index,i)=>{
        gl.enableVertexAttribArray(index);
        gl.vertexAttribPointer(index,i===3?1:3,gl.FLOAT,false,40,i*12);
      });
      gl.uniformMatrix3fv(rotation,false,columns.flat());
      gl.uniform2f(scale,2*pixels/w,2*pixels/h);
      gl.drawArrays(gl.TRIANGLES,0,models[kind].count);
    };
  }
  return {mesh,renderer,vertex,fragment,shades};
})();
