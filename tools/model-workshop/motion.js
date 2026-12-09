'use strict';
// Turn native table-11 samples into row-major 3x4 bind-to-pose matrices.
// Bone IDs address model vertices. Track IDs address the animation stream.
function decodeMotion(base64, bones) {
  const bytes = Uint8Array.from(atob(base64), c => c.charCodeAt(0));
  const data = new DataView(bytes.buffer);
  const frameStart = data.getUint16(6) + 6, count = bytes[18], stride = bytes[19];
  const tracks = [];
  let header = 20;
  for (let i = 0; i < bytes[17]-1; i++) {
    const axes = [];
    for (let axis = 0; axis < 3; axis++) {
      const flags = data.getUint16(header);
      header += 2;
      let scale = 0, scaleBits = 0;
      if (flags & 16) {
        scale = data.getUint16(header);
        header += 2;
        scaleBits = scale ? scale & 15 : 16;
      }
      axes.push([flags >>> 5, flags & 15, scale & 0xfff0, scaleBits]);
    }
    tracks.push(axes);
  }
  if (header > frameStart || frameStart + count*stride > bytes.length) throw Error('Invalid motion header.');
  const centers = [];
  for (const {offset,parent} of bones)
    centers.push(offset.map((n,k) => n + (parent === 255 ? 0 : centers[parent][k])));
  const matrices = new Float32Array(count*bones.length*12);
  for (let frame = 0; frame < count; frame++) {
    let bit = (frameStart + frame*stride)*8;
    const take = n => {
      let value = 0;
      for (let end = bit+n; bit < end; bit++) value = value*2 + ((bytes[bit>>>3] >>> (7-(bit&7))) & 1);
      return value;
    };
    const root = [0,1,2].map(k => (data.getInt16(8+2*k)+take(bytes[14+k]))/32);
    const rotations = tracks.map(axes => {
      const angles = [], scales = [];
      for (const [base,width,scale,scaleWidth] of axes) {
        angles.push(((base+take(width)) & 2047)*Math.PI/1024);
        scales.push(((scale+(take(scaleWidth)<<4)) & 65535)/32768 || 1);
      }
      const [x,y,z] = angles.map(Math.cos), [a,b,c] = angles.map(Math.sin);
      const [sx,sy,sz] = scales;
      return [z*y*sx,(z*b*a-c*x)*sy,(z*b*x+c*a)*sz,0,
              c*y*sx,(c*b*a+z*x)*sy,(c*b*x-z*a)*sz,0,
              -b*sx,y*a*sy,y*x*sz,0];
    });
    if (bit > (frameStart+(frame+1)*stride)*8) throw Error('Invalid motion stride.');
    const globals = [];
    for (const [id,bone] of bones.entries()) {
      const local = rotations[bone.track].slice();
      const parent = globals[bone.parent];
      for (let k=0;k<3;k++) local[4*k+3] = bone.offset[k]+(parent ? 0 : root[k]);
      const pose = local.slice();
      if (parent) for (let r=0;r<3;r++) for (let c=0;c<4;c++)
        pose[4*r+c] = parent[4*r]*local[c] + parent[4*r+1]*local[4+c] +
          parent[4*r+2]*local[8+c] + (c===3 ? parent[4*r+3] : 0);
      globals.push(pose);
      const index = (frame*bones.length+id)*12;
      matrices.set(pose,index);
      for (let r=0;r<3;r++) matrices[index+4*r+3] -=
        pose[4*r]*centers[id][0]+pose[4*r+1]*centers[id][1]+pose[4*r+2]*centers[id][2];
    }
  }
  return matrices;
}
