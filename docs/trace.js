// Meridional section of the sequential model. All lengths are in millimeters.
// Each surface stores radius, vertex z, incident index, exit index and clear radius.
const sectionOptics = (() => {
  function sag(surface, y) {
    const [r, z] = surface;
    if (!r) return z;
    return z + y*y / (r + Math.sign(r) * Math.sqrt(Math.max(0, r*r - y*y)));
  }

  // Label incoming parallel rays by the height of their first glass intersection.
  // Intersect only the vertex-facing cap of each sphere and apply Snell's law.
  function trace(lens, firstY, angle, iris, offset) {
    const surfaces = lens.surfaces;
    let dz = Math.cos(angle), dy = Math.sin(angle);
    let z = sag(surfaces[0], firstY), y = firstY;
    const start = -lens.sensor * .17;
    const points = [[start, y + (start-z)*dy/dz]];
    for (let j = 0; j < surfaces.length; j++) {
      const [r, vertex, before, after, clear] = surfaces[j];
      if (j) {
        const h = z-vertex;
        let t;
        if (r === 0) {
          t = -h/dz;
        } else {
          const b = y*dy + (h-r)*dz, c = y*y + h*(h-2*r);
          const disc = b*b - c;
          if (disc <= 0) return null;
          t = c/(-b + Math.sign(r)*Math.sqrt(disc));
        }
        if (!Number.isFinite(t) || t < -1e-7) return null;
        z += dz*t;
        y += dy*t;
      }
      points.push([z,y]);
      if (Math.abs(y) > clear + 1e-8) return null;
      if (j === lens.stop && Math.abs(y) > clear*iris) return {points, stopped:true};
      if (before === after) continue;
      const nz = r ? (z-vertex)/r - 1 : -1;
      const ny = r ? y/r : 0;
      const cosI = -(nz*dz + ny*dy), eta = before/after;
      const k = 1 - eta*eta*(1 - cosI*cosI);
      if (k <= 0 || cosI <= 0) return null;
      const correction = eta*cosI - Math.sqrt(k);
      dz = eta*dz + nz*correction;
      dy = eta*dy + ny*correction;
      if (dz <= 0) return null;
    }
    const film = lens.sensor+offset;
    if (film <= z) return null;
    const hit = y + (film-z)*dy/dz;
    points.push([film,hit]);
    return {points,hit,stopped:false};
  }

  function bundle(lens, degrees, iris, offset) {
    const passed = [], stopped = [];
    let min=Infinity, max=-Infinity;
    for (let j=-200;j<=200;j++) {
      const ray=trace(lens, lens.surfaces[0][4]*j/200, degrees*Math.PI/180, iris, offset);
      if (!ray) continue;
      if (ray.stopped) {
        stopped.push(ray.points);
      } else {
        passed.push(ray.points);
        min=Math.min(min,ray.hit);
        max=Math.max(max,ray.hit);
      }
    }
    function select(rays,n) {
      if (rays.length<=n) return rays;
      return Array.from({length:n},(_,i)=>rays[Math.round(i*(rays.length-1)/(n-1))]);
    }
    return {passed:select(passed,13),stopped:select(stopped,8),min,max};
  }
  const fieldLimit = lens => Math.floor(Math.atan(lens.circle*.9/lens.f)*180/Math.PI*10)/10;
  return {sag, trace, bundle, fieldLimit};
})();
