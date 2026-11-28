"""Campaign sectors 2-5 (ADR-024), built from the same kit as L_ResearchDistrict.

build_levels.py imports this module and passes its helpers (Level, floor_rect, rail_line, wall_line, terminal,
powered_light, ...). Each sector is a list of decks joined by bridges over the void, the same elevated-district idea as
the first sector, at 3-4x its walkable area. The vocabulary here (deck, bridge, raised_deck, station, drone, robot,
gateway_plaza, ...) keeps every placement in one coordinate system per sector and records the bounds, so the NavMesh
and Lightmass volumes, reflection captures and perf cameras follow the layout instead of being typed in by hand.

Conventions (same as the district): cm, Z up, decks at z=0 unless raised; a power node, terminal or gateway faces
along its yaw (the player approaches from that side); patrol points are relative to the route actor.
"""
import math
import random

import unreal

H = None   # build_levels helpers, set by build()


class Sector:
    """Collects bounds, zones, reflection captures and cameras while a sector is built"""

    def __init__(self, L, name):
        self.L = L
        self.name = name
        self.min = [1e9, 1e9, 1e9]
        self.max = [-1e9, -1e9, -1e9]
        self.zones = []          # (x0, x1, y0, y1, z) of every walkable rectangle
        self.captures = []
        self.cams = []
        self.nodes = 0
        self.rng = random.Random(name)
        self.floor = None        # floor material for this sector's decks (None = the mesh's own glossy floor)

    def grow(self, x0, x1, y0, y1, z):
        self.min = [min(self.min[0], x0), min(self.min[1], y0), min(self.min[2], z)]
        self.max = [max(self.max[0], x1), max(self.max[1], y1), max(self.max[2], z)]
        self.zones.append((x0, x1, y0, y1, z))

    def center(self):
        return ((self.min[0] + self.max[0]) * 0.5, (self.min[1] + self.max[1]) * 0.5)


# =================================================================== layout vocabulary

def _intervals(ax, ay, bx, by, openings):
    """Solid stretches of a deck side, in cm along it from (ax, ay): the side minus every opening (x, y, half width)
    that lies on it. Openings are cut exactly, so a rail or wall ends where a bridge or hall begins."""
    length = math.hypot(bx - ax, by - ay)
    ux, uy = (bx - ax) / length, (by - ay) / length
    cuts = []
    for ox, oy, hw in openings:
        along = (ox - ax) * ux + (oy - ay) * uy
        perp = abs((ox - ax) * -uy + (oy - ay) * ux)
        if perp < 60.0 and -hw < along < length + hw:
            cuts.append((max(0.0, along - hw), min(length, along + hw)))
    cuts.sort()
    solid, t = [], 0.0
    for c0, c1 in cuts:
        if c0 > t + 20.0:
            solid.append((t, c0))
        t = max(t, c1)
    if length > t + 20.0:
        solid.append((t, length))
    return length, ux, uy, solid


def _modules(ax, ay, bx, by, openings):
    """(x, y, yaw, y-scale) of 400 cm modules filling the solid stretches of a side exactly"""
    length, ux, uy, solid = _intervals(ax, ay, bx, by, openings)
    yaw = math.degrees(math.atan2(uy, ux)) + 90.0
    out = []
    for t0, t1 in solid:
        n = max(1, int(round((t1 - t0) / 400.0)))
        seg = (t1 - t0) / n
        for i in range(n):
            t = t0 + seg * (i + 0.5)
            out.append((ax + ux * t, ay + uy * t, yaw, seg / 400.0, i))
    return out


def edge(S, ax, ay, bx, by, z, folder, openings=(), kind="rail", window_every=0, height_scale=1.0):
    """Rails (with invisible blockers) or walls along one side of a deck, leaving openings clear"""
    L = S.L
    for x, y, yaw, sc, i in _modules(ax, ay, bx, by, openings):
        if kind == "wall":
            module = "SM_Wall_Window_400" if window_every and i % window_every == window_every // 2 else "SM_Wall_400"
            L.mesh(module, (x, y, z), rot=(0, yaw, 0), scale=(1, sc, height_scale), folder=folder, lightmap=96)
        else:
            L.mesh("SM_Railing_400", (x, y, z), rot=(0, yaw, 0), scale=(1, sc, 1), folder=folder)
            L.mesh("SM_Blocker_100", (x, y, z), rot=(0, yaw, 0), scale=(0.1, 4.0 * sc, 3.2), folder=folder + "/Blockers", hidden=True)


def floor(S, x0, x1, y0, y1, z, folder, tile=1200.0, lightmap=160):
    """Floor tiles like the district's floor_rect, in the sector's floor material (S.floor)"""
    nx = max(1, int(round((x1 - x0) / tile)))
    ny = max(1, int(round((y1 - y0) / tile)))
    sx, sy = (x1 - x0) / nx, (y1 - y0) / ny
    for i in range(nx):
        for j in range(ny):
            S.L.mesh("SM_Floor_400", (x0 + sx * (i + 0.5), y0 + sy * (j + 0.5), z), scale=(sx / 400.0, sy / 400.0, 1), folder=folder,
                     lightmap=lightmap, material=S.floor)


def deck(S, x0, x1, y0, y1, z=0.0, folder="", openings=(), walls="", window_every=3, tile=1200.0, lightmap=160,
         capture=True, trims=True):
    """A rectangular deck over the void: floor, rails on every side except openings, walls on the sides in `walls`
    ('n' = +Y, 's' = -Y, 'e' = +X, 'w' = -X). openings: (x, y, half width) points on the deck's edge."""
    floor(S, x0, x1, y0, y1, z, folder, tile=tile, lightmap=lightmap)
    sides = (("s", (x0, y0, x1, y0)), ("n", (x0, y1, x1, y1)), ("w", (x0, y0, x0, y1)), ("e", (x1, y0, x1, y1)))
    for name, (ax, ay, bx, by) in sides:
        kind = "wall" if name in walls else "rail"
        off = 20.0 if kind == "wall" else 0.0     # walls stand just outside the floor edge, like the district's
        if name == "s":
            ay = by = ay - off
        elif name == "n":
            ay = by = ay + off
        elif name == "w":
            ax = bx = ax - off
        else:
            ax = bx = ax + off
        edge(S, ax, ay, bx, by, z, folder + "/Edges", openings, kind, window_every if kind == "wall" else 0)
        if trims and kind == "rail":
            nx, ny = {"s": (0, 30), "n": (0, -30), "w": (30, 0), "e": (-30, 0)}[name]
            for x, y, yaw, sc, _i in _modules(ax + nx, ay + ny, bx + nx, by + ny, [(ox + nx, oy + ny, hw) for ox, oy, hw in openings]):
                S.L.mesh("SM_Floor_Edge_400", (x, y, z), rot=(0, yaw, 0), scale=(1, sc, 1), folder=folder + "/Edges", collide=False, lightmap=32)
    S.grow(x0, x1, y0, y1, z)
    if capture:
        S.captures.append(((x0 + x1) * 0.5, (y0 + y1) * 0.5, z + 450.0))


def pylons(S, ax, ay, bx, by, z, folder, spacing=2400.0):
    """Visual support columns from the city floor (z -3500) to just under a bridge (no collision, no shadow)"""
    length = math.hypot(bx - ax, by - ay)
    if length < 2800.0:
        return
    for t in _spaced(1200.0, length - 1200.0, spacing):
        x, y = ax + (bx - ax) * t / length, ay + (by - ay) * t / length
        S.L.mesh("SM_Pillar_600", (x, y, -3500), scale=(1.8, 1.8, (3500.0 + z - 60.0) / 600.0), folder=folder + "/Pylons",
                 collide=False, shadow=False, lightmap=16)


def bridge(S, ax, ay, bx, by, z=0.0, width=800.0, folder="Bridges", lamps=0, required=1):
    """Axis-aligned bridge between two deck edges, rails on both long sides, light strips; lamps = lamp-post spacing"""
    L = S.L
    hw = width * 0.5
    pylons(S, ax, ay, bx, by, z, folder)
    if abs(ay - by) < 1.0:   # along X
        x0, x1 = min(ax, bx), max(ax, bx)
        floor(S, x0, x1, ay - hw, ay + hw, z, folder, tile=min(1200.0, x1 - x0), lightmap=128)
        edge(S, x0, ay - hw, x1, ay - hw, z, folder)
        edge(S, x0, ay + hw, x1, ay + hw, z, folder)
        n = max(1, int(round((x1 - x0) / 400.0)))
        for sy in (-1, 1):
            L.mesh("SM_LightStrip_400", ((x0 + x1) * 0.5, ay + sy * (hw - 5), z + 5), rot=(0, 90, 0), scale=(1, n, 1), folder=folder, collide=False)
        if lamps:
            for x in _spaced(x0 + 400, x1 - 400, lamps):
                for sy in (-1, 1):
                    lamp(S, x, ay + sy * (hw - 90), z, 90 if sy < 0 else -90, required, folder)
        S.grow(x0, x1, ay - hw, ay + hw, z)
    else:                    # along Y
        y0, y1 = min(ay, by), max(ay, by)
        floor(S, ax - hw, ax + hw, y0, y1, z, folder, tile=min(1200.0, y1 - y0), lightmap=128)
        edge(S, ax - hw, y0, ax - hw, y1, z, folder)
        edge(S, ax + hw, y0, ax + hw, y1, z, folder)
        n = max(1, int(round((y1 - y0) / 400.0)))
        for sx in (-1, 1):
            L.mesh("SM_LightStrip_400", (ax + sx * (hw - 5), (y0 + y1) * 0.5, z + 5), rot=(0, 0, 0), scale=(1, n, 1), folder=folder, collide=False)
        if lamps:
            for y in _spaced(y0 + 400, y1 - 400, lamps):
                for sx in (-1, 1):
                    lamp(S, ax + sx * (hw - 90), y, z, 0 if sx < 0 else 180, required, folder)
        S.grow(ax - hw, ax + hw, y0, y1, z)


def _spaced(a, b, spacing):
    n = max(1, int((b - a) // spacing) + 1)
    if n == 1:
        return [(a + b) * 0.5]
    step = (b - a) / (n - 1)
    return [a + step * i for i in range(n)]


def lamp(S, x, y, z, yaw, required, folder, emergency=False, rgb=(0.35, 0.8, 1.0)):
    """Lamp post (head reaches along its yaw) with a powered light under the head"""
    S.L.mesh("SM_LampPost", (x, y, z), rot=(0, yaw, 0), folder=folder + "/Lamps")
    hx, hy = math.cos(math.radians(yaw)) * 60.0, math.sin(math.radians(yaw)) * 60.0
    H.powered_light(S.L, (x + hx, y + hy, z + 435), required, emergency=emergency, rgb=rgb, intensity=26, radius=1000, fixture=False)


def fills(S, x0, x1, y0, y1, z, folder, spacing=2400.0, rgb=(0.72, 0.84, 1.0), intensity=18.0, radius=1500.0, shadows=False):
    """Baked fill lights on a grid (free at run time); keep the count modest, every one adds Lightmass time"""
    for x in _spaced(x0 + spacing * 0.5, x1 - spacing * 0.5, spacing):
        for y in _spaced(y0 + spacing * 0.5, y1 - spacing * 0.5, spacing):
            S.L.point_light((x, y, z + 520), rgb, intensity, radius, folder=folder + "/Lights", shadows=shadows, label="Fill")


def raised_deck(S, x0, x1, y0, y1, z, stairs_x, folder, openings=()):
    """A deck at height z (multiple of 300) reached by stairs climbing +Y from its south edge at stairs_x"""
    L = S.L
    run = 480.0 * (z / 300.0)
    deck(S, x0, x1, y0, y1, z, folder, openings=[(stairs_x, y0, 220.0)] + list(openings), tile=400 if (x1 - x0) < 2500 else 1200,
         lightmap=128, capture=False, trims=False)
    steps = int(round(z / 300.0))
    for i in range(steps):
        sy = y0 - run + 480.0 * i
        L.mesh("SM_Stairs_300", (stairs_x, sy, 300.0 * i), rot=(0, 90, 0), folder=folder + "/Stairs", collide=False)
        L.mesh("SM_Stairs_300_Ramp", (stairs_x, sy, 300.0 * i), rot=(0, 90, 0), folder=folder + "/Stairs", hidden=True)
    for x in _spaced(x0 + 200, x1 - 200, 900):
        for y in (y0 + 200, y1 - 200):
            L.mesh("SM_Pillar_600", (x, y, 0), scale=(0.8, 0.8, z / 600.0), folder=folder)
    return (stairs_x, y0 - run)


def station(S, x, y, z, yaw, letter, folder="Gameplay/PowerNodes", panels=True):
    """A power station: node facing along yaw, two control panels behind it, a baked fill light and a cyan accent"""
    S.nodes += 1
    L = S.L
    L.actor(unreal.NexusPowerNode, (x, y, z), (0, yaw, 0), folder=folder, label="PowerNode_" + letter,
            node_name=H.text("Power Station " + letter))
    if panels:
        bx, by = -math.cos(math.radians(yaw)), -math.sin(math.radians(yaw))
        px, py = -by, bx
        for s in (-1, 1):
            L.mesh("SM_ControlPanel", (x + bx * 260 + px * s * 230, y + by * 260 + py * s * 230, z), rot=(0, yaw, 0),
                   folder=S.name + "/Stations", label="ControlPanel_" + letter)
    L.point_light((x + math.cos(math.radians(yaw)) * 300, y + math.sin(math.radians(yaw)) * 300, z + 480), (0.72, 0.84, 1.0), 20, 1000,
                  folder=S.name + "/Stations/Lights", shadows=True, label="Fill_Station" + letter)
    L.point_light((x, y, z + 420), (0.3, 0.7, 1.0), 8, 700, folder=S.name + "/Stations/Lights")


def bay(S, x0, x1, y0, y1, open_side, folder, z=0.0):
    """A walled bay off a deck: walls on three sides, open on open_side (it shares that edge with the deck)"""
    walls = "".join(c for c in "nsew" if c != open_side)
    mouth = {"n": ((x0 + x1) * 0.5, y1, (x1 - x0) * 0.5), "s": ((x0 + x1) * 0.5, y0, (x1 - x0) * 0.5),
             "e": (x1, (y0 + y1) * 0.5, (y1 - y0) * 0.5), "w": (x0, (y0 + y1) * 0.5, (y1 - y0) * 0.5)}[open_side]
    deck(S, x0, x1, y0, y1, z, folder, openings=[mouth], walls=walls, window_every=3, tile=1000, lightmap=128, trims=False)


def drone(S, center, points, label, wait=1.5):
    route = H.patrol(S.L, (center[0], center[1], 0), points, "Route_" + label, wait)
    first = points[0]
    d = S.L.actor(unreal.NexusSecurityDrone, (center[0] + first[0], center[1] + first[1], 120), (0, 0, 0), folder="Gameplay/AI", label=label)
    d.set_editor_property("patrol_route", route)
    return d


def robot(S, center, points, label, wait=1.0, z=0.0):
    cls = H.EAL.load_blueprint_class(H.ROOT + "/Characters/Enemies/BP_NexusCombatRobot")
    first = points[0]
    r = S.L.actor(cls, (center[0] + first[0], center[1] + first[1], z + 100), (0, 0, 0), folder="Gameplay/AI", label=label)
    if len(points) > 1:
        route = H.patrol(S.L, (center[0], center[1], z), points, "Route_" + label, wait)
        r.set_editor_property("patrol_route", route)
    return r


def guard(S, loc, yaw, label):
    cls = H.EAL.load_blueprint_class(H.ROOT + "/Characters/Enemies/BP_NexusCombatRobot")
    return S.L.actor(cls, (loc[0], loc[1], loc[2] + 100), (0, yaw, 0), folder="Gameplay/AI", label=label)


def start_pad(S, folder="A_Start"):
    """The arrival pad at the origin (same as the district's): round platform, exit toward +X, player start"""
    L = S.L
    L.mesh("SM_Platform_Round", (0, 0, 0), folder=folder, label="StartPlatform", lightmap=384)
    for i in range(24):
        a0, a1 = math.radians(i * 15), math.radians((i + 1) * 15)
        mid = math.degrees((a0 + a1) / 2)
        if -20 < (mid if mid <= 180 else mid - 360) < 20:
            continue
        H.rail_line(L, math.cos(a0) * 1170, math.sin(a0) * 1170, math.cos(a1) * 1170, math.sin(a1) * 1170, 0, folder)
    L.actor(unreal.PlayerStart, (-650, 0, 100), (0, 0, 0), folder=folder, label="PlayerStart")
    for p in ((-300, 700), (-300, -700)):
        L.mesh("SM_LampPost", (p[0], p[1], 0), rot=(0, 180 if p[1] > 0 else 0, 0), folder=folder)
        L.point_light((p[0], p[1], 420), (0.35, 0.75, 1.0), 18, 900, folder=folder + "/Lights")
    L.mesh("SM_Crate_120", (-600, 650, 0), rot=(0, 20, 0), folder=folder)
    L.mesh("SM_SupplyBox", (-720, 500, 0), rot=(0, 15, 0), folder=folder)
    H.checkpoint(L, (-600, 0, 200), 0, "CP_Start")
    S.grow(-1200, 1200, -1200, 1200, 0)
    S.captures.append((0, 0, 300))


def gateway_plaza(S, x0, x1, y0, y1, gate_x, folder="Z_Plaza", openings=(), required=None, z=0.0):
    """The sector's exit: a deck with the NEXUS gateway facing -X at (gate_x, centre y), its stair guards and lamps
    that light up when every station is online"""
    L = S.L
    cy = (y0 + y1) * 0.5
    deck(S, x0, x1, y0, y1, z, folder, openings=openings, lightmap=192)
    L.actor(unreal.NexusGateway, (gate_x, cy, z), (0, 180, 0), folder="Gameplay", label="NexusGateway", ring_center_height=720.0)
    for sy in (-1, 1):
        L.mesh("SM_Chevron_Barrier", (gate_x - 500, cy + sy * 610, z), folder=folder, label="ChevronBarrier")
    req = required if required is not None else S.nodes
    for x in _spaced(x0 + 600, gate_x - 1400, 900):
        for sy in (-1, 1):
            lamp(S, x, cy + sy * 1100, z, 90 if sy < 0 else -90, req, folder)
    L.point_light((gate_x - 1200, cy, 600), (0.2, 0.6, 1.0), 30, 2500, folder=folder + "/Lights")
    H.checkpoint(L, (x0 + 300, cy, 200), 0, "CP_Plaza")
    return (gate_x, cy)


def crates(S, x, y, yaw, folder, stack=1):
    L = S.L
    L.mesh("SM_Crate_120", (x, y, 0), rot=(0, yaw, 0), folder=folder)
    if stack > 1:
        L.mesh("SM_Crate_120", (x + 20, y - 10, 120), rot=(0, yaw + 12, 0), scale=(0.8, 0.8, 0.8), folder=folder)


PAINTS = ("MI_Prop_ContainerNavy", "MI_Prop_ContainerGraphite", "MI_Prop_ContainerWhite", "MI_Prop_ContainerAmber")


def container(S, x, y, yaw, folder, z=0.0, stacked=False):
    """A cargo container (SM_Container_600: 244 x 600 x 259 cm), paint picked per container; amber stays rare"""
    def paint():
        k = S.rng.random()
        name = PAINTS[0] if k < 0.38 else PAINTS[1] if k < 0.7 else PAINTS[2] if k < 0.9 else PAINTS[3]
        return unreal.load_asset(H.ROOT + "/Materials/Instances/" + name)
    S.L.mesh("SM_Container_600", (x, y, z), rot=(0, yaw, 0), folder=folder, lightmap=96, material=paint())
    if stacked:
        S.L.mesh("SM_Container_600", (x, y, z + 259), rot=(0, yaw + 1.5, 0), folder=folder, lightmap=96, material=paint())


def tank(S, x, y, folder):
    S.L.mesh("SM_Tank", (x, y, 0), rot=(0, S.rng.uniform(0, 360), 0), folder=folder, lightmap=128)


def pipe_rack(S, x, y, yaw, folder):
    S.L.mesh("SM_PipeRack_800", (x, y, 0), rot=(0, yaw, 0), folder=folder, lightmap=64)


def cryo_pod(S, x, y, folder):
    S.L.mesh("SM_CryoPod", (x, y, 0), rot=(0, S.rng.choice((0, 90, 180, 270)), 0), folder=folder, lightmap=64)


def crane(S, x0, y0, x1, y1, height, folder):
    """A gantry crane: two tall pillars per end and a beam span (decoration; the pillars collide)"""
    L = S.L
    sz = height / 600.0
    for (x, y) in ((x0, y0), (x1, y1)):
        L.mesh("SM_Pillar_600", (x, y, 0), scale=(1.6, 1.6, sz), folder=folder, lightmap=64)
    length = math.hypot(x1 - x0, y1 - y0)
    yaw = math.degrees(math.atan2(y1 - y0, x1 - x0)) - 90.0
    L.mesh("SM_Beam_400", ((x0 + x1) * 0.5, (y0 + y1) * 0.5, height + 30), rot=(0, yaw, 0), scale=(2.4, length / 400.0, 2.0),
           folder=folder, collide=False, shadow=True, lightmap=64)
    L.mesh("SM_LightStrip_400", ((x0 + x1) * 0.5, (y0 + y1) * 0.5, height - 5), rot=(0, yaw, 0), scale=(1, length / 400.0, 1),
           folder=folder, collide=False)


def cover(S, items, folder):
    for (x, y), yaw in items:
        S.L.mesh("SM_Barrier_300", (x, y, 0), rot=(0, yaw, 0), folder=folder)


# =================================================================== sky per sector

def sector_sky(S, seed, moon_rot, moon_rgb, fog_rgb, fog_density=0.022, spire_offset=26000.0, gate=(0.0, 0.0),
               planet_offset=(253000, -90000, 120000), planet_rot=(10, 30, 0), sun_dir=(-0.42, 0.89, 0.15)):
    """Atmosphere (the district's, with this sector's moon and fog), a skyline ring around the sector that keeps clear
    of every walkable rectangle, the city floor under it and the NEXUS spire beyond the gateway"""
    L = S.L
    cx, cy = S.center()
    H.atmosphere(L, sky_center=(cx, cy, 0), moon_rot=moon_rot, moon_rgb=moon_rgb, fog_rgb=fog_rgb, fog_density=fog_density,
                 planet_offset=planet_offset, planet_rot=planet_rot, sun_dir=sun_dir)
    half = max(S.max[0] - S.min[0], S.max[1] - S.min[1]) * 0.5
    L.mesh("SM_Floor_400", (cx, cy, -3500), scale=((half * 2 + 160000) / 400.0, (half * 2 + 160000) / 400.0, 1), folder="Skyline",
           label="CityFloor", mobility=H.MOVABLE, collide=False, shadow=False)
    spire = (gate[0] + spire_offset, gate[1])
    L.mesh("SM_Nexus_Spire", (spire[0], spire[1], -3500), folder="Skyline", label="NexusSpire", mobility=H.MOVABLE, collide=False, shadow=False)
    L.mesh("SM_Nexus_Beam", (spire[0], spire[1], -3500 + 28100), folder="Skyline", label="NexusSpire_Beam", mobility=H.MOVABLE, collide=False, shadow=False)
    rng = random.Random(seed)
    meshes = ["SM_Tower_A", "SM_Tower_B", "SM_Tower_D", "SM_Tower_E", "SM_Block_A", "SM_Block_B", "SM_Facility"]
    placed = skipped = 0
    for ring, (r0, r1, count) in enumerate(((half + 6000, half + 14000, 16), (half + 15000, half + 26000, 20), (half + 28000, half + 46000, 16))):
        for i in range(count):
            a = (i / count) * 2 * math.pi + rng.uniform(-0.15, 0.15)
            r = rng.uniform(r0, r1)
            x, y = cx + math.cos(a) * r, cy + math.sin(a) * r
            s = rng.uniform(0.6, 1.3) * (1.0 + ring * 0.35)
            name, yaw, sz = rng.choice(meshes), rng.uniform(0, 360), rng.uniform(0.8, 1.4)
            foot = 1700.0 * s
            near_zone = any(zx0 - foot - 2500 < x < zx1 + foot + 2500 and zy0 - foot - 2500 < y < zy1 + foot + 2500 for zx0, zx1, zy0, zy1, _z in S.zones)
            in_sightline = gate[0] < x < spire[0] and abs(y - gate[1]) < 6500.0 + foot
            near_spire = math.hypot(x - spire[0], y - spire[1]) < 7000.0 + foot
            if near_zone or in_sightline or near_spire:
                skipped += 1
                continue
            L.mesh(name, (x, y, -3500), rot=(0, yaw, 0), scale=(s, s, s * sz), folder="Skyline", mobility=H.MOVABLE, collide=False, shadow=False)
            placed += 1
    H.log("{} skyline: {} towers placed, {} skipped".format(S.name, placed, skipped))


def finish(S, world, path, shots):
    """Volumes from the recorded bounds, reflection captures, perf/showcase cameras, navigation, save"""
    L = S.L
    mx, my = (S.min[0] + S.max[0]) * 0.5, (S.min[1] + S.max[1]) * 0.5
    ex, ey = (S.max[0] - S.min[0]) * 0.5 + 600, (S.max[1] - S.min[1]) * 0.5 + 600
    top = S.max[2]
    L.volume(unreal.LightmassImportanceVolume, (mx, my, 600 + top * 0.5), (ex, ey, 1800 + top * 0.5), label="LightmassImportance")
    L.volume(unreal.NavMeshBoundsVolume, (mx, my, 400 + top * 0.5), (ex + 200, ey + 200, 1000 + top * 0.5), label="NavBounds")
    for loc in S.captures:
        L.actor(unreal.SphereReflectionCapture, loc, folder="Lighting/Reflection")
    for tag, src, dst in shots:
        L.camera(src, H.look_at(src, dst), ["ShowcaseCam", tag], 75.0, folder="Cameras/Showcase", label=tag)
    L.actor(unreal.NexusShowcaseDirector, (0, 0, 500), folder="Dev", label="ShowcaseDirector")
    built = unreal.NexusEditorScriptLibrary.build_navigation_now(world)
    H.log("{}: navigation data built: {}".format(S.name, built))
    H.save_map(world, path)
    H.log("{}: {} actors, {} stations, walkable bounds x {:.0f}..{:.0f}, y {:.0f}..{:.0f} ({:.0f} x {:.0f} m)".format(
        S.name, L.count, S.nodes, S.min[0], S.max[0], S.min[1], S.max[1], (S.max[0] - S.min[0]) / 100.0, (S.max[1] - S.min[1]) / 100.0))


def new_sector(name):
    path = H.MAPS + "/" + name
    world = H.new_map(path)
    ws = world.get_world_settings()
    ws.set_editor_property("kill_z", -1500.0)
    ws.set_editor_property("default_game_mode", unreal.NexusGameMode.static_class())
    S = Sector(H.Level(name.replace("L_", "")), name)
    S.floor = unreal.load_asset(H.ROOT + "/Materials/Instances/" + FLOORS.get(name, "MI_Env_FloorSatin"))
    return world, path, S


# Floor per sector: worn concrete in the foundry yards, satin panels elsewhere
FLOORS = {"L_FoundryYards": "MI_Env_Concrete"}


# =================================================================== sector 2: Foundry Yards

def build_foundry():
    world, path, S = new_sector("L_FoundryYards")
    L = S.L
    start_pad(S)
    bridge(S, 1150, 0, 2400, 0, folder="Bridges/B1")

    # Yard A (50 x 48 m): briefing, station ALPHA in a bay on the south edge, one robot on patrol, container stacks
    A = "A_YardA"
    deck(S, 2400, 7400, -2400, 2400, 0, A, openings=[(2400, 0, 400), (5000, 2400, 400), (5000, -2400, 600)])
    bay(S, 4400, 5600, -3600, -2400, "n", A + "/Bay")
    station(S, 5000, -3200, 0, 90, "ALPHA")
    H.terminal(L, (2750, -2250, 0), 90, *BRIEFING_FOUNDRY, briefing=True, label="Terminal_Briefing")
    H.terminal(L, (4560, -3450, 0), 45, *LOG_FOUNDRY_1, label="Terminal_Log1")
    for x, y, yaw, st in ((3200, 1700, 0, True), (3200, 1000, 0, False), (6600, 1700, 90, True), (6600, -1300, 90, False)):
        container(S, x, y, yaw, A + "/Containers", stacked=st)
    crane(S, 2900, -1900, 2900, 1900, 1500, A + "/Crane")
    crane(S, 7000, -1900, 7000, 1900, 1500, A + "/Crane")
    cover(S, [((4300, 600), 15), ((5900, -500), -20)], A + "/Cover")
    crates(S, 3000, -1500, 10, A, 2)
    crates(S, 7000, 300, 35, A)
    for x in (3400, 4300, 5700, 6600):
        lamp(S, x, 2280, 0, -90, 1, A)
    fills(S, 2400, 7400, -2400, 2400, 0, A, spacing=2500)
    robot(S, (5000, 0), [(-1500, 1200, 0), (1500, 1200, 0), (1500, -800, 0), (-1500, -800, 0)], "Robot_YardA")
    H.checkpoint(L, (2700, 0, 200), 0, "CP_YardA")
    H.health_pack(L, (6900, -2000, 0), "HealthPack_YardA")

    # Bridge north to Yard B
    bridge(S, 5000, 2400, 5000, 4400, folder="Bridges/B2")

    # Yard B (70 x 52 m): station BETA on a raised deck, a drone crossing the yard
    B = "B_YardB"
    deck(S, 3000, 10000, 4400, 9600, 0, B, openings=[(5000, 4400, 400), (10000, 7000, 400)])
    raised_deck(S, 7800, 9800, 8000, 9400, 300, 8200, B + "/Deck")
    station(S, 9300, 8700, 300, 180, "BETA")
    H.terminal(L, (8600, 9250, 300), -90, *LOG_FOUNDRY_2, label="Terminal_Log2")
    for x, y, yaw, st in ((3700, 5300, 90, True), (3700, 8700, 90, False), (6100, 9000, 0, True), (9300, 5200, 0, False)):
        container(S, x, y, yaw, B + "/Containers", stacked=st)
    crane(S, 4400, 5000, 4400, 9000, 1800, B + "/Crane")
    for ty in (6400, 7650):
        tank(S, 3550, ty, B + "/Tanks")
    cover(S, [((5600, 6200), 0), ((7000, 7800), 90), ((8400, 6000), 30)], B + "/Cover")
    crates(S, 6500, 5200, 20, B, 2)
    for y in (5400, 7000, 8600):
        lamp(S, 3120, y, 0, 0, 2, B)
    fills(S, 3000, 10000, 4400, 9600, 0, B, spacing=2600)
    drone(S, (6600, 7000), [(-2400, -1500, 0), (2000, -1500, 0), (2000, 1500, 0), (-2400, 1500, 0)], "Drone_YardB", 2.0)
    H.checkpoint(L, (5000, 4700, 200), 90, "CP_YardB")
    H.health_pack(L, (9600, 4800, 0), "HealthPack_YardB")

    # Bridge east to the gantry, then the gantry south (12 m wide, 134 m long) with a drone
    bridge(S, 10000, 7000, 13600, 7000, folder="Bridges/B3", lamps=1800, required=2)
    G = "C_Gantry"
    deck(S, 13600, 14800, -6000, 7400, 0, G, openings=[(13600, 7000, 400), (14800, 0, 400), (14200, -6000, 400)], tile=1200)
    for y in range(-5000, 7000, 2000):
        lamp(S, 13700, y, 0, 0, 2, G, emergency=True)
    cover(S, [((14400, 4200), 90), ((14000, 1800), 90), ((14450, -2400), 90), ((14000, -4300), 90)], G + "/Cover")
    drone(S, (14200, 0), [(0, 6200, 0), (0, -5400, 0)], "Drone_Gantry", 2.5)
    fills(S, 13600, 14800, -6000, 7400, 0, G, spacing=3400)
    H.checkpoint(L, (14200, 6800, 200), -90, "CP_Gantry")

    # Yard C (80 x 56 m): station GAMMA in the south bay, two robots, a container maze
    C = "D_YardC"
    deck(S, 10000, 18000, -11600, -6000, 0, C, openings=[(14200, -6000, 400), (14200, -11600, 600)])
    bay(S, 13200, 15200, -12800, -11600, "n", C + "/Bay")
    station(S, 14200, -12400, 0, 90, "GAMMA")
    H.terminal(L, (13400, -12650, 0), 45, *LOG_FOUNDRY_3, label="Terminal_Log3")
    for x, y, yaw, st in ((11200, -7000, 0, True), (11200, -9600, 0, False), (12600, -8300, 90, True), (16000, -7200, 90, False),
                          (16900, -9300, 0, True), (15600, -10500, 90, False)):
        container(S, x, y, yaw, C + "/Containers", stacked=st)
    crane(S, 10600, -11000, 17400, -11000, 1600, C + "/Crane")
    pipe_rack(S, 17500, -7300, 0, C + "/Pipes")
    tank(S, 10500, -8300, C + "/Tanks")
    cover(S, [((13300, -8000), 0), ((15100, -8600), 0), ((14200, -10000), 90)], C + "/Cover")
    for x in (11400, 13000, 15400, 17000):
        lamp(S, x, -6120, 0, -90, 2, C, emergency=True)
    fills(S, 10000, 18000, -11600, -6000, 0, C, spacing=2800)
    robot(S, (14200, -8800), [(-3350, 1600, 0), (2600, 1600, 0), (2600, -1600, 0), (-3350, -1600, 0)], "Robot_YardC")
    guard(S, (14900, -11300, 0), 120, "Robot_BayGuard")
    H.checkpoint(L, (14200, -6400, 200), -90, "CP_YardC")
    H.health_pack(L, (10500, -6500, 0), "HealthPack_YardC")
    H.health_pack(L, (17500, -11200, 0), "HealthPack_Bay")

    # Bridge east from the gantry to the gateway plaza
    bridge(S, 14800, 0, 18000, 0, folder="Bridges/B4", lamps=1600, required=3)
    gate = gateway_plaza(S, 18000, 25000, -3600, 3600, 23800, openings=[(18000, 0, 400)])
    drone(S, (20800, 0), [(-1800, -2400, 0), (1200, -2400, 0), (1200, 2400, 0), (-1800, 2400, 0)], "Drone_Plaza", 1.5)
    for x, y, yaw in ((19600, 2800, 0), (19600, -2800, 0)):
        container(S, x, y, yaw, "Z_Plaza/Containers")
    fills(S, 18000, 25000, -3600, 3600, 0, "Z_Plaza", spacing=2400)
    H.health_pack(L, (18600, 1200, 0), "HealthPack_Plaza")

    # Amber smelter haze, a lower and warmer moon
    sector_sky(S, seed=21, planet_offset=(220000, 150000, 95000), planet_rot=(-15, 60, 0), sun_dir=(0.2, -0.95, 0.25), moon_rot=(-28, 230, 0), moon_rgb=(0.75, 0.72, 0.85), fog_rgb=((0.06, 0.05, 0.045), (0.3, 0.2, 0.12)), gate=gate)
    finish(S, world, path, [
        ("Shot_01_Start", (-1050, 350, 320), (5000, 0, 300)),
        ("Shot_02_YardA", (3700, 2100, 650), (6200, -2000, 150)),
        ("Shot_03_YardB", (5600, 4800, 700), (9300, 8700, 400)),
        ("Shot_04_Gantry", (14200, 7200, 450), (14200, -5000, 200)),
        ("Shot_05_YardC", (12400, -6300, 650), (14200, -12000, 200)),
        ("Shot_06_Plaza", (18400, -2600, 450), (23800, 0, 650)),
        ("Shot_07_Vista", (5000, -2200, 1200), (23800, 0, 600)),
    ])


BRIEFING_FOUNDRY = ("FOUNDRY CONTROL // STATUS",
                    "Sector 2 power: OFFLINE. The foundry's three furnace substations (ALPHA, BETA, GAMMA) went dark when AEGIS "
                    "sealed the district.\n\nThe yards are wide and open: drones see a long way here. Use the containers and cover "
                    "barriers to break their line of sight.\n\nRestart the substations to wake the next gateway.")
LOG_FOUNDRY_1 = ("Shift report // Yard A",
                 "Crane 2 is stuck at full height again. The new security units patrol between the stacks now; they do not "
                 "care that we have quotas.\n\nSubstation ALPHA is in the south bay of this yard.")
LOG_FOUNDRY_2 = ("Shift report // Yard B",
                 "BETA's console is up on the loading deck. Take the stairs by the north crane. The drone over this yard "
                 "flares amber before it fires - when you see it, move.")
LOG_FOUNDRY_3 = ("AEGIS // Containment note",
                 "FOUNDRY GATEWAY HELD AT ZERO FLUX.\nUNAUTHORISED RESTARTS OF SUBSTATION GAMMA WILL BE TREATED AS HOSTILE.\n\n"
                 "[appended by hand] GAMMA is past the gantry, at the far end of Yard C.")


# =================================================================== sector 3: Skybridge Transit

def build_skybridge():
    world, path, S = new_sector("L_SkybridgeTransit")
    L = S.L
    start_pad(S)
    bridge(S, 1150, 0, 2400, 0, folder="Bridges/B0")

    # Platform 1: the transit concourse, briefing
    P1 = "A_Concourse"
    deck(S, 2400, 6400, -2000, 2000, 0, P1, openings=[(2400, 0, 400), (6400, 0, 500)])
    H.terminal(L, (2750, -1850, 0), 90, *BRIEFING_SKY, briefing=True, label="Terminal_Briefing")
    for x in (3200, 4400, 5600):
        for sy in (-1, 1):
            H.street_prop(L, "SM_Bench", (x, sy * 1700), -90 * sy, P1 + "/Street")
    H.street_tree(L, (3000, 1500), True, P1 + "/Street")
    H.street_tree(L, (5800, -1500), False, P1 + "/Street")
    H.street_prop(L, "SM_Kiosk_Vending", (6000, 1650), -90, P1 + "/Street")
    H.street_prop(L, "SM_InfoPillar", (2700, 900), 0, P1 + "/Street", lightmap=32)
    fills(S, 2400, 6400, -2000, 2000, 0, P1, spacing=2000)
    H.checkpoint(L, (2700, 0, 200), 0, "CP_Concourse")

    # The first span: 60 m over the void, 10 m wide, with a drone
    bridge(S, 6400, 0, 12400, 0, width=1000, folder="Bridges/Span1", lamps=1500, required=1)
    cover(S, [((8200, 250), 0), ((9700, -250), 0)], "Bridges/Span1/Cover")
    drone(S, (9400, 0), [(-2600, 0, 0), (2600, 0, 0)], "Drone_Span1", 2.0)

    # Tower deck T1: station ALPHA on a raised deck, a robot
    T1 = "B_Tower1"
    deck(S, 12400, 16400, -2400, 2400, 0, T1, openings=[(12400, 0, 500), (14500, 2400, 500), (16400, 0, 500)])
    raised_deck(S, 13000, 15800, -2400 + 1300, -2400 + 2300, 300, 13600, T1 + "/Deck")
    station(S, 15300, -600, 300, 180, "ALPHA")
    H.terminal(L, (14400, -250, 300), -90, *LOG_SKY_1, label="Terminal_Log1")
    robot(S, (14400, 900), [(-1500, 0, 0), (1500, 0, 0)], "Robot_Tower1")
    for x in (12800, 16000):
        for y in (-2000, 2000):
            H.street_prop(L, "SM_InfoPillar", (x, y), 0, T1, lightmap=32)
    fills(S, 12400, 16400, -2400, 2400, 0, T1, spacing=2000)
    H.checkpoint(L, (12700, 0, 200), 0, "CP_Tower1")
    H.health_pack(L, (16000, 1900, 0), "HealthPack_Tower1")

    # North span to platform 2
    bridge(S, 14500, 2400, 14500, 8400, width=1000, folder="Bridges/Span2", lamps=1500, required=1)
    drone(S, (14500, 5400), [(0, -2400, 0), (0, 2400, 0)], "Drone_Span2", 2.0)

    P2 = "C_Platform2"
    deck(S, 11000, 19000, 8400, 12400, 0, P2, openings=[(14500, 8400, 500), (19000, 10400, 500)])
    station(S, 11800, 10400, 0, 0, "BETA")
    H.terminal(L, (12100, 12200, 0), -90, *LOG_SKY_2, label="Terminal_Log2")
    cover(S, [((13600, 9600), 0), ((15400, 11200), 0), ((16800, 9400), 90)], P2 + "/Cover")
    H.street_tree(L, (17800, 12000), True, P2 + "/Street")
    H.street_tree(L, (17800, 8800), False, P2 + "/Street")
    for x in (13000, 15000, 17000):
        lamp(S, x, 12280, 0, -90, 2, P2)
    drone(S, (15000, 10400), [(-2600, -1300, 0), (2600, -1300, 0), (2600, 1300, 0), (-2600, 1300, 0)], "Drone_Platform2", 1.5)
    fills(S, 11000, 19000, 8400, 12400, 0, P2, spacing=2600)
    H.checkpoint(L, (14500, 8700, 200), 90, "CP_Platform2")
    H.health_pack(L, (11400, 12000, 0), "HealthPack_Platform2")

    # East span to platform 3
    bridge(S, 19000, 10400, 25000, 10400, width=1000, folder="Bridges/Span3", lamps=1500, required=2)

    P3 = "D_Platform3"
    deck(S, 25000, 30000, 6000, 13000, 0, P3, openings=[(25000, 10400, 500), (28000, 6000, 500)])
    station(S, 29200, 12000, 0, -135, "GAMMA")
    H.terminal(L, (25400, 12700, 0), -45, *LOG_SKY_3, label="Terminal_Log3")
    cover(S, [((26600, 9000), 90), ((28400, 10400), 0), ((27000, 11800), 0)], P3 + "/Cover")
    for x, y, yaw, st in ((29300, 7200, 0, True), (25800, 7000, 90, False)):
        container(S, x, y, yaw, P3 + "/Containers", stacked=st)
    robot(S, (27500, 9800), [(-1600, -1800, 0), (1600, -1800, 0), (1600, 1800, 0), (-1600, 1800, 0)], "Robot_Platform3")
    drone(S, (27500, 9500), [(0, 2800, 0), (0, -2800, 0)], "Drone_Platform3", 2.0)
    fills(S, 25000, 30000, 6000, 13000, 0, P3, spacing=2500)
    H.checkpoint(L, (25300, 10400, 200), 0, "CP_Platform3")
    H.health_pack(L, (29600, 9800, 0), "HealthPack_Platform3")

    # South span to the terminus, and the long direct span from tower 1 (the gateway is in sight from the start)
    bridge(S, 28000, 6000, 28000, 3600, width=1000, folder="Bridges/Span4")
    bridge(S, 16400, 0, 24000, 0, width=1000, folder="Bridges/Span5", lamps=1600, required=3)
    drone(S, (20200, 0), [(-3000, 0, 0), (3000, 0, 0)], "Drone_Span5", 2.0)
    gate = gateway_plaza(S, 24000, 32000, -3600, 3600, 30600, openings=[(24000, 0, 500), (28000, 3600, 500)])
    H.street_tree(L, (24600, 3000), True, "Z_Plaza/Street")
    H.street_tree(L, (24600, -3000), False, "Z_Plaza/Street")
    fills(S, 24000, 32000, -3600, 3600, 0, "Z_Plaza", spacing=2600)
    H.health_pack(L, (24800, -1600, 0), "HealthPack_Plaza")

    # High and clear: a colder moon, thin fog, the city far below
    sector_sky(S, seed=33, planet_offset=(240000, -40000, 150000), planet_rot=(20, -40, 0), sun_dir=(-0.6, 0.7, -0.35), moon_rot=(-40, 170, 0), moon_rgb=(0.55, 0.72, 1.0), fog_rgb=((0.03, 0.06, 0.12), (0.12, 0.2, 0.34)), fog_density=0.016, gate=gate)
    finish(S, world, path, [
        ("Shot_01_Start", (-1050, 350, 320), (6400, 0, 300)),
        ("Shot_02_Span1", (6700, 0, 320), (12400, 0, 200)),
        ("Shot_03_Tower1", (12700, 2100, 500), (15300, -600, 400)),
        ("Shot_04_Span2", (14500, 2700, 350), (14500, 8400, 200)),
        ("Shot_05_Platform2", (18600, 8800, 500), (11800, 10400, 200)),
        ("Shot_06_Platform3", (25400, 6400, 500), (29200, 12000, 200)),
        ("Shot_07_Plaza", (24400, -2600, 450), (30600, 0, 650)),
        ("Shot_08_Vista", (6000, 1600, 1100), (30600, 0, 600)),
    ])


BRIEFING_SKY = ("TRANSIT CONTROL // STATUS",
                "Sector 3 power: OFFLINE. The transit line's substations sit on three tower decks: ALPHA on tower one, BETA on "
                "the north platform, GAMMA on the east platform.\n\nThe spans are long and narrow. Drones patrol them end to end; "
                "time your crossing, or use the cover barriers mid-span.\n\nThe terminus gateway is straight ahead - and it will "
                "stay sealed until all three are online.")
LOG_SKY_1 = ("Commuter note",
             "Last train left at 21:40. The doors never opened at the terminus. Everybody on the platform saw the light "
             "inside the gateway go out.\n\nThe ALPHA console is up the stairs on this tower deck.")
LOG_SKY_2 = ("Transit maintenance",
             "BETA powers the north signals. If you are reading this, the drone up here is still running its loop. It loses "
             "you behind cover in a second and a half. Use that.")
LOG_SKY_3 = ("AEGIS // Directive 3",
             "TRANSIT SUSPENDED. TERMINUS GATEWAY LOCKED.\n\n[fragment] ...the signal on the other side answered our test "
             "pattern. It used our own voice...")


# =================================================================== sector 4: Cryo Archive

def build_cryo():
    world, path, S = new_sector("L_CryoArchive")
    L = S.L
    start_pad(S)
    bridge(S, 1150, 0, 2400, 0, folder="Bridges/B0")

    # Courtyard 1: walled north and south (windowed), briefing, one robot
    C1 = "A_Courtyard"
    deck(S, 2400, 7400, -2500, 2500, 0, C1, openings=[(2400, 0, 400), (7400, 0, 900)], walls="ns", window_every=2)
    H.terminal(L, (2750, -2350, 0), 90, *BRIEFING_CRYO, briefing=True, label="Terminal_Briefing")
    for x in (3400, 4900, 6400):
        H.street_tree(L, (x, 1900), x == 4900, C1 + "/Street")
        H.street_prop(L, "SM_Bench", (x, -2050), 90, C1 + "/Street")
    robot(S, (5000, 0), [(-1800, 900, 0), (1800, 900, 0), (1800, -900, 0), (-1800, -900, 0)], "Robot_Courtyard")
    fills(S, 2400, 7400, -2500, 2500, 0, C1, spacing=2500, rgb=(0.78, 0.88, 1.0))
    H.checkpoint(L, (2700, 0, 200), 0, "CP_Courtyard")

    # Hall A: a 60 m walled hall with ceiling ribs and corridor lights, a drone
    HA = "B_HallA"
    deck(S, 7400, 13400, -1000, 1000, 0, HA, openings=[(7400, 0, 900), (13400, 0, 900)], walls="ns", window_every=3, trims=False)
    for x in range(7800, 13400, 800):
        L.mesh("SM_Beam_400", (x, 0, 545), rot=(0, 0, 0), scale=(1, 5.2, 1), folder=HA)
        H.powered_light(L, (x, 0, 500), 1, emergency=True, intensity=24, radius=1000, rot=(0, 90, 0))
        L.mesh("SM_LightStrip_400", (x, -995, 30), rot=(0, 90, 0), scale=(1, 0.9, 1), folder=HA, collide=False)
    for x in range(8200, 13400, 1600):
        L.point_light((x, 0, 470), (0.78, 0.88, 1.0), 20, 1100, folder=HA + "/Lights", shadows=True, label="Fill_Hall")
    cover(S, [((9400, 450), 0), ((11400, -450), 0)], HA + "/Cover")
    drone(S, (10400, 0), [(-2400, 0, 0), (2400, 0, 0)], "Drone_HallA", 2.0)
    H.checkpoint(L, (7700, 0, 200), 0, "CP_HallA")

    # Courtyard 2: the hub of the archive (60 x 80 m), wings north and south, the vault hall east
    C2 = "C_Hub"
    deck(S, 13400, 19400, -4000, 4000, 0, C2, openings=[(13400, 0, 900), (16400, 4000, 900), (16400, -4000, 900), (19400, 0, 900)])
    L.actor(unreal.NexusHubReactor, (16400, 0, 0), folder=C2, label="HubReactor")
    for i in range(8):
        a = math.radians(i * 45 + 22.5)
        L.mesh("SM_Pillar_600", (16400 + math.cos(a) * 2600, math.sin(a) * 2600, 0), scale=(1, 1, 1.6), folder=C2)
    robot(S, (16400, 0), [(-2200, 2200, 0), (2200, 2200, 0), (2200, -2200, 0), (-2200, -2200, 0)], "Robot_Hub")
    fills(S, 13400, 19400, -4000, 4000, 0, C2, spacing=2600, rgb=(0.78, 0.88, 1.0))
    H.checkpoint(L, (13700, 0, 200), 0, "CP_Hub")
    H.health_pack(L, (14000, 3400, 0), "HealthPack_Hub")

    # North wing hall and archive room (station ALPHA)
    NW = "D_NorthWing"
    deck(S, 15600, 17200, 4000, 9000, 0, NW, openings=[(16400, 4000, 700), (16400, 9000, 700)], walls="ew", window_every=0, tile=800, trims=False)
    for y in range(4400, 9000, 900):
        H.powered_light(L, (16400, y, 480), 1, emergency=True, intensity=20, radius=900, rot=(0, 0, 0))
    NA = "D_NorthArchive"
    deck(S, 13400, 19400, 9000, 13000, 0, NA, openings=[(16400, 9000, 700)], walls="nwe", window_every=3)
    station(S, 16400, 12200, 0, -90, "ALPHA")
    H.terminal(L, (13800, 12700, 0), -45, *LOG_CRYO_1, label="Terminal_Log1")
    for x in (14200, 15000, 17800, 18600):
        for y in (9800, 11000):
            cryo_pod(S, x, y, NA + "/Pods")
    guard(S, (18400, 12200, 0), -135, "Robot_NorthGuard")
    fills(S, 13400, 19400, 9000, 13000, 0, NA, spacing=2400, rgb=(0.7, 0.85, 1.0), shadows=True)
    H.checkpoint(L, (16400, 9300, 200), 90, "CP_North")

    # South wing hall and archive room (station BETA)
    SW = "E_SouthWing"
    deck(S, 15600, 17200, -9000, -4000, 0, SW, openings=[(16400, -4000, 700), (16400, -9000, 700)], walls="ew", window_every=0, tile=800, trims=False)
    for y in range(-8600, -4000, 900):
        H.powered_light(L, (16400, y, 480), 1, emergency=True, intensity=20, radius=900, rot=(0, 0, 0))
    SA = "E_SouthArchive"
    deck(S, 13400, 19400, -13000, -9000, 0, SA, openings=[(16400, -9000, 700)], walls="swe", window_every=3)
    station(S, 16400, -12200, 0, 90, "BETA")
    H.terminal(L, (19000, -12700, 0), 135, *LOG_CRYO_2, label="Terminal_Log2")
    for x in (14200, 15000, 17800, 18600):
        for y in (-9800, -11000):
            cryo_pod(S, x, y, SA + "/Pods")
    drone(S, (16400, -11000), [(-2200, -800, 0), (2200, -800, 0), (2200, 800, 0), (-2200, 800, 0)], "Drone_SouthArchive", 1.5)
    fills(S, 13400, 19400, -13000, -9000, 0, SA, spacing=2400, rgb=(0.7, 0.85, 1.0), shadows=True)
    H.checkpoint(L, (16400, -9300, 200), -90, "CP_South")
    H.health_pack(L, (13900, -12500, 0), "HealthPack_South")

    # Vault hall east and the vault (station GAMMA), then the gateway plaza beyond
    VH = "F_VaultHall"
    deck(S, 19400, 25400, -1000, 1000, 0, VH, openings=[(19400, 0, 900), (25400, 0, 900)], walls="ns", window_every=4, trims=False)
    for x in range(19800, 25400, 800):
        L.mesh("SM_Beam_400", (x, 0, 545), rot=(0, 0, 0), scale=(1, 5.2, 1), folder=VH)
        H.powered_light(L, (x, 0, 500), 2, emergency=True, intensity=24, radius=1000, rot=(0, 90, 0))
    V = "G_Vault"
    deck(S, 25400, 31400, -4000, 4000, 0, V, openings=[(25400, 0, 900), (31400, 0, 400)], walls="ns", window_every=3)
    station(S, 28400, 3200, 0, -90, "GAMMA")
    H.terminal(L, (30900, -3700, 0), 135, *LOG_CRYO_3, label="Terminal_Log3")
    for x in (26400, 27400, 29400, 30400):
        for y in (-2800, 2000):
            cryo_pod(S, x, y, V + "/Pods")
    robot(S, (28400, 0), [(-2000, -1000, 0), (2000, -1000, 0), (2000, 1000, 0), (-2000, 1000, 0)], "Robot_Vault")
    drone(S, (28400, 0), [(0, -2600, 0), (0, 2400, 0)], "Drone_Vault", 2.0)
    fills(S, 25400, 31400, -4000, 4000, 0, V, spacing=2500, rgb=(0.7, 0.85, 1.0), shadows=True)
    H.checkpoint(L, (25700, 0, 200), 0, "CP_Vault")
    H.health_pack(L, (30900, 3400, 0), "HealthPack_Vault")

    bridge(S, 31400, 0, 34000, 0, folder="Bridges/BV", lamps=1300, required=3)
    gate = gateway_plaza(S, 34000, 41000, -3600, 3600, 39800, openings=[(34000, 0, 400)])
    fills(S, 34000, 41000, -3600, 3600, 0, "Z_Plaza", spacing=2400)

    # Cold, misty and pale: a high white moon and blue fog
    sector_sky(S, seed=47, planet_offset=(200000, -170000, 110000), planet_rot=(5, 120, 0), sun_dir=(0.1, 0.98, 0.15), moon_rot=(-52, 140, 0), moon_rgb=(0.7, 0.8, 1.0), fog_rgb=((0.05, 0.08, 0.13), (0.2, 0.28, 0.4)), fog_density=0.03, gate=gate)
    finish(S, world, path, [
        ("Shot_01_Start", (-1050, 350, 320), (7400, 0, 300)),
        ("Shot_02_Courtyard", (2700, 2200, 450), (7400, 0, 250)),
        ("Shot_03_HallA", (7600, 600, 250), (13400, -200, 220)),
        ("Shot_04_Hub", (13800, -3500, 550), (16400, 0, 500)),
        ("Shot_05_NorthArchive", (16400, 9400, 350), (16400, 12200, 200)),
        ("Shot_06_SouthArchive", (16400, -9400, 350), (16400, -12200, 200)),
        ("Shot_07_Vault", (25700, -3400, 450), (28400, 3200, 250)),
        ("Shot_08_Plaza", (34400, -2600, 450), (39800, 0, 650)),
    ])


BRIEFING_CRYO = ("ARCHIVE CONTROL // STATUS",
                 "Sector 4 power: OFFLINE. The cryo archive stores the NEXUS research samples. Its substations are in the north "
                 "archive (ALPHA), the south archive (BETA) and the vault (GAMMA).\n\nThe halls are narrow: a drone in a hall has "
                 "nowhere to look but at you. Wait for it to turn.\n\nThe vault's far door leads to the archive gateway.")
LOG_CRYO_1 = ("Cryo log // Dr. I. Kade",
              "We put the gateway's first samples on ice. They are still warm. Every reading says they should not be.\n\n"
              "ALPHA keeps the north archive cold. Restart it before anything thaws.")
LOG_CRYO_2 = ("Archive maintenance",
              "South archive fault, again. The security drone in here is set to loop the pods. It flares before it fires; "
              "hide behind a pod and it will lose you.")
LOG_CRYO_3 = ("AEGIS // Vault seal",
              "VAULT SEALED. SAMPLE CLASS: BEYOND.\n\n[fragment] ...they are not samples of something. They are samples from "
              "somewhere...")


# =================================================================== sector 5: Nexus Core (finale)

def build_core():
    world, path, S = new_sector("L_NexusCore")
    L = S.L
    # The start pad sits west of the core; the core hub at the origin of this sector is offset east
    start_pad(S)
    bridge(S, 1150, 0, 2400, 0, folder="Bridges/B0")

    # West terrace: briefing, station DELTA
    W = "A_WestTerrace"
    deck(S, 2400, 7400, -3000, 3000, 0, W, openings=[(2400, 0, 400), (7400, 0, 500)])
    H.terminal(L, (2750, -2850, 0), 90, *BRIEFING_CORE, briefing=True, label="Terminal_Briefing")
    station(S, 5000, 2400, 0, -90, "DELTA")
    for x in (3400, 6600):
        for sy in (-1, 1):
            H.street_tree(L, (x, sy * 2400), sy > 0, W + "/Street")
    robot(S, (5000, -800), [(-1600, -1200, 0), (1600, -1200, 0), (1600, 800, 0), (-1600, 800, 0)], "Robot_West")
    fills(S, 2400, 7400, -3000, 3000, 0, W, spacing=2500)
    H.checkpoint(L, (2700, 0, 200), 0, "CP_West")

    bridge(S, 7400, 0, 10000, 0, width=1000, folder="Bridges/BW", lamps=1300, required=1)

    # The core: a 100 x 100 m deck around the NEXUS gateway, exits to the north, south and east decks
    CX = 15000
    C = "B_Core"
    gate = gateway_plaza(S, 10000, 20000, -5000, 5000, CX + 3200,
                         openings=[(10000, 0, 500), (CX - 1000, 5000, 500), (CX - 1000, -5000, 500), (20000, 0, 500)], required=4)
    for i in range(8):
        a = math.radians(i * 45 + 22.5)
        L.mesh("SM_Pillar_600", (CX + math.cos(a) * 4300, math.sin(a) * 4300, 0), scale=(1.2, 1.2, 2.2), folder=C, lightmap=64)
    cover(S, [((12400, 2600), 0), ((12400, -2600), 0), ((14200, 3600), 90), ((14200, -3600), 90)], C + "/Cover")
    drone(S, (CX - 1000, 0), [(-3000, -3600, 0), (2200, -3600, 0), (2200, 3600, 0), (-3000, 3600, 0)], "Drone_Core", 1.5)
    fills(S, 10000, 20000, -5000, 5000, 0, C, spacing=2500)
    H.health_pack(L, (10500, 4400, 0), "HealthPack_Core")

    # North deck: station ALPHA, robot
    bridge(S, CX - 1000, 5000, CX - 1000, 8000, width=1000, folder="Bridges/BN")
    N = "C_North"
    deck(S, 11000, 17000, 8000, 12000, 0, N, openings=[(CX - 1000, 8000, 500)])
    station(S, CX - 1000, 11200, 0, -90, "ALPHA")
    H.terminal(L, (11400, 11700, 0), -45, *LOG_CORE_1, label="Terminal_Log1")
    robot(S, (CX - 1000, 10000), [(-2200, -800, 0), (2200, -800, 0)], "Robot_North")
    for x, y, yaw in ((11700, 8700, 0), (16300, 8700, 0)):
        container(S, x, y, yaw, N + "/Containers")
    fills(S, 11000, 17000, 8000, 12000, 0, N, spacing=2400)
    H.checkpoint(L, (CX - 1000, 8300, 200), 90, "CP_North")
    H.health_pack(L, (16500, 11500, 0), "HealthPack_North")

    # South deck: station BETA, drone
    bridge(S, CX - 1000, -5000, CX - 1000, -8000, width=1000, folder="Bridges/BS")
    So = "D_South"
    deck(S, 11000, 17000, -12000, -8000, 0, So, openings=[(CX - 1000, -8000, 500)])
    station(S, CX - 1000, -11200, 0, 90, "BETA")
    H.terminal(L, (16600, -11700, 0), 135, *LOG_CORE_2, label="Terminal_Log2")
    drone(S, (CX - 1000, -10000), [(-2400, -1000, 0), (2400, -1000, 0), (2400, 1000, 0), (-2400, 1000, 0)], "Drone_South", 1.5)
    cover(S, [((12600, -9600), 90), ((15400, -10400), 0)], So + "/Cover")
    fills(S, 11000, 17000, -12000, -8000, 0, So, spacing=2400)
    H.checkpoint(L, (CX - 1000, -8300, 200), -90, "CP_South")

    # East deck behind the gateway: station GAMMA on a raised deck, guarded
    bridge(S, 20000, 0, 23000, 0, width=1000, folder="Bridges/BE")
    E = "E_East"
    deck(S, 23000, 29000, -4000, 4000, 0, E, openings=[(23000, 0, 500)])
    raised_deck(S, 26000, 28600, 1000, 3600, 300, 26600, E + "/Deck")
    station(S, 28000, 2300, 300, 180, "GAMMA")
    H.terminal(L, (24000, -3600, 0), 90, *LOG_CORE_3, label="Terminal_Log3")
    guard(S, (25600, 2000, 0), -60, "Robot_EastGuard")
    drone(S, (26000, -1800), [(-2200, 0, 0), (2200, 0, 0)], "Drone_East", 2.0)
    fills(S, 23000, 29000, -4000, 4000, 0, E, spacing=2400)
    H.checkpoint(L, (23300, 0, 200), 0, "CP_East")
    H.health_pack(L, (28500, -3500, 0), "HealthPack_East")

    # The spire stands right behind the core: violet-cyan night
    sector_sky(S, seed=58, planet_offset=(260000, 20000, 175000), planet_rot=(25, 10, 0), sun_dir=(-0.75, -0.55, 0.35), moon_rot=(-36, 200, 0), moon_rgb=(0.62, 0.66, 1.0), fog_rgb=((0.045, 0.05, 0.11), (0.2, 0.18, 0.36)), spire_offset=20000.0, gate=gate)
    finish(S, world, path, [
        ("Shot_01_Start", (-1050, 350, 320), (7400, 0, 300)),
        ("Shot_02_West", (2700, -2600, 450), (5000, 2400, 250)),
        ("Shot_03_Core", (10400, -4400, 600), (CX + 3200, 0, 700)),
        ("Shot_04_North", (CX - 1000, 8300, 400), (CX - 1000, 11200, 200)),
        ("Shot_05_South", (CX - 1000, -8300, 400), (CX - 1000, -11200, 200)),
        ("Shot_06_East", (23400, -3400, 450), (28000, 2300, 400)),
        ("Shot_07_Vista", (2800, 2600, 1100), (CX + 3200, 0, 800)),
    ])


BRIEFING_CORE = ("NEXUS CORE // STATUS",
                 "Final sector. The NEXUS gateway's own substations: DELTA on this terrace, ALPHA on the north deck, BETA on the "
                 "south deck, GAMMA on the raised deck behind the gateway.\n\nAEGIS has pulled every unit it has left into the "
                 "core. Restart all four stations and step through.")
LOG_CORE_1 = ("Research log 120 // Dr. I. Kade",
              "If the gateway opens again I am going through. Nine seconds was enough to see a sky that was not ours.\n\n"
              "ALPHA: north deck console.")
LOG_CORE_2 = ("AEGIS // Final directive",
              "IF THE GATEWAY OPENS, SEAL THE CORE.\nIF THE CORE IS BREACHED, LET THEM GO.\n\n[the rest of the directive is blank]")
LOG_CORE_3 = ("Unsigned note",
              "GAMMA sits behind the gateway itself, up on the east deck. Whoever restores it will see what is on the other side "
              "first. Make it count.")


SECTORS = {
    "L_FoundryYards": build_foundry,
    "L_SkybridgeTransit": build_skybridge,
    "L_CryoArchive": build_cryo,
    "L_NexusCore": build_core,
}


def build(helpers, names):
    global H
    H = helpers
    for name in names:
        if name in SECTORS:
            H.log("building sector " + name)
            SECTORS[name]()
