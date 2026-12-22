# Los tres mejores estadios de Uruguay para la cancha F8 de 60 x 40 m, con sus rasgos propios:
#
#   centenario     Estadio Centenario (1930): óvalo de hormigón de una bandeja con las fosas detrás de los arcos, la
#                  tribuna Olímpica de dos bandejas con los palcos y, detrás, la Torre de los Homenajes; torres de luz
#                  en las esquinas y el Parque Batlle alrededor.
#   campeonsiglo   Campeón del Siglo (2016): tribunas cerradas en las esquinas, empinadas, butacas amarillas y negras
#                  con letras pintadas, la principal techada con palcos; alrededor campo abierto, estacionamiento y ruta.
#   parquecentral  Gran Parque Central (1900): cuatro tribunas sueltas pegadas a la cancha, esquinas abiertas con
#                  torres de luz, butacas blancas con franjas rojas y azules, la principal techada; en pleno barrio.
#
# Como en los otros estadios, no son de ningún club: cada fondo es de una hinchada (el local en el de x negativa) y el
# juego pinta sus trapos, banderas y público (src/onthepitch/hinchada.cpp). La fachada de afuera de las tribunas lleva
# pilares y aberturas (exterior.png) en vez de hormigón liso.
#
#   powershell -ExecutionPolicy Bypass -File tools/blender/texturas_uruguay.ps1
#   blender -b -P tools/blender/uruguay_gf.py -- --estadio centenario [--render <carpeta>]
#
# Genera en data/media/objects/stadiums/<estadio>/ <estadio>.ase, .object, manga.ase, pitch.ase y hinchas.txt. El túnel
# y la manga están donde en los otros estadios (la intro sale por ahí). Coordenadas del juego: X a lo largo, Y a lo
# ancho, Z arriba. La cámara de TV (y = -40, z = 17) ve la cancha por encima de la bandeja de su lado.

import bpy, bmesh, math, os, random, re, sys
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
DATA = os.path.join(ROOT, "data")
sys.path.insert(0, HERE)
import ase_export
import texturas_hd

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
NAME = argv[argv.index("--estadio") + 1] if "--estadio" in argv else "centenario"
assert NAME in ("centenario", "campeonsiglo", "parquecentral"), NAME
RENDER = argv[argv.index("--render") + 1] if "--render" in argv else None
REL = "media/objects/stadiums/" + NAME
OUT = os.path.join(DATA, *REL.split("/"))

PITCH_SCALE = 30.0 / 55.0
GRASS = (60.0 * PITCH_SCALE, 40.0 * PITCH_SCALE)
FY = 26.0                                  # frente de la principal (+Y) y del lateral de TV (-Y)
PODIUM = 1.6
LOW_ROWS = 8                               # platea baja de la principal, cortada por el túnel
TUNNEL_HALF, TUNNEL_ROOF, TUNNEL_ROW = 2.4, 3.0, 4
MANGA_END = 22.6
CROWD_H = 1.0
AD_Y, AD_X = 23.2, 34.0
UV01 = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]

os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)


def solid(name, hexcolor, kind=None):
    return texturas_hd.make(name, hexcolor, OUT, REL, kind)


MATS = []


def mat(name, diffuse, bump="", spec="", selfillum=0.0, shine=0.1, strength=0.05):
    m = bpy.data.materials.new(name)
    m["gf_diffuse"], m["gf_bump"], m["gf_specular"] = diffuse, bump, spec
    m["gf_selfillum"], m["gf_shine"], m["gf_shinestrength"] = selfillum, shine, strength
    m.use_nodes = True
    m.use_backface_culling = True
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    img = nt.nodes.new("ShaderNodeTexImage")
    img.image = bpy.data.images.load(os.path.join(DATA, *diffuse.split("/")), check_existing=True)
    nt.links.new(img.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(img.outputs["Alpha"], bsdf.inputs["Alpha"])
    if selfillum > 0:
        nt.links.new(img.outputs["Color"], bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = selfillum * 3.0
    nt.nodes.active = img
    MATS.append(m)
    return m


# --- Colores de cada estadio ---
SPEC = {
    "centenario":    dict(seats=["4aa8dc", "e9e9e9"], accent="4aa8dc", dark="13233f", roof=False, seed=1930),
    "campeonsiglo":  dict(seats=["f2c400", "161616"], accent="f2c400", dark="161616", roof=True, seed=2016),
    "parquecentral": dict(seats=["eeeeee", "c8202f", "1d3f8f"], accent="c8202f", dark="1d3f8f", roof=True, seed=1900),
}[NAME]

CONCRETE = mat("hormigon", "media/textures/concrete/concrete.wall01a.jpg", "media/textures/concrete/concrete.wall01_normal.jpg",
               "media/textures/concrete/concrete.wall01_specular.jpg", shine=0.04, strength=0.06)
EXT = mat("exterior", REL + "/exterior.png", shine=0.05, strength=0.05)
ACCENT = mat("acento", solid("acento", SPEC["accent"]))
DARKC = mat("color_oscuro", solid("color_oscuro", SPEC["dark"]))
WHITE = mat("blanco", solid("blanco", "e9e9e9"))
DARK = mat("oscuro", solid("oscuro", "3a3d42"))
GLASS = mat("vidrio", solid("vidrio", "1a2c34"), selfillum=0.35, shine=0.3, strength=0.5)
LAMP = mat("foco", solid("foco", "fff6d6"), selfillum=1.0)
CROWD = mat("publico", texturas_hd.crowd("publico_" + NAME, SPEC["seats"][0], OUT, REL), "media/textures/stadium/publico_hd_normal.png",
            shine=0.18, strength=0.02)
AD = mat("publicidad", "media/textures/stadium/ad_placeholder.jpg", shine=0.1, strength=0.2)
TRACK = mat("piso", "media/textures/stadium/greenish_floor.png")
PAVED = mat("explanada", solid("explanada", "9a978f", "paving"))
PARK = mat("parque", solid("parque", "4f7a3a", "grass"))
FIELD = mat("campo", solid("campo", "6f8f45", "grass"))
PATH = mat("sendero", solid("sendero", "b8a98a", "sand"))
ROAD = mat("calle", solid("calle", "3b3c3e", "asphalt"))
ROOF = mat("techo", solid("techo", "8a8e94", "roof"))
TREE = mat("arbol", solid("arbol", "3d6b33", "foliage"))
TREE2 = mat("arbol_claro", solid("arbol_claro", "5d8a3c", "foliage"))
TRUNK = mat("tronco", solid("tronco", "6b5a48", "bark"))
METAL = mat("metal", solid("metal", "9aa0a6", "metal"), shine=0.4, strength=0.3)
FOSA = mat("fosa", solid("fosa", "2a8cc0", "water"), shine=0.4, strength=0.3)
FLAG = mat("bandera", REL + "/bandera.png")
SIGN = mat("letrero", REL + "/letrero.png", selfillum=0.15)
WORDS = [mat("letras_%d" % i, REL + "/letras_%d.png" % i) for i in range(2)]
TRAPOS = [mat("trapo_%d" % i, REL + "/trapo_%d.png" % i) for i in range(2)]
FACADES = [mat(n, REL + "/%s.png" % n) for n in ("fachada_blanca", "fachada_beige", "fachada_gris", "fachada_vidrio")]
TOWER = mat("torre", REL + "/torre.png", shine=0.05, strength=0.05) if NAME == "centenario" else None
HINCHADA = "media/objects/stadiums/hinchada"
TEAM = {k: mat(k, HINCHADA + "/%s.png" % k) for k in ("trapo_local", "trapo_visita", "bandera_local", "bandera_visita")}
CROWD_SIDE = [mat("publico_" + k, HINCHADA + "/publico_%s.png" % k, "media/textures/stadium/publico_hd_normal.png", shine=0.18, strength=0.02)
              for k in ("local", "visita")]
SEATS = [mat("butaca_%d" % i, solid("butaca_%d" % i, h, "seat"), shine=0.25, strength=0.15) for i, h in enumerate(SPEC["seats"])]
AISLE = 10


def stripes(pattern):
    """Franjas de butacas fila por fila: 'a' = butaca 0, 'b' = 1, 'c' = 2, '-' = pasillo de hormigón."""
    return [CONCRETE if ch == "-" else SEATS["abc".index(ch)] for ch in pattern]


def new_bm():
    bm = bmesh.new()
    return bm, bm.loops.layers.uv.new("UVMap")


def to_object(name, bm, skip=False):
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for m in MATS:
        mesh.materials.append(m)
    obj = bpy.data.objects.new(name, mesh)
    if skip:
        obj["gf_skip"] = 1
    bpy.context.collection.objects.link(obj)
    return obj


def box_uv(f, uvl, scale=0.25):
    f.normal_update()
    n = f.normal
    ax = max(range(3), key=lambda k: abs(n[k]))
    a, b = [k for k in range(3) if k != ax]
    for l in f.loops:
        l[uvl].uv = (l.vert.co[a] * scale, l.vert.co[b] * scale)


def quad(bm, uvl, pts, material, uvs=None, scale=0.25):
    f = bm.faces.new([bm.verts.new(p) for p in pts])
    f.material_index = MATS.index(material)
    if uvs:
        for l, uv in zip(f.loops, uvs):
            l[uvl].uv = uv
    else:
        box_uv(f, uvl, scale)
    return f


def box(bm, uvl, center, size, material):
    (cx, cy, cz), (sx, sy, sz) = center, [s / 2.0 for s in size]
    v = [(cx + dx * sx, cy + dy * sy, cz + dz * sz) for dz in (-1, 1) for dy in (-1, 1) for dx in (-1, 1)]
    for idx in ((0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)):
        quad(bm, uvl, [v[i] for i in idx], material)


def straight(a, b, normal):
    def at(t, d):
        return (a[0] + (b[0] - a[0]) * t + normal[0] * d, a[1] + (b[1] - a[1]) * t + normal[1] * d)
    return at, lambda d: math.dist(a, b)


def ellipse(center, a, b, th0, th1, n=2.0):
    """Cuarto de óvalo (semiejes a y b, de th0 a th1); n > 2 lo hace más cuadrado. d lo agranda hacia afuera."""
    def at(t, d):
        th = th0 + (th1 - th0) * t
        c, s = math.cos(th), math.sin(th)
        return (center[0] + math.copysign(abs(c) ** (2.0 / n), c) * (a + d), center[1] + math.copysign(abs(s) ** (2.0 / n), s) * (b + d))

    def length(d):
        pts = [at(i / 24.0, d) for i in range(25)]
        return sum(math.dist(pts[i], pts[i + 1]) for i in range(24))
    return at, length


def tier_profile(start, height, rows, depth, rise, pattern, bottom=None, front=CONCRETE):
    """Contorno cerrado de la bandeja: [(d, h, material del lado que empieza ahí)]. Atrás, la fachada exterior."""
    if bottom is None:
        bottom = height - 1.3 if start > 0 else 0.0
    rowm = stripes(pattern)
    pts = [(start, max(bottom, height - 1.3), front)]
    d, h = start, height
    for r in range(rows):
        m = rowm[r % len(rowm)]
        pts.append((d, h, m))
        d += depth
        pts.append((d, h, m))
        h += rise
    pts.append((d, h, CONCRETE))
    pts.append((d + 0.4, h + 1.4, EXT))
    pts.append((d + 0.4, bottom, DARK))
    return pts


def build_band(name, path, profile, step=1.2):
    bm, uvl = new_bm()
    rings, along = [], []
    s = 0.0
    for at, length in path:
        n = max(1, int(round(length(0.0) / step)))
        for i in range(n + 1):
            if rings and i == 0:
                continue
            if i > 0:
                s += length(0.0) / n
            rings.append([bm.verts.new((*at(i / n, d), h)) for d, h, _m in profile])
            along.append(s * 0.25)
    k = len(profile)
    prof = [0.0]
    for j in range(k):
        (d0, h0, _), (d1, h1, _) = profile[j], profile[(j + 1) % k]
        prof.append(prof[-1] + math.hypot(d1 - d0, h1 - h0) * 0.25)
    for r in range(len(rings) - 1):
        a, b = rings[r], rings[r + 1]
        for j in range(k):
            f = bm.faces.new((a[j], a[(j + 1) % k], b[(j + 1) % k], b[j]))
            m = profile[j][2]
            if m in SEATS and r % AISLE == AISLE // 2:
                m = CONCRETE                     # escalera entre las butacas
            f.material_index = MATS.index(m)
            if m is EXT:
                # la fachada se mide por afuera (en las curvas es más larga que el frente): pilares cada 4 m de verdad
                (d0, h0, _), (d1, h1, _) = profile[j], profile[(j + 1) % k]
                p0, p1 = Vector(a[j].co), Vector(b[j].co)
                u0 = r and f_ext_u[0] or 0.0
                u1 = u0 + (p1 - p0).length * 0.25
                f_ext_u[0] = u1
                for l, uv in zip(f.loops, ((u0, h0 * 0.25), (u0, h1 * 0.25), (u1, h1 * 0.25), (u1, h0 * 0.25))):
                    l[uvl].uv = uv
                continue
            for l, uv in zip(f.loops, ((along[r], prof[j]), (along[r], prof[j + 1]),
                                       (along[r + 1], prof[j + 1]), (along[r + 1], prof[j]))):
                l[uvl].uv = uv
    for ring in (rings[0][::-1], rings[-1]):
        f = bm.faces.new(ring)
        f.material_index = MATS.index(EXT or DARK)
        box_uv(f, uvl)
    vol = 0.0
    for f in bm.faces:
        f.normal_update()
        vol += f.calc_area() * f.normal.dot(f.calc_center_median())
    assert vol > 0, "%s: caras hacia adentro (contorno antihorario?)" % name
    return to_object(name, bm)


f_ext_u = [0.0]
st, st_uv = new_bm()
crowd_bm, crowd_uv = new_bm()
rng = random.Random(SPEC["seed"])
EMPTY = []   # rectángulos sin público: ahí se ven las letras pintadas


def painted(path, t0, t1, r0, r1, tier, material):
    """Bloque pintado sobre la pendiente de las butacas (filas r0 a r1), legible desde la cancha."""
    at, _length = path
    start, height, _rows, depth, rise = tier
    d0, d1 = start + r0 * depth, start + r1 * depth
    z = lambda d: height + (d - start) * rise / depth + 0.06
    out = Vector(at(t0, d0 + 1.0)) - Vector(at(t0, d0))
    right = Vector((out.y, -out.x))
    if (Vector(at(t1, d0)) - Vector(at(t0, d0))).dot(right) < 0:
        t0, t1 = t1, t0
    pts = [(*at(t0, d0), z(d0)), (*at(t1, d0), z(d0)), (*at(t1, d1), z(d1)), (*at(t0, d1), z(d1))]
    quad(st, st_uv, pts, material, UV01)
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    EMPTY.append((min(xs) - 0.5, min(ys) - 0.5, max(xs) + 0.5, max(ys) + 0.5))


def crowd_rows(path, start, height, rows, depth, rise, first=0, spacing=3.0, density=0.8, material=CROWD):
    """Una tira de público por fila, mirando a la cancha; con huecos, y sin tapar las letras."""
    for r in range(first, rows):
        d = start + r * depth + depth * 0.6
        z = height + r * rise + 0.15
        u = rng.random()
        for at, length in path:
            n = max(1, int(round(length(d) / spacing)))
            for i in range(n):
                p0, p1 = at(i / n, d), at((i + 1) / n, d)
                seg = Vector(p1) - Vector(p0)
                u1 = u + seg.length / 7.0
                mid = ((p0[0] + p1[0]) / 2.0, (p0[1] + p1[1]) / 2.0)
                if rng.random() > density or any(x0 < mid[0] < x1 and y0 < mid[1] < y1 for x0, y0, x1, y1 in EMPTY):
                    u = u1
                    continue
                out = Vector(at(i / n, d + 1.0)) - Vector(p0)
                pts = [(*p0, z), (*p1, z), (*p1, z + CROWD_H), (*p0, z + CROWD_H)]
                uvs = [(u, 0.0), (u1, 0.0), (u1, 1.0), (u, 1.0)]
                if seg.y * out.x - seg.x * out.y > 0:
                    pts.reverse()
                    uvs = [(-u, 1.0), (-u1, 1.0), (-u1, 0.0), (-u, 0.0)]
                quad(crowd_bm, crowd_uv, pts, material, uvs)
                u = u1


def hang(path, t, d, z_top, w, h, material):
    at, length = path
    dt = (w / 2.0) / length(d)
    p0, p1 = at(t - dt, d), at(t + dt, d)
    out = Vector(at(t, d + 1.0)) - Vector(at(t, d))
    seg = Vector(p1) - Vector(p0)
    if seg.y * out.x - seg.x * out.y > 0:
        p0, p1 = p1, p0
    quad(st, st_uv, [(*p0, z_top - h), (*p1, z_top - h), (*p1, z_top), (*p0, z_top)], material, UV01)


def flag(x, y, z, material, along, pole=7.0, w=3.0, h=1.5):
    box(st, st_uv, (x, y, z + pole / 2.0), (0.15, 0.15, pole), METAL)
    (ax, ay) = along
    for (a, b), k in ((((x, y), (x + ax * w, y + ay * w)), 0), (((x + ax * w, y + ay * w), (x, y)), 1)):
        a, b = (a[0] + ay * 0.03 * k, a[1] + ax * 0.03 * k), (b[0] + ay * 0.03 * k, b[1] + ax * 0.03 * k)
        quad(st, st_uv, [(*a, z + pole - 1.5 - h + 1.5), (*b, z + pole - 1.5 - h + 1.5), (*b, z + pole), (*a, z + pole)], material, UV01)


def light_tower(x, y, h, sx, sy):
    """Torre de luz: mástil reticulado (cuatro patas) y la parrilla de focos mirando a la cancha."""
    for dx in (-0.6, 0.6):
        for dy in (-0.6, 0.6):
            box(st, st_uv, (x + dx, y + dy, h / 2.0), (0.25, 0.25, h), METAL)
    for z in range(4, int(h), 6):
        box(st, st_uv, (x, y, z), (1.5, 1.5, 0.2), METAL)
    box(st, st_uv, (x - sx * 0.6, y - sy * 0.6, h + 1.6), (6.5, 6.5, 0.4), METAL)
    box(st, st_uv, (x - sx * 1.0, y - sy * 1.0, h + 3.0), (6.0, 6.0, 2.6), LAMP)


# --- Las tribunas de cada estadio ---
T = TUNNEL_HALF
BOWL = (0.0, PODIUM, 28, 0.8, 0.45)            # lateral de TV y fondos (la cámara ve por encima)
UPPER = (0.0, 11.0, 16, 0.8, 0.6)             # bandeja alta de la principal, sobre los palcos
wall_y = FY + LOW_ROWS * BOWL[3] + 0.4         # frente de los palcos
side_paths = []                                # [(caminos, material del público)] para el público y los trapos

if NAME == "centenario":
    FX, END_A = 26.0, 20.0
    FONDO_L = [ellipse((-FX, 0.0), END_A, wall_y, math.pi / 2, math.pi), ellipse((-FX, 0.0), END_A, FY, math.pi, 1.5 * math.pi)]
    TV = straight((-FX, -FY), (FX, -FY), (0, -1))
    FONDO_R = [ellipse((FX, 0.0), END_A, FY, 1.5 * math.pi, 2 * math.pi), ellipse((FX, 0.0), END_A, wall_y, 0.0, math.pi / 2)]
    BOWL = (0.0, PODIUM, 30, 0.8, 0.45)
    pattern = "aaaaa-"                         # Ámsterdam, Colombes y América: butacas celestes, pasillo cada 6 filas
    build_band("bandeja", [*FONDO_L, TV, *FONDO_R], tier_profile(*BOWL, pattern))
    painted(TV, 0.2, 0.8, 4, 20, BOWL, WORDS[0])        # "URUGUAY" en la América (la ve la cámara de los fondos)
    side_paths = [(FONDO_L, CROWD_SIDE[0]), ([TV], CROWD), (FONDO_R, CROWD_SIDE[1])]
    ENDS = (FONDO_L, FONDO_R)
    main_pattern, upper_pattern = "abaaa-", "aaaab-"
elif NAME == "campeonsiglo":
    FX, EX = 26.0, 36.0
    FONDO_L = [ellipse((-FX, 0.0), EX - FX, wall_y, math.pi / 2, math.pi, 6.0), ellipse((-FX, 0.0), EX - FX, FY, math.pi, 1.5 * math.pi, 6.0)]
    TV = straight((-FX, -FY), (FX, -FY), (0, -1))
    FONDO_R = [ellipse((FX, 0.0), EX - FX, FY, 1.5 * math.pi, 2 * math.pi, 6.0), ellipse((FX, 0.0), EX - FX, wall_y, 0.0, math.pi / 2, 6.0)]
    BOWL = (0.0, PODIUM, 28, 0.8, 0.5)
    pattern = "abaaab"                         # amarillas con franjas negras
    build_band("bandeja", [*FONDO_L, TV, *FONDO_R], tier_profile(*BOWL, pattern))
    painted(TV, 0.15, 0.85, 5, 21, BOWL, WORDS[0])
    side_paths = [(FONDO_L, CROWD_SIDE[0]), ([TV], CROWD), (FONDO_R, CROWD_SIDE[1])]
    ENDS = (FONDO_L, FONDO_R)
    main_pattern, upper_pattern = "aaab", "abab"
else:  # parquecentral: cuatro tribunas sueltas
    FX, EX, EW = 29.0, 35.6, 19.5
    TV = straight((-FX, -FY), (FX, -FY), (0, -1))
    FONDO_L = [straight((-EX, EW), (-EX, -EW), (-1, 0))]
    FONDO_R = [straight((EX, -EW), (EX, EW), (1, 0))]
    TVB = (0.0, PODIUM, 24, 0.8, 0.5)
    ENDB = (0.0, PODIUM, 20, 0.8, 0.55)
    build_band("lateral_tv", [TV], tier_profile(*TVB, "aabaac"))
    build_band("fondo_izq", FONDO_L, tier_profile(*ENDB, "aabaac"))
    build_band("fondo_der", FONDO_R, tier_profile(*ENDB, "aabaac"))
    painted(TV, 0.18, 0.82, 4, 18, TVB, WORDS[0])
    BOWL = TVB
    side_paths = [(FONDO_L, CROWD_SIDE[0], ENDB), ([TV], CROWD, TVB), (FONDO_R, CROWD_SIDE[1], ENDB)]
    ENDS = (FONDO_L, FONDO_R)
    main_pattern, upper_pattern = "abac", "aaca"

PALCOS_R = straight((FX, FY), (T, FY), (0, 1))
TUNNEL = straight((T, FY), (-T, FY), (0, 1))
PALCOS_L = straight((-T, FY), (-FX, FY), (0, 1))
MAIN_UP = straight((FX, wall_y), (-FX, wall_y), (0, 1))
LOW = (0.0, PODIUM, LOW_ROWS, 0.8, 0.45)

# --- Tribuna principal (+Y): platea baja cortada por el túnel, palcos vidriados y bandeja alta ---
start, height, rows, depth, rise = LOW
for side, path in (("der", PALCOS_R), ("izq", PALCOS_L)):
    build_band("platea_" + side, [path], tier_profile(start, height, LOW_ROWS, depth, rise, main_pattern))
over = tier_profile(start + TUNNEL_ROW * depth, height + TUNNEL_ROW * rise, LOW_ROWS - TUNNEL_ROW, depth, rise, main_pattern,
                    bottom=TUNNEL_ROOF)
build_band("platea_tunel", [TUNNEL], over)
build_band("bandeja_alta", [MAIN_UP], tier_profile(*UPPER, upper_pattern, bottom=UPPER[1] - 0.4, front=WHITE))
painted(MAIN_UP, 0.12, 0.88, 3, 13, UPPER, WORDS[1])

palco_z0 = height + LOW_ROWS * rise + 1.8
palco_z1 = UPPER[1] - 0.4
back_y = wall_y + UPPER[2] * UPPER[3] + 1.4
BACK_Z = UPPER[1] + UPPER[2] * UPPER[4] + 1.6
box(st, st_uv, (0.0, (wall_y + 0.3 + back_y) / 2.0, palco_z1 / 2.0), (2 * FX, back_y - wall_y - 0.3, palco_z1), DARK)
box(st, st_uv, (0.0, wall_y + 0.15, (palco_z0 + palco_z1) / 2.0), (2 * FX, 0.1, palco_z1 - palco_z0), GLASS)
for i in range(-int(FX / 3), int(FX / 3) + 1):
    box(st, st_uv, (i * 3.0, wall_y + 0.05, (palco_z0 + palco_z1) / 2.0), (0.25, 0.3, palco_z1 - palco_z0), WHITE)
box(st, st_uv, (0.0, wall_y + 0.05, palco_z0 + 0.15), (2 * FX, 0.35, 0.3), ACCENT)
box(st, st_uv, (0.0, back_y + 0.5, BACK_Z / 2.0), (2 * FX + 1.0, 1.0, BACK_Z), EXT)          # fachada de atrás
for sx in (-1, 1):
    box(st, st_uv, (sx * (FX + 0.25), (wall_y + back_y + 1.0) / 2.0, BACK_Z / 2.0), (0.5, back_y + 1.0 - wall_y, BACK_Z), EXT)

if SPEC["roof"]:
    ROOF_Z = BACK_Z + 4.0
    for x in range(-int(FX) + 2, int(FX) - 1, 8):                                                    # columnas atrás
        box(st, st_uv, (x, back_y + 1.3, ROOF_Z / 2.0), (0.5, 0.5, ROOF_Z), METAL)
    box(st, st_uv, (0.0, (wall_y - 1.0 + back_y + 1.6) / 2.0, ROOF_Z + 0.2), (2 * FX + 2.0, back_y + 2.6 - wall_y, 0.4), ROOF)
    box(st, st_uv, (0.0, wall_y - 1.0, ROOF_Z - 0.5), (2 * FX + 2.0, 0.4, 1.6), DARKC)          # frente del techo
    box(st, st_uv, (0.0, wall_y, ROOF_Z - 1.45), (2 * FX - 4.0, 0.8, 0.3), LAMP)               # focos bajo el techo
    for x in range(-int(FX) + 2, int(FX) - 1, 8):                                                    # tensores
        box(st, st_uv, (x, (wall_y + back_y) / 2.0, ROOF_Z + 1.6), (0.3, back_y - wall_y, 0.3), METAL)
    quad(st, st_uv, [(-22.0, wall_y - 1.22, ROOF_Z - 1.25), (22.0, wall_y - 1.22, ROOF_Z - 1.25), (22.0, wall_y - 1.22, ROOF_Z + 0.25),
                     (-22.0, wall_y - 1.22, ROOF_Z + 0.25)], SIGN, UV01)
    box(st, st_uv, (0.0, back_y - 2.0, ROOF_Z + 2.0), (8.0, 4.0, 3.5), DARK)                       # cabina de TV
else:
    quad(st, st_uv, [(-20.0, back_y - 0.02, BACK_Z - 3.0), (20.0, back_y - 0.02, BACK_Z - 3.0), (20.0, back_y - 0.02, BACK_Z - 0.6),
                     (-20.0, back_y - 0.02, BACK_Z - 0.6)], SIGN, UV01)

if NAME == "centenario":
    # La Torre de los Homenajes: alta y blanca, con las aletas verticales, los nueve balcones y la bandera arriba
    TY, TH = back_y + 6.0, 64.0
    box(st, st_uv, (0.0, TY, TH / 2.0), (6.0, 5.0, TH), TOWER)
    for sx in (-1, 1):
        box(st, st_uv, (sx * 3.4, TY, TH / 2.0 - 4.0), (0.8, 6.0, TH - 8.0), TOWER)               # aletas
    for i in range(9):
        box(st, st_uv, (0.0, TY - 2.7, 14.0 + i * 5.0), (5.0, 0.8, 0.35), CONCRETE)              # balcones
    box(st, st_uv, (0.0, TY, TH + 0.5), (7.0, 6.0, 1.0), CONCRETE)
    box(st, st_uv, (0.0, TY, TH + 6.0), (0.18, 0.18, 11.0), METAL)
    flag(0.0, TY - 0.2, TH + 4.0, FLAG, (1.0, 0.0), pole=7.5, w=5.0, h=2.6)
    for sx in (-1, 1):
        box(st, st_uv, (sx * 9.5, TY - 1.0, BACK_Z + 0.4), (12.0, 5.0, 0.6), CONCRETE)            # las alas

# --- Público de los fondos y el lateral de TV, y de la principal ---
for entry in side_paths:
    paths, material = entry[0], entry[1]
    tier = entry[2] if len(entry) > 2 else BOWL
    crowd_rows(paths, *tier, material=material)
for path in (PALCOS_R, PALCOS_L):
    crowd_rows([path], *LOW)
crowd_rows([TUNNEL], *LOW, first=TUNNEL_ROW)
crowd_rows([MAIN_UP], *UPPER)

# --- Torres de luz ---
if NAME == "centenario":
    for sx in (-1, 1):
        for sy in (-1, 1):
            light_tower(sx * 64.0, sy * 47.0, 46.0, sx, sy)
elif NAME == "campeonsiglo":
    for sx in (-1, 1):
        for sy in (-1, 1):
            light_tower(sx * 62.0, sy * 56.0, 40.0, sx, sy)
else:
    for sx in (-1, 1):
        for sy in (-1, 1):
            light_tower(sx * 41.0, sy * 31.0, 34.0, sx, sy)                                       # en las esquinas abiertas

# --- Túnel y manga (mismas medidas que en los otros estadios: la intro sale por ahí) ---
tunnel_back = wall_y - 0.15
roof_front = TUNNEL_ROW * 0.8
box(st, st_uv, (0.0, FY + roof_front / 2.0, TUNNEL_ROOF + 0.2), (2 * T, roof_front, 0.4), CONCRETE)
box(st, st_uv, (0.0, FY - 0.1, TUNNEL_ROOF + 0.2), (2 * T, 0.2, 0.6), ACCENT)
box(st, st_uv, (0.0, tunnel_back, TUNNEL_ROOF / 2.0), (2 * T, 0.3, TUNNEL_ROOF), DARK)
box(st, st_uv, (0.0, (FY + tunnel_back) / 2.0, 0.01), (2 * T, tunnel_back - FY, 0.02), DARK)
for x in (-0.9, 0.9):
    box(st, st_uv, (x, (FY + roof_front + tunnel_back) / 2.0, TUNNEL_ROOF - 0.04), (0.25, tunnel_back - FY - roof_front - 0.6, 0.06), LAMP)
    box(st, st_uv, (x, FY + roof_front / 2.0, TUNNEL_ROOF - 0.04), (0.25, roof_front - 0.6, 0.06), LAMP)
outer = [(1.9, 0.0), (1.9, 2.0), (1.3, 2.8), (-1.3, 2.8), (-1.9, 2.0), (-1.9, 0.0)]
inner = [(-1.75, 0.0), (-1.75, 1.95), (-1.25, 2.65), (1.25, 2.65), (1.75, 1.95), (1.75, 0.0)]
manga_profile = [(x, z, ACCENT) for x, z in outer[:-1]] + [(outer[-1][0], 0.0, DARK)] + \
                [(x, z, DARK) for x, z in inner[:-1]] + [(inner[-1][0], 0.0, WHITE)]
manga_profile = [(-d, h, m) for d, h, m in manga_profile]
_ext = EXT
EXT = None                                   # la manga no lleva fachada
manga = build_band("manga", [straight((0.0, FY), (0.0, MANGA_END), (-1, 0))], manga_profile, step=1.0)
EXT = _ext
manga["gf_ase"] = "manga.ase"

# --- Carteles de publicidad (uno por objeto: el juego les sortea un aviso) ---
ad_n = 0


def ad_row(a, b, y_or_x, along_x, pieces):
    global ad_n
    for i in range(pieces):
        s0 = a + (b - a) * i / pieces
        s1 = a + (b - a) * (i + 1) / pieces
        bm, uvl = new_bm()
        p = (lambda s, o: (s, y_or_x + o)) if along_x else (lambda s, o: (y_or_x + o, s))
        for a0, a1 in ((s0, s1), (s1, s0)):
            quad(bm, uvl, [(*p(a0, 0.0), 0.0), (*p(a1, 0.0), 0.0), (*p(a1, 0.0), 1.0), (*p(a0, 0.0), 1.0)], AD, UV01)
        to_object("cartel_%02d" % ad_n, bm)
        ad_n += 1


ad_row(-33.0, 33.0, -AD_Y, True, 4)
ad_row(-33.0, -2.6, AD_Y, True, 2)
ad_row(2.6, 33.0, AD_Y, True, 2)
ad_row(-22.0, 22.0, -AD_X, False, 3)
ad_row(-22.0, 22.0, AD_X, False, 3)

# --- Trapos en la baranda y banderas de cada hinchada ---
for paths, side in ((ENDS[0], "local"), (ENDS[1], "visita")):
    for path in paths:
        for t in (0.3, 0.7):
            hang(path, t, -0.08, PODIUM - 0.05, 4.0, 1.4, TEAM["trapo_" + side])
SIDE_TRAPOS = [TEAM["trapo_local"], TRAPOS[0], TEAM["trapo_visita"], TRAPOS[1]]
trapo = 0
for path, ts in ((TV, [0.08 + i * 0.12 for i in range(8)]), (PALCOS_R, (0.25, 0.75)), (PALCOS_L, (0.25, 0.75))):
    for t in ts:
        hang(path, t, -0.08, PODIUM - 0.05, 4.0, 1.4, SIDE_TRAPOS[trapo % len(SIDE_TRAPOS)])
        trapo += 1
for i in range(3):
    hang(MAIN_UP, 0.2 + i * 0.3, -0.08, UPPER[1] - 0.05, 6.0, 2.0, SIDE_TRAPOS[(trapo + i) % len(SIDE_TRAPOS)])

end_tier = side_paths[0][2] if len(side_paths[0]) > 2 else BOWL
top_d = end_tier[2] * end_tier[3]
top_z = end_tier[1] + end_tier[2] * end_tier[4]
for paths, side in ((ENDS[0], "local"), (ENDS[1], "visita")):
    for at, length in paths:
        for t in (0.25, 0.75):
            x, y = at(t, top_d + 0.2)
            out = Vector(at(t, top_d + 1.2)) - Vector((x, y))
            flag(x, y, top_z + 1.4, TEAM["bandera_" + side], (-out.y, out.x))
for x in (-FX + 2.0, FX - 2.0):                                                                    # Uruguay en la principal
    flag(x, back_y + 0.5, BACK_Z + (4.2 if SPEC["roof"] else 0.0), FLAG, (1.0, 0.0), pole=6.0, w=3.2, h=1.8)

# --- Alrededores ---
country, cu = new_bm()


def frame(bm, uvl, inner, outer, material, scale, z=0.0):
    (ix, iy), (ox, oy) = inner, outer
    for x0, y0, x1, y1 in ((-ox, -oy, ox, -iy), (-ox, iy, ox, oy), (-ox, -iy, -ix, iy), (ix, -iy, ox, iy)):
        quad(bm, uvl, [(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], material, scale=scale)


def strip(bm, uvl, x0, y0, x1, y1, material, z=0.03, scale=0.25):
    quad(bm, uvl, [(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], material, scale=scale)


def tree(x, y, size, kind=0):
    """Árbol: tronco y copa en dos pisos (más redonda que una pirámide sola)."""
    m = TREE if kind == 0 else TREE2
    box(country, cu, (x, y, 1.5 * size), (0.4 * size, 0.4 * size, 3.0 * size), TRUNK)
    for r, z0, z1 in ((3.0 * size, 2.5 * size, 6.5 * size), (2.2 * size, 5.0 * size, 9.0 * size)):
        rot = rng.uniform(0.0, math.pi / 2)
        base = [(x + math.cos(rot + k * math.pi / 3) * r, y + math.sin(rot + k * math.pi / 3) * r, z0) for k in range(6)]
        for i in range(6):
            quad(country, cu, [base[i], base[(i + 1) % 6], (x, y, z1)], m)
        country.faces.new([country.verts.new(p) for p in base[::-1]]).material_index = MATS.index(m)


def eucalipto(x, y, size):
    box(country, cu, (x, y, 4.0 * size), (0.35 * size, 0.35 * size, 8.0 * size), TRUNK)
    r, z0, z1 = 2.2 * size, 6.0 * size, 15.0 * size
    base = [(x + math.cos(k * math.pi / 2.5) * r, y + math.sin(k * math.pi / 2.5) * r, z0) for k in range(5)]
    for i in range(5):
        quad(country, cu, [base[i], base[(i + 1) % 5], (x, y, z1)], TREE)


def building(x0, y0, x1, y1, h, facade, roof=ROOF):
    """Edificio: fachadas con ventanas (la textura son 12 m x 24 m) y techo plano."""
    u = 0.0
    for a, b in (((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))):
        w = math.dist(a, b) / 12.0
        quad(country, cu, [(*a, 0.0), (*b, 0.0), (*b, h), (*a, h)], facade, [(u, 0.0), (u + w, 0.0), (u + w, h / 24.0), (u, h / 24.0)])
        u += w
    quad(country, cu, [(x0, y0, h), (x1, y0, h), (x1, y1, h), (x0, y1, h)], roof)


frame(st, st_uv, GRASS, (48.0, 34.0) if NAME == "centenario" else (37.5, 26.5), TRACK, 0.25)
outer_x = 70.0 if NAME == "centenario" else 62.0
outer_y = 62.0 if NAME == "centenario" else 58.0

if NAME == "centenario":
    # las fosas celestes entre la cancha y cada fondo curvo
    for paths, sx in ((FONDO_L, -1), (FONDO_R, 1)):
        pts = []
        for at, length in paths:
            pts += [at(i / 24.0, 0.0) for i in range(25)]
        pts = [p for p in pts if abs(p[1]) <= AD_X - 12.0]
        pts.sort(key=lambda p: p[1])
        x_in = sx * (AD_X + 0.4)
        for p, q in zip(pts, pts[1:]):
            ring = [(x_in, p[1], 0.02), (p[0], p[1], 0.02), (q[0], q[1], 0.02), (x_in, q[1], 0.02)]
            if sx < 0:
                ring.reverse()
            quad(st, st_uv, ring, FOSA)
    # explanada alrededor del óvalo y el Parque Batlle: pasto, senderos y muchos árboles
    frame(country, cu, (48.0, 34.0), (95.0, 80.0), PAVED, 0.125)
    frame(country, cu, (95.0, 80.0), (330.0, 330.0), PARK, 0.05)
    for o in (-120.0, 120.0):
        strip(country, cu, -330.0, o - 2.0, 330.0, o + 2.0, PATH)
        strip(country, cu, o - 2.0, -330.0, o + 2.0, 330.0, PATH)
    for o in (170.0, -170.0):
        strip(country, cu, -330.0, o - 8.0, 330.0, o + 8.0, ROAD, 0.04)
        strip(country, cu, o - 8.0, -330.0, o + 8.0, 330.0, ROAD, 0.04)
    placed = 0
    while placed < 520:
        x, y = rng.uniform(-160.0, 160.0), rng.uniform(-160.0, 160.0)
        if abs(x) < 100.0 and abs(y) < 85.0:
            continue
        if -60.0 < x < 60.0 and y < -85.0 and rng.random() < 0.7:   # menos árboles por donde entra la cámara de la intro
            continue
        if any(abs(abs(v) - 120.0) < 4.0 for v in (x, y)):
            continue
        tree(x, y, rng.uniform(0.9, 1.5), rng.randrange(2))
        placed += 1
    for bx in range(-310, 311, 44):
        for by in range(-310, 311, 44):
            if abs(bx) < 190 and abs(by) < 190:
                continue
            h = rng.choice((9.0, 12.0, 15.0, 21.0, 30.0, 45.0)) if rng.random() < 0.8 else rng.uniform(50.0, 75.0)
            building(bx - 15.0, by - 15.0, bx + 15.0, by + 15.0, h, rng.choice(FACADES))
    lane_y = -(FY + BOWL[2] * BOWL[3] + 8.0)
elif NAME == "campeonsiglo":
    # explanada y estacionamiento, después campo abierto con montes de eucaliptos y la ruta
    frame(country, cu, (37.5, 26.5), (110.0, 90.0), PAVED, 0.125)
    for x in range(-100, 101, 6):                                        # líneas del estacionamiento
        strip(country, cu, x - 0.08, -88.0, x + 0.08, -70.0, WHITE, 0.035)
    frame(country, cu, (110.0, 90.0), (400.0, 400.0), FIELD, 0.04)
    strip(country, cu, -400.0, -160.0, 400.0, -146.0, ROAD, 0.04)        # la ruta
    strip(country, cu, -400.0, -153.3, 400.0, -152.7, WHITE, 0.05)
    strip(country, cu, -8.0, -146.0, 8.0, -90.0, ROAD, 0.04)             # el acceso
    for cx, cy, n in ((-200.0, 120.0, 40), (180.0, 160.0, 50), (230.0, -60.0, 30), (-230.0, -40.0, 35), (0.0, 250.0, 60)):
        for _ in range(n):
            eucalipto(cx + rng.gauss(0.0, 22.0), cy + rng.gauss(0.0, 14.0), rng.uniform(0.9, 1.3))
    for i in range(40):                                                  # cortina de árboles junto a la ruta
        tree(-300.0 + i * 15.0 + rng.uniform(-3, 3), -175.0 + rng.uniform(-3, 3), rng.uniform(0.9, 1.3), i % 2)
    lane_y = -(FY + BOWL[2] * BOWL[3] + 8.0)
else:
    # La Blanqueada: veredas, calles y manzanas de casas bajas y algunos edificios, pegados al estadio
    frame(country, cu, (37.5, 26.5), (outer_x, outer_y), PAVED, 0.125)
    frame(country, cu, (outer_x, outer_y), (outer_x + 14.0, outer_y + 14.0), ROAD, 0.1)
    frame(country, cu, (outer_x + 14.0, outer_y + 14.0), (400.0, 400.0), PAVED, 0.1)
    for bx in range(-330, 331, 40):
        for by in range(-330, 331, 40):
            if abs(bx) < outer_x + 34.0 and abs(by) < outer_y + 34.0:
                continue
            for k in range(4):                                           # cuatro casas por manzana
                x0, y0 = bx - 16.0 + (k % 2) * 16.0, by - 16.0 + (k // 2) * 16.0
                h = rng.choice((5.5, 6.0, 8.5, 9.0)) if rng.random() < 0.85 else rng.uniform(18.0, 36.0)
                if by < 0 and abs(bx) < 90:
                    h = min(h, 9.0)                                      # por ahí entra la cámara de la intro
                building(x0 + 0.5, y0 + 0.5, x0 + 15.5, y0 + 15.5, h, rng.choice(FACADES))
            if rng.random() < 0.6:
                tree(bx + 20.0, by + rng.uniform(-14, 14), rng.uniform(0.7, 1.0), 1)
    for x in range(-int(outer_x) + 6, int(outer_x) - 5, 12):            # árboles de la vereda
        for y in (outer_y - 3.0, -outer_y + 3.0):
            if NAME == "parquecentral" and y < 0 and abs(x) < 20:
                continue
            tree(x, y, 0.8, 1)
    lane_y = -(FY + TVB[2] * TVB[3] + 6.0)

to_object("alrededores", country)
to_object("estructura", st)
to_object("publico", crowd_bm)

ref, ref_uv = new_bm()
quad(ref, ref_uv, [(-GRASS[0], -GRASS[1], 0.0), (GRASS[0], -GRASS[1], 0.0), (GRASS[0], GRASS[1], 0.0), (-GRASS[0], GRASS[1], 0.0)], TRACK)
to_object("referencia_cesped", ref, skip=True)

# --- Exportar al juego ---
with open(os.path.join(DATA, "media", "objects", "stadiums", "test", "pitch.ase"), encoding="latin-1") as fh:
    pitch = fh.read()
pitch = re.sub(r"(\*MESH_VERTEX\s+\d+\s+)(\S+)\s+(\S+)\s+(\S+)",
               lambda m: "%s%.4f\t%.4f\t%s" % (m.group(1), float(m.group(2)) * PITCH_SCALE,
                                                 float(m.group(3)) * PITCH_SCALE, m.group(4)), pitch)
with open(os.path.join(OUT, "pitch.ase"), "w", encoding="latin-1", newline="\n") as fh:
    fh.write(pitch)
with open(os.path.join(OUT, "hinchas.txt"), "w", newline="\n") as fh:
    fh.write("%.1f\n" % lane_y)
with open(os.path.join(OUT, NAME + ".object"), "w", newline="\n") as fh:
    fh.write("""<object>

	<geometry>
		<filename>pitch.ase</filename>
		<name>pitch</name>
		<position>0, 0, 0</position>
		<rotation>0, 0, 0, 0</rotation>
		<properties>
			<physicable>false</physicable>
			<movable>false</movable>
		</properties>
	</geometry>

	<geometry>
		<filename>%s.ase</filename>
		<name>%s</name>
		<position>0, 0, 0</position>
		<rotation>0, 0, 0, 0</rotation>
		<properties>
			<physicable>true</physicable>
			<physics_collision_type>box</physics_collision_type>
			<physics_collision_box_x>200</physics_collision_box_x>
			<physics_collision_box_y>100</physics_collision_box_y>
			<physics_collision_box_z>0.01</physics_collision_box_z>
			<movable>false</movable>
		</properties>
	</geometry>

</object>
""" % (NAME, NAME))
ase_export.export_all(os.path.join(OUT, NAME + ".ase"))

if RENDER:
    os.makedirs(RENDER, exist_ok=True)
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_WORKBENCH'
    scene.display.shading.light = 'STUDIO'
    scene.display.shading.color_type = 'TEXTURE'
    scene.display.shading.show_shadows = True
    scene.display.shading.show_cavity = True
    scene.render.resolution_x, scene.render.resolution_y = 960, 540
    scene.view_settings.view_transform = 'Standard'
    scene.view_settings.exposure = 0.6
    world = bpy.data.worlds.new("cielo")
    world.color = (0.35, 0.5, 0.75)
    scene.world = world
    cam_data = bpy.data.cameras.new("cam")
    cam_data.clip_end = 1000.0
    cam = bpy.data.objects.new("cam", cam_data)
    cam["gf_skip"] = 1
    scene.collection.objects.link(cam)
    scene.camera = cam
    shots = {
        "aerea": ((30.0, -125.0, 60.0), (0.0, 12.0, 15.0), 50),
        "tv": ((0.0, -40.0, 17.0), (0.0, 0.0, 0.0), 45),
        "fondo": ((-45.0 if NAME == "centenario" else -33.0, 0.0, 8.0), (0.0, 0.0, 0.0), 60),
    }
    for name, (eye, look, fov) in shots.items():
        cam.location = eye
        cam.rotation_euler = (Vector(look) - Vector(eye)).to_track_quat('-Z', 'Y').to_euler()
        cam_data.angle = math.radians(fov)
        scene.render.filepath = os.path.join(RENDER, NAME + "_" + name + ".png")
        bpy.ops.render.render(write_still=True)
print("Estadio listo:", NAME)
