'use strict';

const $ = id => document.getElementById(id);
const canvas = $('canvas');
const ctx = canvas.getContext('2d');
const layer = document.createElement('canvas');
const layerCtx = layer.getContext('2d');
const groups = {
  adventure: 'Adventure - Full detail',
  multiplayer_low_poly: 'Multiplayer - Low poly'
};
const presets = {orbit: [0.48, 0.13], front: [0, 0], side: [Math.PI / 2, 0],
  back: [Math.PI, 0], top: [0, Math.PI / 2]};
let mesh, pixels, depth, camera, edgeMode = false, frame = 0;
let loadNumber = 0;
const pointers = new Map();
const library = window.dk64Library || {models:{},textures:{},motions:{}};
const models = new Map(Object.entries(library.models));
const characters = new Map();
for (const [key, actor] of models) {
  if (!characters.has(actor.title)) {
    characters.set(actor.title, new Map());
    $('model').append(new Option(actor.title, actor.title));
  }
  characters.get(actor.title).set(actor.group, key);
}
$('model').disabled = !characters.size;
let currentMode = 'adventure';
const decodeBytes = text => Uint8Array.from(atob(text), c => c.charCodeAt(0));
function unpackTextures(textures) {
  return new Map(Object.entries(textures).map(([name,[w,h,bytes]]) => {
    const data = decodeBytes(bytes);
    if (!Number.isInteger(w) || !Number.isInteger(h) || w<=0 || h<=0 || data.length!==w*h*4)
      throw Error('Invalid RGBA texture '+name);
    return [name,{w,h,data}];
  }));
}
const textureLibrary = unpackTextures(library.textures);
let currentModel, preferTextures = true;
function parseOBJ(source, textures=textureLibrary) {
  const vertices = [], faces = [], coords = [], surfaces = [], weaponFaces = [], handFaces = [];
  const vertexColors = [], normals = [];
  let material;
  let hand = 0, equipment = false;
  for (const raw of source.split(/\r?\n/)) {
    const line = raw.split('#')[0].trim();
    if (!line) continue;
    const [type, ...words] = line.split(/\s+/);
    if (type === 'v') {
      const v = words.slice(0, 3).map(Number);
      if (v.length !== 3 || !v.every(Number.isFinite)) throw Error('Invalid OBJ vertex.');
      vertices.push(v);
      const rgb = words.length === 6 ? words.slice(3).map(Number) : null;
      vertexColors.push(rgb?.every(n => Number.isFinite(n) && n >= 0 && n <= 1)
        ? rgb.map(n => n * 255) : null);
    } else if (type === 'vt') {
      coords.push(words.slice(0,2).map(Number));
    } else if (type === 'vn') {
      const n = words.slice(0,3).map(Number);
      if (n.length !== 3 || !n.every(Number.isFinite)) throw Error('Invalid OBJ normal.');
      normals.push(n);
    } else if (type === 'usemtl') {
      material = words.join(' ');
    } else if (type === 'g') {
      equipment = words.includes('Equipment');
      hand = words.includes('Right_hand_grip') ? 1 : words.includes('Right_hand_free') ? -1 : 0;
    } else if (type === 'f') {
      const indices = words.map(word => {
        const i = Number(word.split('/')[0]);
        if (!Number.isInteger(i) || i === 0) throw Error('Invalid OBJ face.');
        return i > 0 ? i - 1 : vertices.length + i;
      });
      if (indices.length < 3) throw Error('Incomplete OBJ face.');
      const texture = textures.get(material);
      const uv = words.map(word => {
        const n = Number(word.split('/')[1]);
        return coords[n < 0 ? coords.length+n : n-1];
      });
      const faceNormals = words.map(word => {
        const n = Number(word.split('/')[2]);
        return normals[n < 0 ? normals.length+n : n-1];
      });
      for (let i = 1; i < indices.length - 1; i++) {
        faces.push([indices[0], indices[i], indices[i+1]]);
        weaponFaces.push(equipment);
        handFaces.push(hand);
        const colors = [vertexColors[indices[0]],vertexColors[indices[i]],vertexColors[indices[i+1]]];
        const cornerNormals = [faceNormals[0],faceNormals[i],faceNormals[i+1]];
        surfaces.push(texture && uv[0] && uv[i] && uv[i+1]
          ? {texture, uv:[uv[0],uv[i],uv[i+1]], colors:colors.every(Boolean) ? colors : null,
             normals:cornerNormals.every(Boolean) ? cornerNormals : null}
          : colors.every(Boolean) ? {colors} : null);
      }
    }
  }
  if (!faces.length) throw Error('This OBJ has no faces to display.');
  const used = new Set(faces.flat());
  const min = [Infinity, Infinity, Infinity], max = [-Infinity, -Infinity, -Infinity];
  for (const i of used) {
    if (!vertices[i]) throw Error('Face references a missing vertex.');
    vertices[i].forEach((n, k) => { min[k] = Math.min(min[k], n); max[k] = Math.max(max[k], n); });
  }
  const center = min.map((v, k) => (v + max[k]) / 2);
  let radius = 0;
  for (const i of used) radius = Math.max(radius, Math.hypot(...vertices[i].map((v,k) => v-center[k])));
  if (!radius) throw Error('The model has zero size.');
  return {vertices: vertices.map(v => v.map((n,k) => (n-center[k])/radius)), raw: vertices,
    faces, surfaces, weaponFaces, handFaces,
    floor: (min[1]-center[1])/radius};
}

let matricesPerFrame = 0;
let binding, blends, matrices, clipBounds, frameIndex = 0, frameCount = 0;

let playing = false, playbackRequest = 0, startedAt = 0;
function skinPoint(vertex, offset, out) {
  const [x,y,z] = mesh.raw[vertex];
  let m = offset + binding[vertex] * 12;
  for (let axis = 0; axis < 3; axis++, m += 4) {
    out[axis] = matrices[m]*x + matrices[m+1]*y + matrices[m+2]*z + matrices[m+3];
  }
  const second = blends?.[vertex];
  if (second) {
    const [bone, weight] = second;
    let m = offset + bone * 12;
    for (let axis = 0; axis < 3; axis++, m += 4) {
      const point = matrices[m]*x + matrices[m+1]*y + matrices[m+2]*z + matrices[m+3];
      out[axis] += (point - out[axis]) * weight;
    }
  }
  return out;
}

function faceVisible(face, equipped) {
  if (equipped) return mesh.handFaces[face] !== -1;
  return !mesh.weaponFaces[face] && mesh.handFaces[face] !== 1;
}

function fitClip() {
  if (!matrices) return;
  // Use one box for the whole clip so the camera stays still during jumps and lunges.
  const visible = new Set();
  const equipped = $('weapon').checked;
  mesh.faces.forEach((face, i) => {
    if (faceVisible(i, equipped)) for (const v of face) visible.add(v);
  });
  const lo = [Infinity,Infinity,Infinity], hi = [-Infinity,-Infinity,-Infinity], point = [];
  for (let offset = 0; offset < matrices.length; offset += matricesPerFrame) {
    for (const v of visible) {
      skinPoint(v, offset, point);
      for (let axis = 0; axis < 3; axis++) {
        lo[axis] = Math.min(lo[axis], point[axis]);
        hi[axis] = Math.max(hi[axis], point[axis]);
      }
    }
  }
  const center = lo.map((n, k) => (n+hi[k])/2);
  let maxDistanceSquared = 0;
  for (let offset = 0; offset < matrices.length; offset += matricesPerFrame) {
    for (const v of visible) {
      skinPoint(v, offset, point);
      const x = point[0]-center[0], y = point[1]-center[1], z = point[2]-center[2];
      maxDistanceSquared = Math.max(maxDistanceSquared, x*x + y*y + z*z);
    }
  }
  clipBounds = {center, radius: Math.sqrt(maxDistanceSquared) || 1};
}

function setFrame(index) {
  frameIndex = index;
  $('timeline').value = index + 1;
  $('frame-count').textContent = 'Frame ' + (index + 1) + ' / ' + frameCount;
  schedule();
}

function tick(now) {
  const index = Math.floor(Math.max(0, now-startedAt)*30/1000) % frameCount;
  if (index !== frameIndex) setFrame(index);
  playbackRequest = requestAnimationFrame(tick);
}

function setPlaying(value) {
  cancelAnimationFrame(playbackRequest);
  playing = value;
  $('play').textContent = value ? 'Pause' : 'Play';
  if (value) {
    startedAt = performance.now() - frameIndex*1000/30;
    playbackRequest = requestAnimationFrame(tick);
  }
}

function selectClip(name) {
  setPlaying(false);
  $('clip').value = name;
  for (const option of clipOptions.children) {
    option.setAttribute('aria-selected', String(option.value === name));
    if (option.value === name) $('clip-title').textContent = option.textContent;
  }
  const actor = models.get(currentModel);
  $('weapon').checked = Boolean(name && actor.weaponClips?.includes(actor.clips[name]));
  $('transport').hidden = !name;
  matrices = name ? decodeMotion(library.motions[actor.clips[name]], actor.bones) : null;
  frameCount = matrices ? matrices.length / matricesPerFrame : 0;
  if (matrices) {
    fitClip();
    $('timeline').max = frameCount;
    setFrame(0);
    setPlaying(true);
  } else schedule();
}

const clipPicker = $('clip-picker'), clipButton = $('clip'), clipOptions = $('clip-options');

function closeClipPicker(returnFocus = false) {
  clipOptions.hidden = true;
  clipButton.setAttribute('aria-expanded', 'false');
  if (returnFocus) clipButton.focus({preventScroll:true});
}

function focusClipOption(option) {
  option.focus({preventScroll:true});
  const top = option.offsetTop - clipOptions.clientTop;
  if (top < clipOptions.scrollTop) clipOptions.scrollTop = top;
  else if (top + option.offsetHeight > clipOptions.scrollTop + clipOptions.clientHeight)
    clipOptions.scrollTop = top + option.offsetHeight - clipOptions.clientHeight;
}

function openClipPicker() {
  clipOptions.hidden = false;
  clipButton.setAttribute('aria-expanded', 'true');
  focusClipOption(clipOptions.querySelector('[aria-selected=true]'));
}

clipButton.onclick = () => clipOptions.hidden ? openClipPicker() : closeClipPicker();
clipButton.onkeydown = e => {
  if (e.key === 'ArrowDown' || e.key === 'ArrowUp') {
    e.preventDefault();
    openClipPicker();
  }
};
clipOptions.onclick = e => {
  const option = e.target.closest('[role=option]');
  if (!option) return;
  selectClip(option.value);
  closeClipPicker(true);
};
clipOptions.onkeydown = e => {
  const item = e.target;
  if (e.key === 'Escape') {
    e.preventDefault();
    closeClipPicker(true);
  } else if (['ArrowDown','ArrowUp','Home','End'].includes(e.key)) {
    e.preventDefault();
    const next = e.key === 'Home' ? clipOptions.firstElementChild :
      e.key === 'End' ? clipOptions.lastElementChild :
      e.key === 'ArrowDown' ? item.nextElementSibling : item.previousElementSibling;
    if (next) focusClipOption(next);
  }
};
clipPicker.addEventListener('focusout', e => {
  if (e.relatedTarget && !clipPicker.contains(e.relatedTarget)) closeClipPicker();
});
document.addEventListener('pointerdown', e => {
  if (!clipOptions.hidden && !clipPicker.contains(e.target)) closeClipPicker();
});
$('play').onclick = () => setPlaying(!playing);
$('timeline').oninput = e => {
  setPlaying(false);
  setFrame(Number(e.target.value) - 1);
};
$('weapon').onchange = () => { fitClip(); schedule(); };

function schedule() {
  if (!frame) frame = requestAnimationFrame(draw);
}

function reset() {
  camera = {yaw: presets.orbit[0], pitch: presets.orbit[1], zoom: 1, x: 0, y: 0};
  $('angle').value = 'orbit';
  schedule();
}

function draw() {
  frame = 0;
  if (!mesh) return;
  const w = Math.max(1, canvas.clientWidth), h = Math.max(1, canvas.clientHeight);
  // Keep the software depth buffer responsive on large high-density displays.
  const density = Math.min(devicePixelRatio || 1, 1.5, 1800 / Math.max(w, h));
  const width = Math.max(1, Math.round(w * density)), height = Math.max(1, Math.round(h * density));
  if (!pixels || width !== canvas.width || height !== canvas.height) {
    canvas.width = layer.width = width;
    canvas.height = layer.height = height;
    pixels = layerCtx.createImageData(width, height);
    depth = new Float32Array(width * height);
  }
  const scale = 0.414 * Math.min(width, height) * camera.zoom;
  const ox = width/2 + camera.x*density, oy = height*0.52 + camera.y*density;
  const cy = Math.cos(camera.yaw), sy = Math.sin(camera.yaw);
  const cp = Math.cos(camera.pitch), sp = Math.sin(camera.pitch);
  // Preview light expressed in model space, from above and beside the camera.
  const lx = -.30*cy + sy*(.80*cp-.52*sp), ly = .52*cp+.80*sp;
  const lz = .30*sy + cy*(.80*cp-.52*sp);
  function cornerLight(n, vertex) {
    let [x,y,z] = n;
    if (matrices) {
      const start = frameIndex*matricesPerFrame;
      const i = start + 12*binding[vertex];
      const rotate = j => matrices[j]*n[0] + matrices[j+1]*n[1] + matrices[j+2]*n[2];
      x = rotate(i); y = rotate(i+4); z = rotate(i+8);
      const second = blends?.[vertex];
      if (second) {
        const j = start + 12*second[0], w = second[1];
        x += (rotate(j)-x)*w; y += (rotate(j+4)-y)*w; z += (rotate(j+8)-z)*w;
      }
    }
    return Math.max(.24, Math.min(1.05, .54 + .46*(lx*x+ly*y+lz*z)/(Math.hypot(x,y,z)||1)));
  }
  function project([x,y,z]) {
    const forward = sy*x + cy*z;
    return [ox + scale*(cy*x-sy*z), oy - scale*(cp*y-sp*forward), sp*y + cp*forward];
  }

  ctx.clearRect(0, 0, width, height);
  if (camera.pitch > 0.025) {
    ctx.beginPath();
    for (let i = -10; i <= 10; i++) {
      const t = i * 0.26, y = (matrices ? -clipBounds.center[1]/clipBounds.radius : mesh.floor) - 0.012;
      for (const [a,b] of [[[t,y,-2.6],[t,y,2.6]],[[-2.6,y,t],[2.6,y,t]]]) {
        const p = project(a), q = project(b);
        ctx.moveTo(p[0],p[1]); ctx.lineTo(q[0],q[1]);
      }
    }
    ctx.lineWidth = density;
    ctx.strokeStyle = 'rgba(180,180,180,0.12)';
    ctx.stroke();
  }

  pixels.data.fill(0);
  depth.fill(-Infinity);
  const points = matrices ? mesh.raw.map((_, v) => {
    const point = skinPoint(v, frameIndex * matricesPerFrame, []);
    return project(point.map((n, k) => (n - clipBounds.center[k]) / clipBounds.radius));
  }) : mesh.vertices.map(project);
  const equipped = $('weapon').checked;
  for (let face = 0; face < mesh.faces.length; face++) {
    if (!faceVisible(face, equipped)) continue;
    const [ia,ib,ic] = mesh.faces[face];
    const surface = preferTextures && mesh.surfaces[face];
    const [ax,ay,az] = points[ia], [bx,by,bz] = points[ib], [cx,cy2,cz] = points[ic];
    const ux = bx-ax, uy = by-ay, vx = cx-ax, vy = cy2-ay;
    const area = ux*vy - uy*vx;
    if (Math.abs(area) < 0.001) continue;
    const dwx = vy/area, dwy = -vx/area, dvx = -uy/area, dvy = ux/area;
    const dz1 = bz-az, dz2 = cz-az;
    const gx = (dwx*dz1 + dvx*dz2)*scale, gy = (dwy*dz1 + dvy*dz2)*scale;
    // The visible side's camera-space normal is proportional to (-gx, gy, 1).
    const light = Math.max(0, (0.44*gx + 0.69*gy + 0.57) / Math.hypot(gx,gy,1));
    const lighting = surface?.normals?.map((n,k) => cornerLight(n, mesh.faces[face][k]));
    const r = 112+136*light, g = 100+125*light, b = 76+113*light;
    const x0 = Math.max(0,Math.floor(Math.min(ax,bx,cx))), x1 = Math.min(width-1,Math.ceil(Math.max(ax,bx,cx)));
    const y0 = Math.max(0,Math.floor(Math.min(ay,by,cy2))), y1 = Math.min(height-1,Math.ceil(Math.max(ay,by,cy2)));
    const line = density*0.75;
    const e1 = line*Math.hypot(dwx,dwy), e2 = line*Math.hypot(dvx,dvy);
    const e3 = line*Math.hypot(dwx+dvx,dwy+dvy);
    for (let y = y0; y <= y1; y++) {
      let u = (x0+.5-ax)*dwx + (y+.5-ay)*dwy, v = (x0+.5-ax)*dvx + (y+.5-ay)*dvy;
      for (let x = x0; x <= x1; x++, u+=dwx, v+=dvx) {
        if (u < 0 || v < 0 || u+v > 1) continue;
        const z = az + u*dz1 + v*dz2, i = y*width+x;
        if (z <= depth[i]) continue;
        const shade = edgeMode && (u<e1 || v<e2 || 1-u-v<e3) ? 0.32 : 1;
        const offset = 4*i;
        if (surface && surface.texture) {
          const {uv,texture} = surface;
          const s = uv[0][0] + u*(uv[1][0]-uv[0][0]) + v*(uv[2][0]-uv[0][0]);
          const t = 1-(uv[0][1] + u*(uv[1][1]-uv[0][1]) + v*(uv[2][1]-uv[0][1]));
          const texel = 4*(Math.floor((t-Math.floor(t))*texture.h)*texture.w +
                           Math.floor((s-Math.floor(s))*texture.w));
          if (!texture.data[texel+3]) continue;
          if (surface.colors) {
            const [a,b,c] = surface.colors;
            for (let k=0; k<3; k++) {
              const tint = a[k]+u*(b[k]-a[k])+v*(c[k]-a[k]);
              pixels.data[offset+k] = texture.data[texel+k]*shade*tint/255;
            }
          } else {
            const factor = shade*(lighting ? lighting[0]+u*(lighting[1]-lighting[0])+v*(lighting[2]-lighting[0])
                                           : 0.78+0.22*light);
            for (let c=0; c<3; c++) pixels.data[offset+c] = texture.data[texel+c]*factor;
          }
        } else if (surface && surface.colors) {
          const [a,b,c] = surface.colors;
          for (let k=0; k<3; k++) pixels.data[offset+k] = shade*(a[k]+u*(b[k]-a[k])+v*(c[k]-a[k]));
        } else {
          pixels.data[offset] = r*shade; pixels.data[offset+1] = g*shade;
          pixels.data[offset+2] = b*shade;
        }
        depth[i] = z;
        pixels.data[offset+3] = 255;
      }
    }
  }
  layerCtx.putImageData(pixels, 0, 0);
  ctx.drawImage(layer, 0, 0);
}

function showModel(key, parsed) {
  const actor = models.get(key);
  const next = parsed || parseOBJ(actor.obj, actor.images || textureLibrary);
  const source = library.models[actor.actor];
  const previousSource = library.models[models.get(currentModel)?.actor];
  const sameCharacter = source && source.title === previousSource?.title;
  const previous = $('clip').value, paused = !playing, previousFrame = frameIndex;
  const weapon = $('weapon').checked;
  mesh = next;
  currentModel = key;
  binding = actor.binding;
  blends = actor.blends;
  matricesPerFrame = (actor.bones?.length || 0)*12;
  closeClipPicker();
  clipOptions.replaceChildren();
  const names = Object.keys(actor.clips || {});
  for (const name of ['', ...names]) {
    const option = document.createElement('button');
    option.type = 'button';
    option.tabIndex = -1;
    option.setAttribute('role','option');
    option.value = name;
    option.textContent = name || 'Bind pose';
    clipOptions.append(option);
  }
  $('motion-panel').hidden = !binding;
  $('weapon-control').hidden = !mesh.weaponFaces.some(Boolean);
  const slot = previous?.match(/^Player slot [0-9A-F]+ /)?.[0];
  const nextClip = (sameCharacter && actor.clips?.[previous] ? previous : names.find(name => slot && name.startsWith(slot))) || '';
  selectClip(nextClip);
  if (sameCharacter || nextClip) {
    if (sameCharacter) {
      $('weapon').checked = weapon;
      fitClip();
    }
    if (matrices) {
      setFrame(Math.min(previousFrame,frameCount-1));
      setPlaying(!paused);
    }
  } else reset();
  $('textured').disabled = !mesh.surfaces.some(Boolean);
  updateSurfaceButtons();
  $('name').textContent = actor.title;
  $('group').textContent = groups[actor.group] || (actor.group==='local' ? 'Local edits' : actor.group);
  $('asset').textContent = key;
  $('folder').textContent = '';
  $('vertices').textContent = mesh.raw.length.toLocaleString();
  $('triangles').textContent = mesh.faces.length.toLocaleString();
  $('mode').hidden = !source;
  if (source) {
    currentMode = source.group;
    for (const mode of Object.keys(groups)) {
      const button = $(mode);
      button.disabled = !characters.get(source.title).has(mode);
      button.setAttribute('aria-pressed', String(mode === currentMode));
      button.title = button.disabled ? 'This version is unavailable in the loaded library.' : groups[mode];
    }
  }
  $('model').value = library.models[key] ? source.title : key;
  $('status').textContent = '';
  schedule();
}

function addLibraryEdit(groupKey,title,key) {
  const select = $('model');
  let group = [...select.querySelectorAll('optgroup')].find(el => el.label === groupKey);
  if (!group) {
    group=document.createElement('optgroup');
    group.label=groupKey;
    select.append(group);
  }
  group.append(new Option(title,key));
  select.disabled = false;
}
function readEdit(edit,title,group) {
  if (!edit || typeof edit!=='object') throw Error('Expected a workshop model export.');
  const source=library.models[edit.actor];
  if (edit.format!=='dk64-model-v1' || !source) throw Error('Load this edit in the extracted library for its source actor.');
  const images=new Map([...textureLibrary,...unpackTextures(edit.textures || {})]);
  const parsed=parseOBJ(edit.obj,images);
  const validBone=n=>Number.isInteger(n) && n>=0 && n<source.bones.length;
  if (!Array.isArray(edit.binding) || edit.binding.length!==parsed.raw.length || !edit.binding.every(validBone)) throw Error('Invalid bone bindings.');
  const blends=[];
  for (const [vertex,bone,weight] of edit.blends || []) {
    if (!Number.isInteger(vertex) || vertex<0 || vertex>=edit.binding.length || !validBone(bone) ||
        !Number.isFinite(weight) || weight<=0 || weight>1) throw Error('Invalid secondary influence.');
    blends[vertex]=[bone,weight];
  }
  return {actor:{...source,group,title,obj:edit.obj,images,binding:edit.binding,blends},parsed};
}
function showCharacter(title, mode) {
  const versions = characters.get(title);
  if (!versions) return;
  loadNumber++;
  showModel(versions.get(mode) || versions.values().next().value);
}
$('model').onchange = e => {
  const key = e.target.value;
  if (characters.has(key)) showCharacter(key, currentMode);
  else if (models.has(key)) {
    loadNumber++;
    showModel(key);
  }
};
for (const mode of Object.keys(groups)) {
  $(mode).onclick = () => {
    const source = library.models[models.get(currentModel)?.actor];
    if (source && mode !== currentMode) showCharacter(source.title, mode);
  };
}
$('open').onclick = () => $('file').click();
async function openFile(file) {
  if (!file) return;
  const number=++loadNumber;
  try {
    const text=await file.text();
    if (number!==loadNumber) return;
    let actor, parsed;
    if (file.name.toLowerCase().endsWith('.json')) {
      const edit=JSON.parse(text);
      ({actor,parsed}=readEdit(edit,file.name,'local'));
    } else {
      parsed=parseOBJ(text);
      actor={title:file.name,group:'local',obj:text};
    }
    const key='local/'+file.name;
    if (!models.has(key)) addLibraryEdit('Local edits',file.name,key);
    models.set(key,actor);
    showModel(key,parsed);
  } catch (error) { $('status').textContent='Could not open '+file.name+'. '+error.message; }
}
$('file').onchange = e => { openFile(e.target.files[0]); e.target.value=''; };
canvas.ondragover = e => e.preventDefault();
canvas.ondrop = e => { e.preventDefault(); openFile(e.dataTransfer.files[0]); };

function zoom(factor) {
  camera.zoom = Math.max(.15,Math.min(16,camera.zoom*factor));
  schedule();
}
function orbit(dx,dy) {
  camera.yaw -= dx*.009;
  camera.pitch = Math.max(-Math.PI/2,Math.min(Math.PI/2,camera.pitch+dy*.009));
  $('angle').value = 'custom';
  schedule();
}
$('minus').onclick = () => zoom(1/1.2);
$('plus').onclick = () => zoom(1.2);
$('fit').onclick = reset;
$('angle').onchange = e => {
  [camera.yaw,camera.pitch] = presets[e.target.value];
  schedule();
};
function updateSurfaceButtons() {
  const textured = preferTextures && !$('textured').disabled;
  $('textured').setAttribute('aria-pressed', String(textured));
  $('solid').setAttribute('aria-pressed', String(!textured));
}
for (const id of ['textured','solid']) $(id).onclick = () => {
  preferTextures = id === 'textured';
  updateSurfaceButtons();
  schedule();
};
$('edges').onchange = e => {
  edgeMode = e.target.checked;
  schedule();
};
canvas.oncontextmenu = e => e.preventDefault();
canvas.onwheel = e => {
  e.preventDefault();
  const delta = e.deltaY*(e.deltaMode===1 ? 16 : e.deltaMode===2 ? canvas.clientHeight : 1);
  zoom(Math.exp(-Math.max(-300,Math.min(300,delta))*.0016));
};
canvas.onpointerdown = e => {
  canvas.focus({preventScroll:true});
  canvas.setPointerCapture(e.pointerId);
  pointers.set(e.pointerId,[e.clientX,e.clientY]);
};
canvas.onpointermove = e => {
  const last = pointers.get(e.pointerId);
  if (!last) return;
  const dx = e.clientX-last[0], dy = e.clientY-last[1];
  pointers.set(e.pointerId,[e.clientX,e.clientY]);
  if (pointers.size === 2) {
    const [,other] = [...pointers].find(([id]) => id!==e.pointerId);
    const old = Math.hypot(last[0]-other[0],last[1]-other[1]);
    if (old > 1) zoom(Math.hypot(e.clientX-other[0],e.clientY-other[1])/old);
    camera.x += dx/2; camera.y += dy/2;
  } else if (e.shiftKey || (e.buttons & 6)) {
    camera.x += dx; camera.y += dy;
  } else orbit(dx,dy);
  schedule();
};
canvas.onlostpointercapture = e => pointers.delete(e.pointerId);
canvas.onkeydown = e => {
  const steps = {ArrowLeft:[-10,0],ArrowRight:[10,0],ArrowUp:[0,-10],ArrowDown:[0,10]};
  if (steps[e.key]) orbit(...steps[e.key]);
  else if (e.key.toLowerCase() === 'f') reset();
  else if (['+','='].includes(e.key)) zoom(1.2);
  else if (e.key==='-') zoom(1/1.2);
  else return;
  e.preventDefault();
};
new ResizeObserver(schedule).observe(canvas);
reset();
let selected = models.has('adventure/krusha') ? 'adventure/krusha' : 'shared/krusha';
let reviewError = '';
let preferredReview;
for (const [i,entry] of (window.dk64Review || []).entries()) {
  try {
    let actor;
    if (entry.actor) {
      const base = library.models[entry.actor];
      if (!base) throw Error('Base actor is missing from this library.');
      actor = {...base,title:entry.name,group:entry.group};
    } else {
      ({actor} = readEdit(entry.model,entry.name,entry.group));
    }
    const key = 'review/'+i;
    models.set(key,actor);
    addLibraryEdit(entry.group,entry.name,key);
    if (entry.group==='Progression') selected=key;
    if (entry.selected) preferredReview=key;
  } catch (error) { reviewError='Could not load '+entry.name+'. '+error.message; }
}
if (models.size) showModel(preferredReview || selected);
if (reviewError) $('status').textContent=reviewError;
