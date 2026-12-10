"""Faceted coral crest for the private prison. Positive depth faces the doorway."""
import math

ENLARGEMENT = 1.65  # Base width relative to the original crown.
HORN_SCALE = 1.15 * .81 * 1.04
HORN_LENGTH = 1.0545  # Centerline stretch; base radii use HORN_SCALE alone.
LOWERING = 5  # Minimum root clearance in local model units.


def horn_mesh(normal, depth, y, radius, profile, seat_angle=0, scale=HORN_SCALE):
    """Build eight-sided rings and a shared tip, tapering along the centerline."""
    rings = []
    length_scale = scale * HORN_LENGTH
    tip_rise = profile[-1][1]
    slope = math.radians(seat_angle)
    palette = ((226, 113, 76), (244, 145, 114), (255, 181, 169))
    for offset, rise in profile[:-1]:
        t = rise / tip_rise
        d = depth + offset * length_scale
        r = radius * ENLARGEMENT * scale * (1 - t)
        band = 0 if t < .5 else 1
        mix = 2 * t - band
        rgb = [a + (b - a) * mix for a, b in zip(palette[band], palette[band + 1])]
        ring = []
        for j in range(8):
            angle = j * math.pi / 4
            dx, dz = r * math.cos(angle), r * math.sin(angle)
            # Tilt the rear rim into the dome along its steep local slope.
            # The ring center, radius, and horn axis retain their dimensions.
            forward = dx * normal[0] + dz * normal[1]
            seated_depth = d + forward * (math.cos(slope) - 1)
            point = (normal[0] * seated_depth + dx,
                     y + rise * length_scale + forward * math.sin(slope),
                     normal[1] * seated_depth + dz)
            shade = .68 + .32 * max(0, math.cos(angle - .8))
            ring.append((point, tuple(round(c * shade) for c in rgb)))
        rings.append(ring)
    tip_depth = depth + profile[-1][0] * length_scale
    tip = ((normal[0] * tip_depth, y + tip_rise * length_scale, normal[1] * tip_depth),
           tuple(round(c * .98) for c in palette[-1]))
    faces = []
    for j in range(8):
        k = (j + 1) % 8
        for lower, upper in zip(rings, rings[1:]):
            faces.extend(((lower[j], upper[k], lower[k]), (lower[j], upper[j], upper[k])))
        faces.append((rings[-1][j], tip, rings[-1][k]))
    return [tuple(zip(*face)) for face in faces]


def front_horn(normal, smooth=True):
    # Keep the shading rings on one straight axis in both meshes.
    sections = 3 if smooth else 2
    profile = [(44 * i / sections, 209 * i / sections) for i in range(sections + 1)]
    return horn_mesh(normal, 32, 192.3 - LOWERING, 32, profile)


def horns(normal):
    return (front_horn(normal),
            horn_mesh(normal, -88, 165.1 - LOWERING, 26, ((0, 0), (-15, 74), (-30, 148))),
            horn_mesh(normal, -166, 90.0, 20, ((0, 0), (-41.9, 60.25), (-83.8, 120.5)),
                      seat_angle=65, scale=HORN_SCALE * .88))


def triangles(tangent, normal):
    """Flat face list used by the exterior inspection tools."""
    return [face for horn in horns(normal) for face in horn]
