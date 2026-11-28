"""Generates the orbital-vista textures, an invented Earth-like planet and an equirectangular star sky, into
SourceArt/Planet/:

  T_Planet_Albedo.png  2048 x 1024  RGB  sRGB    surface colour only: no clouds, no lighting
  T_Planet_Clouds.png  2048 x 1024  L    linear  cloud opacity
  T_Planet_Masks.png   2048 x 1024  RGB  linear  R open water (0 land and sea ice), G city lights, B land height 0..1
  T_Planet_Normal.png  2048 x 1024  RGB  linear  normal (R east, G north, B up), from the land height
  T_Sky_Stars.png      4096 x 2048  L    sRGB    star field with a Milky-Way band (8-bit grayscale)

  Normal: green = +NORTH (OpenGL-style +Y). The planet material decodes it in its own east/north/up frame built
  from the sphere point, not in UE tangent space, so it must NOT be flipped to the DirectX -Y convention.
  Stars: the PNG stays single-channel grayscale holding sRGB-encoded values; UE imports it as linear G8 and the
  sky material squares the sample, which approximates the sRGB decode.

  python -I Scripts/Art/make_planet.py <project dir> [--only planet clouds stars] [--preview DIR]

--preview renders check images from the files just written (albedo + clouds, a lit orthographic view of the planet,
4x crops across the lon = +-180 seam, polar views, the star map and a 1:1 star crop) into DIR.

Mapping convention (the planet and sky materials rely on it). For pixel (col, row) of a W x H map:
  u = (col + 0.5) / W, v = (row + 0.5) / H, lon = (u - 0.5) * 2 pi, lat = (0.5 - v) * pi
  p = (cos lat cos lon, cos lat sin lon, sin lat), Z up
The material inverts it with u = atan2(y, x) / (2 pi) + 0.5, v = 0.5 - asin(z) / pi. Every noise field is evaluated
on the 3D point p, never on (u, v), so nothing has a seam at lon = +-180 or pinches at the poles. The few image-space
steps (blurs, gradients) wrap in longitude and widen their horizontal footprint by 1/cos(lat).

Method
  Noise    3D gradient (Perlin) noise with an integer hash instead of a permutation table, so the lattice never
           repeats. Every octave of every fBm has its own fixed random rotation and offset, so lattice axes never
           line up between octaves and no grid shows. Also ridged (1 - |n|)^2 multifractal and billow (|n|) sums.
           Domain warps are kept below a displacement gradient of about 1, so shapes bend without folding.
  Terrain  Continents are domain-warped fBm plus a rough high-frequency term (gain 0.62) for fractal coastlines.
           Sea level is the area-weighted quantile that leaves 68 % of the sphere's area under water; the coast is
           anti-aliased from the elevation gradient (a 1-2 px ramp). Height = low plains rising inland + plateaus
           + mountain ranges, cut by a dendritic valley network (the crest lines of a ridged field, used as
           valleys), and ramped up from the shore over ~20 px (35 % within the first ~5 px), so coasts are neither
           the steepest step nor one long escarpment in front of a raised interior. Ranges follow the jittered zero
           lines of a smooth noise (interior chains) or a jittered inland contour of the continent field (coastal
           cordilleras); a low-frequency gate breaks both into separate chains. Their width comes from the angular
           distance |f| / |grad f| to that line and swells/pinches 0.7-1.6x along the chain. A range is not one
           crest: a ridged noise evaluated on a domain that advances ~1 lattice unit per range width across the
           chain but only slowly along it gives several roughly parallel ridges that fork, end and step en echelon,
           highest near the axis, with foothills to the sides.
  Ocean    Depth below sea level in the smooth continent field -> abyss, deep, slope and shelf colours; the shelf
           width varies with noise, so some coasts have broad shallow seas and some drop off at once. Warm, very
           shallow banks turn turquoise; high-latitude water is greyer.
  Biomes   Temperature = latitude curve - altitude lapse + noise. Moisture = a Hadley-cell latitude curve (wet
           equator, dry 20-30 deg, wet 45-60 deg) + noise + ocean proximity (spherical blurs of the ocean mask at
           3 and 8 deg) - rain shadow (mountains upwind: east of a pixel in the trade winds, west of it in the
           westerlies). Colours come from a temperature x moisture table of satellite-image colours (bilinear, so
           biomes blend), then red-desert tints, sand seas with dune streaks stretched east-west along the trade
           winds, salt-pan tints (no isolated specks), brightness noise, dark dendritic valleys (no bright vein network in deserts), bare
           rock on high ground (local dark ground in deserts) and snow driven by the smoothed height above a
           latitude-dependent snow line, with patches under ~6 px removed. Inland lakes are dark fresh water, or
           ochre brine and white salt crusts in arid basins (crusts get no glint). The polar ice edge is shifted
           +-9 deg by a low-frequency longitude term plus geography (continental land and coasts with land to the
           west are colder, open ocean warmer): ice sheets on land above ~65 deg (further on high ground) with
           jagged edges; sea ice is solid pack above ~70 deg with a wide marginal zone (55-66 deg) of floes fading
           to a thin grey apron, and long thin leads.
  Clouds   Domain-warped fBm (two warp levels) on a domain squeezed along the polar axis, so systems stretch
           east-west like zonal weather, plus ridged-noise fronts in the storm belts. A latitude bias builds the
           equatorial convergence band, the clear subtropics and the 50-60 deg storm belts; dry land gets fewer
           clouds and wet land more. Four cyclones add a designed density and damp the background noise (and the
           latitude bias) around them: two tropical (two main and three feeder rain bands, narrower than a cosine,
           tapering outward and broken into convective clusters, clear lanes between them, a round central dense
           overcast with faint curved banding, a clear eye inside a smooth bright eyewall ring and a broken,
           slightly thinner moat) and two extratropical (a comma arm winding into the low with thinner lanes
           between its turns, a dry slot in its trough, a warm-front shield, a cold front trailing equatorward,
           cellular cold air behind it, clearer air around the system). Only these analytic arms are spirals: the
           background fields see 0.25 of a cyclone's twist at most, and all small cells are evaluated on the
           unwarped point, so nothing is wound into concentric streaks. Opacity = 1 - exp(-(0.6 + 0.15 t) t) of an
           optical thickness with a soft onset (thick decks reach 1): a slow ramp whose edges two isotropic billow
           fields (24 and 36) break into cells; deck interiors stay bright, only the gaps between those cells
           darken them by up to 11 %. A thin sheet layer over ~30 % of the area (a gradual mask x a soft random cap
           0.20-0.56 x zonally stretched high-frequency fibres, so the sheets are wispy and no opacity is a
           plateau) and stretched cirrus are screened on top. The threshold is found by bisection so 50 % of the
           area has opacity >= 0.3 before the thin layer. Pre-blurred 0.6 px against shimmer.
  Masks    R: open water: the anti-aliased coastline, softened, with sea ice removed (no glint on ice).
           G: night lights. A density map (land x temperate x not desert x lowland x populated noise clusters x
           coast proximity) drives a seeded point process whose acceptance saturates at 35 % of the peak density,
           so dense regions stay a network of separate points, and falls off faster than the density below that,
           so thinly settled land between regions stays dark; each town is a pre-filtered Gaussian dot with a
           capped power-law size, plus many faint villages, ~26 metro cores (8-16 bright cities within 0.3-0.6
           deg, at least 4 deg apart), a capped sprawl glow and faint ridged-noise networks.
           B: land height 0..1, 0 at sea level and on all water.
  Normal   Central differences of the land height, wrapping in longitude, east distance scaled by 1/cos(lat).
           The strength is set so the steepest 0.5 % of INLAND land (the ~6 px shore strip excluded, and its tilt
           faded by coast distance) tilts about 20 deg; steeper slopes roll off smoothly toward 32 deg, so a low sun
           leaves soft shading rather than black lines, and the ranges' crests are rounded by a 1-px blur of the
           height before differencing (faded out over 75-88 deg latitude where only ice domes are); plains and
           ocean stay flat. Green = +north, see above.
  Stars    Stars are splatted as small Gaussians (sigma >= 0.65 px, widened by 1/cos(lat) horizontally so they are
           round on the sky), so nothing aliases at 1:1. Brightness follows N(>F) ~ 1/F: many faint stars and a
           few hundred bright ones with a 1.0-1.2 px sigma core and a faint halo. A tilted great circle carries the
           Milky Way: a soft band with a wide central bulge, clumpy star clouds (lognormal fBm) with a fine
           lognormal grain, soft-edged dust lanes stretched along the band that absorb at most 70 %, and extra
           faint stars toward the plane (thinned behind dust). Tone-mapped, then sRGB.

Needs numpy and Pillow only. Deterministic: fixed seeds, the same input always gives the same files.
"""
import argparse
import math
import os
import time

import numpy as np
from PIL import Image

PW, PH = 2048, 1024        # planet maps
SW, SH = 4096, 2048        # star map
OCEAN_FRACTION = 0.68      # of the sphere's area
CLOUD_COVER = 0.50         # area fraction with cloud opacity >= 0.3 (before the thin layer and cirrus)
CLOUD_SOFT = 0.20          # density range of one optical-thickness unit: wider = more semi-transparent cloud
CLOUD_FIRM = 0.15          # quadratic term of the optical thickness: thick decks still close up to near-opaque
THIN_COVER = 0.30          # area fraction under the thin, wispy sheet layer (opacity up to ~0.56)
NOISE_SCALE = 1.85         # one octave of the gradient noise has std ~0.19; this brings it to ~0.35

HX, HY, HZ = np.uint32(0x8DA6B343), np.uint32(0xD8163841), np.uint32(0xCB1AB31F)
MIX1, MIX2 = np.uint32(0x7FEB352D), np.uint32(0x846CA68B)


# ----------------------------------------------------------------------------------------------------------------
# Noise
# ----------------------------------------------------------------------------------------------------------------
def random_rotation(rng):
    q, r = np.linalg.qr(rng.normal(size=(3, 3)))
    q = q * np.sign(np.diag(r))
    if np.linalg.det(q) < 0:
        q[:, 0] = -q[:, 0]
    return [[float(v) for v in row] for row in q]


class Noise:
    """3D gradient noise. seed picks the gradient table, the hash stream and the per-octave rotations/offsets."""

    def __init__(self, seed, slots=24):
        rng = np.random.default_rng(seed)
        g = rng.normal(size=(256, 3))
        g /= np.linalg.norm(g, axis=1, keepdims=True)
        self.gx, self.gy, self.gz = (np.ascontiguousarray(g[:, i], dtype=np.float32) for i in range(3))
        self.rot = [random_rotation(rng) for _ in range(slots)]
        self.off = [[float(v) for v in rng.uniform(-50.0, 50.0, 3)] for _ in range(slots)]
        self.seed = np.uint32(int(rng.integers(1, 2 ** 31)))

    def perlin(self, x, y, z):
        """Raw gradient noise of three fresh float32 arrays (modified in place), about +-0.6, std ~0.19"""
        fx, fy, fz = np.floor(x), np.floor(y), np.floor(z)
        x -= fx
        y -= fy
        z -= fz
        hx0 = fx.astype(np.int32).view(np.uint32) * HX
        hy0 = fy.astype(np.int32).view(np.uint32) * HY
        hz0 = fz.astype(np.int32).view(np.uint32) * HZ
        hx1, hy1, hz1 = hx0 + HX, hy0 + HY, hz0 + HZ
        u = x * x * x * (x * (x * 6.0 - 15.0) + 10.0)
        v = y * y * y * (y * (y * 6.0 - 15.0) + 10.0)
        w = z * z * z * (z * (z * 6.0 - 15.0) + 10.0)
        x1, y1, z1 = x - 1.0, y - 1.0, z - 1.0
        gx, gy, gz, seed = self.gx, self.gy, self.gz, self.seed

        def corner(hx, hy, hz, px, py, pz):
            h = hx ^ hy
            h ^= hz
            h ^= seed
            h ^= h >> 16
            h *= MIX1
            h ^= h >> 15
            h *= MIX2
            h ^= h >> 16
            h &= 255
            d = np.take(gx, h) * px
            d += np.take(gy, h) * py
            d += np.take(gz, h) * pz
            return d

        c000 = corner(hx0, hy0, hz0, x, y, z)
        c100 = corner(hx1, hy0, hz0, x1, y, z)
        a = c000 + u * (c100 - c000)
        c010 = corner(hx0, hy1, hz0, x, y1, z)
        c110 = corner(hx1, hy1, hz0, x1, y1, z)
        b = c010 + u * (c110 - c010)
        lo = a + v * (b - a)
        c001 = corner(hx0, hy0, hz1, x, y, z1)
        c101 = corner(hx1, hy0, hz1, x1, y, z1)
        a = c001 + u * (c101 - c001)
        c011 = corner(hx0, hy1, hz1, x, y1, z1)
        c111 = corner(hx1, hy1, hz1, x1, y1, z1)
        b = c011 + u * (c111 - c011)
        hi = a + v * (b - a)
        return lo + w * (hi - lo)

    def octave(self, x, y, z, k, f):
        r, o = self.rot[k], self.off[k]
        X = (r[0][0] * x + r[0][1] * y + r[0][2] * z) * f + o[0]
        Y = (r[1][0] * x + r[1][1] * y + r[1][2] * z) * f + o[1]
        Z = (r[2][0] * x + r[2][1] * y + r[2][2] * z) * f + o[2]
        return self.perlin(X, Y, Z)

    def fbm(self, x, y, z, octaves, freq, lac=2.0, gain=0.5, start=0):
        """fBm normalised to std ~0.35 whatever the octave count (amplitudes summed in quadrature)"""
        total, amp, norm = None, 1.0, 0.0
        for o in range(octaves):
            n = self.octave(x, y, z, start + o, freq)
            if total is None:
                total = n * amp
            else:
                total += n * amp
            norm += amp * amp
            amp *= gain
            freq *= lac
        return total * (NOISE_SCALE / math.sqrt(norm))

    def billow(self, x, y, z, octaves, freq, lac=2.0, gain=0.5, start=0):
        """Sum of |noise|: rounded puffs separated by thin creases (cumulus texture), mean ~0.28"""
        total, amp, norm = None, 1.0, 0.0
        for o in range(octaves):
            n = np.abs(self.octave(x, y, z, start + o, freq) * NOISE_SCALE)
            total = n * amp if total is None else total + n * amp
            norm += amp
            amp *= gain
            freq *= lac
        return total / norm

    def ridged(self, x, y, z, octaves, freq, lac=2.0, gain=0.5, start=0):
        """Ridged multifractal, 0..1: sharp crests where the noise crosses zero, octaves weighted by the last one"""
        total, amp, norm, weight = None, 1.0, 0.0, None
        for o in range(octaves):
            n = np.clip(1.0 - np.abs(self.octave(x, y, z, start + o, freq) * NOISE_SCALE), 0.0, 1.0)
            n *= n
            if weight is not None:
                n *= weight
            weight = np.clip(n * 2.0, 0.0, 1.0)
            total = n * amp if total is None else total + n * amp
            norm += amp
            amp *= gain
            freq *= lac
        return total / norm


# ----------------------------------------------------------------------------------------------------------------
# Sphere helpers
# ----------------------------------------------------------------------------------------------------------------
def sphere_rows(w, h, r0, r1):
    """Unit-sphere points and latitude for rows r0..r1 of a w x h equirect map, flattened float32 (convention above)"""
    v = (np.arange(r0, r1, dtype=np.float64) + 0.5) / h
    u = (np.arange(w, dtype=np.float64) + 0.5) / w
    lat = (0.5 - v) * np.pi
    lon = (u - 0.5) * 2.0 * np.pi
    cl, sl = np.cos(lat)[:, None], np.sin(lat)[:, None]
    x = (cl * np.cos(lon)[None, :]).astype(np.float32).ravel()
    y = (cl * np.sin(lon)[None, :]).astype(np.float32).ravel()
    z = np.broadcast_to(sl, (r1 - r0, w)).astype(np.float32).ravel()
    la = np.broadcast_to(lat[:, None], (r1 - r0, w)).astype(np.float32).ravel()
    return x, y, z, la


def row_lat(h):
    return (0.5 - (np.arange(h) + 0.5) / h) * np.pi


def run_rows(w, h, chunk_rows, fn, names):
    """Calls fn(x, y, z, lat) -> dict of flat arrays for every row chunk; returns the full h x w float32 fields"""
    out = {n: np.empty((h, w), np.float32) for n in names}
    for r0 in range(0, h, chunk_rows):
        r1 = min(h, r0 + chunk_rows)
        res = fn(*sphere_rows(w, h, r0, r1))
        for n in names:
            out[n][r0:r1] = res[n].reshape(r1 - r0, w)
    return out


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def area_weights(h, w):
    return np.broadcast_to(np.cos(row_lat(h))[:, None], (h, w)).astype(np.float32)


def area_quantile(field, q):
    """Value below which a fraction q of the sphere's AREA lies (equirect rows weighted by cos lat)"""
    h, w = field.shape
    flat = field.ravel()
    order = np.argsort(flat, kind="stable")
    cw = np.cumsum(area_weights(h, w).ravel()[order], dtype=np.float64)
    i = int(np.searchsorted(cw, q * cw[-1]))
    return float(flat[order[min(i, flat.size - 1)]])


def area_mean(field):
    wts = area_weights(*field.shape)
    return float((field * wts).sum(dtype=np.float64) / wts.sum(dtype=np.float64))


def _box_rows_wrap(a, rad):
    """Horizontal box blur, per-row fractional radius rad (pixels), wrapping in longitude"""
    h, w = a.shape
    r0 = np.floor(rad).astype(np.int64)
    f = (rad - r0)[:, None]
    pad = int(r0.max()) + 2
    padded = np.concatenate([a[:, -pad:], a, a[:, :pad]], axis=1)
    c = np.concatenate([np.zeros((h, 1)), np.cumsum(padded, axis=1)], axis=1)
    cols = np.arange(w)[None, :] + pad

    def box(r):
        hi = np.take_along_axis(c, cols + r[:, None] + 1, 1)
        lo = np.take_along_axis(c, cols - r[:, None], 1)
        return (hi - lo) / (2 * r + 1)[:, None]

    return box(r0) * (1.0 - f) + box(r0 + 1) * f


def _box_cols_clamp(a, rad):
    r0 = int(math.floor(rad))
    f = rad - r0
    pad = r0 + 2
    padded = np.pad(a, ((pad, pad), (0, 0)), mode="edge")
    c = np.concatenate([np.zeros((1, a.shape[1])), np.cumsum(padded, axis=0)], axis=0)
    rows = np.arange(a.shape[0]) + pad

    def box(r):
        return (c[rows + r + 1] - c[rows - r]) / (2 * r + 1)

    return box(r0) * (1.0 - f) + box(r0 + 1) * f


def blur_sphere(img, sigma_px, passes=3):
    """Gaussian-like blur with the same ANGULAR radius everywhere: sigma_px is measured at the equator, rows blur
    horizontally over sigma / cos(lat) pixels (wrapping), columns vertically (clamped at the poles). 3 box passes."""
    h, w = img.shape
    rad = max(0.0, (math.sqrt(12.0 * sigma_px * sigma_px / passes + 1.0) - 1.0) * 0.5)
    rx = np.minimum(rad / np.maximum(np.cos(row_lat(h)), 1e-3), w * 0.5 - 2.0)
    out = img.astype(np.float64)
    for _ in range(passes):
        out = _box_rows_wrap(out, rx)
        out = _box_cols_clamp(out, rad)
    return out.astype(np.float32)


def blur_small(img, sigma):
    """Small separable Gaussian in pixel space, wrapping in longitude, clamped at the poles (anti-shimmer pre-blur)"""
    r = max(1, int(math.ceil(3.0 * sigma)))
    k = np.exp(-np.arange(-r, r + 1) ** 2 / (2.0 * sigma * sigma))
    k = (k / k.sum()).astype(np.float32)
    out = np.zeros_like(img)
    for i, kv in enumerate(k):
        out += kv * np.roll(img, i - r, axis=1)
    padded = np.pad(out, ((r, r), (0, 0)) + ((0, 0),) * (img.ndim - 2), mode="edge")
    res = np.zeros_like(img)
    for i, kv in enumerate(k):
        res += kv * padded[i:i + img.shape[0]]
    return res


def srgb_to_lin(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4).astype(np.float32)


def lin_to_srgb(c):
    c = np.clip(c, 0.0, 1.0)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(c, 1.0 / 2.4) - 0.055).astype(np.float32)


def to_u8(a):
    return (np.clip(a, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)


def rgb(*c):
    return np.array(c, np.float32) / 255.0


def mix(a, b, t):
    return a + (b - a) * t


# ----------------------------------------------------------------------------------------------------------------
# Planet surface: albedo, masks, normal
# ----------------------------------------------------------------------------------------------------------------
PLANET_NOISE = {name: Noise(seed) for name, seed in (
    ("warp", 101), ("cont", 202), ("belt", 303), ("ridge", 404), ("hill", 505), ("moist", 606), ("temp", 707),
    ("var", 808), ("ice", 909), ("shelf", 1010), ("city", 1111), ("spine", 1212), ("cord", 1313), ("dune", 1414))}

N_SPINE = PLANET_NOISE["spine"]

PLANET_FIELDS = ("cont", "low", "spine", "belt", "mdet", "plateau", "erode", "moist", "patch", "temp", "var_a",
                 "var_b", "var_c", "ice1", "ice2", "crack", "shelf", "pop", "net", "cwid", "cgate", "cjit", "dune",
                 "erg", "icelon", "lead")


def planet_chunk(x, y, z, lat):
    N = PLANET_NOISE
    w = N["warp"]
    qx = x + 0.36 * w.fbm(x, y, z, 5, 1.1, start=0)
    qy = y + 0.36 * w.fbm(x, y, z, 5, 1.1, start=5)
    qz = z + 0.36 * w.fbm(x, y, z, 5, 1.1, start=10)
    f = {}
    # continents: a smooth warped fBm (also the bathymetry), plus a broad term that gathers land into a few large
    # masses, plus rough high-frequency detail (gain 0.62) for fractal coastlines, bays and islands
    low = N["cont"].fbm(qx, qy, qz, 5, 1.25, gain=0.5) + 0.55 * N["cont"].fbm(x, y, z, 2, 0.55, start=10)
    f["low"] = low
    f["cont"] = low + 0.17 * N["cont"].fbm(qx, qy, qz, 6, 8.0, gain=0.62, start=12)
    f["spine"] = N["spine"].fbm(x + 0.4 * (qx - x), y + 0.4 * (qy - y), z + 0.4 * (qz - z), 2, 2.2, gain=0.4)
    f["belt"] = N["belt"].fbm(x, y, z, 3, 1.3)
    f["mdet"] = N["ridge"].ridged(x, y, z, 5, 15.0, gain=0.6)         # crests and valleys, 2-40 px
    f["plateau"] = N["belt"].fbm(qx, qy, qz, 3, 2.2, start=4)
    f["erode"] = N["hill"].ridged(x, y, z, 5, 18.0, gain=0.6)       # valley/crest network, 1-60 px
    f["moist"] = N["moist"].fbm(qx, qy, qz, 6, 1.6, gain=0.55)
    f["patch"] = N["moist"].fbm(x, y, z, 5, 10.0, gain=0.62, start=8)
    f["temp"] = N["temp"].fbm(x, y, z, 4, 1.6)
    f["var_a"] = N["var"].fbm(x, y, z, 5, 4.0, gain=0.6, start=0)
    f["var_b"] = N["var"].fbm(x, y, z, 4, 2.2, start=5)
    f["var_c"] = N["var"].fbm(x, y, z, 3, 40.0, start=9)
    f["ice1"] = N["ice"].fbm(x, y, z, 6, 2.6, start=0)
    f["ice2"] = N["ice"].fbm(x, y, z, 4, 13.0, start=6)
    f["crack"] = N["ice"].ridged(x, y, z, 3, 20.0, start=10)
    f["shelf"] = N["shelf"].fbm(x, y, z, 3, 1.6)
    f["pop"] = N["city"].fbm(qx, qy, qz, 5, 3.0, gain=0.55, start=0)
    f["net"] = N["city"].ridged(x, y, z, 3, 16.0, start=7)
    f["cwid"] = N["cord"].fbm(x, y, z, 3, 3.2, start=0)          # range width along its length
    f["cgate"] = N["cord"].fbm(x, y, z, 2, 2.0, start=3)         # breaks the coastal cordillera into chains
    f["cjit"] = N["cord"].fbm(x, y, z, 3, 2.6, start=5)          # wanders the cordillera off the coast contour
    f["dune"] = N["dune"].fbm(x, y, z * 4.0, 3, 20.0, gain=0.55)  # streaks long east-west (trade-wind dunes)
    f["erg"] = N["dune"].fbm(x, y, z, 3, 3.5, start=3)           # where the sand seas are
    f["icelon"] = N["ice"].fbm(x, y, z, 3, 1.3, start=13)        # large swings of the polar ice edge
    # sea-ice leads: ridged noise on a domain squeezed along x, so cracks run as long near-parallel lines
    f["lead"] = N["ice"].ridged(x * 3.0, y, z, 2, 7.0, start=16)
    return f


def lut2d(table, t_nodes, m_nodes, T, M):
    """Bilinear lookup of an (nT, nM, 3) colour table at fractional table positions of T and M"""
    nT, nM = len(t_nodes), len(m_nodes)
    ti = np.interp(T, t_nodes, np.arange(nT)).astype(np.float32)
    mi = np.interp(M, m_nodes, np.arange(nM)).astype(np.float32)
    t0 = np.clip(np.floor(ti).astype(np.int32), 0, nT - 2)
    m0 = np.clip(np.floor(mi).astype(np.int32), 0, nM - 2)
    ft = (ti - t0)[..., None]
    fm = (mi - m0)[..., None]
    c00, c10, c01, c11 = table[t0, m0], table[t0 + 1, m0], table[t0, m0 + 1], table[t0 + 1, m0 + 1]
    return (c00 * (1 - ft) + c10 * ft) * (1 - fm) + (c01 * (1 - ft) + c11 * ft) * fm


def sphere_gradient(f):
    """|grad f| in units per radian of arc: central differences, wrapping in longitude, east step scaled by cos lat"""
    h, w = f.shape
    cl = np.maximum(np.cos(row_lat(h)), 0.05).astype(np.float32)[:, None]
    de = (np.roll(f, -1, 1) - np.roll(f, 1, 1)) / (2.0 * (2.0 * math.pi / w) * cl)
    fp = np.pad(f, ((1, 1), (0, 0)), mode="edge")
    dn = (fp[:-2] - fp[2:]) / (2.0 * (math.pi / h))
    return np.sqrt(de * de + dn * dn)


def offset_rows(a, offsets):
    """out[r, c] = a[r, (c + offsets[r]) % w]: reads each row a per-row number of pixels to the east"""
    h, w = a.shape
    cols = (np.arange(w)[None, :] + np.round(offsets).astype(np.int64)[:, None]) % w
    return np.take_along_axis(a, cols, 1)


def rain_shadow(m):
    """Mountains upwind of each pixel: east of it in the trade-wind belt, west of it in the westerlies"""
    h, w = m.shape
    lat = row_lat(h)
    a = np.degrees(np.abs(lat))
    cl = np.maximum(np.cos(lat), 0.15)
    trade = (1.0 - smoothstep(24.0, 32.0, a))[:, None]
    west = (smoothstep(28.0, 36.0, a) * (1.0 - smoothstep(62.0, 70.0, a)))[:, None]
    acc = np.zeros_like(m)
    for deg in (2.0, 4.5, 8.0):
        d = deg / 360.0 * w / cl
        acc += trade * offset_rows(m, d) + west * offset_rows(m, -d)
    return acc / 3.0


# Temperature (rows, cold -> hot) x moisture (columns, dry -> wet), satellite-image colours (sRGB)
BIOME_T = [0.0, 0.22, 0.40, 0.58, 0.78, 1.0]
BIOME_M = [0.0, 0.28, 0.50, 0.72, 1.0]
BIOME = np.array([
    # dry ............................................................................ wet
    [(146, 142, 134), (136, 134, 126), (128, 128, 122), (122, 124, 120), (118, 122, 120)],   # polar desert
    [(124, 114, 96), (108, 102, 82), (88, 90, 68), (70, 80, 58), (60, 74, 56)],             # tundra
    [(150, 134, 102), (118, 112, 78), (72, 84, 48), (40, 58, 34), (32, 50, 30)],            # steppe / boreal
    [(182, 158, 116), (148, 134, 90), (96, 104, 56), (52, 76, 36), (38, 64, 30)],           # temperate
    [(208, 176, 128), (176, 146, 96), (124, 118, 66), (60, 84, 36), (34, 62, 26)],          # subtropical
    [(212, 180, 130), (182, 150, 98), (114, 112, 58), (46, 74, 30), (26, 52, 22)],          # tropical
], np.float32) / 255.0

OCEAN_ABYSS = rgb(7, 17, 44)
OCEAN_DEEP = rgb(10, 25, 60)
OCEAN_SLOPE = rgb(15, 38, 80)
OCEAN_SHELF = rgb(24, 62, 106)
OCEAN_SHALLOW = rgb(46, 118, 140)      # warm, very shallow banks
OCEAN_COLD = rgb(14, 32, 56)           # greyer high-latitude water
DESERT_RED = rgb(172, 108, 70)
SALT = rgb(212, 202, 182)
ROCK = rgb(112, 102, 92)
ROCK_DARK = rgb(62, 58, 54)
SNOW = rgb(228, 234, 240)
ICE_SHEET = rgb(226, 232, 238)
ICE_BLUE = rgb(188, 204, 222)
SEA_ICE = rgb(214, 222, 230)
SEA_ICE_THIN = rgb(112, 132, 152)
ERG_SAND = rgb(214, 168, 108)          # sand seas
GREEN_TINT = np.array([0.92, 1.06, 0.92], np.float32)   # wet valley floors
LAKE_DARK = rgb(16, 36, 58)            # fresh-water lakes
LAKE_BRINE = rgb(122, 120, 88)         # shallow brine in arid basins
SALT_CRUST = rgb(214, 206, 186)        # dry salt crusts


def build_planet(fields):
    """Turns the noise fields into albedo (sRGB float), masks (float) and the land height. Returns a dict."""
    h, w = PH, PW
    lat = np.broadcast_to(row_lat(h)[:, None], (h, w)).astype(np.float32)
    alat = np.degrees(np.abs(lat)).astype(np.float32)
    e = fields["cont"]

    # sea level by area, anti-aliased coastline from the elevation gradient (in pixels)
    thr = area_quantile(e, OCEAN_FRACTION)
    gx = (np.roll(e, -1, 1) - np.roll(e, 1, 1)) * 0.5
    ep = np.pad(e, ((1, 1), (0, 0)), mode="edge")
    gy = (ep[2:] - ep[:-2]) * 0.5
    grad = np.sqrt(gx * gx + gy * gy) + 1e-6
    land = np.clip(0.5 + (e - thr) / (1.2 * grad), 0.0, 1.0)
    hard_land = e > thr

    # land height: low plains rising inland, plateaus, mountain ranges, hills; 0 at the coast
    hl = np.clip(e - thr, 0.0, None) / float(e.max() - thr)
    inland = smoothstep(0.0, 0.05, hl)
    # ranges: bands along the zero lines of a low-frequency noise (long curving chains), only inside belts, carved
    # by ridged detail into crests and valleys; they dominate the top of the height range. The band width uses the
    # true angular distance to the zero line, |s| / |grad s|, so ranges stay narrow where the noise is flat.
    # The width also swells and pinches along each chain (0.4x .. 1.6x), so no range is a constant-width stripe.
    wvar = 0.7 + 0.9 * smoothstep(-0.3, 0.3, fields["cwid"])
    width = math.radians(1.1) * (0.7 + 0.6 * smoothstep(-0.3, 0.3, fields["plateau"])) * wvar

    px, py, pz, _ = sphere_rows(w, h, 0, h)

    def chain(f, start):
        """Envelope (0..1) of a range along the zero line of f, and its relief: not one crest line but several
        roughly parallel ridges. A ridged noise is evaluated on a domain that advances ~1 lattice unit per range
        width across the chain (with the signed distance u) but only slowly along it, so its crests run along the
        range and fork, end and step en echelon; highest near the axis, lower ridges and foothills to the sides."""
        u = f / ((sphere_gradient(f) + 1e-3) * width)               # signed distance to the axis, in widths
        env_f = 0.55 * np.exp(-u * u) + 0.45 * np.exp(-(u / 3.2) ** 2)
        uc = np.clip(u, -5.0, 5.0).ravel().astype(np.float32)
        rid = N_SPINE.ridged(18.0 * px + 0.75 * uc, 18.0 * py - 0.55 * uc, 18.0 * pz + 0.45 * uc, 3, 1.0, gain=0.55,
                             start=start).reshape(h, w)
        relief = (np.exp(-(u / 2.4) ** 2) * (0.25 + 0.75 * smoothstep(0.05, 0.75, rid))
                  * (0.6 + 0.4 * np.exp(-u * u)))
        return env_f, relief

    # interior ranges along the (jittered) zero line of the spine noise, and cordilleras that roughly follow the
    # coast inland (a jittered iso-line of the blurred continent field), each switched on in different stretches;
    # a second low-frequency gate breaks both into separate chains (complementary halves: where one is gated off
    # the other may run), so no range traces one smooth line for thousands of km
    s = fields["spine"] + 0.10 * fields["cjit"]
    belt = smoothstep(0.0, 0.35, fields["belt"]) * smoothstep(-0.30, 0.02, -fields["cgate"])
    low_s = blur_sphere(fields["low"], 8.0)
    cord_gate = smoothstep(0.05, 0.35, -fields["belt"]) * smoothstep(-0.12, 0.22, fields["cgate"])
    env_s, rel_s = chain(s, 4)
    env_c, rel_c = chain(low_s - (thr + 0.08 + 0.05 * fields["cjit"]), 8)
    env = np.maximum(belt * env_s, cord_gate * env_c)
    relief = np.maximum(belt * rel_s, cord_gate * rel_c)
    mdet = fields["mdet"]
    erode = fields["erode"]
    # the crest lines of the ridged erosion field are used as dendritic VALLEYS (carved down, darker), not crests
    valley = smoothstep(0.62, 0.90, erode)
    mountains = relief * (0.30 + 0.70 * mdet) * (0.6 + 0.4 * smoothstep(-0.2, 0.4, fields["belt"]))
    plateau = smoothstep(0.15, 0.55, fields["plateau"]) * smoothstep(0.02, 0.2, hl)
    lowland = smoothstep(0.0, 0.35, hl)
    height = (0.10 * lowland + 0.16 * plateau * (1.0 - 0.25 * valley) + 0.05 * (1.0 - valley) * (0.3 + 0.7 * lowland)
              + 1.0 * mountains * (1.0 - 0.45 * valley)) * inland
    # ramp the land up from the shore over ~20 px, so the coastline is not the steepest step of the map (it used to
    # jump 0 -> 0.07 in 1-2 px and the normal map embossed every coast while inland ranges barely showed; a short
    # ramp up to a raised interior also drew every such coast as one long escarpment with a black shadow)
    coast_ramp = (smoothstep(0.5, 1.0, blur_sphere(land, 5.0))
                  * np.maximum(smoothstep(0.5, 1.0, blur_sphere(land, 12.0)), 0.35))   # small islands keep relief
    height = np.where(hard_land, height * coast_ramp, 0.0).astype(np.float32)
    height /= float(height.max())                                   # no clipping: crests keep their shape

    # climate
    ocean = 1.0 - land
    near = blur_sphere(ocean, 16.0)                     # ~3 deg: coastal climate
    far = blur_sphere(ocean, 48.0)                      # ~8 deg: continental interiors are dry
    shadow = rain_shadow(blur_sphere(mountains * inland * hard_land, 4.0))
    t_lat = 1.0 - (alat / 90.0) ** 1.35
    temp = t_lat - 0.60 * height + 0.09 * fields["temp"]
    jit_lat = np.clip(alat + 7.0 * fields["temp"], 0.0, 90.0)
    m_lat = np.interp(jit_lat, [0, 7, 14, 21, 30, 40, 50, 60, 75, 90],
                      [0.90, 0.84, 0.60, 0.26, 0.20, 0.46, 0.70, 0.66, 0.46, 0.32]).astype(np.float32)
    moist = (m_lat + 0.55 * fields["moist"] + 0.22 * fields["patch"] + 0.30 * (near - 0.25)
             + 0.30 * (far - 0.35) - 0.10 * height - 0.9 * shadow + 0.10 * (valley - 0.2))   # valleys wetter

    # land colour from the biome table, then hue and brightness variation
    col = lut2d(BIOME, BIOME_T, BIOME_M, np.clip(temp, 0, 1), np.clip(moist, 0, 1))
    dry = 1.0 - smoothstep(0.10, 0.36, moist)
    hot = smoothstep(0.45, 0.75, temp)
    col = mix(col, DESERT_RED[None, None], (dry * hot * smoothstep(-0.05, 0.45, fields["var_b"]) * 0.7)[..., None])
    # sand seas (ergs): orange sand with dune streaks stretched east-west along the trade winds
    erg = dry * hot * smoothstep(-0.1, 0.4, fields["erg"]) * (1.0 - smoothstep(0.06, 0.22, height))
    col = mix(col, ERG_SAND[None, None], (erg * 0.5)[..., None])
    col = col * (1.0 + erg * 0.20 * fields["dune"])[..., None]
    salt = dry * hot * smoothstep(0.55, 0.80, fields["var_c"]) * 0.5
    salt = salt * smoothstep(0.12, 0.30, blur_small(salt, 1.5))     # salt flats, no isolated near-white specks
    col = mix(col, SALT[None, None], salt[..., None])
    col = col * (1.0 + 0.10 * fields["var_a"] + 0.09 * fields["var_c"] + 0.07 * fields["patch"])[..., None]
    # terrain texture: dark dendritic valleys (slightly greener where wet); no bright vein network where dry
    tex = -valley * (0.09 + 0.07 * dry) + (erode - 0.3) * 0.08 * (1.0 - dry)
    col = col * (1.0 + tex)[..., None]
    col = mix(col, col * GREEN_TINT[None, None], (valley * (1.0 - dry) * 0.35)[..., None])
    # mountains: darker valleys, lighter crests, bare rock up high, snow above a latitude-dependent snow line
    col = col * (1.0 + env * (0.25 * mdet - 0.10))[..., None]
    rock_w = smoothstep(0.15, 0.45, height) * (0.30 + 0.70 * mdet) * (0.50 + 0.50 * dry)
    rock = mix(ROCK_DARK[None, None], ROCK[None, None], mdet[..., None])
    rock = mix(rock, col * 0.78, (dry * 0.55)[..., None])        # desert ranges: darker local ground, not grey
    col = mix(col, rock, rock_w[..., None])
    # snow from the smoothed height and crest field (no single-pixel peaks), soft onset, then every patch smaller
    # than ~6 px is dropped (blurred and re-thresholded) so no salt-like specks dot the ranges
    hs = blur_sphere(height, 1.5)
    ms = blur_small(mdet, 1.0)
    snowline = 0.95 * t_lat ** 1.4 + 0.05 * fields["ice1"]
    snow_m = 1.6 * (hs - snowline) + 0.6 * (ms - 0.55) - 0.15 * valley       # crests first, not valleys
    snow = (smoothstep(-0.05, 0.25, snow_m) * smoothstep(0.08, 0.25, env)
            * (0.3 + 0.7 * smoothstep(0.25, 0.65, ms + 0.6 * (hs - snowline))))
    snow = snow * smoothstep(0.30, 0.55, blur_small(snow, 1.0))
    col = mix(col, SNOW[None, None], (snow * 0.95)[..., None])

    # where the polar ice edge sits: large low-frequency swings (+-9 deg) plus geography: continental land and
    # coasts with land upwind to the west are colder, so ice reaches further equatorward there; open ocean far
    # from land (warm currents) keeps it poleward
    cl_row = np.maximum(np.cos(row_lat(h)), 0.15)
    west_land = sum(offset_rows(land, -deg / 360.0 * w / cl_row) for deg in (3.0, 6.0, 10.0)) / 3.0
    shift = np.clip(8.0 * np.clip(fields["icelon"] / 0.35, -1.5, 1.5) + 6.0 * (0.55 - far) + 3.0 * west_land,
                    -9.0, 10.0).astype(np.float32)
    # the shift redistributes ice, it does not add any: each hemisphere's mean over 55-75 deg is removed, so the
    # average edge stays near 66 deg
    wts = area_weights(h, w)
    for hemi in (lat > 0, lat < 0):
        sel = hemi & (alat > 55.0) & (alat < 75.0)
        shift -= np.where(hemi, float((shift * wts)[sel].sum() / wts[sel].sum()), 0.0).astype(np.float32)

    # ice sheets on land above ~65 deg (further on high ground and where the shift says), jagged edge, rock outcrops
    cap = alat + 0.6 * shift + 5.5 * fields["ice1"] + 1.8 * fields["ice2"]
    land_ice = smoothstep(64.5, 66.0, cap + 8.0 * height)
    ice_col = mix(ICE_BLUE[None, None], ICE_SHEET[None, None],
                  smoothstep(-0.5, 0.3, fields["var_a"] + 0.3 * fields["ice2"])[..., None])
    ice_col = ice_col * (1.0 - 0.025 * smoothstep(0.5, 0.9, fields["crack"]))[..., None]
    outcrop = smoothstep(0.55, 0.85, mdet) * smoothstep(0.25, 0.5, env)
    ice_col = mix(ice_col, ROCK_DARK[None, None], (outcrop * 0.7)[..., None])
    col = mix(col, ice_col, land_ice[..., None])

    # ocean: coarse-field depth -> abyss .. slope .. shelf (shelf width varies), warm shallow banks, colder water
    dl = thr - fields["low"]                              # depth in the smooth field (negative in bays)
    depth = np.clip(thr - e, 0.0, None)
    shelf_w = 0.015 + 0.085 * smoothstep(-0.25, 0.45, fields["shelf"])
    shelf = 1.0 - smoothstep(shelf_w * 0.55, shelf_w, dl)
    slope = 1.0 - smoothstep(shelf_w, shelf_w + 0.14, dl)
    abyss = smoothstep(0.22, 0.55, dl)
    oc = mix(OCEAN_DEEP[None, None], OCEAN_ABYSS[None, None], abyss[..., None])
    oc = mix(oc, OCEAN_SLOPE[None, None], slope[..., None])
    oc = mix(oc, OCEAN_SHELF[None, None], (shelf * 0.9)[..., None])
    warm = smoothstep(0.62, 0.85, t_lat)
    vshallow = (1.0 - smoothstep(0.0, 0.03, depth)) * smoothstep(0.1, 0.4, fields["var_b"])
    oc = mix(oc, OCEAN_SHALLOW[None, None], (vshallow * warm * 0.75)[..., None])
    oc = mix(oc, OCEAN_COLD[None, None], (smoothstep(40.0, 65.0, alat) * 0.5)[..., None])
    oc = oc * (1.0 + 0.05 * fields["var_b"])[..., None]
    # inland lakes: dark fresh water in wet climates; in arid basins shallow ochre brine and white salt crusts
    # instead of deep-ocean navy (the crusts are not open water, so they get no glint)
    lake = (1.0 - land) * (1.0 - smoothstep(0.12, 0.32, near)) * (1.0 - smoothstep(0.35, 0.6, far))
    land_moist = blur_sphere(moist * land, 6.0) / np.maximum(blur_sphere(land, 6.0), 0.05)
    arid = (1.0 - smoothstep(0.12, 0.34, land_moist)) * smoothstep(0.30, 0.50, temp)
    crust = smoothstep(-0.1, 0.3, fields["var_c"] + 0.6 * fields["var_b"])
    lake_c = mix(LAKE_BRINE[None, None], SALT_CRUST[None, None], crust[..., None])
    oc = mix(oc, LAKE_DARK[None, None], (lake * (1.0 - arid) * 0.6)[..., None])
    oc = mix(oc, lake_c, (lake * arid * 0.92)[..., None])
    salt_pan = lake * arid * crust

    # sea ice: solid pack above ~70 deg (shifted like the ice sheets), a wide marginal zone of broken floes whose
    # concentration fades out over ~55-66 deg, long thin leads
    sea_cap = alat + shift + 5.0 * fields["ice1"]
    solid = smoothstep(69.5, 72.5, sea_cap + 3.0 * fields["ice2"] + 1.5 * fields["var_c"])
    conc = smoothstep(55.0, 66.0, sea_cap + 2.5 * fields["ice2"])       # ice concentration of the marginal zone
    floes = (smoothstep(-0.15, 0.25, fields["ice2"] * 0.8 + 0.35 * fields["var_c"] + (sea_cap - 64.0) / 6.0)
             * smoothstep(55.0, 64.0, sea_cap))
    floes = np.maximum(floes * (0.45 + 0.55 * conc), 0.35 * conc)        # thin grey apron under the floes
    leads = smoothstep(0.90, 0.98, fields["lead"])
    sea_ice = np.maximum(solid, floes) * (1.0 - leads * (0.30 - 0.18 * solid))
    thin = smoothstep(0.0, 0.7, sea_ice)
    ice_c = mix(SEA_ICE_THIN[None, None], SEA_ICE[None, None], thin[..., None])
    ice_c = ice_c * (1.0 + 0.05 * fields["var_a"])[..., None]
    oc = mix(oc, ice_c, sea_ice[..., None])

    albedo = np.clip(mix(oc, col, land[..., None]), 0.0, 1.0)

    # masks
    water = blur_small((1.0 - land) * (1.0 - sea_ice) * (1.0 - 0.9 * salt_pan), 0.6)

    # city lights: towns scattered by a density map (point process), joined by faint networks
    near_coast = blur_sphere(ocean, 4.0)                 # within ~1 deg of water
    coast_w = 0.25 + 0.75 * smoothstep(0.02, 0.25, near_coast)
    habit = (np.exp(-((temp - 0.62) / 0.17) ** 2) * (0.15 + 0.85 * smoothstep(0.15, 0.40, moist))
             * (1.0 - smoothstep(0.10, 0.32, height)) * (1.0 - land_ice))
    populated = smoothstep(0.0, 0.40, fields["pop"])
    density = (hard_land * habit * populated * coast_w).astype(np.float32)
    lights = city_lights(density, fields["net"])

    return {"albedo": albedo, "water": water, "lights": lights, "height": height, "land": land, "thr": thr,
            "sea_ice": sea_ice, "temp": temp, "moist": moist, "env": env, "mountains": mountains}


def splat_points(acc, w, h, lon, lat, flux, sigma):
    """Adds Gaussian dots (sub-pixel centres, horizontal sigma widened by 1/cos lat so they are round on the sphere)
    into the flat w*h array acc. Each dot's weights are normalised so it adds exactly its flux."""
    col = (lon / (2.0 * math.pi) + 0.5) * w - 0.5                 # continuous pixel coordinates (centre = integer)
    row = (0.5 - lat / math.pi) * h - 0.5
    stretch = np.minimum(1.0 / np.maximum(np.cos(lat), 1e-3), 40.0)
    sx, sy = sigma * stretch, sigma * np.ones_like(stretch)
    hx = np.ceil(3.0 * sx).astype(np.int64)
    hy = np.ceil(3.0 * sy).astype(np.int64)
    keys = hx * 1000 + hy
    idx_all, w_all = [], []
    for key in np.unique(keys):
        sel = np.nonzero(keys == key)[0]
        kx, ky = int(key // 1000), int(key % 1000)
        c0 = np.round(col[sel]).astype(np.int64)
        r0 = np.round(row[sel]).astype(np.int64)
        ox = np.arange(-kx, kx + 1)
        oy = np.arange(-ky, ky + 1)
        dx = (c0[:, None] + ox[None, :]) - col[sel][:, None]
        dy = (r0[:, None] + oy[None, :]) - row[sel][:, None]
        wx = np.exp(-dx * dx / (2.0 * sx[sel][:, None] ** 2))
        wy = np.exp(-dy * dy / (2.0 * sy[sel][:, None] ** 2))
        wgt = wy[:, :, None] * wx[:, None, :]
        wgt *= (flux[sel] / wgt.sum(axis=(1, 2)))[:, None, None]
        rr = np.broadcast_to(r0[:, None, None] + oy[None, :, None], wgt.shape)
        cc = np.broadcast_to((c0[:, None, None] + ox[None, None, :]) % w, wgt.shape)
        ok = (rr >= 0) & (rr < h)
        idx_all.append((rr * w + cc)[ok])
        w_all.append(wgt[ok])
    acc += np.bincount(np.concatenate(idx_all), weights=np.concatenate(w_all), minlength=w * h)


def city_lights(density, net, n_towns=400000, n_villages=1500000, n_metros=26, seed=5150):
    """Night lights: towns drawn by rejection sampling against the density map (fixed seed), power-law sizes, each a
    small pre-filtered Gaussian, plus many faint villages; faint lit networks follow ridged-noise lines inside
    populated land. The acceptance falls off faster than the density, so thinly settled land between regions stays
    dark, and a few metro cores (tight clusters of bright towns at the densest places) stand out. Densest regions
    stay a network of separate points (largest G > 0.5 blob ~100-150 px)."""
    h, w = density.shape
    rng = np.random.default_rng(seed)
    dmax = max(float(density.max()), 1e-6)

    def lookup(lon, lat):
        col = np.clip(((lon / (2 * math.pi) + 0.5) * w).astype(np.int64), 0, w - 1)
        row = np.clip(((0.5 - lat / math.pi) * h).astype(np.int64), 0, h - 1)
        return density[row, col]

    def draw(n, power, top=0.6):
        # acceptance saturates at 35 % of the peak density (probability top), so even the densest regions keep gaps
        # between towns instead of merging into one blob; below that it falls off as a power of the density
        lon = rng.uniform(-math.pi, math.pi, n)
        lat = np.arcsin(rng.uniform(-1.0, 1.0, n))
        d = lookup(lon, lat)
        keep = rng.random(n) < (np.minimum(d / dmax, 0.35) / 0.35) ** power * top
        return lon[keep], lat[keep], d[keep]

    lon, lat, d = draw(n_towns, 1.1, 0.5)
    size = np.minimum(rng.random(lon.size) ** -1.3, 25.0) * (0.5 + d)
    vlon, vlat, _ = draw(n_villages, 1.6)                      # villages: flux 0.3-0.9, never bright on their own
    # metro cores: centres where the density is highest, each 8-16 bright cities within ~0.3-0.6 deg
    cands = np.stack(draw(60000, 2.0)[:2], 1)
    centres = []                                                # at least 4 deg apart, so no two cores merge
    for lo0, la0 in cands:
        if len(centres) >= n_metros:
            break
        p0 = (math.cos(la0) * math.cos(lo0), math.cos(la0) * math.sin(lo0), math.sin(la0))
        if all(p0[0] * q[0] + p0[1] * q[1] + p0[2] * q[2] < math.cos(math.radians(4.0)) for q in centres):
            centres.append(p0)
    mlon, mlat, msize = [], [], []
    for cx_, cy_, cz_ in centres:
        lo0, la0 = math.atan2(cy_, cx_), math.asin(cz_)
        k = int(rng.integers(8, 16))
        spread = math.radians(rng.uniform(0.3, 0.6))
        r = np.abs(rng.normal(0.0, spread, k))
        th = rng.uniform(0.0, 2.0 * math.pi, k)
        la = la0 + r * np.cos(th)
        lo = lo0 + r * np.sin(th) / max(math.cos(la0), 0.2)
        mlon.append(lo); mlat.append(la); msize.append(3.0 + 7.0 * np.exp(-(r / spread) ** 2))
    mlon, mlat, msize = np.concatenate(mlon), np.concatenate(mlat), np.concatenate(msize)
    on_land = lookup(mlon, mlat) > 0
    lon = np.concatenate([lon, vlon, mlon[on_land]])
    lat = np.concatenate([lat, vlat, mlat[on_land]])
    size = np.concatenate([size, 0.6 * (0.5 + rng.random(vlon.size)), msize[on_land]])
    acc = np.zeros(w * h, np.float64)
    splat_points(acc, w, h, lon, lat, size, 0.55 + 0.12 * np.log10(np.maximum(size, 1.0)))
    lights = acc.reshape(h, w).astype(np.float32)
    # towns faint, cities bright, plus a capped sprawl glow (the sprawl alone never reaches G = 0.5)
    lights = 1.0 - np.exp(-lights * 0.35) + np.minimum(0.22, 0.28 * blur_small(lights, 2.0))
    lanes = smoothstep(0.86, 0.98, net) * smoothstep(0.15, 0.6, density / dmax)
    lights = np.maximum(lights, 0.22 * blur_small(lanes.astype(np.float32), 0.6))
    print("  city lights: {} towns, {} metro cores".format(lon.size, len(centres)))
    return np.clip(lights, 0.0, 1.0)


def normal_from_height(height, land=None, tilt_deg=20.0, soft=None, max_deg=32.0):
    """(east, north, up) normal of the land height, wrapping in longitude, 1/cos(lat) east scaling; water (land
    coverage 0) stays exactly flat. Green = +north (OpenGL-style +Y): the planet material decodes the map in its own
    east/north/up frame, NOT UE tangent space, so it must not be flipped to DirectX -Y.
    With the land coverage given, the strip within ~6 px of the shore is excluded from the strength normalisation
    and its tilt is faded by coast distance, so the steepest 0.5 % that set the strength are inland relief.
    soft (0..1) blends in a 1-px blur of the height first (used on the ranges, so crests are rounded instead of
    flipping the normal within one pixel); slopes roll off smoothly toward max_deg instead of being clamped."""
    if soft is not None:
        height = height + soft * (blur_small(height, 0.9) - height)
    h, w = height.shape
    dlon = 2.0 * math.pi / w
    dlat = math.pi / h
    cl = np.maximum(np.cos(row_lat(h)), 0.05).astype(np.float32)[:, None]
    de = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) / (2.0 * dlon * cl)
    hp = np.pad(height, ((1, 1), (0, 0)), mode="edge")
    dn = (hp[:-2] - hp[2:]) / (2.0 * dlat)                  # row 0 is north
    g = np.sqrt(de * de + dn * dn)
    # fade out over 75-88 deg (ice-sheet domes; 1/cos(lat) would amplify pixel steps there) and cap the tilt
    fade = (1.0 - smoothstep(75.0, 88.0, np.degrees(np.abs(row_lat(h))))).astype(np.float32)[:, None]
    inland = height > 0
    if land is not None:
        coast = smoothstep(0.5, 0.95, blur_sphere(land, 4.0))
        fade = fade * land * coast
        inland = inland & (coast > 0.999)
    land_g = g[inland]
    k = math.tan(math.radians(tilt_deg)) / max(float(np.percentile(land_g, 99.5)), 1e-6) if land_g.size else 0.0
    nx, ny = -k * de * fade, -k * dn * fade
    slope = np.sqrt(nx * nx + ny * ny)
    smax = math.tan(math.radians(max_deg))
    cap = smax * np.tanh(slope / smax) / np.maximum(slope, 1e-6)
    nx, ny, nz = nx * cap, ny * cap, np.ones_like(height)
    inv = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz)
    return np.dstack([nx * inv, ny * inv, nz * inv]).astype(np.float32), k


# ----------------------------------------------------------------------------------------------------------------
# Clouds
# ----------------------------------------------------------------------------------------------------------------
CLOUD_NOISE = {name: Noise(seed) for name, seed in (("warp", 2101), ("base", 2202), ("mid", 2303),
                                                       ("puff", 2404), ("cirrus", 2505), ("jit", 2606),
                                                       ("front", 2707), ("thin", 2808), ("deck", 2909))}
CLOUD_FIELDS = ("dens", "cyc", "puff", "fine", "cir", "thin", "fib", "tcap", "eyeo", "eyew", "shade")

# kind, lat deg, lon deg, radius deg, twist rad, eye radius deg (tropical), strength, arms, arm pitch
CYCLONES = [
    ("tropical", 17.0, -38.0, 8.0, 4.0, 0.42, 0.90, 2, 1.4),     # northern hemisphere hurricane
    ("tropical", -14.0, 128.0, 7.0, 3.6, 0.38, 0.80, 2, 1.4),    # southern
    ("extra", 54.0, 150.0, 8.5, 1.1, 0.0, 0.70, 1, 1.9),         # extratropical lows: comma cloud + trailing front
    ("extra", -50.0, -95.0, 9.0, 1.2, 0.0, 0.70, 1, 1.9),
]


def _sph(lat_deg, lon_deg):
    la, lo = math.radians(lat_deg), math.radians(lon_deg)
    return np.array([math.cos(la) * math.cos(lo), math.cos(la) * math.sin(lo), math.sin(la)])


def _cyclone_frame(lat_c, lon_c):
    c = _sph(lat_c, lon_c)
    b1 = np.cross([0.0, 0.0, 1.0], c)                       # east at the centre
    b1 /= np.linalg.norm(b1)
    b2 = np.cross(c, b1)                                     # north at the centre
    return [float(v) for v in c], [float(v) for v in b1], [float(v) for v in b2]


def cyclone_warp(x, y, z, amount=1.0):
    """Rotates the noise domain around each cyclone centre by an angle that grows toward it (anticlockwise in the
    north, clockwise in the south). amount scales the twist: the background fields get only 0.25 of it, so they bend
    around a storm without being wound into concentric streaks (the storm's own bands are drawn analytically)."""
    qx, qy, qz = x.copy(), y.copy(), z.copy()
    for kind, lat_c, lon_c, rad_deg, twist, eye_deg, strength, arms, pitch in CYCLONES:
        (cx, cy, cz), _, _ = _cyclone_frame(lat_c, lon_c)
        dd = np.arccos(np.clip(x * cx + y * cy + z * cz, -1.0, 1.0)) / math.radians(rad_deg)
        sign = 1.0 if lat_c > 0 else -1.0
        theta = (-sign * amount * twist * np.exp(-dd * dd * 1.2)
                 * np.minimum(1.0, 1.0 / np.maximum(dd, 0.05)) ** 0.3)
        ct, st = np.cos(theta), np.sin(theta)
        # Rodrigues: p' = p cos t + (c x p) sin t + c (c . p)(1 - cos t), applied to the current warped points
        kx = cy * qz - cz * qy
        ky = cz * qx - cx * qz
        kz = cx * qy - cy * qx
        kd = (cx * qx + cy * qy + cz * qz) * (1.0 - ct)
        qx, qy, qz = qx * ct + kx * st + cx * kd, qy * ct + ky * st + cy * kd, qz * ct + kz * st + cz * kd
    return qx, qy, qz


def cyclone_density(x, y, z, puff, cells):
    """Cloud density of the cyclones, built in each one's own frame (puff: 0..1 cumulus cells, cells: 0..1 convective
    clusters, both on the unwarped points). Returns (extra, calm, eye_o, eye_w, shade): an additive density, a 0..1
    factor by which the background noise is damped (so the designed structure reads instead of drowning in the
    zonal noise), an opacity profile with its blend weight for the tropical cores, and a multiplier that puts faint
    curved banding into their central overcast.
    Only these analytic arms are wound into spirals; the background noise around a storm is bent by 0.25 of its
    twist at most. Tropical: spiral rain bands broken into convective clusters, a central dense overcast with a
    ragged edge, a clear eye inside a bright eyewall ring with a slightly thinner moat around it. Extratropical: a
    comma whose single arm winds cyclonically into the low, a narrow dry slot in the arm's trough, a warm-front
    shield ahead of the triple point, a cold-front band trailing equatorward from it in an arc that bows east, a
    clearer warm sector ahead of the front and broken cold-air cloud behind it; arm and front break into clusters."""
    extra = np.zeros_like(x)
    calm = np.zeros_like(x)
    eye_o = np.zeros_like(x)
    eye_w = np.zeros_like(x)
    shade = np.ones_like(x)
    for kind, lat_c, lon_c, rad_deg, twist, eye_deg, strength, arms, pitch in CYCLONES:
        (cx, cy, cz), b1, b2 = _cyclone_frame(lat_c, lon_c)
        dot = np.clip(x * cx + y * cy + z * cz, -1.0, 1.0)
        d = np.arccos(dot)
        dd = d / math.radians(rad_deg)
        sign = 1.0 if lat_c > 0 else -1.0
        pe = x * b1[0] + y * b1[1] + z * b1[2]
        pn = x * b2[0] + y * b2[1] + z * b2[2]
        env = np.exp(-dd * dd * 1.5)
        if kind == "tropical":
            phi = np.arctan2(pn, pe)
            lr = np.log(np.maximum(dd, 0.02))
            spiral = 0.5 + 0.5 * np.cos(arms * (phi + sign * pitch * lr))
            feeder = 0.5 + 0.5 * np.cos((arms + 1) * (phi + sign * 1.15 * pitch * lr) + 1.7)
            # main rain bands narrower than a cosine plus thinner feeder bands, tapering outward, broken along their
            # length into convective clusters, with clear lanes between them outside the central overcast
            band = np.maximum(smoothstep(0.50, 0.97, spiral), 0.7 * smoothstep(0.75, 0.99, feeder))
            reach = 1.0 - smoothstep(0.85 + 0.4 * cells, 1.5 + 0.3 * cells, dd)     # bands end at different radii
            arm = band * reach * (0.45 + 0.55 * cells) * (0.45 + 1.1 * puff)
            lanes = (1.0 - band) * smoothstep(0.34, 0.58, dd)
            term = strength * np.exp(-(dd / 1.25) ** 2) * (1.7 * arm - 0.9 * lanes)
            # central dense overcast, round with a slightly ragged edge
            term += 2.2 * strength * np.exp(-(dd / (0.34 + 0.05 * cells)) ** 2)
            eye = math.radians(eye_deg)
            term -= 3.5 * np.exp(-(d / eye) ** 2)
            c = 0.9 * np.exp(-(dd / 1.1) ** 2)
            # core opacity: clear eye, a smooth bright eyewall ring (~1-2 eye radii), then a broken, slightly
            # thinner moat around ~2.8 radii before the textured overcast takes over
            r = d / eye * (1.0 + 0.14 * (puff - 0.5))
            o = 0.08 + 0.92 * smoothstep(0.75, 1.15, r)
            o -= (0.26 * np.exp(-((r - 2.8) / 0.7) ** 2) * (0.45 + 0.55 * puff)
                  * (0.45 + 0.55 * np.cos(0.5 * (phi + sign * 2.0 * np.log(np.maximum(r, 0.5)))) ** 2))
            w = 1.0 - smoothstep(3.4, 4.6, r)
            eye_o = np.where(w > eye_w, o, eye_o)
            eye_w = np.maximum(eye_w, w)
            # faint curved banding inside the overcast (its own tight spiral, only within ~0.5 R)
            inner = smoothstep(0.55, 1.0, 0.5 + 0.5 * np.cos(4.0 * (phi + sign * 0.9 * lr)))
            shade -= 0.10 * inner * (0.4 + 0.6 * puff) * np.exp(-(dd / 0.4) ** 2) * smoothstep(1.5, 3.0, r)
        else:
            # mirrored frame: ex east, nx poleward (degrees), so both hemispheres use the same layout and the
            # arm winds anticlockwise inward here = cyclonically on the real sphere
            ex = np.degrees(np.arctan2(pe, np.maximum(dot, 0.05)))
            nx = sign * np.degrees(np.arctan2(pn, np.maximum(dot, 0.05)))
            th = np.arctan2(nx, ex)
            th_f = math.radians(-25.0)                                      # triple point: east-south-east
            arm = 0.5 + 0.5 * np.cos(th - th_f + pitch * np.log(np.maximum(dd, 0.03)))
            comma = np.exp(-(dd / 1.05) ** 2) * smoothstep(0.35, 0.8, arm)
            core = np.exp(-(dd / 0.3) ** 2)
            slot = smoothstep(0.80, 0.97, 1.0 - arm) * smoothstep(0.12, 0.25, dd) * (1.0 - smoothstep(0.6, 0.85, dd))
            # thinner lanes between the turns of the comma, so its spiral reads inside the overcast
            lanes = (1.0 - smoothstep(0.25, 0.65, arm)) * np.exp(-(dd / 0.95) ** 2) * smoothstep(0.10, 0.22, dd)
            x0, y0 = 0.9 * rad_deg * math.cos(th_f), 0.9 * rad_deg * math.sin(th_f)
            shield = np.exp(-((ex - x0 - 3.0) / 5.0) ** 2 - ((nx - y0 - 3.0) / 3.5) ** 2)
            s = y0 - nx                                                     # degrees equatorward of the triple point
            ec = x0 + 0.25 * s - 0.03 * s * s                               # cold-front line, bowing east
            slope = 0.25 - 0.06 * s
            fw = (1.0 + 0.04 * np.maximum(s, 0.0)) * np.sqrt(1.0 + slope * slope)
            along = smoothstep(-1.5, 1.0, s) * (1.0 - smoothstep(14.0, 24.0, s))
            front = np.exp(-((ex - ec) / fw) ** 2) * along
            warm = np.exp(-((ex - ec - 5.0) / 3.5) ** 2) * smoothstep(-1.0, 6.0, s) * (1.0 - smoothstep(10.0, 18.0, s))
            behind = ec - ex                                                # degrees west of the front
            cold = (smoothstep(1.5, 4.5, behind) * (1.0 - smoothstep(7.0, 14.0, behind))
                    * smoothstep(-1.0, 6.0, s) * (1.0 - smoothstep(12.0, 22.0, s)))
            term = strength * (1.9 * comma * (0.5 + 0.7 * puff) * (0.45 + 0.75 * cells) + 0.9 * core
                               + 0.8 * shield * (0.7 + 0.5 * cells)
                               + 1.6 * front * (0.45 + 0.9 * puff) * (0.55 + 0.6 * cells)
                               - 1.5 * slot - 1.0 * lanes * (1.2 - puff) - 0.5 * warm
                               - 0.35 * cold * (1.6 - 2.0 * puff) - 0.8 * np.exp(-(dd / 1.6) ** 2))
            c = np.maximum(0.85 * np.exp(-(dd / 1.6) ** 2), 0.5 * np.exp(-((ex - ec) / (3.0 * fw)) ** 2) * along)
            far_side = dot <= 0.2                                           # the other side of the globe
            term = np.where(far_side, 0.0, term)
            c = np.where(far_side, 0.0, c)
        extra += term
        calm = np.maximum(calm, c)
    return extra, calm, eye_o, eye_w, shade


def lat_cloud_bias(alat_deg, jitter):
    a = np.clip(alat_deg + jitter, 0.0, 90.0)
    return (0.30 * np.exp(-(a / 6.0) ** 2) + 0.30 * np.exp(-((a - 56.0) / 11.0) ** 2)
            - 0.32 * np.exp(-((a - 24.0) / 9.0) ** 2) - 0.10 * np.exp(-((a - 88.0) / 10.0) ** 2))


def cloud_chunk(x, y, z, lat):
    N = CLOUD_NOISE
    # cumulus cells, finer cells and convective clusters are evaluated on the unwarped point, so nothing small is
    # ever wound around a storm into concentric wood-grain streaks
    puff = N["puff"].billow(x, y, z, 3, 24.0, gain=0.55)            # isotropic: cotton, not fibres
    fine = N["deck"].billow(x, y, z, 2, 36.0, gain=0.45)            # small cells: broken edges, creases in decks
    cells = smoothstep(-0.25, 0.30, N["jit"].fbm(x, y, z, 3, 16.0, start=4))     # convective clusters, 0..1
    cyc, calm, eye_o, eye_w, shade = cyclone_density(x, y, z, np.clip(puff / 0.56, 0.0, 1.0), cells)
    # every background field sees only 0.25 of each cyclone's twist: it bends around the storm, it is not wound up
    sx, sy, sz = cyclone_warp(x, y, z, 0.25)
    ax, ay, az = sx, sy, sz * 1.9                             # squeeze along the axis: zonal stretching
    w = N["warp"]
    # two warp levels, each kept below a displacement gradient of ~1 so the flow bends but never folds
    bx = ax + 0.40 * w.fbm(ax, ay, az, 4, 1.2, gain=0.45, start=0)
    by = ay + 0.40 * w.fbm(ax, ay, az, 4, 1.2, gain=0.45, start=4)
    bz = az + 0.40 * w.fbm(ax, ay, az, 4, 1.2, gain=0.45, start=8)
    cx = bx + 0.06 * w.fbm(bx, by, bz, 3, 3.5, start=12)
    cy = by + 0.06 * w.fbm(bx, by, bz, 3, 3.5, start=15)
    cz = bz + 0.06 * w.fbm(bx, by, bz, 3, 3.5, start=18)
    large = N["base"].fbm(cx, cy, cz, 5, 1.7, gain=0.5)
    mid = N["mid"].fbm(cx, cy, cz, 4, 7.0, gain=0.55)
    streak = N["mid"].fbm(cx, cy, cz * 2.5, 3, 14.0, gain=0.6, start=4)
    front = N["front"].ridged(bx, by, bz, 3, 1.3, gain=0.5)       # long curved bands (fronts)
    cir = N["cirrus"].fbm(sx, sy, sz * 5.0, 4, 3.0, gain=0.6)
    # thin sheets (altostratus / cirrostratus): where they are (low frequency, stretched zonally), their fibres
    # (high-frequency streaks stretched east-west) and a soft random cap on their opacity
    thin = (N["thin"].fbm(bx, by, bz * 1.3, 4, 2.2, gain=0.5)
            + 0.35 * N["thin"].fbm(sx, sy, sz * 3.0, 3, 9.0, gain=0.55, start=4))
    fib = N["thin"].fbm(sx, sy, sz * 4.0, 3, 20.0, gain=0.6, start=8)
    tcap = N["thin"].fbm(x, y, z, 2, 3.0, start=12)
    jit = 6.0 * N["jit"].fbm(x, y, z, 3, 1.5)
    alat = np.degrees(np.abs(lat))
    midlat = smoothstep(25.0, 40.0, alat) * (1.0 - smoothstep(68.0, 80.0, alat))
    dens = ((large + 0.40 * mid + 0.10 * streak + 0.45 * smoothstep(0.45, 0.85, front) * midlat) * (1.0 - 0.8 * calm)
            + lat_cloud_bias(alat, jit) * (1.0 - 0.5 * calm))
    return {"dens": dens.astype(np.float32), "cyc": cyc.astype(np.float32), "puff": puff, "fine": fine, "cir": cir,
            "thin": thin, "fib": fib, "tcap": tcap, "eyeo": eye_o.astype(np.float32),
            "eyew": eye_w.astype(np.float32), "shade": shade.astype(np.float32)}


def cloud_opacity(dens, puff, fine, thr):
    """Optical thickness grows past the threshold (zero-slope onset); two isotropic cell fields (puff, fine) shift
    the threshold locally, which breaks edges into cells (less inside thick decks). Opacity = 1 - exp(-0.6 t), a
    slow ramp, so there is a real range of semi-transparent cloud. Deck interiors stay bright: only the gaps between
    the cells darken them (by up to 11 %), a small-scale lumpy texture, never broad grey patches."""
    x = (dens - thr) / CLOUD_SOFT
    s = smoothstep(1.0, 3.0, x)
    x = x + (1.4 - 0.6 * s) * (puff - 0.5) + (0.9 - 0.5 * s) * (fine - 0.5)
    t = np.maximum(x, 0.0)
    o = np.minimum(1.0, (1.0 - np.exp(-(0.6 + CLOUD_FIRM * t) * t)) / 0.97)     # thick decks reach 1
    return o * (1.0 - (0.06 * (1.0 - puff) ** 2 + 0.05 * (1.0 - fine) ** 2) * smoothstep(0.6, 0.95, o))


def build_clouds(f, planet):
    dens = f["dens"] + f["cyc"]
    if planet is not None:   # fewer clouds over dry land, more over wet land and rain forest
        dens = dens + planet["land"] * 0.22 * np.clip(planet["moist"] - 0.45, -0.6, 0.5)
    puff = np.clip(f["puff"] / 0.56, 0.0, 1.0)
    fine = np.clip(f["fine"] / 0.56, 0.0, 1.0)
    # threshold by bisection: CLOUD_COVER of the area has opacity >= 0.3
    lo, hi = float(np.percentile(dens, 2)), float(np.percentile(dens, 98))
    for _ in range(18):
        thr = 0.5 * (lo + hi)
        cov = area_mean((cloud_opacity(dens, puff, fine, thr) >= 0.3).astype(np.float32))
        lo, hi = (thr, hi) if cov > CLOUD_COVER else (lo, thr)
    c = cloud_opacity(dens, puff, fine, thr)
    # tropical cores: clear eye, bright eyewall ring, slightly thinner moat, blended into the dense overcast
    c = c * f["shade"] * (1.0 - f["eyew"]) + f["eyeo"] * f["eyew"]
    alat = np.degrees(np.abs(np.broadcast_to(row_lat(PH)[:, None], (PH, PW))))
    belt = 0.35 + 0.65 * smoothstep(25.0, 45.0, alat)
    cirrus = smoothstep(0.35, 0.90, f["cir"]) * 0.35 * belt
    # thin layer over ~THIN_COVER of the area: a gradual mask x a soft random cap (0.20-0.52) x streaky fibres
    # (0.12-1), so the sheets are wispy and textured and no opacity value is a plateau
    tq = area_quantile(f["thin"], 1.0 - THIN_COVER)
    mask = smoothstep(tq - 0.04, tq + 0.16, f["thin"])
    wisp = 0.5 + 0.5 * np.tanh(f["fib"] / 0.4)
    cap = 0.38 + 0.18 * np.tanh(f["tcap"] / 0.5)
    thin = mask * cap * (0.2 + 0.8 * wisp)
    c = 1.0 - (1.0 - c) * (1.0 - cirrus) * (1.0 - thin)
    return blur_small(c.astype(np.float32), 0.6)


# ----------------------------------------------------------------------------------------------------------------
# Stars
# ----------------------------------------------------------------------------------------------------------------
STAR_NOISE = {name: Noise(seed) for name, seed in (("clump", 3101), ("dust", 3202), ("warp", 3303),
                                                     ("grain", 3404))}
GAL_POLE = np.array([0.32, -0.50, 0.80]) / np.linalg.norm([0.32, -0.50, 0.80])
_gc = np.array([-0.55, -0.62, -0.18])
GAL_CENTRE = _gc - GAL_POLE * np.dot(_gc, GAL_POLE)
GAL_CENTRE /= np.linalg.norm(GAL_CENTRE)
GAL_THIRD = np.cross(GAL_POLE, GAL_CENTRE)


def galaxy_profile(px, py, pz):
    """Milky-Way band density (unclumped) and galactic latitude in radians"""
    gp = [float(v) for v in GAL_POLE]
    gc = [float(v) for v in GAL_CENTRE]
    b = np.arcsin(np.clip(px * gp[0] + py * gp[1] + pz * gp[2], -1.0, 1.0))
    cosc = np.clip(px * gc[0] + py * gc[1] + pz * gc[2], -1.0, 1.0)
    dc = np.arccos(cosc)                                      # angle from the galactic centre
    width = math.radians(6.0) * (1.0 + 1.2 * np.exp(-(dc / 0.7) ** 2))
    band = np.exp(-(b / width) ** 2) + 0.12 * np.exp(-(b / (3.0 * width)) ** 2)
    band *= 0.45 + 0.55 * np.exp(-(dc / 1.6) ** 2)            # brighter toward the centre
    bulge = np.exp(-(dc / 0.40) ** 2) * np.exp(-(b / 0.24) ** 2)    # wide, bright central bulge
    return band + 2.0 * bulge, b, width


def star_glow_chunk(x, y, z, lat):
    N = STAR_NOISE
    band, b, width = galaxy_profile(x, y, z)
    clumps = np.exp(1.5 * N["clump"].fbm(x, y, z, 6, 4.0, gain=0.55))
    # dust: the domain is stretched 3x across the plane, so lanes run along the band as long filaments
    gp = [float(v) for v in GAL_POLE]
    k = 2.0 * (x * gp[0] + y * gp[1] + z * gp[2])
    dx, dy, dz = x + k * gp[0], y + k * gp[1], z + k * gp[2]
    wx = N["warp"].fbm(dx, dy, dz, 3, 3.0, start=0)
    wy = N["warp"].fbm(dx, dy, dz, 3, 3.0, start=3)
    wz = N["warp"].fbm(dx, dy, dz, 3, 3.0, start=6)
    dust_n = N["dust"].fbm(dx + 0.25 * wx, dy + 0.25 * wy, dz + 0.25 * wz, 5, 5.0, gain=0.5)
    lane = np.exp(-((b - 0.15 * width) / (0.55 * width)) ** 2)  # lanes sit slightly off the mid-plane
    # soft-edged lanes that absorb at most 70 %: smoky dust, not black cut-outs
    dust = smoothstep(-0.35, 0.75, dust_n) * lane
    # fine lognormal grain (unresolved stars) so the glow is never smooth smoke at 1:1
    grain = np.exp(0.45 * N["grain"].fbm(x, y, z, 2, 150.0, gain=0.7))
    dens = band * clumps * grain
    glow = dens * (1.0 - 0.70 * dust)
    return {"glow": glow.astype(np.float32), "dens": dens.astype(np.float32)}


def random_sky_points(rng, n):
    zs = rng.uniform(-1.0, 1.0, n)
    lon = rng.uniform(-math.pi, math.pi, n)
    return lon, np.arcsin(zs)


def band_sky_points(rng, n):
    """Points concentrated toward the galactic plane (Gaussian in galactic latitude, more toward the centre)"""
    l = rng.normal(0.0, 1.3, n)                               # galactic longitude, peaked at the centre
    l = np.where(rng.random(n) < 0.45, rng.uniform(-math.pi, math.pi, n), l)
    b = rng.normal(0.0, math.radians(7.0), n)
    gp, gc, g3 = GAL_POLE, GAL_CENTRE, GAL_THIRD
    p = (np.cos(b) * np.cos(l))[:, None] * gc + (np.cos(b) * np.sin(l))[:, None] * g3 + np.sin(b)[:, None] * gp
    return np.arctan2(p[:, 1], p[:, 0]), np.arcsin(np.clip(p[:, 2], -1, 1))


def build_stars():
    t = time.time()
    f = run_rows(SW, SH, 8, star_glow_chunk, ("glow", "dens"))
    print("  star glow fields {:.1f}s".format(time.time() - t))
    rng = np.random.default_rng(424242)
    acc = np.zeros(SW * SH, np.float64)
    # field stars: power-law brightness, N(>F) ~ 1/F over a ~2000x range (a few hundred bright ones)
    n_field = 100000
    lon, lat = random_sky_points(rng, n_field)
    u = rng.random(n_field)
    flux = np.minimum(1.0 / np.maximum(u, 1e-9), 2000.0)
    # Milky-Way stars: fainter on average, plus a dense haze of very faint ones
    n_band, n_haze = 70000, 160000
    blon, blat = band_sky_points(rng, n_band)
    bflux = np.minimum(rng.random(n_band) ** (-1.0 / 1.1), 200.0)
    hlon, hlat = band_sky_points(rng, n_haze)
    hflux = 0.45 + 0.4 * rng.random(n_haze)
    lon = np.concatenate([lon, blon, hlon])
    lat = np.concatenate([lat, blat, hlat])
    flux = np.concatenate([flux, bflux, hflux])
    # haze stars are thinned where dust lanes are (look up the glow/density ratio at their pixel)
    col = np.clip(((lon / (2 * math.pi) + 0.5) * SW).astype(np.int64), 0, SW - 1)
    row = np.clip(((0.5 - lat / math.pi) * SH).astype(np.int64), 0, SH - 1)
    clear = np.clip(f["glow"][row, col] / np.maximum(f["dens"][row, col], 1e-6), 0.0, 1.0)
    keep = rng.random(lon.size) < (0.15 + 0.85 * clear)
    keep[:n_field] = True
    lon, lat, flux = lon[keep], lat[keep], flux[keep]
    # size: faint stars 0.65 px, brightest ~1.15 px core
    lf = np.log10(flux)
    sigma = 0.65 + 0.17 * np.clip(lf - 0.8, 0.0, None)
    splat_points(acc, SW, SH, lon, lat, flux, sigma)
    bright = flux > 250.0                                    # faint halo on the brightest few hundred
    splat_points(acc, SW, SH, lon[bright], lat[bright], flux[bright] * 0.06, np.full(int(bright.sum()), 2.6))
    print("  {} stars, {} with halo, splats {:.1f}s".format(lon.size, int(bright.sum()), time.time() - t))
    F0 = 0.0042                                              # linear peak scale of a flux-1 star
    lin = acc.reshape(SH, SW).astype(np.float32) * F0 + 0.013 * f["glow"]
    lin = 1.0 - np.exp(-lin * 1.6)
    return lin_to_srgb(lin)


# ----------------------------------------------------------------------------------------------------------------
# Previews
# ----------------------------------------------------------------------------------------------------------------
def sample_bilinear(img, u, v):
    """img h x w (x c) float; u wraps, v clamps"""
    h, w = img.shape[:2]
    x = u * w - 0.5
    y = v * h - 0.5
    x0 = np.floor(x)
    y0 = np.floor(y)
    fx = (x - x0).astype(np.float32)
    fy = (y - y0).astype(np.float32)
    x0 = x0.astype(np.int64) % w
    x1 = (x0 + 1) % w
    y0i = np.clip(y0.astype(np.int64), 0, h - 1)
    y1i = np.clip(y0.astype(np.int64) + 1, 0, h - 1)
    if img.ndim == 3:
        fx, fy = fx[:, None], fy[:, None]
    a = img[y0i, x0] * (1 - fx) + img[y0i, x1] * fx
    b = img[y1i, x0] * (1 - fx) + img[y1i, x1] * fx
    return a * (1 - fy) + b * fy


def dir_to_uv(px, py, pz):
    u = np.arctan2(py, px) / (2.0 * math.pi) + 0.5
    v = 0.5 - np.arcsin(np.clip(pz, -1.0, 1.0)) / math.pi
    return u, v


def camera_basis(lat0, lon0, roll_deg=0.0):
    f = _sph(lat0, lon0)
    up = np.array([0.0, 0.0, 1.0]) - f * f[2]
    up /= np.linalg.norm(up)
    right = np.cross(up, f)
    r = math.radians(roll_deg)
    right, up = right * math.cos(r) + up * math.sin(r), up * math.cos(r) - right * math.sin(r)
    return right, up, f


def render_lit_planet(alb, clouds, masks, normal, size=800, ss=2, lat0=20.0, lon0=-60.0):
    S = size * ss
    RAD = 0.86                                               # disk radius in half-frame units
    A = srgb_to_lin(alb.astype(np.float32) / 255.0)
    C = clouds.astype(np.float32) / 255.0
    W_ = masks[..., 0].astype(np.float32) / 255.0
    G = masks[..., 1].astype(np.float32) / 255.0
    Nm = normal.astype(np.float32) / 127.5 - 1.0
    X, Y, Z = camera_basis(lat0, lon0, roll_deg=-8.0)
    # sun from the right and slightly in front: ~60 % of the disk lit
    Lc = np.array([0.975, 0.10, 0.20])
    Lc /= np.linalg.norm(Lc)
    L = Lc[0] * X + Lc[1] * Y + Lc[2] * Z
    jj, ii = np.mgrid[0:S, 0:S].astype(np.float32)
    sx = ((ii + 0.5) / S * 2.0 - 1.0) / RAD
    sy = (1.0 - (jj + 0.5) / S * 2.0) / RAD
    r = np.sqrt(sx * sx + sy * sy)
    out = np.zeros((S, S, 3), np.float32)
    inside = r < 1.0
    a, b = sx[inside], sy[inside]
    nzc = np.sqrt(np.maximum(1.0 - a * a - b * b, 0.0))
    P = a[:, None] * X + b[:, None] * Y + nzc[:, None] * Z    # planet-space point
    mu_s = P @ L
    mu_v = nzc
    u, v = dir_to_uv(P[:, 0], P[:, 1], P[:, 2])
    alb_s = sample_bilinear(A, u, v)
    cl = sample_bilinear(C, u, v)
    wat = sample_bilinear(W_, u, v)
    city = sample_bilinear(G, u, v)
    nm = sample_bilinear(Nm, u, v)
    # tangent frame
    lon = np.arctan2(P[:, 1], P[:, 0])
    lat = np.arcsin(np.clip(P[:, 2], -1, 1))
    E = np.stack([-np.sin(lon), np.cos(lon), np.zeros_like(lon)], 1)
    Nn = np.stack([-np.sin(lat) * np.cos(lon), -np.sin(lat) * np.sin(lon), np.cos(lat)], 1)
    Ns = nm[:, 0:1] * E + nm[:, 1:2] * Nn + nm[:, 2:3] * P
    Ns /= np.linalg.norm(Ns, axis=1, keepdims=True)
    # sunlight colour after the atmosphere: white overhead, reddening toward the terminator
    beta = np.array([0.20, 0.42, 1.0], np.float32)
    hatm = 0.025

    def airmass(mu):
        mu = np.asarray(mu, np.float32)
        return (np.sqrt(mu * mu + 2.0 * hatm + hatm * hatm) - mu) / hatm

    def sun_colour(mu):
        return np.minimum(np.exp(-0.10 * beta[None, :] * (airmass(np.maximum(mu, -0.04))[:, None] - 1.0)), 1.0)

    sun = sun_colour(mu_s)
    day = smoothstep(-0.03, 0.05, mu_s)
    # surface: Lambert on the normal-mapped surface, cloud shadows cast along the sun direction
    lam = np.maximum(Ns @ L, 0.0) * day
    Lt = L[None, :] - P * mu_s[:, None]                      # sunward tangent direction
    Lt_n = Lt / np.maximum(np.linalg.norm(Lt, axis=1, keepdims=True), 1e-6)
    sh_off = 0.003 / np.maximum(mu_s, 0.2)
    Pc = P + Lt_n * sh_off[:, None]
    Pc /= np.linalg.norm(Pc, axis=1, keepdims=True)
    cl_shadow = sample_bilinear(C, *dir_to_uv(Pc[:, 0], Pc[:, 1], Pc[:, 2]))
    surf = alb_s * (lam * (1.0 - 0.65 * cl_shadow))[:, None] * sun
    # ocean glint (GGX, wind-roughened sea)
    V = Z
    Hv = L + V
    Hv /= np.linalg.norm(Hv)
    nh = np.clip(P @ Hv, 0.0, 1.0)
    a2 = 0.18 * 0.18
    D = a2 / (math.pi * (nh * nh * (a2 - 1.0) + 1.0) ** 2)
    vh = float(np.dot(V, Hv))
    F = 0.02 + 0.98 * (1.0 - vh) ** 5
    spec = D * F / (4.0 * np.maximum(mu_v, 0.05)) * smoothstep(0.0, 0.15, mu_s)
    surf += (wat * spec * (1.0 - cl_shadow * 0.8))[:, None] * sun * 3.5
    # clouds: lit tops (a little beyond the terminator), relief from the cloud gradient toward the sun
    Pf = P + Lt_n * 0.002
    Pf /= np.linalg.norm(Pf, axis=1, keepdims=True)
    cl_sun = sample_bilinear(C, *dir_to_uv(Pf[:, 0], Pf[:, 1], Pf[:, 2]))
    relief = np.clip(1.0 + 0.9 * (cl - cl_sun), 0.75, 1.2)
    cday = smoothstep(-0.05, 0.04, mu_s)
    cshade = np.maximum(mu_s + 0.02, 0.0) * cday * relief * (0.82 + 0.18 * cl)
    cloud_rad = 0.90 * cshade[:, None] * sun
    alpha_c = np.clip(cl, 0.0, 1.0)[:, None]
    col = surf * (1.0 - alpha_c) + cloud_rad * alpha_c
    # night lights, dimmed and spread by cloud
    night = 1.0 - smoothstep(-0.10, 0.02, mu_s)
    col += (city * night * (1.0 - 0.75 * cl))[:, None] * np.array([1.0, 0.60, 0.26]) * 0.45
    # atmosphere: extinction of the surface + Rayleigh-blue in-scatter, stronger toward the limb
    am_v = airmass(mu_v)
    tau = 0.05
    col *= np.exp(-tau * beta[None, :] * am_v[:, None])
    lit_atm = smoothstep(-0.12, 0.25, mu_s)
    scat_col = 0.80 * beta / beta.max() + 0.20 * np.array([1.0, 0.9, 0.8])
    scat = (1.0 - np.exp(-tau * am_v))[:, None] * scat_col[None, :] * sun
    col += scat * lit_atm[:, None] * 1.1
    out[inside] = col
    # limb glow outside the disk: exponential atmosphere seen edge-on
    rim = (r >= 1.0) & (r < 1.08)
    ra = r[rim]
    nl = np.stack([sx[rim] / ra, sy[rim] / ra, np.zeros_like(ra)], 1)
    mu_l = nl @ Lc
    hs = 0.008
    dens = np.exp(-(ra - 1.0) / hs)
    lit_l = smoothstep(-0.15, 0.30, mu_l)
    edge_scat = (1.0 - np.exp(-tau * airmass(np.zeros(1))))[0]
    out[rim] = (dens * lit_l * edge_scat * 1.1)[:, None] * scat_col[None, :] * sun_colour(mu_l)
    # filmic tone curve, downsample
    img = 1.0 - np.exp(-out * 1.7)
    img = img.reshape(size, ss, size, ss, 3).mean(axis=(1, 3))
    lit_frac = float((mu_s > 0).mean())
    return to_u8(lin_to_srgb(img)), lit_frac


def render_polar(albc, size=512, north=True):
    """Unlit orthographic view straight down on a pole (checks for pinching)"""
    jj, ii = np.mgrid[0:size, 0:size].astype(np.float32)
    a = (ii + 0.5) / size * 2.0 - 1.0
    b = 1.0 - (jj + 0.5) / size * 2.0
    r2 = a * a + b * b
    inside = r2 < 1.0
    zc = np.sqrt(np.maximum(1.0 - r2, 0.0))
    pz = zc if north else -zc
    py = b if north else -b
    u, v = dir_to_uv(a[inside], py[inside], pz[inside])
    out = np.zeros((size, size, 3), np.float32)
    out[inside] = sample_bilinear(albc, u, v)
    return out


def make_previews(out_dir, prev_dir):
    os.makedirs(prev_dir, exist_ok=True)

    def load(name):
        return np.asarray(Image.open(os.path.join(out_dir, name)))

    files = [os.path.join(out_dir, n) for n in ("T_Planet_Albedo.png", "T_Planet_Clouds.png",
                                                 "T_Planet_Masks.png", "T_Planet_Normal.png")]
    if all(os.path.exists(p) for p in files):
        alb, clouds, masks, normal = (load(os.path.basename(p)) for p in files)
        c = clouds.astype(np.float32)[..., None] / 255.0
        albc = alb.astype(np.float32) / 255.0 * (1.0 - c) + c * np.array([0.93, 0.94, 0.96])
        Image.fromarray(to_u8(albc)).save(os.path.join(prev_dir, "p1_albedo_clouds.png"))
        Image.fromarray(alb).resize((1024, 512), Image.Resampling.LANCZOS).save(
            os.path.join(prev_dir, "p1_albedo_small.png"))
        t = time.time()
        lit, frac = render_lit_planet(alb, clouds, masks, normal)
        Image.fromarray(lit).save(os.path.join(prev_dir, "p2_planet_lit.png"))
        print("  lit render {:.1f}s, {:.0f} % of the disk lit".format(time.time() - t, frac * 100))
        lit2, _ = render_lit_planet(alb, clouds, masks, normal, lat0=-12.0, lon0=150.0)
        Image.fromarray(lit2).save(os.path.join(prev_dir, "p2_planet_lit_b.png"))
        # seam crops at 4x: albedo, albedo+clouds, clouds, normal, masks; rows where most land crosses the seam
        landc = masks[:, list(range(PW - 40, PW)) + list(range(40)), 2] > 0
        score = np.convolve(landc[150:PH - 150].sum(axis=1), np.ones(96), mode="valid")
        r0 = int(np.argmax(score)) + 150
        cols = list(range(PW - 40, PW)) + list(range(40))
        crops = [alb[r0:r0 + 96][:, cols], to_u8(albc[r0:r0 + 96][:, cols]),
                 np.repeat(clouds[r0:r0 + 96][:, cols, None], 3, 2),
                 normal[r0:r0 + 96][:, cols], masks[r0:r0 + 96][:, cols]]
        sheet = np.concatenate([np.pad(cp, ((0, 0), (0, 4), (0, 0))) for cp in crops], axis=1)
        Image.fromarray(sheet).resize((sheet.shape[1] * 4, sheet.shape[0] * 4), Image.Resampling.NEAREST).save(
            os.path.join(prev_dir, "p3_seam_4x.png"))
        print("  seam crop rows {}-{}".format(r0, r0 + 96))
        polar = np.concatenate([render_polar(albc, 512, True), render_polar(albc, 512, False)], axis=1)
        Image.fromarray(to_u8(polar)).save(os.path.join(prev_dir, "p5_poles.png"))
        mview = masks.copy()
        Image.fromarray(np.concatenate([np.repeat(mview[..., i:i + 1], 3, 2) for i in range(3)], axis=0)).resize(
            (1024, 1536), Image.Resampling.LANCZOS).save(os.path.join(prev_dir, "p6_masks.png"))
        Image.fromarray(normal).resize((1024, 512), Image.Resampling.LANCZOS).save(
            os.path.join(prev_dir, "p6_normal.png"))
    sp = os.path.join(out_dir, "T_Sky_Stars.png")
    if os.path.exists(sp):
        st = Image.open(sp)
        st.resize((2048, 1024), Image.Resampling.LANCZOS).save(os.path.join(prev_dir, "p4_stars_small.png"))
        arr = np.asarray(st)
        # 1:1 crop centred on the brightest part of the band, and a 4x zoom of its middle
        sm = np.asarray(st.resize((256, 128), Image.Resampling.BOX)).astype(np.float32)
        rr, cc = np.unravel_index(np.argmax(sm[16:112]), sm[16:112].shape)
        cy, cx = (rr + 16) * 16 + 8, cc * 16 + 8
        cy = int(np.clip(cy, 300, SH - 300))
        crop = np.take(arr, range(cx - 400, cx + 400), axis=1, mode="wrap")[cy - 300:cy + 300]
        Image.fromarray(crop).save(os.path.join(prev_dir, "p4_stars_crop_1to1.png"))
        z = crop[300 - 48:300 + 48, 400 - 64:400 + 64]
        Image.fromarray(z).resize((512, 384), Image.Resampling.NEAREST).save(
            os.path.join(prev_dir, "p4_stars_zoom_4x.png"))
        crop2 = arr[200:500, 1000:1600]
        Image.fromarray(crop2).save(os.path.join(prev_dir, "p4_stars_crop_dark_1to1.png"))


# ----------------------------------------------------------------------------------------------------------------
def save_png(path, arr, mode):
    Image.fromarray(arr, mode).save(path)
    im = Image.open(path)
    print("wrote {} ({}x{} {}, {} bytes)".format(path, im.width, im.height, im.mode, os.path.getsize(path)))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("project", nargs="?", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
    ap.add_argument("--only", nargs="+", choices=("planet", "clouds", "stars"), default=("planet", "clouds", "stars"))
    ap.add_argument("--preview", metavar="DIR", help="write check images into DIR")
    ap.add_argument("--preview-only", action="store_true", help="only render previews from the existing files")
    args = ap.parse_args()
    out_dir = os.path.join(os.path.abspath(args.project), "SourceArt", "Planet")
    os.makedirs(out_dir, exist_ok=True)
    t0 = time.time()
    if not args.preview_only:
        planet = None
        if "planet" in args.only or "clouds" in args.only:
            t = time.time()
            fields = run_rows(PW, PH, 16, planet_chunk, PLANET_FIELDS)
            print("planet noise fields {:.1f}s".format(time.time() - t))
            planet = build_planet(fields)
            del fields
            land_frac = area_mean(planet["land"])
            print("  ocean {:.1f} % of the area, land {:.1f} %".format(100 * (1 - land_frac), 100 * land_frac))
        if "planet" in args.only:
            save_png(os.path.join(out_dir, "T_Planet_Albedo.png"), to_u8(planet["albedo"]), "RGB")
            masks = np.dstack([planet["water"], planet["lights"], planet["height"]])
            save_png(os.path.join(out_dir, "T_Planet_Masks.png"), to_u8(masks), "RGB")
            nrm, k = normal_from_height(planet["height"], planet["land"], soft=smoothstep(0.1, 0.4, planet["env"]))
            print("  normal strength k = {:.4f}".format(k))
            save_png(os.path.join(out_dir, "T_Planet_Normal.png"), to_u8(nrm * 0.5 + 0.5), "RGB")
            print("planet done {:.1f}s".format(time.time() - t0))
        if "clouds" in args.only:
            t = time.time()
            cf = run_rows(PW, PH, 16, cloud_chunk, CLOUD_FIELDS)
            print("cloud noise fields {:.1f}s".format(time.time() - t))
            c = build_clouds(cf, planet)
            print("  cloud mean opacity {:.2f}, area with opacity > 0.5: {:.1f} %".format(
                area_mean(c), 100 * area_mean((c > 0.5).astype(np.float32))))
            save_png(os.path.join(out_dir, "T_Planet_Clouds.png"), to_u8(c), "L")
        if "stars" in args.only:
            t = time.time()
            s = build_stars()
            print("  stars: {:.1f} % of pixels below 8/255".format(100 * float((s < 8 / 255).mean())))
            save_png(os.path.join(out_dir, "T_Sky_Stars.png"), to_u8(s), "L")
            print("stars {:.1f}s".format(time.time() - t))
        print("total generation {:.1f}s".format(time.time() - t0))
    if args.preview:
        t = time.time()
        make_previews(out_dir, args.preview)
        print("previews {:.1f}s -> {}".format(time.time() - t, args.preview))


if __name__ == "__main__":
    main()
