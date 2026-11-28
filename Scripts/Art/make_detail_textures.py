"""Draws the NEXUS tileable detail textures into SourceArt/Textures/. They tile on characters and on the environment
kit, so every map wraps seamlessly: its right edge continues into its left edge and its top into its bottom.

  T_Detail_ArmorPanel_N.png    1024 px  tangent normal: hard-surface armour panelling (seams, insets, bolts, vents)
  T_Detail_Fabric_N.png         512 px  tangent normal: rip-stop technical fabric (2/2 twill on an 8 px thread pitch,
                                         rip-stop grid every 8 threads = 64 px)
  T_Detail_BrushedMetal_N.png   512 px  tangent normal: fine brushed streaks (along X) and a few broad, soft dents
  T_Detail_Concrete_N.png      1024 px  tangent normal: weathered concrete / composite floor (pores, cracks, spalls)
  T_Detail_Masks.png           1024 px  packed linear masks: R roughness grunge (mean 0.5), G scratches and chips,
                                         B soft dirt / cavity accumulation

Method. Every map is a field on a torus:
  * noise is white noise shaped in the frequency domain (rfft2, filter, irfft2), which is periodic by construction;
    band-pass, power-law (fBm-like) and anisotropic (brushed, streaked) noise only differ in the filter
  * blurs are Gaussian filters applied in the frequency domain, so they wrap around the edges
  * shapes (panel seams, insets, bolts, vent slots, scratches, chips) are drawn from wrapped coordinates: a shape that
    crosses an edge continues on the opposite edge
  * cracks and pores use periodic jittered-grid Worley (cellular) noise whose cell grid divides the tile, sampled
    through a periodic domain warp
Normal maps come from a height field measured in output pixels: central differences with np.roll (which wraps), then
n = normalize(-k * dh/dx, -k * dh/dy, 1), where y runs down the image. That sign gives DirectX-style maps (green = -Y:
green is bright on faces that point toward the bottom of the image), which is Unreal's convention, so do not tick
"Flip Green Channel" on import. The armour, fabric and concrete maps have hard edges, so they are computed at 2x or 4x
and their normals are box-averaged and renormalised to the output size. Normals are stored as round((n*0.5+0.5)*255)
in 8-bit RGB; a flat texel is (128, 128, 255) and z > 0 always.

Mip and tiling rules the maps follow (they are sampled at a distance and tiled many times):
  * no relief finer than the output pixel grid: noise bands stop at 2-3 output px, and the concrete and fabric height
    fields are low-passed to the output Nyquist rate before the normals are taken, so the 8-bit normals stay
    integrable (curl-free) instead of sparkling
  * the fabric weave is coarse enough (8 px threads, 32 px twill repeat, 64 px rip-stop) that the twill ribs and the
    grid survive into mip 2, where the suit fabric is seen from a few metres
  * almost no slope at wavelengths of 256 px or more, so a tiled surface shows no tile-sized blotch grid
  * the armour layout has no continuous full-width seam and no single large feature that marks the tile period

UE import: the four normal maps with Compression Settings = Normalmap (sRGB off); T_Detail_Masks with Compression
Settings = Masks (sRGB off).

  python -I Scripts/Art/make_detail_textures.py <project dir> [--only armor fabric metal concrete masks]

Needs numpy and Pillow. Deterministic: each map has its own fixed seed, so the same input always gives the same files.
"""
import argparse
import math
import os
import time
from collections import deque

import numpy as np
from PIL import Image

F32 = np.float32
CHUNK_ROWS = 256     # Worley noise is evaluated in row chunks to bound its temporaries


# ----------------------------------------------------------------------------------------------------------------------
# Periodic building blocks

def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def freqs(h, w):
    """Frequency grids (cycles per working pixel) laid out like np.fft.rfft2 of an h x w array"""
    fy = np.fft.fftfreq(h).astype(F32)[:, None]
    fx = np.fft.rfftfreq(w).astype(F32)[None, :]
    return fy, fx


def spectral(rng, n, amp):
    """n x n periodic noise: white noise shaped in the frequency domain by amp(fy, fx); zero mean, unit std"""
    white = rng.standard_normal((n, n), dtype=F32)
    fy, fx = freqs(n, n)
    out = np.fft.irfft2(np.fft.rfft2(white) * amp(fy, fx).astype(F32), s=(n, n)).astype(F32)
    out -= out.mean()
    sd = float(out.std())
    return out / sd if sd > 0 else out


def band(p_max, p_min, beta=1.0):
    """Filter for noise whose features run from p_max down to p_min working pixels; amplitude ~ f^-beta in the band"""
    f_lo, f_hi = 1.0 / p_max, 1.0 / p_min

    def amp(fy, fx):
        f = np.sqrt(fy * fy + fx * fx)
        r = (f / f_lo) ** 4
        return (r / (1.0 + r)) * np.exp(-(f / f_hi) ** 2) * np.power(np.maximum(f, f_lo * 0.5), -beta)
    return amp


def streaks(len_x, len_y):
    """Anisotropic Gaussian filter: correlation length len_x along X and len_y along Y (working pixels)"""
    def amp(fy, fx):
        return np.exp(-(fx * len_x) ** 2 - (fy * len_y) ** 2)
    return amp


def blur(img, sigma):
    """Wrap-around Gaussian blur (sigma in working pixels)"""
    n0, n1 = img.shape
    fy, fx = freqs(n0, n1)
    g = np.exp(-2.0 * math.pi ** 2 * sigma ** 2 * (fx * fx + fy * fy)).astype(F32)
    return np.fft.irfft2(np.fft.rfft2(img) * g, s=(n0, n1)).astype(F32)


def to01(x):
    lo, hi = float(x.min()), float(x.max())
    return (x - lo) / (hi - lo) if hi > lo else np.zeros_like(x)


def stamp(img, ss, cx, cy, rx, ry, fn, mode="add"):
    """Evaluates fn(dx, dy, ix) over a box of half-size (rx, ry) output px around (cx, cy), wrapped onto img.
    dx, dy are offsets from the centre in output px (a row and a column vector); ix indexes img (and any other field
    of the same size). The box must be smaller than the tile so that no texel is visited twice."""
    n0, n1 = img.shape
    xs = np.arange(int(math.floor((cx - rx) * ss)), int(math.ceil((cx + rx) * ss)))
    ys = np.arange(int(math.floor((cy - ry) * ss)), int(math.ceil((cy + ry) * ss)))
    dx = ((xs + 0.5) / ss - cx).astype(F32)[None, :]
    dy = ((ys + 0.5) / ss - cy).astype(F32)[:, None]
    ix = np.ix_(ys % n0, xs % n1)
    vals = np.broadcast_to(fn(dx, dy, ix), (len(ys), len(xs)))
    if mode == "add":
        img[ix] += vals
    elif mode == "max":
        img[ix] = np.maximum(img[ix], vals)
    else:
        img[ix] = vals


def polyline(img, ss, pts, profile, env=None):
    """Draws a wrapped polyline into img with max-blending. profile(d) maps the distance to the line (output px) to a
    value; env(t) scales it along the line, t = 0..1 from the first point to the last."""
    seg = [math.hypot(pts[k + 1][0] - pts[k][0], pts[k + 1][1] - pts[k][1]) for k in range(len(pts) - 1)]
    total = max(sum(seg), 1e-6)
    t0 = 0.0
    reach = 3.0
    for k in range(len(pts) - 1):
        (ax, ay), (bx, by) = pts[k], pts[k + 1]
        t1 = t0 + seg[k] / total
        abx, aby = bx - ax, by - ay
        l2 = max(abx * abx + aby * aby, 1e-6)
        ta, tb = t0, t1

        def fn(dx, dy, ix, ax=ax, ay=ay, abx=abx, aby=aby, l2=l2, ta=ta, tb=tb):
            # dx, dy are relative to the segment's box centre; shift them to be relative to its start
            px = dx + (abx * 0.5)
            py = dy + (aby * 0.5)
            s = np.clip((px * abx + py * aby) / l2, 0.0, 1.0)
            d = np.sqrt((px - s * abx) ** 2 + (py - s * aby) ** 2)
            v = profile(d)
            if env is not None:
                v = v * env(ta + s * (tb - ta))
            return v
        stamp(img, ss, ax + abx * 0.5, ay + aby * 0.5, abs(abx) * 0.5 + reach, abs(aby) * 0.5 + reach, fn, "max")
        t0 = t1


def worley(px, py, size, cells, pts):
    """Periodic jittered-grid Worley noise. px, py: sample positions in output px (any range, e.g. domain-warped);
    the size x size tile holds cells x cells square cells, one feature point each (pts: cells*cells x 2 in [0, 1)).
    Returns F1, F2 (output px) and the index of the nearest point. Evaluated in row chunks."""
    cell = size / cells
    f1 = np.empty(px.shape, F32)
    f2 = np.empty(px.shape, F32)
    nid = np.empty(px.shape, np.int32)
    for r0 in range(0, px.shape[0], CHUNK_ROWS):
        x = px[r0:r0 + CHUNK_ROWS] / cell
        y = py[r0:r0 + CHUNK_ROWS] / cell
        gx, gy = np.floor(x), np.floor(y)
        b1 = np.full(x.shape, np.inf, F32)
        b2 = np.full(x.shape, np.inf, F32)
        bi = np.zeros(x.shape, np.int32)
        for oy in (-1, 0, 1):
            for ox in (-1, 0, 1):
                cx, cy = gx + ox, gy + oy
                k = (np.mod(cy, cells) * cells + np.mod(cx, cells)).astype(np.int32)
                d = (cx + pts[k, 0] - x) ** 2 + (cy + pts[k, 1] - y) ** 2
                closer = d < b1
                b2 = np.where(closer, b1, np.minimum(b2, d))
                bi = np.where(closer, k, bi)
                b1 = np.where(closer, d, b1)
        f1[r0:r0 + CHUNK_ROWS] = np.sqrt(b1) * cell
        f2[r0:r0 + CHUNK_ROWS] = np.sqrt(b2) * cell
        nid[r0:r0 + CHUNK_ROWS] = bi
    return f1, f2, nid


def pixel_grid(size, ss):
    """Working-pixel centres in output px, as full 2D arrays (x, y)"""
    c = (np.arange(size * ss, dtype=F32) + 0.5) / ss
    return np.broadcast_to(c[None, :], (c.size, c.size)), np.broadcast_to(c[:, None], (c.size, c.size))


# ----------------------------------------------------------------------------------------------------------------------
# Normal maps

def height_to_normal(h, strength, ss):
    """DirectX (UE) tangent normals from a periodic height field in output px sampled at ss samples per output px"""
    k = strength * 0.5 * ss
    n = np.empty(h.shape + (3,), F32)
    n[..., 0] = -k * (np.roll(h, -1, 1) - np.roll(h, 1, 1))
    n[..., 1] = -k * (np.roll(h, -1, 0) - np.roll(h, 1, 0))    # DirectX: +G = toward the bottom of the image
    n[..., 2] = 1.0
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return n


def downsample_normals(n, ss):
    if ss == 1:
        return n
    s0, s1, _ = n.shape
    m = n.reshape(s0 // ss, ss, s1 // ss, ss, 3).mean(axis=(1, 3))
    return m / np.linalg.norm(m, axis=2, keepdims=True)


def save_normal(n, path):
    n = n.copy()
    n[..., 2] = np.maximum(n[..., 2], 1e-3)
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    rgb = np.clip(np.rint((n * 0.5 + 0.5) * 255.0), 0, 255).astype(np.uint8)
    Image.fromarray(rgb, "RGB").save(path, optimize=True)


def save_rgb01(rgb, path):
    Image.fromarray(np.clip(np.rint(rgb * 255.0), 0, 255).astype(np.uint8), "RGB").save(path, optimize=True)


# ----------------------------------------------------------------------------------------------------------------------
# T_Detail_ArmorPanel_N

CELL = 16            # the panel layout lives on a 16 px lattice
SEAM_MAIN = 2.5      # half-width (px) of the seams between panels: about 5 px wide
SEAM_SUB = 1.6       # half-width of seams that subdivide a panel into a group: about 3 px wide


def split_lengths(rng, total, choices, min_len):
    """Random lengths from choices that sum exactly to total; a remainder shorter than min_len joins the last one"""
    out = []
    while total - sum(out) > max(choices):
        out.append(int(rng.choice(choices)))
    rest = total - sum(out)
    if rest >= min_len or not out:
        out.append(rest)
    else:
        out[-1] += rest
    return out


def components(lab):
    """Connected regions (4-neighbour, wrapped) of equal labels. Returns the relabelled grid and, per region, its cells
    as unwrapped (row, col) coordinates (a region that crosses the tile edge keeps contiguous coordinates)."""
    g0, g1 = lab.shape
    out = np.full(lab.shape, -1, np.int32)
    regions = []
    for i0 in range(g0):
        for j0 in range(g1):
            if out[i0, j0] >= 0:
                continue
            k = len(regions)
            cells = [(i0, j0)]
            out[i0, j0] = k
            q = deque(cells)
            while q:
                i, j = q.popleft()
                for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    a, b = i + di, j + dj
                    if out[a % g0, b % g1] < 0 and lab[a % g0, b % g1] == lab[i0, j0]:
                        out[a % g0, b % g1] = k
                        cells.append((a, b))
                        q.append((a, b))
            regions.append(np.array(cells, np.int32))
    return out, regions


def clean_thin(lab, rounds=12):
    """Finds the cells that are not covered by a 3x3 block of their own region (slivers and arms narrower than 48 px
    left by cutting panels) and hands each connected patch of them, whole, to the neighbouring region it shares the
    longest border with, so the patch's straight edges stay straight"""
    g0, g1 = lab.shape
    for _ in range(rounds):
        full = np.ones(lab.shape, bool)          # the 3x3 block whose top-left cell is (i, j) is one region
        for di in range(3):
            for dj in range(3):
                full &= np.roll(lab, (-di, -dj), (0, 1)) == lab
        cov = np.zeros(lab.shape, bool)           # some such block contains (i, j)
        for di in range(3):
            for dj in range(3):
                cov |= np.roll(full, (di, dj), (0, 1))
        if cov.all():
            break
        new = lab.copy()
        seen = cov.copy()
        for i0, j0 in np.argwhere(~cov):
            if seen[i0, j0]:
                continue
            patch, q = [(i0, j0)], deque([(i0, j0)])
            seen[i0, j0] = True
            while q:
                i, j = q.popleft()
                for a, b in (((i + 1) % g0, j), ((i - 1) % g0, j), (i, (j + 1) % g1), (i, (j - 1) % g1)):
                    if not seen[a, b] and lab[a, b] == lab[i0, j0]:
                        seen[a, b] = True
                        patch.append((a, b))
                        q.append((a, b))
            votes = {}
            for i, j in patch:
                for a, b in (((i + 1) % g0, j), ((i - 1) % g0, j), (i, (j + 1) % g1), (i, (j - 1) % g1)):
                    v = int(lab[a, b])
                    if v != lab[i0, j0]:
                        votes[v] = votes.get(v, 0) + 1
            if votes:
                pick = max(sorted(votes), key=lambda v: votes[v])
                for i, j in patch:
                    new[i, j] = pick
        lab = new
    return lab


def largest_rect(cells):
    """Largest axis-aligned rectangle (in cells) inside a region given as unwrapped cell coordinates:
    returns (row0, col0, rows, cols)"""
    r0, c0 = cells.min(axis=0)
    hh, ww = cells.max(axis=0) - (r0, c0) + 1
    m = np.zeros((hh, ww), bool)
    m[cells[:, 0] - r0, cells[:, 1] - c0] = True
    best = (0, r0, c0, 1, 1)
    run = np.zeros(ww, np.int32)
    for i in range(hh):
        run = np.where(m[i], run + 1, 0)
        for j in range(ww):
            mh = 1 << 30
            for k in range(j, ww):
                mh = min(mh, int(run[k]))
                if mh == 0:
                    break
                area = mh * (k - j + 1)
                if area > best[0]:
                    best = (area, r0 + i - mh + 1, c0 + j, mh, k - j + 1)
    return best[1:]


def rect_pieces(cells, rect):
    """The cells of a region outside the rectangle rect = (row0, col0, rows, cols), as rectangles at least 3 cells on a
    side, or None when the rest is not made of such rectangles"""
    r0, c0, rr, cc = rect
    rest = {(int(i), int(j)) for i, j in cells if not (r0 <= i < r0 + rr and c0 <= j < c0 + cc)}
    out = []
    while rest:
        seed = min(rest)
        comp, q = {seed}, deque([seed])
        while q:
            i, j = q.popleft()
            for a, b in ((i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1)):
                if (a, b) in rest and (a, b) not in comp:
                    comp.add((a, b))
                    q.append((a, b))
        rest -= comp
        ii = [v[0] for v in comp]
        jj = [v[1] for v in comp]
        h_, w_ = max(ii) - min(ii) + 1, max(jj) - min(jj) + 1
        if len(comp) != h_ * w_ or min(h_, w_) < 3:
            return None
        out.append((min(ii), min(jj), h_, w_))
    return out


def straightest_seam(lab):
    """Longest straight seam run on any lattice line of the label grid, horizontal and vertical, as a fraction of the
    tile (wrapped)"""
    g = lab.shape[0]
    out = []
    for grid in (lab, lab.T):
        seam = grid != np.roll(grid, 1, 0)       # seam[i, j]: an edge between rows i-1 and i at column j
        best = 0
        for i in range(g):
            row = seam[i]
            if row.all():
                best = g
                break
            r = np.roll(row, -int(np.argmin(row)))
            run = 0
            for v in r:
                run = run + 1 if v else 0
                best = max(best, run)
        out.append(best / g)
    return out


def armor_layout(rng, size, tries=10):
    """Draws several candidate layouts and keeps the one whose longest straight seam (horizontal or vertical) is
    shortest, so no seam line runs across most of the tile and reveals its period"""
    best = None
    for _ in range(tries):
        cand = layout_candidate(np.random.default_rng(int(rng.integers(0, 2 ** 31))), size)
        h_run, v_run = straightest_seam(cand[0])
        span_frac = cand[4] / max(cand[3], 1)
        score = max(h_run, v_run) + 0.5 * abs(span_frac - 0.3)
        if best is None or score < best[0]:
            best = (score, cand, h_run, v_run)
    return best[1] + (best[2], best[3])


def layout_candidate(rng, size):
    """Panels on a 16 px lattice that partition the torus. Starts as staggered rows (brickwork with varied rows), then
    about 30% of the panels grow down through the next row (some only along part of their width, giving L shapes),
    some horizontal seams step up or down by 16-32 px, and some panels are split into groups by narrow seams (tall
    two-row panels most often, giving vertically stacked groups; L shapes into an L-shaped group). Returns the label
    grid (cells), the group of each label, one record per panel (dict: x, y, w, h in px of its largest rectangle,
    rect and span flags), the number of panels before grouping and how many of those span two rows."""
    g = size // CELL
    lab = np.full((g, g), -1, np.int32)
    rows = [v // CELL for v in split_lengths(rng, size, (112, 128, 160, 192, 224, 256), 112)]
    y = int(rng.integers(0, g))
    row_panels = []
    nxt = 0
    prev = None
    for rh in rows:
        widths = [v // CELL for v in split_lengths(rng, size, (96, 112, 144, 176, 208, 256, 320), 96)]
        starts = np.cumsum([0] + widths[:-1])
        best = None
        for _ in range(8):      # stagger: keep this row's vertical seams away from the previous row's
            x = int(rng.integers(0, g))
            score = 0 if prev is None else min(abs((b - p + g // 2) % g - g // 2) for b in (x + starts) % g for p in prev)
            if best is None or score > best[0]:
                best = (score, x)
        x = best[1]
        prev = (x + starts) % g
        cur = []
        for wd in widths:
            lab[np.ix_(np.arange(y, y + rh) % g, np.arange(x, x + wd) % g)] = nxt
            cur.append((nxt, x, wd))
            nxt += 1
            x += wd
        row_panels.append((y, rh, cur))
        y += rh

    def boundaries(row_y):
        line = lab[row_y % g]
        return [j for j in range(g) if line[j] != line[j - 1]]

    def snap(e, bnds):
        best = None
        for b in bnds:
            d = (b - e + g // 2) % g - g // 2
            if abs(d) <= 3 and (best is None or abs(d) < abs(best)):
                best = d
        return e + (best if best is not None else 0)

    touched, spanners = set(), set()
    nrows = len(row_panels)

    def move_edge(pid, y0, rh, old_e, new_e, left):
        """Moves pid's left or right edge within its own row from column old_e to new_e (the neighbour on that side
        gives or takes the columns), so that a panel growing into the next row keeps straight sides. Returns False,
        changing nothing, when the neighbour is not a plain panel of this row."""
        if new_e == old_e:
            return True
        rows_ = np.arange(y0, y0 + rh) % g
        cols = np.arange(min(old_e, new_e), max(old_e, new_e)) % g
        grows = (new_e < old_e) if left else (new_e > old_e)
        nb_col = cols if grows else np.array([(old_e - 1) % g if left else old_e % g])
        nb = set(int(v) for v in np.unique(lab[np.ix_(rows_, nb_col)]))
        if len(nb) != 1 or nb & (spanners | {pid}):
            return False
        n_id = nb.pop()
        lab[np.ix_(rows_, cols)] = pid if grows else n_id
        touched.add(n_id)
        return True

    # Two-row panels: about 30% of the panels grow down through the next row over their whole width or part of it
    # (an L shape). A panel that has been cut by one of them does not grow itself. Outer edges snap to the seams of
    # the next row when they are within 48 px, and the panel's upper part is widened or narrowed to match.
    cands = [(r, pid, x0, wd) for r, (y0, rh, cur) in enumerate(row_panels) for pid, x0, wd in cur]
    target = int(round(0.3 * len(cands)))
    for idx in rng.permutation(len(cands)):
        r, pid, x0, wd = cands[int(idx)]
        if len(spanners) >= target or pid in touched:
            continue
        y0, rh = row_panels[r][0], row_panels[r][1]
        y1, rh1, _ = row_panels[(r + 1) % nrows]
        bnds = boundaries(y1)
        mode = rng.random()
        a, b = snap(x0, bnds), snap(x0 + wd, bnds)
        outer_l = outer_r = True
        if mode >= 0.6:                         # L shape: grows down along its left or right part only
            inner = snap(x0 + int(round(wd * rng.uniform(0.4, 0.6))), bnds)
            if inner - a >= 4 and b - inner >= 4:
                if mode < 0.8:
                    b, outer_r = inner, False
                else:
                    a, outer_l = inner, False
        if b - a < 4:
            continue
        cols = np.arange(a, b) % g
        below = set(int(v) for v in np.unique(lab[np.ix_(np.arange(y1, y1 + rh1) % g, cols)]))
        if below & (spanners | {pid}):
            continue
        saved = lab.copy()
        if not ((not outer_l or move_edge(pid, y0, rh, x0, a, True)) and
                (not outer_r or move_edge(pid, y0, rh, x0 + wd, b, False))):
            lab[:] = saved
            continue
        lab[np.ix_(np.arange(y1, y1 + rh1) % g, cols)] = pid
        spanners.add(pid)
        touched.add(pid)
        touched |= below
    # Stepped seams: panels move their top edge up or down by one or two cells (16-32 px) over their own width, so no
    # horizontal seam runs straight across the tile. Each panel steps at most once, and the panels on both sides of
    # the moved edge keep at least 5 cells (80 px) of height in every column.
    stepped = set()

    def run_len(col, start, step, label):
        k = 0
        while k < g and lab[(start + step * k) % g, col] == label:
            k += 1
        return k

    def try_step(pid, y0):
        """Moves pid's top edge (at row y0, over the columns where pid has it) up or down by one or two cells"""
        if pid in stepped:
            return False
        top = (lab[y0 % g] == pid) & (lab[(y0 - 1) % g] != pid)
        if not top.any() or top.all() or int(np.sum(top & ~np.roll(top, 1))) != 1:
            return False
        cols = np.nonzero(top)[0]
        for delta in rng.permutation((-2, -1, 1, 2)):
            delta = int(delta)
            if all(run_len(j, y0 - 1, -1, lab[(y0 - 1) % g, j]) - max(-delta, 0) >= 5 and
                   run_len(j, y0, 1, pid) - max(delta, 0) >= 5 for j in cols):
                for j in cols:
                    if delta < 0:
                        lab[np.arange(y0 + delta, y0) % g, j] = pid
                    else:
                        lab[np.arange(y0, y0 + delta) % g, j] = lab[(y0 - 1) % g, j]
                stepped.add(pid)
                return True
        return False

    for r, (y0, rh, cur) in enumerate(row_panels):
        for pid, x0, wd in cur:
            if rng.random() < 0.4:
                try_step(pid, y0)

    # A row edge that still runs straight for more than ~45% of the tile gets more steps inside that run
    def longest_run(seam):
        if seam.all():
            return 0, g
        best, j0 = (0, 0), int(np.argmin(seam))
        k = 0
        while k < g:
            if seam[(j0 + k) % g]:
                s0 = k
                while k < g and seam[(j0 + k) % g]:
                    k += 1
                best = max(best, (k - s0, j0 + s0))
            k += 1
        return best[1], best[0]

    for r, (y0, rh, cur) in enumerate(row_panels):
        for _ in range(8):
            start, length = longest_run(lab[(y0 - 1) % g] != lab[y0 % g])
            if length <= int(0.45 * g):
                break
            inside = sorted(set(int(lab[y0 % g, (start + k) % g]) for k in range(2, length - 2)))
            if not any(try_step(int(pid), y0) for pid in rng.permutation(inside)):
                break

    lab = clean_thin(lab)
    orig = lab
    lab, regions = components(lab)
    spans = set(k for k, cells in enumerate(regions) if int(orig[cells[0, 0] % g, cells[0, 1] % g]) in spanners)

    # Groups: split some rectangular panels with narrow seams. Tall panels are stacked into 2-3 pieces more often.
    group = {}
    panels = []
    nxt = len(regions)

    def emit(r0, c0, rr, cc, grp, span):
        nonlocal nxt
        lab[np.ix_(np.arange(r0, r0 + rr) % g, np.arange(c0, c0 + cc) % g)] = nxt
        group[nxt] = grp
        panels.append(dict(x=c0 * CELL, y=r0 * CELL, w=cc * CELL, h=rr * CELL, rect=True, span=span))
        nxt += 1

    def subdivide(r0, c0, rr, cc, grp, span, depth=0):
        if depth < 2:
            p_v = 0.65 if rr >= 16 else 0.4
            if rr >= 11 and rng.random() < p_v:
                parts = 3 if rr >= 20 and rng.random() < 0.5 else 2
                cuts = sorted(int(v) for v in rng.choice(np.arange(4, rr - 3), parts - 1, replace=False))
                if all(b - a >= 4 for a, b in zip([0] + cuts, cuts + [rr])):
                    for a, b in zip([0] + cuts, cuts + [rr]):
                        subdivide(r0 + a, c0, b - a, cc, grp, span, depth + 1)
                    return
            if cc >= 16 and rng.random() < 0.45:
                cut = int(np.clip(round(cc * rng.uniform(0.3, 0.7)), 5, cc - 5))
                subdivide(r0, c0, rr, cut, grp, span, depth + 1)
                subdivide(r0, c0 + cut, rr, cc - cut, grp, span, depth + 1)
                return
        emit(r0, c0, rr, cc, grp, span)

    for k, cells in enumerate(regions):
        r0, c0 = cells.min(axis=0)
        rr, cc = cells.max(axis=0) - (r0, c0) + 1
        if len(cells) == rr * cc:
            subdivide(int(r0), int(c0), int(rr), int(cc), k, k in spans)
        else:   # L-shaped or stepped
            lr0, lc0, lrr, lcc = largest_rect(cells)
            pieces = rect_pieces(cells, (lr0, lc0, lrr, lcc))
            if pieces is not None and rng.random() < 0.55:
                # an L-shaped group: its largest rectangle and the rectangular rest, split by narrow seams
                for pr0, pc0, prr, pcc in [(lr0, lc0, lrr, lcc)] + pieces:
                    emit(int(pr0), int(pc0), int(prr), int(pcc), k, k in spans)
            else:   # one panel; features use its largest rectangle
                lab[cells[:, 0] % g, cells[:, 1] % g] = nxt
                group[nxt] = k
                panels.append(dict(x=int(lc0) * CELL, y=int(lr0) * CELL, w=int(lcc) * CELL, h=int(lrr) * CELL,
                                   rect=False, span=k in spans))
                nxt += 1
    return lab, group, panels, len(regions), len(spans)


def draw_seams(d, ss, lab, group):
    """Max-blends the groove depth of every lattice edge between two different panels into d: wide seams between
    groups, narrow seams inside a group. Runs are drawn as capsules, so the union is exact at joints and corners."""
    g = lab.shape[0]

    def run_segments(diff, hw_of):
        segs = []
        for i in range(g):
            j = 0
            while j < g:
                if not diff[i, j]:
                    j += 1
                    continue
                hw = hw_of(i, j)
                k = j
                while k < g and diff[i, k] and hw_of(i, k) == hw and k - j < 16:
                    k += 1
                segs.append((i, j, k, hw))
                j = k
        return segs

    up = np.roll(lab, 1, 0)              # cell above
    left = np.roll(lab, 1, 1)            # cell to the left
    hseg = run_segments(up != lab, lambda i, j: SEAM_SUB if group[int(up[i, j])] == group[int(lab[i, j])] else SEAM_MAIN)
    labt, leftt = lab.T, left.T
    vseg = run_segments(leftt != labt,
                        lambda i, j: SEAM_SUB if group[int(leftt[i, j])] == group[int(labt[i, j])] else SEAM_MAIN)
    for horizontal, segs in ((True, hseg), (False, vseg)):
        for i, j, k, hw in segs:
            a, b, c = j * CELL, k * CELL, i * CELL            # run from a to b along the edge line at c
            mid, half = (a + b) * 0.5, (b - a) * 0.5

            def fn(dx, dy, ix, half=half, hw=hw, horizontal=horizontal):
                along, across = (dx, dy) if horizontal else (dy, dx)
                dd = np.sqrt(np.maximum(np.abs(along) - half, 0.0) ** 2 + across * across)
                return groove(dd, hw)
            if horizontal:
                stamp(d, ss, mid, c, half + hw + 1, hw + 1, fn, "max")
            else:
                stamp(d, ss, c, mid, hw + 1, half + hw + 1, fn, "max")


def groove(d, hw):
    """Bevelled seam profile (depth >= 0) at distance d from the seam centre line: flat bottom, smooth bevel, soft lip"""
    return (0.8 * hw) * (1.0 - smoothstep(0.3 * hw, hw, d))


def chamfer_box(dx, dy, a, b, c):
    """Signed distance (negative inside) to a box of half-size a x b with 45-degree corner chamfers of size c"""
    qx, qy = np.abs(dx), np.abs(dy)
    return np.maximum(np.maximum(qx - a, qy - b), (qx + qy - (a + b - c)) * (1.0 / math.sqrt(2.0)))


def add_inset(h, ss, cx, cy, a, b, c, kind):
    """recess: a soft-floored pocket; raise: a plate with a crisp 1.5 px 45-degree top bevel and a thin parting line
    around its foot, so raised and recessed insets read differently; outline: an engraved line"""
    if kind == "recess":
        fn = lambda dx, dy, ix: -1.0 * (1.0 - smoothstep(-2.0, 0.0, chamfer_box(dx, dy, a, b, c)))
    elif kind == "raise":
        def fn(dx, dy, ix):
            d = chamfer_box(dx, dy, a, b, c)
            plate = 1.1 * np.clip(-d / 1.5, 0.0, 1.0)               # flat top, linear bevel 1.5 px wide
            return plate - 0.35 * np.exp(-((d - 0.7) / 0.6) ** 2)   # parting line at the foot of the bevel
    else:   # engraved outline
        fn = lambda dx, dy, ix: -groove(np.abs(chamfer_box(dx, dy, a, b, c)), 1.3)
    stamp(h, ss, cx, cy, a + 3, b + 3, fn)


def add_capsule(h, ss, cx, cy, half, r, ang, depth, bw=1.4):
    """Recessed capsule slot (half-length half, radius r) at angle ang"""
    ca, sa = math.cos(ang), math.sin(ang)

    def fn(dx, dy, ix):
        along = dx * ca + dy * sa
        side = -dx * sa + dy * ca
        d = np.sqrt(np.maximum(np.abs(along) - half, 0.0) ** 2 + side * side) - r
        return -depth * (1.0 - smoothstep(-bw, 0.0, d))
    stamp(h, ss, cx, cy, half * abs(ca) + r + 2, half * abs(sa) + r + 2, fn)


def add_vent(h, ss, rng, cx, cy, max_w, max_h, variant):
    """One of four vent styles, sized at random within max_w x max_h px (centre cx, cy):
    slots: parallel capsule slots in a recessed frame; grille: two or three columns of short slots; perf: a grid of
    round holes on a raised plate; louvre: slanted slits in an engraved outline"""
    if variant == "slots":
        horizontal = rng.random() < 0.5
        along_max, across_max = (max_w, max_h) if horizontal else (max_h, max_w)
        slot_len = float(min(along_max - 20, rng.uniform(44, 110)))
        pitch = float(rng.uniform(9, 12))
        n_slots = int(np.clip((across_max - 24) // pitch, 2, int(rng.integers(3, 8))))
        across = (n_slots - 1) * pitch
        fa, fb = slot_len * 0.5 + 7, across * 0.5 + 3 + 7
        add_inset(h, ss, cx, cy, *((fa, fb) if horizontal else (fb, fa)), 4.0, "recess")
        for k in range(n_slots):
            off = -across * 0.5 + k * pitch
            add_capsule(h, ss, cx if horizontal else cx + off, cy + off if horizontal else cy, slot_len * 0.5 - 3,
                        2.8, 0.0 if horizontal else math.pi / 2, 2.2)
    elif variant == "grille":
        cols = 2 if max_w < 150 or rng.random() < 0.5 else 3
        slot_len = float(rng.uniform(24, 40))
        pitch = float(rng.uniform(8, 10))
        n_rows = int(np.clip((max_h - 26) // pitch, 2, int(rng.integers(4, 10))))
        gap = 8.0
        tw = cols * slot_len + (cols - 1) * gap
        th = (n_rows - 1) * pitch
        add_inset(h, ss, cx, cy, tw * 0.5 + 6, th * 0.5 + 2.5 + 6, 4.0, "recess")
        for cidx in range(cols):
            sx = cx - tw * 0.5 + slot_len * 0.5 + cidx * (slot_len + gap)
            for k in range(n_rows):
                add_capsule(h, ss, sx, cy - th * 0.5 + k * pitch, slot_len * 0.5 - 2.5, 2.4, 0.0, 2.0)
    elif variant == "perf":
        pitch = float(rng.uniform(7.5, 9.5))
        nx_ = int(np.clip((max_w - 24) // pitch, 3, int(rng.integers(5, 12))))
        ny_ = int(np.clip((max_h - 24) // pitch, 2, int(rng.integers(3, 8))))
        tw, th = (nx_ - 1) * pitch, (ny_ - 1) * pitch
        add_inset(h, ss, cx, cy, tw * 0.5 + 7, th * 0.5 + 7, 3.0, "raise")
        for a in range(nx_):
            for b in range(ny_):
                add_capsule(h, ss, cx - tw * 0.5 + a * pitch, cy - th * 0.5 + b * pitch, 0.0, 2.2, 0.0, 1.8, 1.2)
    else:   # louvre
        n_sl = int(rng.integers(4, 9))
        pitch = float(rng.uniform(9, 12))
        slot_len = float(rng.uniform(28, 46))
        ang = math.radians(float(rng.choice((-1, 1))) * float(rng.uniform(30, 45)))
        tw = (n_sl - 1) * pitch + slot_len * abs(math.cos(ang)) * 0.5
        th = slot_len * abs(math.sin(ang)) + 4
        add_inset(h, ss, cx, cy, tw * 0.5 + 8, th * 0.5 + 8, 5.0, "outline")
        for k in range(n_sl):
            add_capsule(h, ss, cx - (n_sl - 1) * pitch * 0.5 + k * pitch, cy, slot_len * 0.5 - 2.5, 2.5, ang + math.pi / 2,
                        2.0)


def add_latch(h, ss, rng, cx, cy, horizontal, variant):
    """Small edge hardware: grip slot, push button or hinge bar (random size)"""
    if variant == 0:            # recessed grip slot in a little frame
        ln = float(rng.uniform(16, 30))
        add_inset(h, ss, cx, cy, *((ln * 0.5 + 5, 8.0) if horizontal else (8.0, ln * 0.5 + 5)), 3.0, "recess")
        add_capsule(h, ss, cx, cy, ln * 0.5 - 3, 2.8, 0.0 if horizontal else math.pi / 2, 1.6)
    elif variant == 1:          # raised push button with a recessed centre dot
        a, b = float(rng.uniform(6, 10)), float(rng.uniform(4, 6))
        add_inset(h, ss, cx, cy, *((a, b) if horizontal else (b, a)), 2.0, "raise")
        add_capsule(h, ss, cx, cy, 0.0, 1.6, 0.0, 0.8, 1.0)
    else:                       # hinge: two rivets joined by a recessed bar
        ln = float(rng.uniform(14, 24))
        add_capsule(h, ss, cx, cy, ln * 0.5, 2.0, 0.0 if horizontal else math.pi / 2, 0.7)
        for s in (-1, 1):
            add_rivet(h, ss, cx + (s * ln * 0.5 if horizontal else 0.0), cy + (0.0 if horizontal else s * ln * 0.5))


def add_bolt(h, ss, cx, cy, rad=4.2):
    """Flat-topped round bolt head with a bevelled rim, a socket and a thin seating ring"""
    def fn(dx, dy, ix):
        r = np.sqrt(dx * dx + dy * dy)
        head = 1.3 * (1.0 - smoothstep(rad - 1.4, rad, r))
        socket = 0.7 * (1.0 - smoothstep(rad * 0.28, rad * 0.45, r))
        ring = 0.35 * np.exp(-((r - (rad + 0.9)) / 0.6) ** 2)
        return head - socket - ring
    stamp(h, ss, cx, cy, rad + 3, rad + 3, fn)


def add_rivet(h, ss, cx, cy, rad=2.3):
    def fn(dx, dy, ix):
        q = np.clip(1.0 - (dx * dx + dy * dy) / (rad * rad), 0.0, 1.0)
        return 0.9 * np.sqrt(q)
    stamp(h, ss, cx, cy, rad + 1, rad + 1, fn)


def add_port(h, ss, cx, cy, rad=10.0):
    """Round access port: engraved ring around a slightly raised cap with a small centre recess"""
    def fn(dx, dy, ix):
        r = np.sqrt(dx * dx + dy * dy)
        return (-groove(np.abs(r - rad), 1.3) + 0.4 * (1.0 - smoothstep(rad - 3.0, rad - 1.5, r))
                - 0.6 * (1.0 - smoothstep(rad * 0.22, rad * 0.34, r)))
    stamp(h, ss, cx, cy, rad + 4, rad + 4, fn)


def make_armor(size=1024, ss=2, seed=11301, info=None):
    rng = np.random.default_rng(seed)
    n = size * ss
    lab, group, panels, n_regions, n_spans, h_run, v_run = armor_layout(rng, size)
    seam = np.zeros((n, n), F32)
    draw_seams(seam, ss, lab, group)
    h = -seam
    del seam
    if info is not None:
        info.update(panels=len(panels), regions=n_regions, spans=n_spans, l_shapes=sum(1 for p in panels if not p["rect"]),
                    longest_h=h_run, longest_v=v_run)

    # Panel features. Many small and medium pieces in several styles rather than a few big landmarks: up to seven
    # vents in four styles, insets (recessed, raised, engraved), corner bolts, rivet rows, small ports and latches.
    order = [int(i) for i in rng.permutation(len(panels))]
    used = {}
    variants = ["slots", "grille", "perf", "louvre"]
    rng.shuffle(variants)
    vents = 0
    for i in order:
        p = panels[i]
        w, hh = p["w"], p["h"]
        if vents < 7 and min(w, hh) >= 96 and rng.random() < 0.5:
            fw = float(rng.uniform(0.45, 0.75)) * w
            fh = float(rng.uniform(0.45, 0.75)) * hh
            cx = p["x"] + w * float(rng.uniform(0.4, 0.6))
            cy = p["y"] + hh * float(rng.uniform(0.4, 0.6))
            add_vent(h, ss, rng, cx, cy, min(fw, 170.0), min(fh, 130.0), variants[vents % 4])
            used[i] = "vent"
            vents += 1
    for i in order:
        if i in used:
            continue
        p = panels[i]
        x, y, w, hh = p["x"], p["y"], p["w"], p["h"]
        if min(w, hh) >= 144 and rng.random() < 0.7:
            kind = ("recess", "recess", "raise", "outline")[int(rng.integers(0, 4))]
            m = float(rng.integers(22, 36))
            add_inset(h, ss, x + w * 0.5, y + hh * 0.5, w * 0.5 - m, hh * 0.5 - m, float(rng.uniform(6, 18)), kind)
            used[i] = kind
    ports = 0
    for i in order:
        p = panels[i]
        x, y, w, hh = p["x"], p["y"], p["w"], p["h"]
        kind = used.get(i)
        bolted = False
        if p["rect"] and min(w, hh) >= 96 and kind != "raise" and rng.random() < 0.5:
            o = 11.0
            for bx, by in ((x + o, y + o), (x + w - o, y + o), (x + o, y + hh - o), (x + w - o, y + hh - o)):
                add_bolt(h, ss, bx, by)
            bolted = True
        elif p["rect"] and min(w, hh) >= 96 and rng.random() < 0.35:
            edge = int(rng.integers(0, 4))
            length = w if edge < 2 else hh
            count = int((length - 28) // 16) + 1
            start = (length - (count - 1) * 16) * 0.5
            for k in range(count):
                t = start + k * 16
                pos = {0: (x + t, y + 7), 1: (x + t, y + hh - 7), 2: (x + 7, y + t), 3: (x + w - 7, y + t)}[edge]
                add_rivet(h, ss, pos[0], pos[1])
        if kind is None and not bolted and ports < 5 and min(w, hh) >= 80 and rng.random() < 0.45:
            rad = float(rng.uniform(5.5, 10.0))
            o = rad + 16.0
            corner = int(rng.integers(0, 4))
            add_port(h, ss, x + (o if corner % 2 == 0 else w - o), y + (o if corner < 2 else hh - o), rad)
            ports += 1
        elif kind is None and min(w, hh) >= 80:
            pick = rng.random()
            if pick < 0.5:      # latch hardware in the middle of one edge
                edge = int(rng.integers(0, 4))
                cx, cy = {0: (x + w * 0.5, y + 15), 1: (x + w * 0.5, y + hh - 15),
                          2: (x + 15, y + hh * 0.5), 3: (x + w - 15, y + hh * 0.5)}[edge]
                add_latch(h, ss, rng, cx, cy, edge < 2, int(rng.integers(0, 3)))
            elif pick < 0.75:   # small raised ID plate near a corner (left blank: no text in textures)
                pw, ph = float(rng.uniform(12, 22)), float(rng.uniform(5, 8))
                add_inset(h, ss, x + 22 + pw, y + 22 + ph, pw, ph, 2.5, "raise")

    nrm = height_to_normal(h, 0.85, ss)
    return downsample_normals(nrm, ss), h


# ----------------------------------------------------------------------------------------------------------------------
# T_Detail_Fabric_N

def make_fabric(size=512, ss=4, seed=11302):
    """2/2 twill on an 8 px thread pitch (64 threads per tile), so the twill repeat is 32 px and its diagonal ribs
    survive into mip 2. Warp (vertical) and weft (horizontal) threads are rounded in section and rise and dive with a
    soft (near-cosine) over/under swing; the visible surface is the higher of the two. The warp is slightly heavier
    and its floats are lifted along the twill diagonal, so the cloth reads as diagonal ribs rather than a checker of
    floats. Every 8th thread is a thicker rip-stop thread that rides high over the twill as a narrow ridge on a broad
    shoulder, which draws the grid at 64 px = 1/8 tile; each grid cell is puffed up very slightly. The height field is
    low-passed to the output Nyquist rate before the normals are taken."""
    rng = np.random.default_rng(seed)
    n = size * ss
    pitch = 8.0
    grid = 8                                          # rip-stop every 8 threads
    threads = int(size / pitch)
    c = (np.arange(n, dtype=F32) + 0.5) / ss
    u = c / pitch
    i = np.floor(u).astype(np.int32)
    fu = u - i
    cross = np.sin(math.pi * np.clip((fu - 0.03) / 0.94, 0.0, 1.0)) ** 0.6   # rounded section, narrow V gap

    rip = (np.arange(threads) % grid) == 0
    thick_w = np.where(rip, 1.25, 1.0 + 0.05 * rng.standard_normal(threads)).astype(F32)
    thick_f = np.where(rip, 1.25, 0.88 + 0.05 * rng.standard_normal(threads)).astype(F32)
    base = np.where(rip, 0.8, 0.5).astype(F32)        # rip-stop threads ride high: they barely dip under crossings
    swing = 1.0 - base

    def sq(x):                       # soft over/under swing: close to a cosine, slightly flattened at the top
        return np.tanh(1.2 * x) / math.tanh(1.2)

    # Warp thread i is on top where (i + j) % 4 in {0, 1}; the weft is on top elsewhere
    s_warp = sq(np.cos((2.0 * math.pi / 4.0) * (u[:, None] + i[None, :] - 1.0)))    # rows: y (as u), cols: thread i
    h_warp = (thick_w[i] * cross)[None, :] * (base[i][None, :] + swing[i][None, :] * s_warp)
    s_weft = sq(np.cos((2.0 * math.pi / 4.0) * (u[None, :] + i[:, None] + 1.0)))    # rows: thread j, cols: x
    h_weft = (thick_f[i] * cross)[:, None] * (base[i][:, None] + swing[i][:, None] * s_weft)
    del s_warp, s_weft

    # Fibre texture along each thread (cut off at ~2 output px across the thread)
    fib_v = spectral(rng, n, streaks(1.0 * ss, 10.0 * ss))
    fib_h = spectral(rng, n, streaks(10.0 * ss, 1.0 * ss))
    warp_top = h_warp >= h_weft
    hgt = 0.65 * np.where(warp_top, h_warp * (1.0 + 0.05 * fib_v), h_weft * (1.0 + 0.05 * fib_h))
    del h_warp, h_weft, fib_v, fib_h, warp_top

    # Twill ribs: the warp floats lie on the diagonals u_x + u_y = 1.5 (mod 4) and are pressed up into ribs
    hgt += 0.3 * np.cos((2.0 * math.pi / 4.0) * (u[None, :] + u[:, None] - 1.5))

    # Rip-stop: a narrow (~3 px) ridge on top of each rip-stop thread, on a broad shoulder that lifts the threads
    # next to it (~7 px each side)
    cell = pitch * grid
    dist = np.abs(np.mod(c - pitch * 0.5 + cell * 0.5, cell) - cell * 0.5)    # px to the nearest rip-stop centre line
    ridge = 0.45 * np.exp(-(dist / 5.5) ** 2) + 0.3 * np.exp(-(dist / 1.8) ** 2)
    hgt = hgt + np.maximum(ridge[:, None], ridge[None, :])
    # Each rip-stop cell puffed up slightly between its grid threads, faint drape
    puff = 0.5 - 0.5 * np.cos((2.0 * math.pi / cell) * (c - pitch * 0.5))
    hgt = hgt + 0.55 * (puff[:, None] * puff[None, :]) + 0.35 * spectral(rng, n, band(200 * ss, 64 * ss, 1.2))
    hgt = blur(hgt * 1.8, 0.5 * ss)                    # thread units -> px of height; low-pass to output Nyquist
    nrm = height_to_normal(hgt, 1.0, ss)
    return downsample_normals(nrm, ss), None


# ----------------------------------------------------------------------------------------------------------------------
# T_Detail_BrushedMetal_N

def make_metal(size=512, seed=11303):
    """Brushing along X: noise with a long correlation along X and a short one along Y, at two scales, plus a few
    longer tool marks, three broad soft dents and a whisper of low-frequency waviness"""
    rng = np.random.default_rng(seed)
    n = size
    hgt = 0.13 * spectral(rng, n, streaks(260.0, 0.6))
    hgt += 0.05 * spectral(rng, n, streaks(420.0, 3.0))
    hgt += 0.035 * spectral(rng, n, streaks(120.0, 10.0))

    marks = np.zeros((n, n), F32)
    for _ in range(40):
        x0, y0 = float(rng.uniform(0, size)), float(rng.uniform(0, size))
        length = float(rng.uniform(60, 420))
        ang = float(rng.normal(0.0, 0.006))
        depth = float(rng.uniform(0.4, 1.0))
        segs = max(1, int(length // 60))
        pts = [(x0 + length * k / segs, y0 + math.tan(ang) * length * k / segs) for k in range(segs + 1)]
        polyline(marks, 1, pts, lambda d: np.clip(1.0 - d / 0.9, 0.0, 1.0),
                 env=lambda t, dd=depth: dd * np.clip(np.sin(np.pi * t), 0.0, 1.0) ** 0.5)
    hgt -= 0.3 * marks

    for _ in range(3):      # broad, shallow dents (radius 26-40 px keeps their slope below the 256 px wavelength)
        cx, cy = float(rng.uniform(0, size)), float(rng.uniform(0, size))
        rad, depth = float(rng.uniform(26, 40)), float(rng.uniform(0.35, 0.55))
        stamp(hgt, 1, cx, cy, rad * 3, rad * 3,
              lambda dx, dy, ix, r=rad, d=depth: -d * np.exp(-(dx * dx + dy * dy) / (r * r)))
    hgt += 0.3 * spectral(rng, n, band(size, 128, 1.5))
    return height_to_normal(hgt, 1.0, 1), None


# ----------------------------------------------------------------------------------------------------------------------
# T_Detail_Concrete_N

def make_concrete(size=1024, ss=2, seed=11304):
    """Gentle undulation (120-300 px), medium surface relief, a fine grain that stops at 2.5 px, clustered spalls with
    a sharp rim and a small raised lip, pores, and cracks about 2 px wide with a shallow trough either side so they
    survive into mip 2. The height field is low-passed to the output Nyquist rate before the normals are taken."""
    rng = np.random.default_rng(seed)
    n = size * ss
    X, Y = pixel_grid(size, ss)

    # Gentle undulation, medium surface, fine grain
    hgt = 0.7 * spectral(rng, n, band(300 * ss, 120 * ss, 1.5))
    hgt += 0.22 * spectral(rng, n, band(160 * ss, 5 * ss, 1.6))
    hgt += 0.04 * spectral(rng, n, band(8 * ss, 2.5 * ss, 0.3))

    # Weathering: spalled patches, clustered by a low-frequency mask; lowered and rougher inside, a sharp rim with a
    # 1-2 px raised lip
    cluster = spectral(rng, n, band(512 * ss, 200 * ss, 1.0))
    sp = 0.6 * spectral(rng, n, band(260 * ss, 24 * ss, 1.4)) + 0.8 * cluster
    sp += 0.06 * spectral(rng, n, band(16 * ss, 4 * ss, 0.8))
    spall = smoothstep(1.62, 1.66, sp)
    lip = np.clip(blur(spall, 1.2 * ss) - spall, 0.0, None)
    floor = 1.0 + 0.6 * smoothstep(1.66, 2.3, sp)                       # deeper toward the middle of a spall
    hgt += spall * (0.15 * spectral(rng, n, band(20 * ss, 3.5 * ss, 0.8)) - floor) + 0.7 * lip
    del cluster, sp, spall, lip, floor

    # Pores: round pits at Worley feature points, two size classes, slightly distorted
    wx = 0.7 * spectral(rng, n, band(24 * ss, 4 * ss, 1.0))
    wy = 0.7 * spectral(rng, n, band(24 * ss, 4 * ss, 1.0))
    for cells, prob, rmin, rmax in ((48, 0.45, 0.8, 1.9), (16, 0.40, 1.6, 3.8)):
        pts = rng.random((cells * cells, 2), dtype=F32) * 0.8 + 0.1
        rad = np.where(rng.random(cells * cells) < prob,
                       rmin + (rmax - rmin) * rng.random(cells * cells) ** 2, 0.0).astype(F32)
        f1, _, nid = worley(X + wx, Y + wy, size, cells, pts)
        r = rad[nid]
        q = np.clip(1.0 - (f1 / np.maximum(r, 1e-3)) ** 2, 0.0, 1.0)
        hgt -= 0.75 * r * np.sqrt(q)
        del f1, nid, r, q
    del wx, wy

    # Cracks: edges of domain-warped Worley cells, fragmented by a low-frequency mask; 1.6-2.5 px wide, 0.8-1.0 px
    # deep, with a shallow trough about 5 px wide around them so they still read in mip 2
    for cells, thresh, depth in ((6, 0.3, 1.0), (11, 0.7, 0.8)):
        ax = 14.0 * spectral(rng, n, band(300 * ss, 40 * ss, 1.2)) + 0.6 * spectral(rng, n, band(20 * ss, 3 * ss, 0.8))
        ay = 14.0 * spectral(rng, n, band(300 * ss, 40 * ss, 1.2)) + 0.6 * spectral(rng, n, band(20 * ss, 3 * ss, 0.8))
        pts = rng.random((cells * cells, 2), dtype=F32) * 0.8 + 0.1
        f1, f2, _ = worley(X + ax, Y + ay, size, cells, pts)
        del ax, ay
        edge = (f2 - f1) * 0.5
        half_w = 0.8 + 0.45 * (0.5 + 0.5 * np.tanh(spectral(rng, n, band(90 * ss, 12 * ss, 1.0))))
        mask = smoothstep(thresh, thresh + 0.6, spectral(rng, n, band(400 * ss, 60 * ss, 1.4)))
        hgt -= mask * (depth * (1.0 - smoothstep(0.0, half_w, edge)) + 0.25 * (1.0 - smoothstep(0.0, 3.0, edge)))
        del f1, f2, edge, half_w, mask

    # Low-pass to the output Nyquist rate, box-average the height down to the output grid and take the normals there:
    # the map is then exactly the (central-difference) gradient of one height field, with no curl from aliasing
    hgt = blur(hgt, 0.5 * ss).reshape(size, ss, size, ss).mean(axis=(1, 3))
    return height_to_normal(hgt, 1.0, 1), None


# ----------------------------------------------------------------------------------------------------------------------
# T_Detail_Masks

def make_masks(size=1024, seed=11305):
    rng = np.random.default_rng(seed)
    n = size

    # R: roughness grunge around 0.5: gently soft-clipped fBm blotches (unimodal, no two-tone camouflage), a
    # mid-frequency mottle, faint vertical run-off streaks in patches, fine speckle
    blot = np.tanh(0.8 * spectral(rng, n, band(384, 6, 1.9)))
    mid = spectral(rng, n, band(64, 12, 1.0))
    patch = smoothstep(0.2, 1.4, spectral(rng, n, band(size, 140, 1.5)))
    run = spectral(rng, n, streaks(5.0, 150.0)) * patch
    speck = spectral(rng, n, band(4, 1.0, 0.0))
    r = 0.12 * blot + 0.05 * mid + 0.02 * run + 0.02 * speck
    r = np.clip(0.5 + r - r.mean(), 0.04, 0.96)
    r += 0.5 - r.mean()

    # G: thin scratches (bundles that share a direction, plus strays) and a few chipped areas
    g = np.zeros((n, n), F32)
    breakup = to01(spectral(rng, n, band(40, 3, 0.5)))
    for bundle in range(14):
        bx, by = float(rng.uniform(0, size)), float(rng.uniform(0, size))
        base = float(rng.uniform(0, math.pi))
        for _ in range(int(rng.integers(6, 18))):
            x0 = bx + float(rng.normal(0, 45))
            y0 = by + float(rng.normal(0, 45))
            ang = base + float(rng.normal(0, 0.12))
            length = float(np.exp(rng.uniform(math.log(14), math.log(170))))
            hw = float(rng.uniform(0.15, 0.6))
            inten = float(rng.uniform(0.45, 1.0))
            segs = max(1, int(length // 45))
            pts = [(x0, y0)]
            for _ in range(segs):
                ang += float(rng.normal(0, 0.06))
                pts.append((pts[-1][0] + math.cos(ang) * length / segs, pts[-1][1] + math.sin(ang) * length / segs))
            polyline(g, 1, pts, lambda d, hw=hw: np.clip(hw + 0.5 - d, 0.0, 1.0),
                     env=lambda t, a=inten, sk=float(rng.uniform(0.6, 1.6)): a * np.clip(np.sin(np.pi * t ** sk), 0.0, 1.0) ** 0.4)
    for _ in range(70):
        x0, y0 = float(rng.uniform(0, size)), float(rng.uniform(0, size))
        ang = float(rng.uniform(0, 2 * math.pi))
        length = float(rng.uniform(10, 90))
        pts = [(x0, y0), (x0 + math.cos(ang) * length, y0 + math.sin(ang) * length)]
        hw = float(rng.uniform(0.15, 0.45))
        polyline(g, 1, pts, lambda d, hw=hw: np.clip(hw + 0.5 - d, 0.0, 1.0),
                 env=lambda t, a=float(rng.uniform(0.35, 0.8)): a * np.clip(np.sin(np.pi * t), 0.0, 1.0) ** 0.5)
    g *= 0.55 + 0.45 * breakup

    # Chips: angular paint flakes (a random convex polygon, stretched and rotated) whose straight edges carry only a
    # slight roughness, scaled down on small chips; a few crumbs next to each
    jag = 0.3 * spectral(rng, n, band(28, 6, 1.0)) + 0.15 * spectral(rng, n, band(6, 1.5, 0.3))
    chips = np.zeros((n, n), F32)

    def add_chip(cx, cy, rad, elong, rot, val, sides):
        cs, sn = math.cos(rot), math.sin(rot)
        dirs = (np.arange(sides) + rng.uniform(-0.3, 0.3, sides)) * (2 * math.pi / sides)   # gaps < 180 deg: closed
        reach_k = rng.uniform(0.75, 1.15, sides)

        def fn(dx, dy, ix):
            uu = (dx * cs + dy * sn) / elong
            vv = -dx * sn + dy * cs
            d = np.full(np.broadcast(uu, vv).shape, -np.inf, F32)
            for a, k in zip(dirs, reach_k):
                d = np.maximum(d, uu * math.cos(a) + vv * math.sin(a) - rad * k)
            d = d + jag[ix] * min(1.0, rad / 12.0)
            return val * np.clip(0.5 - d, 0.0, 1.0)
        reach = rad * elong * 1.3 + 5
        stamp(chips, 1, cx, cy, reach, reach, fn, "max")

    for _ in range(18):
        cx, cy = float(rng.uniform(0, size)), float(rng.uniform(0, size))
        rad = float(rng.uniform(4.0, 15.0))
        add_chip(cx, cy, rad, float(rng.uniform(1.0, 2.0)), float(rng.uniform(0, math.pi)),
                 float(rng.uniform(0.85, 1.0)), 7)
        for _ in range(int(rng.integers(0, 4))):              # crumbs next to the chip
            a = float(rng.uniform(0, 2 * math.pi))
            dist = rad * float(rng.uniform(1.2, 1.8)) + 3.0
            add_chip(cx + math.cos(a) * dist, cy + math.sin(a) * dist, float(rng.uniform(1.0, 2.2)), 1.0, 0.0,
                     float(rng.uniform(0.7, 1.0)), 5)
    g = np.clip(np.maximum(g, chips), 0.0, 1.0)

    # B: soft dirt in smaller, sparser pools (about 10% of texels above 0.4, no tile-sized pools), a little run-off
    # below the dirtiest areas, a halo around chips, faint dust
    d0 = spectral(rng, n, band(256, 10, 2.0))
    dirt = 0.05 + 0.6 * smoothstep(0.15, 2.25, d0 + 0.2 * spectral(rng, n, band(64, 4, 1.0)))
    drip = np.clip(spectral(rng, n, streaks(4.0, 80.0)), 0.0, None) * smoothstep(0.8, 1.8, np.roll(d0, 30, 0))
    dirt = dirt + 0.05 * drip + 0.15 * blur(chips, 3.0) + 0.015 * spectral(rng, n, band(6, 1.2, 0.2))
    b = np.clip(blur(dirt, 2.0), 0.0, 1.0)
    return np.dstack([r, g, b]).astype(F32)


# ----------------------------------------------------------------------------------------------------------------------

MAPS = {
    "armor": ("T_Detail_ArmorPanel_N.png", lambda: make_armor()[0], True),
    "fabric": ("T_Detail_Fabric_N.png", lambda: make_fabric()[0], True),
    "metal": ("T_Detail_BrushedMetal_N.png", lambda: make_metal()[0], True),
    "concrete": ("T_Detail_Concrete_N.png", lambda: make_concrete()[0], True),
    "masks": ("T_Detail_Masks.png", make_masks, False),
}


def main():
    ap = argparse.ArgumentParser(description="Draws the NEXUS tileable detail textures into SourceArt/Textures/.")
    ap.add_argument("project", nargs="?", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."),
                    help="project directory (the folder holding Nexus.uproject)")
    ap.add_argument("--only", nargs="+", choices=sorted(MAPS), help="draw only these maps")
    args = ap.parse_args()
    out_dir = os.path.join(args.project, "SourceArt", "Textures")
    os.makedirs(out_dir, exist_ok=True)
    start = time.perf_counter()
    for key in args.only or list(MAPS):
        name, build, is_normal = MAPS[key]
        t0 = time.perf_counter()
        data = build()
        path = os.path.join(out_dir, name)
        (save_normal if is_normal else save_rgb01)(data, path)
        print("wrote {} ({}x{} RGB 8-bit, {} bytes, {:.1f} s)".format(
            path, data.shape[1], data.shape[0], os.path.getsize(path), time.perf_counter() - t0))
    print("total {:.1f} s".format(time.perf_counter() - start))


if __name__ == "__main__":
    main()
