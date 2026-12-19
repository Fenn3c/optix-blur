(() => {
  'use strict';
  const byId = id => document.getElementById(id);
  const design = byId('design'), angle = byId('incidence');
  const iris = byId('opening'), offset = byId('filmPlane');
  const canvas = byId('opticalSection'), ctx = canvas.getContext('2d');
  const sweep = byId('sweep');
  const colors = ['#7cdaff','#ff9565'];
  const {sag,bundle,fieldLimit} = sectionOptics;
  let lens, axial, animation=0, phase=0, previous=0;

  // A common scale on both axes keeps spherical caps and slopes in proportion.
  function draw() {
    const w=canvas.clientWidth, h=canvas.clientHeight;
    if (!w || !h) return;
    const dpr=Math.min(window.devicePixelRatio || 1, 3);
    const pw=Math.round(w*dpr), ph=Math.round(h*dpr);
    if (canvas.width!==pw || canvas.height!==ph) {
      canvas.width=pw;
      canvas.height=ph;
    }
    ctx.setTransform(pw/w,0,0,ph/h,0,0);
    ctx.clearRect(0,0,w,h);
    const degrees=Number(angle.value), fraction=Number(iris.value)/100;
    const delta=Number(offset.value), film=lens.sensor+delta;
    const beam=degrees===0 ? axial : bundle(lens,degrees,fraction,delta);
    const maxY=Math.max(...lens.surfaces.map(s=>s[4]),lens.circle*.95);
    const from=-lens.sensor*.17, to=lens.sensor+Number(offset.max);
    const margin=w<480 ? 13:27;
    const scale=Math.min((w-2*margin)/(to-from), (h-46)/(2*maxY));
    const X=z=>w/2+(z-(from+to)/2)*scale, Y=y=>h/2-y*scale;
    function segment(x1,y1,x2,y2,stroke,lw=1) {
      ctx.beginPath();ctx.moveTo(x1,y1);ctx.lineTo(x2,y2);
      ctx.strokeStyle=stroke;ctx.lineWidth=lw;ctx.stroke();
    }
    const grid=scale*(scale>7?5:scale>3?10:20);
    for(let x=X(0)%grid;x<w;x+=grid)segment(x,0,x,h,'#ffffff0a');
    for(let y=Y(0)%grid;y<h;y+=grid)segment(0,y,w,y,'#ffffff0a');
    ctx.setLineDash([6,5]);
    segment(0,Y(0),w,Y(0),'#ffffff4d');
    ctx.setLineDash([]);

    function cap(s,sign) {
      for(let j=0;j<=54;j++){
        const y=sign*s[4]*(1-2*j/54);
        ctx.lineTo(X(sag(s,y)),Y(y));
      }
    }
    for (let i=0;i<lens.surfaces.length-1;i++){
      const s=lens.surfaces[i];
      if (s[3]===1) continue;
      const back=lens.surfaces[i+1];
      ctx.beginPath();cap(s,1);cap(back,-1);ctx.closePath();
      const depth=Math.max(s[4],back[4]);
      const ink=ctx.createLinearGradient(0,Y(depth),0,Y(-depth));
      ink.addColorStop(0,'#83c2e088');
      ink.addColorStop(.1,'#447da46a');
      ink.addColorStop(.52,'#28435972');
      ink.addColorStop(.89,'#528ab466');
      ink.addColorStop(1,'#8bd3f4aa');
      ctx.fillStyle=ink;ctx.fill();
      ctx.strokeStyle='#9acedbd4';ctx.lineWidth=w<500?.8:1.2;ctx.stroke();
    }
    const stop=X(lens.surfaces[lens.stop][1]);
    const gap=lens.radius*fraction*scale;
    for (const sign of [-1,1]){
      const tip=h/2+sign*gap;
      segment(stop,h/2+sign*maxY*scale,stop,tip,'#b3b8c2',w<500?2:4);
      segment(stop-3,tip,stop+3,tip,'#fff',1.5);
    }
    const sensor=X(film);
    const extent=Math.max(lens.circle*.91,Math.abs(beam.min),Math.abs(beam.max));
    const half=Math.min(h/2-22,Math.max(14,extent*scale));
    segment(sensor,h/2-half,sensor,h/2+half,'#f1ede7',2);
    for(let dy=-half;dy<=half;dy+=7)segment(sensor+3,h/2+dy,sensor+6,h/2+dy,'#a8b1ba',1);
    function paths(rays,color,blocked) {
      ctx.beginPath();
      for(const path of rays) {
        ctx.moveTo(X(path[0][0]),Y(path[0][1]));
        for (let i=1;i<path.length;i++) ctx.lineTo(X(path[i][0]),Y(path[i][1]));
      }
      ctx.strokeStyle=color;
      ctx.globalAlpha=blocked?.45:.76;
      ctx.lineWidth=w<500?.65:1.12;
      if(blocked)ctx.setLineDash([3,5]);
      ctx.stroke();
      ctx.setLineDash([]);ctx.globalAlpha=1;
    }
    paths(beam.stopped,'#b8bdc9',true);
    if (degrees!==0) paths(axial.passed,colors[0],false);
    paths(beam.passed,colors[1],false);
    for(const [b,color] of [[axial,colors[0]],[beam,colors[1]]]){
      if(!b.passed.length)continue;
      ctx.save();ctx.shadowColor=color;ctx.shadowBlur=10;
      ctx.lineCap='round';
      segment(sensor,Y(b.min),sensor,Y(b.max)+.1,color,w<500?3:5);
      ctx.restore();
    }
    ctx.font=(w<480?'10':'12')+'px Consolas, monospace';
    ctx.fillStyle='#babfc6';
    ctx.textAlign='center';ctx.fillText('IRIS',stop,14);
    ctx.textAlign='right';ctx.fillText('SENSOR',Math.min(w-6,sensor+6),14);
    ctx.textAlign='left';
    const bar=scale>6?5:scale>2?10:20;
    segment(10,h-10,10+bar*scale,h-10,'#b6b8bf');
    ctx.fillText(bar+' mm',16+bar*scale,h-7);
    byId('diameter').textContent=beam.passed.length ? (beam.max-beam.min).toFixed(3)+' mm':'Blocked';
    byId('angleOut').textContent=degrees.toFixed(1)+'°';
    byId('irisOut').textContent=iris.value+'%';
    byId('filmOut').textContent=(delta>0?'+':'')+delta.toFixed(2)+' mm';
  }

  function refresh() {
    axial=bundle(lens,0,iris.value/100,Number(offset.value));
    draw();
  }
  function stopSweep() {
    cancelAnimationFrame(animation);
    animation=0;
    sweep.setAttribute('aria-pressed','false');
    sweep.querySelector('span').textContent='Animate angle';
    sweep.querySelector('svg').style.display='';
  }
  function motion(now) {
    if(now-previous>=32) {
      phase+=Math.min(.08,(now-previous)/1000)*.62;
      previous=now;
      angle.value=Math.sin(phase)*Number(angle.max);
      draw();
    }
    animation=requestAnimationFrame(motion);
  }
  function pickLens(){
    stopSweep();
    const relative=Number(angle.value)/Number(angle.max);
    lens=lensModels[Number(design.value)];
    angle.max=fieldLimit(lens);angle.min=-fieldLimit(lens);
    angle.value=Number(angle.max)*relative;
    // Keep the sensor behind the final surface, including its curved rim.
    const last=lens.surfaces[lens.surfaces.length-1];
    const distance=lens.sensor-Math.max(sag(last,last[4]),last[1]);
    offset.min=-Math.min(Number(offset.max),Math.floor((distance-.15)*20)/20);
    offset.value=Math.max(Number(offset.min),Number(offset.value));
    const count=lens.surfaces.filter(s=>s[3]!==1).length;
    byId('glassCount').textContent=count+' elements';
    refresh();
  }
  lensModels.forEach((s,i)=>design.add(new Option(s.name,i)));
  design.onchange=pickLens;
  angle.oninput=()=>{stopSweep();draw()};
  iris.oninput=offset.oninput=refresh;
  byId('resetSection').onclick=()=>{
    stopSweep();
    angle.value=fieldLimit(lens)*10/21.1;iris.value=75;offset.value=0;
    refresh();
  };
  sweep.onclick=()=>{
    if (animation) return stopSweep();
    phase=Math.asin(Number(angle.value)/Number(angle.max));
    previous=performance.now();
    sweep.setAttribute('aria-pressed','true');
    sweep.querySelector('span').textContent='Pause angle';
    sweep.querySelector('svg').style.display='none';
    animation=requestAnimationFrame(motion);
  };
  document.addEventListener('visibilitychange',()=>{if(document.hidden)stopSweep()});
  new IntersectionObserver(records=>{if(!records[0].isIntersecting)stopSweep()}).observe(byId('rays'));
  pickLens();
  new ResizeObserver(draw).observe(canvas);

  const hosts=document.querySelectorAll('.apps button');
  function showHost(index) {
    hosts.forEach((button,j)=>{
      button.setAttribute('aria-pressed',String(j===index));
      byId(button.getAttribute('aria-controls')).hidden=j!==index;
    });
  }
  hosts.forEach((button,i)=>button.onclick=()=>showHost(i));
  showHost(location.hash==='#nukeSteps'?1:0);
  byId('copyPath').onclick=async e=>{
    const button=e.currentTarget;
    const path=byId('pluginPath');
    try{
      await navigator.clipboard.writeText(path.textContent);
      button.textContent='Copied';
    } catch {
      const selection=window.getSelection();
      selection.selectAllChildren(path);
      button.textContent='Ctrl + C';
    }
    setTimeout(()=>button.textContent='Copy',2400);
  };
})();
