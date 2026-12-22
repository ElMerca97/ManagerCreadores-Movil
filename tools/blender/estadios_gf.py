# Estadios reales para la cancha F8 de 60 x 40 m, con sus rasgos propios. Los tres mejores de Uruguay:
#
#   centenario     Estadio Centenario (1930): óvalo de hormigón de una bandeja con las fosas detrás de los arcos, la
#                  tribuna Olímpica de dos bandejas con los palcos y, detrás, la Torre de los Homenajes; torres de luz
#                  en las esquinas y el Parque Batlle alrededor.
#   campeonsiglo   Campeón del Siglo (2016): tribunas cerradas en las esquinas, empinadas, butacas amarillas y negras
#                  con letras pintadas, la principal techada con palcos; alrededor campo abierto, estacionamiento y ruta.
#   parquecentral  Gran Parque Central (1900): cuatro tribunas sueltas pegadas a la cancha, esquinas abiertas con
#                  torres de luz, butacas blancas con franjas rojas y azules, la principal techada; en pleno barrio.
#
# Y cinco del mundo, todos de Mundiales: cuenco cerrado de dos bandejas con el anillo de palcos en el medio, la
# principal más alta y, salvo en Múnich, techo anillo sobre un cerramiento que da la vuelta:
#
#   maracana       Maracaná (1950, Río): techo anillo de membrana blanca, butacas azules, amarillas y blancas, los
#                  cerros de Río detrás de la principal.
#   wembley        Wembley (2007, Londres): butacas rojas, techo gris y el arco blanco sobre la principal; Wembley Way
#                  llega de frente a la puerta.
#   sansiro        San Siro (1926, Milán): las once torres de rampas en espiral, las cuatro de las esquinas con las
#                  vigas rojas del techo arriba; el hipódromo al lado.
#   munich         Arena de Múnich (2005): la piel de almohadones blancos que envuelve las tribunas y hace el techo;
#                  adentro tres bandejas empinadas de butacas grises; campo abierto, estacionamientos y un molino.
#   azteca         Estadio Azteca (1966, Ciudad de México): óvalo enorme con el anillo de palcos, techo sólo sobre la
#                  bandeja alta, la escultura roja en la explanada y los cerros del sur.
#
# Como en los otros estadios, no son de ningún club: cada fondo es de una hinchada (el local en el de x negativa) y el
# juego pinta sus trapos, banderas y público (src/onthepitch/hinchada.cpp). La fachada de afuera de las tribunas lleva
# pilares y aberturas (exterior.png) en vez de hormigón liso.
#
#   powershell -ExecutionPolicy Bypass -File tools/blender/texturas_estadios.ps1
#   blender -b -P tools/blender/estadios_gf.py -- --estadio centenario [--render <carpeta>]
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
WORLD = NAME in ("maracana", "wembley", "sansiro", "munich", "azteca")
assert WORLD or NAME in ("centenario", "campeonsiglo", "parquecentral"), NAME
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
    # los del mundo: n y end_a = forma de los fondos (superelipse), rise = pendiente de las dos bandejas, patterns =
    # bandeja baja, bandeja alta, platea de la principal y su bandeja alta; roof_front = dónde empieza el techo
    "maracana": dict(seats=["1f5fae", "f2c400", "eeeeee"], accent="f2c400", dark="0d5a36", roof=False, seed=1950, n=2.3,
                     end_a=13.0, rise=(0.48, 0.68), patterns=("aaaaa-", "bbbbbc", "acaa", "bbcb"), roof_front=4.0),
    "wembley": dict(seats=["c4122f", "a50e26"], accent="c4122f", dark="1b1f2a", roof=False, seed=2007, n=4.5,
                    end_a=9.0, rise=(0.5, 0.7), patterns=("aaaaa-", "aaaab-", "aaab", "aaab"), roof_front=3.0),
    "sansiro": dict(seats=["c8202f", "1d3f8f", "e8792a"], accent="c8202f", dark="2a2e3a", roof=False, seed=1926, n=5.0,
                    end_a=9.0, rise=(0.5, 0.72), patterns=("aaaaa-", "bbbbb-", "aaac", "bbbc"), roof_front=3.0),
    "munich": dict(seats=["7d8288", "5c6066"], accent="dc052d", dark="1d1f22", roof=False, seed=2005, n=2.8,
                   end_a=9.0, rise=(0.55, 0.75), patterns=("aaaab", "aaaab", "aaab", "aaab"), roof_front=6.0),
    "azteca": dict(seats=["2a56b0", "dadada", "1b7a43"], accent="1b7a43", dark="2a2e3a", roof=False, seed=1966, n=2.2,
                   end_a=14.0, rise=(0.48, 0.66), patterns=("aaaab-", "aaaac-", "aaab", "aaac"), roof_front=15.0),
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
WORDS = [mat("letras_%d" % i, REL + "/letras_%d.png" % i) for i in range(2)] if not WORLD else []   # en esos no hay letras
MEMBRANE = mat("membrana", solid("membrana", "eeeeea", "roof"), selfillum=0.1) if NAME == "maracana" else None
ARCH = mat("arco", solid("arco", "f2f2f0", "metal"), selfillum=0.1, shine=0.4, strength=0.3) if NAME == "wembley" else None
GIRDER = mat("viga", solid("viga", "b3202a", "metal"), shine=0.3, strength=0.2) if NAME in ("sansiro", "azteca") else None
HILL = mat("cerro", solid("cerro", "46663a", "foliage")) if WORLD else None
SKIN = mat("piel", REL + "/piel.png", selfillum=0.2, shine=0.5, strength=0.4) if NAME == "munich" else None
SPIRAL = mat("espiral", REL + "/espiral.png", shine=0.05, strength=0.05) if NAME == "sansiro" else None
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


def tube(pts, r, material, sides=8, bm=None):
    """Caño de sección redonda (o cuadrada con sides=4) por una lista de puntos 3D: arcos, vigas, cables."""
    bm, uvl = bm or (st, st_uv)
    rings = []
    for i, p in enumerate(pts):
        t = (Vector(pts[min(i + 1, len(pts) - 1)]) - Vector(pts[max(i - 1, 0)])).normalized()
        n1 = t.cross(Vector((0.0, 0.0, 1.0)))
        if n1.length < 1e-3:
            n1 = t.cross(Vector((1.0, 0.0, 0.0)))
        n1.normalize()
        n2 = t.cross(n1)
        rings.append([Vector(p) + (n1 * math.cos(k * 2 * math.pi / sides) + n2 * math.sin(k * 2 * math.pi / sides)) * r
                      for k in range(sides)])
    for a, b in zip(rings, rings[1:]):
        for k in range(sides):
            quad(bm, uvl, [a[k], a[(k + 1) % sides], b[(k + 1) % sides], b[k]], material)


def beam(a, b, w, material, bm=None):
    tube([a, b], w * 0.7, material, 4, bm)


def column(x, y, r, h, material, sides=14):
    """Cilindro con la textura dando la vuelta entera (las rampas en espiral de San Siro siguen sin cortarse)."""
    u_total = max(1, round(2 * math.pi * r / 4.0))
    ring = [(x + r * math.cos(2 * math.pi * k / sides), y + r * math.sin(2 * math.pi * k / sides)) for k in range(sides)]
    for k in range(sides):
        p0, p1 = ring[k], ring[(k + 1) % sides]
        u0, u1 = u_total * k / sides, u_total * (k + 1) / sides
        quad(st, st_uv, [(*p0, 0.0), (*p1, 0.0), (*p1, h), (*p0, h)], material, [(u0, 0.0), (u1, 0.0), (u1, h / 4.0), (u0, h / 4.0)])
    quad(st, st_uv, [(*p, h) for p in ring], CONCRETE)


def truss(a, b, z0, h, material):
    """Viga reticulada de cajón (dos cerchas paralelas atadas) de a a b, entre z0 y z0 + h."""
    a, b = Vector((*a, 0.0)), Vector((*b, 0.0))
    side = Vector(((b - a).y, -(b - a).x, 0.0)).normalized() * 1.6
    n = max(1, int((b - a).length / 6.0))
    for o in (side, -side):
        for z in (z0, z0 + h):
            beam(a + o + Vector((0, 0, z)), b + o + Vector((0, 0, z)), 0.7, material)
        for i in range(n + 1):
            p = a.lerp(b, i / n) + o
            beam(p + Vector((0, 0, z0)), p + Vector((0, 0, z0 + h)), 0.35, material)
            if i < n:
                beam(p + Vector((0, 0, z0)), a.lerp(b, (i + 1) / n) + o + Vector((0, 0, z0 + h)), 0.3, material)
    for i in range(0, n + 1, 2):
        p = a.lerp(b, i / n)
        beam(p + side + Vector((0, 0, z0 + h)), p - side + Vector((0, 0, z0 + h)), 0.3, material)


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
elif WORLD:
    # cuenco cerrado: bandeja baja, anillo de palcos y bandeja alta que vuela sobre la baja; la principal sube igual
    FX, END_A, N = 26.0, SPEC["end_a"], SPEC["n"]
    FONDO_L = [ellipse((-FX, 0.0), END_A, wall_y, math.pi / 2, math.pi, N), ellipse((-FX, 0.0), END_A, FY, math.pi, 1.5 * math.pi, N)]
    TV = straight((-FX, -FY), (FX, -FY), (0, -1))
    FONDO_R = [ellipse((FX, 0.0), END_A, FY, 1.5 * math.pi, 2 * math.pi, N), ellipse((FX, 0.0), END_A, wall_y, 0.0, math.pi / 2, N)]
    BOWLP = [*FONDO_L, TV, *FONDO_R]
    r1, r2 = SPEC["rise"]
    pat1, pat2, main_pattern, upper_pattern = SPEC["patterns"]
    BOWL = (0.0, PODIUM, 22, 0.8, r1)
    top1 = PODIUM + BOWL[2] * r1
    d1 = BOWL[2] * BOWL[3] + 0.4                                 # atrás de la bandeja baja: ahí van los palcos
    T2 = (d1 - 4.0, top1 + 1.4 + 3.8, 21, 0.8, r2)
    top2 = T2[1] + T2[2] * r2
    build_band("bandeja", BOWLP, tier_profile(*BOWL, pat1), step=2.0)
    build_band("bandeja_2", BOWLP, tier_profile(*T2, pat2, bottom=T2[1] - 1.3, front=ACCENT), step=2.0)
    build_band("palcos_anillo", BOWLP, [(d1, top1 + 1.4, GLASS), (d1, T2[1] - 1.35, DARK), (d1 + 3.5, T2[1] - 1.35, DARK),
                                        (d1 + 3.5, top1 + 1.4, DARK)], step=2.5)
    side_paths = [(FONDO_L, CROWD_SIDE[0]), ([TV], CROWD), (FONDO_R, CROWD_SIDE[1]),
                  (FONDO_L, CROWD_SIDE[0], T2), ([TV], CROWD, T2), (FONDO_R, CROWD_SIDE[1], T2)]
    ENDS = (FONDO_L, FONDO_R)
    UPPER = (0.0, 11.0, 36, 0.8, 0.62)                          # la principal llega hasta atrás de la bandeja alta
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
if WORDS:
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

if WORLD:
    RING = [MAIN_UP, *BOWLP]                                     # la vuelta entera, con la principal
    DB = T2[0] + T2[2] * T2[3] + 2.0                             # cara de afuera del cerramiento y del techo
    RZ = max(BACK_Z, top2 + 1.4) + 3.0                           # techo: abajo atrás; hacia la cancha baja 3 m
    df = SPEC["roof_front"]
    if NAME == "munich":
        # la piel: sube inflada desde el piso, se dobla arriba y hace el techo hasta el hueco sobre la cancha
        inner = [(33.8, 0.0), (36.3, 10.0), (36.8, 20.0), (35.8, 30.0), (33.0, 36.5), (27.6, 40.3), (18.0, 42.3), (df, 43.3)]
        outer = [(df, 44.5), (18.0, 43.5), (28.0, 41.5), (34.0, 37.5), (37.0, 30.0), (38.0, 20.0), (37.5, 10.0), (35.0, 0.0)]
        build_band("piel", RING, [(d, z, ROOF) for d, z in inner[:-1]] + [(*inner[-1], DARK)] +
                   [(d, z, SKIN) for d, z in outer[:-1]] + [(*outer[-1], DARK)], step=2.5)
        lamp_top = 43.1
    else:
        top_m = MEMBRANE if NAME == "maracana" else ROOF
        build_band("techo", RING, [(df, RZ - 3.0, MEMBRANE if NAME == "maracana" else DARKC), (df, RZ - 1.6, top_m),
                                   (DB, RZ + 1.2, DARK), (DB, RZ, top_m)], step=2.5)
        build_band("cerramiento", RING, [(DB - 1.0, 0.0, DARK), (DB - 1.0, RZ + 0.05, DARK), (DB, RZ + 0.05, EXT), (DB, 0.0, DARK)],
                   step=2.5)
        lamp_top = RZ - 3.0
    build_band("focos_techo", RING, [(df + 1.0, lamp_top - 0.3, LAMP), (df + 1.0, lamp_top, LAMP), (df + 2.2, lamp_top, LAMP),
                                     (df + 2.2, lamp_top - 0.3, LAMP)], step=2.5)

if NAME == "wembley":
    # el arco: 148 m de punta a punta, 66 de alto, inclinado hacia afuera detrás de la principal; tensores al techo
    base_y = wall_y + DB + 4.0
    arch_at = lambda x: (x, base_y + 12.0 * (1.0 - (x / 74.0) ** 2), 66.0 * (1.0 - (x / 74.0) ** 2))
    tube([arch_at(-74.0 + 148.0 * i / 40) for i in range(41)], 1.6, ARCH, 10)
    for sx in (-1, 1):
        box(st, st_uv, (sx * 74.0, base_y, 1.5), (6.0, 6.0, 3.0), CONCRETE)
    for x in (-45.0, -30.0, -15.0, 15.0, 30.0, 45.0):
        beam(arch_at(x), (x * 0.9, wall_y + 16.0, RZ - 0.3), 0.15, METAL)
elif NAME == "sansiro":
    # once torres de rampas: las cuatro grandes de las esquinas sostienen las vigas rojas que van arriba del techo
    for sx in (-1, 1):
        for y in (-53.0, 59.0):
            column(sx * 64.0, y, 6.5, RZ + 8.0, SPIRAL)
    for x, y in ((-30.0, -(FY + DB + 3.5)), (30.0, -(FY + DB + 3.5)), (-32.0, wall_y + DB + 3.5), (0.0, wall_y + DB + 3.5),
                 (32.0, wall_y + DB + 3.5), (-(FX + END_A + DB + 3.5), 0.0), (FX + END_A + DB + 3.5, 0.0)):
        column(x, y, 4.2, RZ - 2.0, SPIRAL)
    for a, b in (((-64.0, -53.0), (64.0, -53.0)), ((-64.0, 59.0), (64.0, 59.0)), ((-64.0, -53.0), (-64.0, 59.0)), ((64.0, -53.0), (64.0, 59.0))):
        truss(a, b, RZ + 2.0, 5.0, GIRDER)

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
elif NAME == "parquecentral":
    for sx in (-1, 1):
        for sy in (-1, 1):
            light_tower(sx * 41.0, sy * 31.0, 34.0, sx, sy)                                       # en las esquinas abiertas
# los del mundo tienen los focos en el borde del techo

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
if not WORLD:                                     # en los techados no hay dónde: la bandera del país va en la explanada
    for paths, side in ((ENDS[0], "local"), (ENDS[1], "visita")):
        for at, length in paths:
            for t in (0.25, 0.75):
                x, y = at(t, top_d + 0.2)
                out = Vector(at(t, top_d + 1.2)) - Vector((x, y))
                flag(x, y, top_z + 1.4, TEAM["bandera_" + side], (-out.y, out.x))
    for x in (-FX + 2.0, FX - 2.0):                                                                # Uruguay en la principal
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


def mountain(x, y, r, h, peak=True, k=10):
    """Cerro de pocos triángulos: base despareja, un anillo a media altura (angosto = pico, ancho = loma) y la cumbre."""
    mid_r, mid_h = (0.45, 0.6) if peak else (0.72, 0.72)
    j = lambda: rng.uniform(0.85, 1.15)
    base = [(x + math.cos(2 * math.pi * i / k) * r * j(), y + math.sin(2 * math.pi * i / k) * r * j(), -1.0) for i in range(k)]
    mid = [(x + math.cos(2 * math.pi * (i + 0.5) / k) * r * mid_r * j(), y + math.sin(2 * math.pi * (i + 0.5) / k) * r * mid_r * j(),
            h * mid_h * rng.uniform(0.9, 1.1)) for i in range(k)]
    top = (x + rng.uniform(-0.08, 0.08) * r, y + rng.uniform(-0.08, 0.08) * r, h)
    for i in range(k):
        n = (i + 1) % k
        quad(country, cu, [base[i], base[n], mid[i]], HILL, scale=0.05)
        quad(country, cu, [mid[i], base[n], mid[n]], HILL, scale=0.05)
        quad(country, cu, [mid[i], mid[n], top], HILL, scale=0.05)


def city(step, keep_out, heights, facades=None, skip=lambda x, y: False):
    """Una cuadrícula de manzanas con un edificio cada una, salvo cerca del estadio y donde skip diga."""
    for bx in range(-340, 341, step):
        for by in range(-340, 341, step):
            if (abs(bx) < keep_out[0] and abs(by) < keep_out[1]) or skip(bx, by):
                continue
            w, d = rng.uniform(0.45, 0.75) * step, rng.uniform(0.45, 0.75) * step
            building(bx - w / 2, by - d / 2, bx + w / 2, by + d / 2, rng.choice(heights), rng.choice(facades or FACADES))


def turbine(x, y, z):
    """Molino de viento: torre, góndola y tres palas."""
    tube([(x, y, z), (x, y, z + 60.0)], 1.3, WHITE, 8, (country, cu))
    box(country, cu, (x, y - 1.0, z + 61.0), (2.5, 6.0, 2.5), WHITE)
    for k in range(3):
        a = k * 2 * math.pi / 3 + 0.3
        beam((x, y - 4.0, z + 61.0), (x + math.cos(a) * 24.0, y - 4.0, z + 61.0 + math.sin(a) * 24.0), 0.9, WHITE, (country, cu))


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
elif WORLD:
    # explanada alrededor; la calle de la intro (hinchas.txt) pasa frente al cerramiento, del lado de la cámara de TV
    lane_y = -(FY + DB + (13.0 if NAME == "munich" else 8.0))
    frame(country, cu, (37.5, 26.5), (100.0, 95.0), PAVED, 0.125)
    for x in (-20.0, 20.0):
        flag(x, lane_y - 6.0, 0.0, FLAG, (1.0, 0.0), pole=12.0, w=4.0, h=2.4)
    lejos = (130.0, 125.0)
    if NAME == "maracana":
        # Río: edificios blancos y beige de altura media y los cerros detrás de la principal
        frame(country, cu, (100.0, 95.0), (400.0, 400.0), PAVED, 0.1)
        city(46, lejos, (12.0, 15.0, 21.0, 30.0, 45.0), FACADES[:3], lambda x, y: y > 120 and abs(x) < 300)
        for x, y, r, h, peak in ((-110.0, 190.0, 60.0, 165.0, True), (120.0, 205.0, 45.0, 100.0, False), (10.0, 265.0, 95.0, 130.0, False),
                                 (-250.0, 230.0, 80.0, 120.0, True), (250.0, 280.0, 90.0, 110.0, False)):
            mountain(x, y, r, h, peak)
        for _ in range(80):
            tree(rng.uniform(-95.0, 95.0), rng.choice((-1, 1)) * rng.uniform(100.0, 120.0), rng.uniform(0.8, 1.2), 1)
    elif NAME == "wembley":
        # Londres: Wembley Way llega de frente a la puerta; manzanas de ladrillo y vidrio
        frame(country, cu, (100.0, 95.0), (400.0, 400.0), PAVED, 0.1)
        strip(country, cu, -12.0, -400.0, 12.0, -95.0, PATH, 0.035)
        city(48, lejos, (9.0, 12.0, 15.0, 21.0, 30.0), None, lambda x, y: y < 0 and abs(x) < 40)
        for y in range(-380, -100, 14):                                       # árboles a los lados de Wembley Way
            for x in (-16.0, 16.0):
                tree(x, y, 0.8, 1)
    elif NAME == "sansiro":
        # Milán: estacionamiento, arboledas, el hipódromo al costado y los edificios más allá
        frame(country, cu, (100.0, 95.0), (400.0, 400.0), PARK, 0.05)
        strip(country, cu, -100.0, -170.0, 100.0, -95.0, PAVED, 0.035, 0.125)
        for x in range(-96, 97, 6):
            strip(country, cu, x - 0.08, -165.0, x + 0.08, -150.0, WHITE, 0.04)
        DIRT = mat("tierra", solid("tierra", "8a6a4a", "dirt"))
        cx, cy = 215.0, -20.0
        oval = lambda a, rx, ry: (cx + math.cos(a) * rx, cy + math.sin(a) * ry, 0.03)
        for i in range(36):
            a0, a1 = 2 * math.pi * i / 36, 2 * math.pi * (i + 1) / 36
            quad(country, cu, [oval(a0, 78.0, 46.0), oval(a1, 78.0, 46.0), oval(a1, 70.0, 38.0), oval(a0, 70.0, 38.0)], DIRT, scale=0.1)
        for _ in range(260):
            x, y = rng.uniform(-260.0, 260.0), rng.uniform(-260.0, 260.0)
            if (abs(x) < 110.0 and abs(y) < 105.0) or (abs(x - cx) < 90.0 and abs(y - cy) < 55.0) or (abs(x) < 105 and -175 < y < -90):
                continue
            tree(x, y, rng.uniform(0.9, 1.4), rng.randrange(2))
        city(50, (300.0, 290.0), (15.0, 21.0, 30.0, 45.0))
    elif NAME == "munich":
        # Fröttmaning: la explanada desde el subte, estacionamientos, la autopista, campo y el cerro con el molino
        frame(country, cu, (100.0, 95.0), (400.0, 400.0), FIELD, 0.04)
        strip(country, cu, -15.0, -400.0, 15.0, -95.0, PAVED, 0.035, 0.125)
        for px in (-170.0, 170.0):
            strip(country, cu, px - 60.0, -80.0, px + 60.0, 80.0, PAVED, 0.035, 0.125)
            for y in range(-76, 77, 6):
                strip(country, cu, px - 55.0, y - 0.08, px + 55.0, y + 0.08, WHITE, 0.04)
        strip(country, cu, -400.0, 210.0, 400.0, 236.0, ROAD, 0.04)
        strip(country, cu, -400.0, 222.7, 400.0, 223.3, WHITE, 0.05)
        mountain(-230.0, -170.0, 80.0, 40.0, False)
        turbine(-230.0, -170.0, 38.0)
        for _ in range(140):
            x, y = rng.uniform(-330.0, 330.0), rng.uniform(-330.0, 330.0)
            if (abs(x) < 240.0 and abs(y) < 110.0) or abs(x) < 25.0 or 200.0 < y < 246.0:
                continue
            tree(x, y, rng.uniform(0.9, 1.3), rng.randrange(2))
    else:  # azteca
        # estacionamiento enorme alrededor, la ciudad de casas bajas de colores y los cerros del sur
        frame(country, cu, (100.0, 95.0), (170.0, 165.0), PAVED, 0.125)
        frame(country, cu, (170.0, 165.0), (400.0, 400.0), PAVED, 0.1)
        city(36, (190.0, 185.0), (6.0, 7.5, 9.0, 9.0, 12.0, 21.0), None, lambda x, y: y > 200 and abs(x) < 320)
        for x, y, r, h, peak in ((0.0, 290.0, 120.0, 140.0, False), (-210.0, 265.0, 90.0, 110.0, True), (220.0, 300.0, 100.0, 160.0, True)):
            mountain(x, y, r, h, peak)
        # la escultura roja de la explanada: trípode de chapas
        sx, sy = -34.0, lane_y - 12.0
        for k in range(3):
            a = k * 2 * math.pi / 3
            beam((sx + math.cos(a) * 7.0, sy + math.sin(a) * 7.0, 0.0), (sx, sy, 17.0), 1.1, GIRDER)
        beam((sx - 6.0, sy, 14.0), (sx + 6.0, sy, 21.0), 0.9, GIRDER)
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
        "intro": ((9.0, lane_y - 8.5, 2.2), (2.5, lane_y + 0.8, 2.1), 70),
    }
    for name, (eye, look, fov) in shots.items():
        cam.location = eye
        cam.rotation_euler = (Vector(look) - Vector(eye)).to_track_quat('-Z', 'Y').to_euler()
        cam_data.angle = math.radians(fov)
        scene.render.filepath = os.path.join(RENDER, NAME + "_" + name + ".png")
        bpy.ops.render.render(write_still=True)
print("Estadio listo:", NAME)
