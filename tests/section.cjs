// Run with Node.js. The diagram itself uses plain browser scripts and needs no bundler.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const source = ['models.js', 'trace.js'].map(file=>
  fs.readFileSync(path.resolve(__dirname,'..','docs',file),'utf8')).join('\n');
const [models, optics] = vm.runInNewContext(source + '\n;[lensModels,sectionOptics]');
assert.equal(models.length,6);
for (const lens of models) {
  const {sag,trace,bundle,fieldLimit} = optics;
  const nearAxis = trace(lens,.01,0,1,0);
  assert(Math.abs(nearAxis.hit)<1e-5, lens.name);
  const maxAngle = fieldLimit(lens);
  for (const a of [0,maxAngle/2,maxAngle]) {
    const wide=bundle(lens,a,1,0), narrow=bundle(lens,a,.4,0);
    assert(wide.passed.length && narrow.passed.length && narrow.stopped.length,lens.name);
    for(const iris of [.1,.55,1]) {
      for(const delta of [-1,0,4]) {
        const rays=bundle(lens,a,iris,delta), reverse=bundle(lens,-a,iris,delta);
        assert(rays.passed.length>0);
        assert(Math.abs(rays.max+reverse.min)<1e-7);
        for (const points of rays.passed) {
          assert.equal(points.length,lens.surfaces.length+2);
          assert.equal(points.at(-1)[0],lens.sensor+delta);
          const angle=([z1,y1],[z2,y2])=>Math.atan2(y2-y1,z2-z1);
          lens.surfaces.forEach((s,j)=>{
            const [r,vertex,n1,n2,limit]=s;
            const [z,y]=points[j+1];
            assert(z>=points[j][0] && z<points[j+2][0]);
            assert(Math.abs(z-sag(s,y))<1e-7);
            assert(Math.abs(y)<=limit*(j===lens.stop?iris:1)+1e-7);
            // Conservation of the tangential component of the optical wave vector.
            const normal=r?-Math.asin(y/r):0;
            const i=angle(points[j],points[j+1])-normal;
            const t=angle(points[j+1],points[j+2])-normal;
            assert(Math.abs(n1*Math.sin(i)-n2*Math.sin(t))<1e-7);
          });
        }
      }
    }
  }
  console.log(lens.name,'OK');
}
