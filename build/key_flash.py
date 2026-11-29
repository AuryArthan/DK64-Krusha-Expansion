"""Screen-space poses from the resized Isles key, rendered as native N64 triangles.

Resolve hidden surfaces once at build time. Applying the fade to the visible
surface then shows the world through the key without exposing its back faces.
Each frame is resolution-independent and shared by all five owners.
"""
import math
import struct

from key_geometry import resize_pickup

BANK = 200
FRAMES = 36


def mesh(model):
    start, = struct.unpack_from('>I', model, 0x40)
    vertices, = struct.unpack_from('>I', model, 0x48)
    slots = {}
    faces = []
    for pos in range(start, vertices, 8):
        a, b = struct.unpack_from('>II', model, pos)
        if a >> 24 == 1:
            count = a >> 12 & 255
            first = (a & 255)//2 - count
            for i in range(count):
                v = vertices + (b & 0xFFFFFF) + 16*i
                slots[first+i] = struct.unpack_from('>3h6x3b', model, v)
        elif a >> 24 == 5:
            faces.append([slots[(a >> shift & 255)//2] for shift in (16, 8, 0)])
    assert len(faces) == 318
    return faces


def det(a, b, c):
    return (b[0]-a[0])*(c[1]-a[1]) - (b[1]-a[1])*(c[0]-a[0])


def cut(poly, distances):
    inside, outside = [], []
    for i, (b, db) in enumerate(zip(poly, distances)):
        a, da = poly[i-1], distances[i-1]
        if (da > 0) != (db > 0):
            t = da/(da-db)
            edge = tuple(v+t*(w-v) for v,w in zip(a,b))
            inside.append(edge)
            outside.append(edge)
        (inside if db > 0 else outside).append(b)
    return inside, outside


def subtract(poly, planes):
    # If a separating plane exists the entire polygon survives intact.
    for plane in planes:
        if all(plane(p) <= 1e-7 for p in poly):
            return [poly]
    remainder = []
    for plane in planes:
        poly, outside = cut(poly, [plane(p) for p in poly])
        if len(outside) >= 3:
            remainder.append(outside)
        if len(poly) < 3:
            break
    return remainder


def project(v, c, s):
    x,y,z,nx,ny,nz = v
    xx, zz = c*x+s*z, c*z-s*x
    nx,nz = c*nx+s*nz, c*nz-s*nx
    norm = max(1, math.sqrt(nx*nx+ny*ny+nz*nz))
    nx,ny,nz = nx/norm,ny/norm,nz/norm
    diffuse = max(0, -.47*nx+.62*ny+.63*nz)
    rim = max(0, .82*nx+.24*ny+.52*nz)
    # Coordinate across a narrow reflected strip. Tilt it across the flat
    # lettering as well, so the entire front of the key never whitens at once.
    strip = nx - .28*ny + .0015*xx + .00045*(y-162) + .29
    return xx,y,zz, .23+.75*diffuse, .26*rim**10, strip


def lit_polygons(poly):
    # Split at the reflection boundaries before Gouraud interpolation. A
    # bright point on one edge should not wash across the whole triangle.
    width = .12
    rest = poly
    pieces = []
    for edge in (-width, 0, width):
        rest, lower = cut(rest, [p[5]-edge for p in rest])
        if len(lower) >= 3:
            pieces.append(lower)
        if len(rest) < 3:
            break
    if len(rest) >= 3:
        pieces.append(rest)
    for piece in pieces:
        yield [(x, y, z, diffuse, rim + (.98-rim)*max(0, 1-abs(strip)/width))
               for x,y,z,diffuse,rim,strip in piece]


def visible(faces, angle):
    c,s = math.cos(angle), math.sin(angle)
    candidates = []
    for face in faces:
        tri = [project(v,c,s) for v in face]
        a,b,d = tri
        area = det(a,b,d)
        if area < 1e-6:
            continue
        dzdx = ((b[2]-a[2])*(d[1]-a[1])-(d[2]-a[2])*(b[1]-a[1]))/area
        dzdy = ((b[0]-a[0])*(d[2]-a[2])-(d[0]-a[0])*(b[2]-a[2]))/area
        planes = [lambda p,a=a,b=b: det(a,b,p) for a,b in zip(tri,tri[1:]+tri[:1])]
        planes.append(lambda p,a=a,dx=dzdx,dy=dzdy: a[2]+dx*(p[0]-a[0])+dy*(p[1]-a[1])-p[2]-1e-6)
        xs,ys,zs = zip(*(p[:3] for p in tri))
        candidates.append((tri, (min(xs),max(xs),min(ys),max(ys),min(zs),max(zs)), planes))
    for tri,(x0,x1,y0,y1,z0,_),_ in candidates:
        polys = [tri]
        for other,(l,r,b,t,_,front),planes in candidates:
            if other is tri or front<=z0 or r<=x0 or l>=x1 or t<=y0 or b>=y1:
                continue
            polys = [part for poly in polys for part in subtract(poly,planes)]
        for poly in polys:
            for piece in lit_polygons(poly):
                for i in range(1,len(piece)-1):
                    if det(piece[0],piece[i],piece[i+1]) > .001:
                        yield (piece[0],piece[i],piece[i+1])


def frame(faces, age):
    t = age/FRAMES
    # Quarter-pixel HUD space. The same camera framing also works in widescreen.
    height = 4*(1.5+640*(.14*t+.86*t*t))
    commands, verts, batch, tris = [], [], {}, []
    def flush():
        n = len(batch)
        if not n:
            return
        commands.append((0x01000000 | n<<12 | n*2, len(verts)*16))
        verts.extend(batch)
        for j in range(0,len(tris),2):
            a = tris[j]
            commands.append((0x06000000|a,tris[j+1]) if j+1<len(tris) else (0x05000000|a,0))
        batch.clear()
        tris.clear()
    for face in visible(faces, math.radians(8+age*7.5)):
        pts = [(round(640+x*height/324), round(480+(162-y)*height/324),
                round(dif*255),round(glint*255)) for x,y,z,dif,glint in face]
        if det(*pts) == 0:
            continue
        if len(set(pts).union(batch)) > 32:
            flush()
        a,b,c = (batch.setdefault(v,len(batch))*2 for v in pts)
        tris.append(a<<16 | b<<8 | c)
    flush()
    commands.append((0xDF000000,0))
    assert len(verts)<4096 and len(commands)<1024
    return (struct.pack('>II',len(commands),len(verts))
            + b''.join(struct.pack('>II',*cmd) for cmd in commands)
            + b''.join(struct.pack('>hhhHhh4B',x,y,0,0,0,0,dif,glint,0,255) for x,y,dif,glint in verts))


def payloads(rom, read):
    faces = mesh(resize_pickup(read(rom,4,316)))
    return [frame(faces,age) for age in range(FRAMES)]
