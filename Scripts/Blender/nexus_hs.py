"""Hard-surface toolkit for the NEXUS characters (ADR-028). Blender 5.2, background mode, units = UE cm.

Coordinates are the mannequin's armature space: +Z up, the character faces -Y, +X is the character's LEFT.

Main idea: armour is made of *plates*. A plate is a 2D outline in the domain of a projection (a cylinder around the
torso, a cylinder around a limb, or a sphere around the head). Every point of a dense triangulation of the outline is
cast from inside the body outwards onto the mannequin surface (or from outside inwards onto another plate), lifted
by a clearance, smoothed, domed toward its middle, then thickened with a bevelled rim. Skin weights come from the
body surface under each plate (smoothed across the plate), or a plate is made rigid on named bones.
"""
import math

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
from mathutils.geometry import delaunay_2d_cdt

# ------------------------------------------------------------------ scene helpers


def link(obj, coll=None):
    (coll or bpy.context.scene.collection).objects.link(obj)
    return obj


def mesh_object(name, verts, faces, coll=None):
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(v) for v in verts], [], [tuple(f) for f in faces])
    me.update(calc_edges=True)
    return link(bpy.data.objects.new(name, me), coll)


def apply_modifiers(obj):
    """Bakes the modifier stack into the mesh (no operator context needed in background mode)."""
    dg = bpy.context.evaluated_depsgraph_get()
    ev = obj.evaluated_get(dg)
    me = bpy.data.meshes.new_from_object(ev, preserve_all_data_layers=True, depsgraph=dg)
    old = obj.data
    obj.modifiers.clear()
    obj.data = me
    bpy.data.meshes.remove(old)
    return obj


def apply_modifiers_keep(obj, keep_types=("ARMATURE",)):
    """Applies every modifier except the kept types (e.g. decimate a skinned body, keep its armature modifier)."""
    keep = [m for m in obj.modifiers if m.type in keep_types]
    for m in keep:
        m.show_viewport = False
    dg = bpy.context.evaluated_depsgraph_get()
    ev = obj.evaluated_get(dg)
    me = bpy.data.meshes.new_from_object(ev, preserve_all_data_layers=True, depsgraph=dg)
    for m in list(obj.modifiers):
        if m.type not in keep_types:
            obj.modifiers.remove(m)
    for m in keep:
        m.show_viewport = True
    old = obj.data
    obj.data = me
    if old.users == 0:
        bpy.data.meshes.remove(old)
    return obj


def set_active(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def delete(obj):
    me = obj.data if obj.type == "MESH" else None
    bpy.data.objects.remove(obj, do_unlink=True)
    if me and me.users == 0:
        bpy.data.meshes.remove(me)


def shade_smooth(obj):
    for p in obj.data.polygons:
        p.use_smooth = True


# ------------------------------------------------------------------ 2D outlines


def catmull(points, samples=8, closed=True):
    """Smooth closed (or open) Catmull-Rom curve through 2D points."""
    pts = [Vector((p[0], p[1])) for p in points]
    n = len(pts)
    out = []
    segs = n if closed else n - 1
    for i in range(segs):
        p0 = pts[(i - 1) % n] if closed or i > 0 else pts[0]
        p1 = pts[i]
        p2 = pts[(i + 1) % n]
        p3 = pts[(i + 2) % n] if closed or i + 2 < n else pts[-1]
        for k in range(samples):
            t = k / samples
            t2, t3 = t * t, t * t * t
            out.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2 + (-p0 + 3 * p1 - 3 * p2 + p3) * t3))
    if not closed:
        out.append(pts[-1])
    return [(v.x, v.y) for v in out]


def rounded(points, radius=1.0, segs=4):
    """Closed polygon with every corner filleted (crisp hard-surface outline with soft corners)."""
    pts = [Vector(p) for p in points]
    n = len(pts)
    out = []
    for i in range(n):
        p0, p1, p2 = pts[i - 1], pts[i], pts[(i + 1) % n]
        a, b = (p0 - p1), (p2 - p1)
        la, lb = a.length, b.length
        if la < 1e-6 or lb < 1e-6:
            continue
        r = min(radius, la * 0.45, lb * 0.45)
        s, e = p1 + a.normalized() * r, p1 + b.normalized() * r
        for k in range(segs + 1):
            t = k / segs
            out.append(tuple((1 - t) * (1 - t) * s + 2 * (1 - t) * t * p1 + t * t * e))
    return out


def resample(poly, step, closed=True):
    """Resamples a polyline to an even spacing."""
    pts = [Vector(p) for p in poly]
    if closed:
        pts = pts + [pts[0]]
    lens = [0.0]
    for i in range(1, len(pts)):
        lens.append(lens[-1] + (pts[i] - pts[i - 1]).length)
    total = lens[-1]
    n = max(3, int(round(total / step)))
    out = []
    j = 0
    count = n if closed else n + 1
    for k in range(count):
        d = total * k / n
        while j < len(lens) - 2 and lens[j + 1] < d:
            j += 1
        seg = lens[j + 1] - lens[j]
        t = 0.0 if seg < 1e-9 else (d - lens[j]) / seg
        out.append(tuple(pts[j].lerp(pts[j + 1], t)))
    return out


def stroke(polyline, width, closed=False, cap=True):
    """Outline polygon of a thick 2D stroke (for energy strips and trims)."""
    pts = [Vector(p) for p in polyline]
    n = len(pts)
    left, right = [], []
    for i in range(n):
        if closed:
            d = (pts[(i + 1) % n] - pts[i - 1])
        else:
            d = pts[min(i + 1, n - 1)] - pts[max(i - 1, 0)]
        d.normalize()
        nrm = Vector((-d.y, d.x)) * (width * 0.5)
        left.append(pts[i] + nrm)
        right.append(pts[i] - nrm)
    if closed:
        return [tuple(p) for p in left], [tuple(p) for p in reversed(right)]
    return [tuple(p) for p in left + list(reversed(right))]


def poly_dist(px, py, poly):
    """Distance of points (numpy arrays) to a closed polygon boundary."""
    P = np.array(poly)
    A = P
    B = np.roll(P, -1, axis=0)
    best = np.full(px.shape, 1e9)
    for (ax, ay), (bx, by) in zip(A, B):
        dx, dy = bx - ax, by - ay
        L2 = dx * dx + dy * dy + 1e-12
        t = np.clip(((px - ax) * dx + (py - ay) * dy) / L2, 0, 1)
        cx, cy = ax + t * dx, ay + t * dy
        best = np.minimum(best, np.hypot(px - cx, py - cy))
    return best


def triangulate(outline, step, holes=()):
    """Even triangulation inside a closed 2D outline (optional hole outlines). Returns (pts2d, tris, boundary flags)."""
    rings = [resample(outline, step)] + [resample(h, step) for h in holes]
    verts, edges = [], []
    for ring in rings:
        base = len(verts)
        verts += ring
        m = len(ring)
        edges += [(base + i, base + (i + 1) % m) for i in range(m)]
    nb = len(verts)
    xs = [p[0] for p in rings[0]]
    ys = [p[1] for p in rings[0]]
    # interior grid points (hexagonal), kept away from the boundary
    gx = np.arange(min(xs), max(xs) + step, step)
    gy = np.arange(min(ys), max(ys) + step, step * 0.866)
    pts = []
    for j, y in enumerate(gy):
        off = (step * 0.5) if j % 2 else 0.0
        for x in gx:
            pts.append((x + off, y))
    if pts:
        a = np.array(pts)
        inside = _inside(a[:, 0], a[:, 1], rings[0])
        for h in rings[1:]:
            inside &= ~_inside(a[:, 0], a[:, 1], h)
        dist = np.full(len(a), 1e9)
        for ring in rings:
            dist = np.minimum(dist, poly_dist(a[:, 0], a[:, 1], ring))
        keep = inside & (dist > step * 0.55)
        verts += [tuple(p) for p in a[keep]]
    res = delaunay_2d_cdt([Vector(v) for v in verts], edges, [], 3 if holes else 2, 1e-6)
    out_verts, _, out_faces = res[0], res[1], res[2]
    orig = res[3]
    pts2 = [(v.x, v.y) for v in out_verts]
    boundary = [False] * len(pts2)
    for i, o in enumerate(orig):
        if o and min(o) < nb:
            boundary[i] = True
    tris = [tuple(f) for f in out_faces if len(f) == 3]
    return pts2, tris, boundary


def _inside(px, py, poly):
    P = np.array(poly)
    x0, y0 = P[:, 0], P[:, 1]
    x1, y1 = np.roll(x0, -1), np.roll(y0, -1)
    res = np.zeros(px.shape, dtype=bool)
    for a, b, c, d in zip(x0, y0, x1, y1):
        cond = ((b > py) != (d > py))
        xint = (c - a) * (py - b) / ((d - b) + 1e-12) + a
        res ^= cond & (px < xint)
    return res


# ------------------------------------------------------------------ projections (domain 2D -> ray)


class TorsoCyl:
    """Vertical cylinder around the spine: u = arc length (cm at radius r0) from the front, + toward the character's
    left; v = height z."""

    def __init__(self, yc=-1.0, r0=15.0, xc=0.0):
        self.yc, self.r0, self.xc = yc, r0, xc

    def ray(self, u, v):
        th = u / self.r0
        d = Vector((math.sin(th), -math.cos(th), 0.0))
        return Vector((self.xc, self.yc, v)), d


class LimbCyl:
    """Cylinder around a limb axis p0 -> p1: u = arc length at radius r0 from the reference direction `ref`
    (+ rotates toward `toward`), v = distance along the axis from p0."""

    def __init__(self, p0, p1, ref, toward, r0=6.0):
        self.p0 = Vector(p0)
        self.a = (Vector(p1) - Vector(p0)).normalized()
        e0 = Vector(ref)
        e0 = (e0 - self.a * e0.dot(self.a)).normalized()
        e1 = self.a.cross(e0)
        if e1.dot(Vector(toward)) < 0:
            e1 = -e1
        self.e0, self.e1, self.r0 = e0, e1, r0
        self.length = (Vector(p1) - Vector(p0)).length

    def ray(self, u, v):
        th = u / self.r0
        d = self.e0 * math.cos(th) + self.e1 * math.sin(th)
        return self.p0 + self.a * v, d


class Sphere:
    """Sphere around c: u = azimuth (deg, 0 = front, + toward the character's left), v = elevation (deg)."""

    def __init__(self, c, front=(0, -1, 0), up=(0, 0, 1)):
        self.c = Vector(c)
        f = Vector(front).normalized()
        upv = Vector(up)
        upv = (upv - f * upv.dot(f)).normalized()
        self.f, self.up = f, upv
        self.left = upv.cross(f)   # up x front = +X (the character's left) for front -Y, up +Z

    def ray(self, u, v):
        az, el = math.radians(u), math.radians(v)
        d = (self.f * math.cos(az) + self.left * math.sin(az)) * math.cos(el) + self.up * math.sin(el)
        return self.c.copy(), d.normalized()


class Cap:
    """Polar cap around a pole direction from centre c (no singularity at the pole): u, v in degrees are an
    azimuthal-equidistant map; rho = hypot(u, v) is the angle from the pole, u points toward `front`, v toward the
    side `pole x front` (the character's left for pole +Z, front -Y)."""

    def __init__(self, c, pole=(0, 0, 1), front=(0, -1, 0)):
        self.c = Vector(c)
        p = Vector(pole).normalized()
        f = Vector(front)
        f = (f - p * f.dot(p)).normalized()
        self.p, self.f, self.l = p, f, p.cross(f)

    def ray(self, u, v):
        rho = math.radians(math.hypot(u, v))
        phi = math.atan2(v, u)
        side = self.f * math.cos(phi) + self.l * math.sin(phi)
        return self.c.copy(), (self.p * math.cos(rho) + side * math.sin(rho)).normalized()


class SuperEllipsoid:
    """Designed analytic surface |x/a|^n + |y/b|^n + |z/c|^n = 1 in a local frame (helmet shells, joint caps).
    cast_out works from any origin inside it."""

    def __init__(self, c, radii, n=2.0, frame=None):
        self.c = Vector(c)
        self.r = Vector(radii)
        self.n = n
        self.R = frame.to_3x3() if frame is not None else Matrix.Identity(3)
        self.Ri = self.R.transposed()

    def F(self, p):
        q = self.Ri @ (p - self.c)
        n = self.n
        return abs(q.x / self.r.x) ** n + abs(q.y / self.r.y) ** n + abs(q.z / self.r.z) ** n

    def grad(self, p):
        q = self.Ri @ (p - self.c)
        n = self.n
        g = Vector(tuple(n * (abs(q[i] / self.r[i]) ** (n - 1)) * math.copysign(1.0, q[i]) / self.r[i] for i in range(3)))
        return (self.R @ g).normalized()

    def cast_out(self, o, d, maxd=200.0):
        if self.F(o) >= 1.0:
            return (None, None, None, None)
        lo, hi = 0.0, maxd
        if self.F(o + d * hi) < 1.0:
            return (None, None, None, None)
        for _ in range(48):
            mid = 0.5 * (lo + hi)
            if self.F(o + d * mid) < 1.0:
                lo = mid
            else:
                hi = mid
        p = o + d * hi
        return (p, self.grad(p), 0, hi)

    def cast_in(self, o, d, start=80.0):
        return self.cast_out(o, d)


# ------------------------------------------------------------------ surfaces


class Surface:
    """A BVH over a mesh (world space) with per-vertex skin weights for weight transfer."""

    def __init__(self, obj, weights=True):
        me = obj.data
        mw = obj.matrix_world
        self.verts = [mw @ v.co for v in me.vertices]
        self.polys = [tuple(p.vertices) for p in me.polygons]
        self.bvh = BVHTree.FromPolygons(self.verts, self.polys, epsilon=0.0)
        self.groups = {}
        self.W = None
        if weights and obj.vertex_groups:
            names = [g.name for g in obj.vertex_groups]
            W = np.zeros((len(me.vertices), len(names)), dtype=np.float32)
            for v in me.vertices:
                for g in v.groups:
                    W[v.index, g.group] = g.weight
            self.names, self.W = names, W

    def cast_out(self, origin, d, maxd=60.0):
        """First hit casting from inside the body outwards."""
        hit = self.bvh.ray_cast(origin, d, maxd)
        return hit

    def cast_in(self, origin, d, start=80.0):
        """First hit coming from outside toward the origin."""
        o = origin + d * start
        return self.bvh.ray_cast(o, -d, start)

    def nearest(self, p):
        return self.bvh.find_nearest(p)

    def weights_at(self, p):
        """Barycentric skin weights of the nearest surface point."""
        loc, nrm, idx, dist = self.bvh.find_nearest(p)
        if idx is None:
            raise RuntimeError("weights_at: no surface near {}".format(tuple(p)))
        poly = self.polys[idx]
        tri = poly[:3]
        a, b, c = (self.verts[i] for i in tri)
        w = _bary(loc, a, b, c)
        acc = np.zeros(self.W.shape[1], dtype=np.float32)
        for wi, vi in zip(w, tri):
            acc += max(0.0, wi) * self.W[vi]
        return acc


def _bary(p, a, b, c):
    v0, v1, v2 = b - a, c - a, p - a
    d00, d01, d11 = v0.dot(v0), v0.dot(v1), v1.dot(v1)
    d20, d21 = v2.dot(v0), v2.dot(v1)
    den = d00 * d11 - d01 * d01
    if abs(den) < 1e-12:
        return (1.0, 0.0, 0.0)
    v = (d11 * d20 - d01 * d21) / den
    w = (d00 * d21 - d01 * d20) / den
    return (1.0 - v - w, v, w)


# ------------------------------------------------------------------ plates


def plate(name, proj, outline, onto, gap=0.6, thick=0.7, bulge=0.6, falloff=4.0, step=1.0, smooth=6,
          holes=(), outside_in=False, clearance=None, bevel=0.22, bevel_segs=2, keep_away=None, flat=0.0,
          max_ratio=1.6):
    """Builds one armour plate.

    proj       TorsoCyl / LimbCyl / Sphere
    outline    closed 2D polygon in the projection's domain
    onto       Surface to project on (the body, or another plate when outside_in=True)
    gap        clearance between the surface hit and the plate's inner face (cm)
    thick      plate thickness (cm), added outwards
    bulge      extra outward dome toward the middle (cm), reaching full height `falloff` cm inside the outline
    smooth     Laplacian smoothing passes (removes the mannequin's small surface detail)
    clearance  Surface the inner face must stay `gap` away from after smoothing (default: onto)
    flat       0..1 blends each point toward the plate's best-fit plane (1 = flat panel)
    """
    pts2, tris, boundary = triangulate(outline, step, holes)
    if not tris:
        raise RuntimeError("plate {}: empty triangulation".format(name))
    P = []
    N = []
    ok = []
    for (u, v) in pts2:
        o, d = proj.ray(u, v)
        hit = onto.cast_in(o, d) if outside_in else onto.cast_out(o, d)
        if hit[0] is None:
            P.append(o + d * 10.0)
            N.append(d.copy())
            ok.append(False)
        else:
            P.append(hit[0])
            n = hit[1] if hit[1].dot(d) > 0 else -hit[1]
            N.append((n * 0.5 + d * 0.5).normalized())
            ok.append(True)
    # rays that ran far past the typical hit (escaped to another limb) count as misses
    dists = sorted((P[i] - proj.ray(*pts2[i])[0]).length for i in range(len(P)) if ok[i])
    if dists:
        med = dists[len(dists) // 2]
        for i in range(len(P)):
            if ok[i] and (P[i] - proj.ray(*pts2[i])[0]).length > med * max_ratio + 1.5:
                ok[i] = False
    misses = ok.count(False)
    if misses > 0.25 * len(ok):
        raise RuntimeError("plate {}: {} of {} rays missed the surface (wrong projection axis?)".format(name, misses, len(ok)))
    # fill misses from neighbours
    nbr = [set() for _ in pts2]
    for a, b, c in tris:
        nbr[a].update((b, c))
        nbr[b].update((a, c))
        nbr[c].update((a, b))
    for _ in range(20):
        changed = False
        for i, good in enumerate(ok):
            if not good:
                gs = [j for j in nbr[i] if ok[j]]
                if gs:
                    P[i] = sum((P[j] for j in gs), Vector()) / len(gs)
                    N[i] = sum((N[j] for j in gs), Vector()).normalized()
                    ok[i] = True
                    changed = True
        if not changed:
            break
    # distance to the outline -> dome profile
    a2 = np.array(pts2)
    dist = poly_dist(a2[:, 0], a2[:, 1], resample(outline, step * 0.5))
    for h in holes:
        dist = np.minimum(dist, poly_dist(a2[:, 0], a2[:, 1], resample(h, step * 0.5)))
    f = np.clip(dist / max(falloff, 1e-3), 0, 1)
    f = f * f * (3 - 2 * f)
    pos = [P[i] + N[i] * (gap + bulge * f[i]) for i in range(len(P))]
    # smoothing: interior points move to the neighbour average, the boundary along itself
    for _ in range(smooth):
        new = []
        for i, p in enumerate(pos):
            ns = nbr[i]
            if not ns:
                new.append(p)
                continue
            if boundary[i]:
                bs = [j for j in ns if boundary[j]]
                avg = sum((pos[j] for j in bs), Vector()) / len(bs) if bs else p
                new.append(p.lerp(avg, 0.35))
            else:
                avg = sum((pos[j] for j in ns), Vector()) / len(ns)
                new.append(p.lerp(avg, 0.6))
        pos = new
    if flat > 0:
        c = sum(pos, Vector()) / len(pos)
        A = np.array([tuple(p - c) for p in pos])
        _, _, vt = np.linalg.svd(A, full_matrices=False)
        n = Vector(vt[2])
        pos = [p - n * (n.dot(p - c)) * flat for p in pos]
    # keep the inner face clear of the surface
    clr = clearance or (None if (outside_in or not isinstance(onto, Surface)) else onto)
    if clr is not None:
        for _ in range(3):
            for i, p in enumerate(pos):
                loc, nrm, idx, dd = clr.nearest(p)
                if loc is None:
                    continue
                want = gap * 0.85
                if dd < want:
                    dirv = (p - loc)
                    if dirv.length < 1e-6:
                        dirv = N[i]
                    pos[i] = loc + dirv.normalized() * want
    if keep_away is not None:
        for i, p in enumerate(pos):
            loc, nrm, idx, dd = keep_away.nearest(p)
            if loc is not None and dd < gap * 0.85:
                pos[i] = loc + (p - loc).normalized() * gap * 0.85
    # orient faces outward (normal along the cast direction)
    faces = []
    for a, b, c in tris:
        fn = (pos[b] - pos[a]).cross(pos[c] - pos[a])
        out = N[a] + N[b] + N[c]
        faces.append((a, b, c) if fn.dot(out) > 0 else (a, c, b))
    obj = mesh_object(name, pos, faces)
    shade_smooth(obj)
    finish_shell(obj, thick, bevel, bevel_segs)
    bad = [v.index for v in obj.data.vertices if not all(math.isfinite(c) and abs(c) < 1e4 for c in v.co)]
    if bad:
        raise RuntimeError("plate {}: {} broken vertices of {} (misses before fill {})".format(name, len(bad), len(obj.data.vertices), misses))
    if misses:
        print("NEXUS_BLENDER note: plate {} filled {} missed rays of {}".format(name, misses, len(ok)), flush=True)
    return obj


def finish_shell(obj, thick, bevel=0.22, segs=2, angle=35.0):
    """Thickness outwards with a closed rim, bevelled rim edges, weighted normals."""
    if thick > 0:
        m = obj.modifiers.new("solid", "SOLIDIFY")
        m.thickness = thick
        m.offset = 1.0
        m.use_rim = True
        m.use_even_offset = True
        m.use_quality_normals = True
    if bevel > 0:
        b = obj.modifiers.new("bevel", "BEVEL")
        b.width = bevel
        b.segments = segs
        b.limit_method = "ANGLE"
        b.angle_limit = math.radians(angle)
        b.harden_normals = True
        b.miter_outer = "MITER_ARC"
    w = obj.modifiers.new("wn", "WEIGHTED_NORMAL")
    w.keep_sharp = True
    w.weight = 50
    apply_modifiers(obj)
    shade_smooth(obj)
    return obj


def ribbon(name, proj, line, width, onto, lift=0.03, thick=0.25, spacing=0.8, closed=False, bevel=0.06, max_ratio=4.0):
    """Low-poly strip (energy line, groove, trim) lying on `onto` (cast from outside in): two rows of points across
    the line, every `spacing` domain units along it, lifted by `lift` and thickened by `thick`."""
    pts = resample(line, spacing, closed)
    n = len(pts)
    rows = []
    for i in range(n):
        if closed:
            a, b = Vector(pts[i - 1]), Vector(pts[(i + 1) % n])
        else:
            a, b = Vector(pts[max(i - 1, 0)]), Vector(pts[min(i + 1, n - 1)])
        t = (b - a).normalized()
        nrm = Vector((-t.y, t.x)) * (width * 0.5)
        row = []
        for q in (Vector(pts[i]) + nrm, Vector(pts[i]) - nrm):
            o, d = proj.ray(q.x, q.y)
            hit = onto.cast_in(o, d)
            if hit[0] is None:
                hit = onto.cast_out(o, d)
            if hit[0] is None:
                row.append(None)
                continue
            nn = hit[1] if hit[1].dot(d) > 0 else -hit[1]
            row.append(hit[0] + nn * lift)
        rows.append(row)
    # drop samples that missed
    keep = [r for r in rows if r[0] is not None and r[1] is not None]
    if len(keep) < 2:
        raise RuntimeError("ribbon {}: projection missed".format(name))
    verts = [p for r in keep for p in r]
    m = len(keep)
    faces = [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(m - 1)]
    if closed:
        faces.append((2 * (m - 1), 2 * (m - 1) + 1, 1, 0))
    obj = mesh_object(name, verts, faces)
    # orient outward: the face normal should point away from the cast origin
    me = obj.data
    o0, d0 = proj.ray(*pts[0])
    if me.polygons and me.polygons[0].normal.dot(d0) < 0:
        me.flip_normals()
    shade_smooth(obj)
    finish_shell(obj, thick, bevel, 1)
    return obj


def deg(cm, radius):
    """Angular step (deg) giving about `cm` spacing on a sphere of `radius`."""
    return math.degrees(cm / radius)


# ------------------------------------------------------------------ solid primitives (hard-surface parts)


def prism(name, poly, axis="X", lo=-1.0, hi=1.0):
    """Closed prism: a 2D polygon extruded along an axis. poly is in the plane of the other two axes, in order
    (X: (y, z), Y: (x, z), Z: (x, y))."""
    n = len(poly)
    verts = []
    for d in (lo, hi):
        for (a, b) in poly:
            if axis == "X":
                verts.append((d, a, b))
            elif axis == "Y":
                verts.append((a, d, b))
            else:
                verts.append((a, b, d))
    faces = [tuple(range(n))[::-1], tuple(range(n, 2 * n))]
    for i in range(n):
        j = (i + 1) % n
        faces.append((i, j, n + j, n + i))
    obj = mesh_object(name, verts, faces)
    _fix_normals(obj)
    return obj


def _fix_normals(obj):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()


def boolean(obj, other, op="INTERSECT", solver="EXACT", keep_other=False):
    m = obj.modifiers.new("bool", "BOOLEAN")
    m.operation = op
    m.solver = solver
    m.object = other
    apply_modifiers(obj)
    if not keep_other:
        delete(other)
    return obj


def profile_solid(name, side, front, top=None, center=(0, 0, 0), span=60.0):
    """Hard-surface volume from orthographic silhouettes (the concept-art 'two-view intersection'):
    side  = polygon in (y, z) seen from the character's side,
    front = polygon in (x, z) seen from the front,
    top   = optional polygon in (x, y). Coordinates are relative to `center`."""
    s = prism(name, side, "X", -span, span)
    f = prism(name + "_f", front, "Y", -span, span)
    boolean(s, f, "INTERSECT")
    if top:
        t = prism(name + "_t", top, "Z", -span, span)
        boolean(s, t, "INTERSECT")
    s.location = Vector(center)
    bpy.context.view_layer.update()
    bake_transform(s)
    return s


def box(name, size, center=(0, 0, 0), rot=None):
    sx, sy, sz = (s * 0.5 for s in size)
    verts = [(-sx, -sy, -sz), (sx, -sy, -sz), (sx, sy, -sz), (-sx, sy, -sz), (-sx, -sy, sz), (sx, -sy, sz), (sx, sy, sz), (-sx, sy, sz)]
    faces = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
    obj = mesh_object(name, verts, faces)
    M = Matrix.Translation(Vector(center))
    if rot is not None:
        M = M @ rot.to_4x4()
    obj.data.transform(M)
    return obj


def cylinder(name, r, h, segs=24, center=(0, 0, 0), axis=(0, 0, 1), r_top=None, caps=True):
    """Cylinder (or cone frustum) centred at `center` along `axis`."""
    rt = r if r_top is None else r_top
    verts = []
    for z, rr in ((-h * 0.5, r), (h * 0.5, rt)):
        for i in range(segs):
            a = 2 * math.pi * i / segs
            verts.append((rr * math.cos(a), rr * math.sin(a), z))
    faces = []
    for i in range(segs):
        j = (i + 1) % segs
        faces.append((i, j, segs + j, segs + i))
    if caps:
        faces.append(tuple(range(segs))[::-1])
        faces.append(tuple(range(segs, 2 * segs)))
    obj = mesh_object(name, verts, faces)
    obj.data.transform(frame_matrix(center, axis))
    return obj


def frame_matrix(center, axis, ref=(0, -1, 0)):
    """Matrix taking local +Z to `axis` at `center` (local +Y toward `ref` as far as possible)."""
    z = Vector(axis).normalized()
    r = Vector(ref)
    if abs(r.normalized().dot(z)) > 0.95:
        r = Vector((1, 0, 0)) if abs(z.x) < 0.9 else Vector((0, 0, 1))
    x = r.cross(z).normalized()
    y = z.cross(x).normalized()
    M = Matrix((x, y, z)).transposed().to_4x4()
    M.translation = Vector(center)
    return M


def bake_transform(obj):
    obj.data.transform(obj.matrix_world)
    obj.matrix_world = Matrix.Identity(4)


def bevel_part(obj, width=0.3, segs=2, angle=35.0, harden=True):
    b = obj.modifiers.new("bevel", "BEVEL")
    b.width = width
    b.segments = segs
    b.limit_method = "ANGLE"
    b.angle_limit = math.radians(angle)
    b.harden_normals = harden
    b.miter_outer = "MITER_ARC"
    w = obj.modifiers.new("wn", "WEIGHTED_NORMAL")
    w.keep_sharp = True
    w.weight = 50
    apply_modifiers(obj)
    shade_smooth(obj)
    return obj


def subdivide_smooth(obj, levels=1):
    m = obj.modifiers.new("sub", "SUBSURF")
    m.levels = levels
    m.render_levels = levels
    apply_modifiers(obj)
    return obj


def join(objs, name=None):
    objs = [o for o in objs if o is not None]
    if not objs:
        return None
    set_active(objs[0])
    for o in objs[1:]:
        o.select_set(True)
    bpy.ops.object.join()
    out = bpy.context.view_layer.objects.active
    if name:
        out.name = name
        out.data.name = name
    return out


def mirror_x(obj, name=None):
    """Copy mirrored across the character's centre plane (left <-> right)."""
    me = obj.data.copy()
    me.transform(Matrix.Scale(-1, 4, Vector((1, 0, 0))))
    me.flip_normals()
    o = link(bpy.data.objects.new(name or obj.name + "_R", me))
    for k, v in obj.items():
        o[k] = v
    return o


# ------------------------------------------------------------------ materials and weights


def assign(obj, mat):
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    for p in obj.data.polygons:
        p.material_index = 0
    return obj


def tag(obj, **kw):
    """Records skinning instructions on the object (read by skin_parts)."""
    for k, v in kw.items():
        obj[k] = v
    return obj


def skin_parts(parts, body_surface, smooth_iters=8, max_infl=4):
    """Weights for each part from custom properties:
       rigid = "bone" or "bone:w,bone2:w"  -> same weights on every vertex
       (none)                              -> transferred from the body surface, then smoothed over the part
       rigid_avg = 1                       -> transferred, then averaged over the whole part (moves as one piece)"""
    for obj in parts:
        me = obj.data
        nv = len(me.vertices)
        rigid = obj.get("rigid")
        if rigid:
            spec = {}
            for item in str(rigid).split(","):
                if ":" in item:
                    b, w = item.split(":")
                    spec[b.strip()] = float(w)
                else:
                    spec[item.strip()] = 1.0
            tot = sum(spec.values())
            for b, w in spec.items():
                g = obj.vertex_groups.get(b) or obj.vertex_groups.new(name=b)
                g.add(range(nv), w / tot, "REPLACE")
            continue
        S = body_surface
        far = [v.index for v in me.vertices if not all(abs(c) < 1e4 for c in v.co)]
        if far:
            raise RuntimeError("part {}: {} broken vertices of {}, first {}".format(obj.name, len(far), nv, tuple(me.vertices[far[0]].co)))
        W = np.array([S.weights_at(obj.matrix_world @ v.co) for v in me.vertices], dtype=np.float32)
        if obj.get("rigid_avg"):
            W[:] = W.mean(axis=0)
        else:
            nbr = [[] for _ in range(nv)]
            for e in me.edges:
                a, b = e.vertices
                nbr[a].append(b)
                nbr[b].append(a)
            for _ in range(smooth_iters):
                W2 = W.copy()
                for i in range(nv):
                    if nbr[i]:
                        W2[i] = 0.5 * W[i] + 0.5 * W[nbr[i]].mean(axis=0)
                W = W2
        # keep the strongest influences, renormalise
        idx = np.argsort(-W, axis=1)[:, :max_infl]
        Wk = np.take_along_axis(W, idx, axis=1)
        Wk = Wk / np.maximum(Wk.sum(axis=1, keepdims=True), 1e-6)
        for i in range(nv):
            for k in range(max_infl):
                w = float(Wk[i, k])
                if w < 0.01:
                    continue
                bname = S.names[idx[i, k]]
                g = obj.vertex_groups.get(bname) or obj.vertex_groups.new(name=bname)
                g.add([i], w, "REPLACE")


def bone_frame(arm, name):
    b = arm.data.bones[name]
    return b.head_local.copy(), b.matrix_local.copy()


def joint(arm, name):
    return arm.data.bones[name].head_local.copy()
