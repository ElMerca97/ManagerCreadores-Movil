// Peinados y barbas a medida de la cabeza del jugador (cabeza_q.js), con las cejas, que así toman el color del pelo. Cada peinado es una cáscara sobre el cráneo que arranca
// en una línea de pelo suave (frente, entradas, patillas, arriba de la oreja y nuca) y se afina hasta casi cero en el
// borde, así no se ve el canto; algunos suman piezas (rodete, colita, melena). Las barbas son cáscaras sobre la cara que
// dejan libres los labios. Salen como hairstyles/<peinado>.ase y hairstyles/barbas/<barba>.ase en data/ y out/; el juego
// junta "<peinado>+<barba>" (lo que guarda el editor) al cargar (Cara::HairStyle), así no hay un archivo por combinación.
// Uso: node tools/creadores/cuerpo/pelo.js
const fs = require("fs");
const path = require("path");
const ase = require("./ase");
const E = require("./esqueleto");
const H = require("./cabeza_q");

const clamp = (x, a, b) => Math.max(a, Math.min(b, x));
const smooth = (e0, e1, x) => { const t = clamp((x - e0) / (e1 - e0), 0, 1); return t * t * (3 - 2 * t); };
const lerp = (a, b, t) => a + (b - a) * t;
const add = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
const mul = (a, s) => [a[0] * s, a[1] * s, a[2] * s];
const dirOf = (theta, phi) => [Math.sin(theta) * Math.cos(phi), -Math.cos(theta) * Math.cos(phi), Math.sin(phi)];

// normal de la superficie de la cabeza (gradiente del SDF)
function normalAt(p) {
  const e = 0.001, g = [0, 1, 2].map((k) => { const a = p.slice(), b = p.slice(); a[k] += e; b[k] -= e; return H.sdf(a) - H.sdf(b); });
  return ase.norm(g);
}
// ruido suave determinista (para mechones y rulos)
function noise(a, b, seed = 0) {
  return Math.sin(a * 7.1 + seed) * Math.cos(b * 5.3 - seed * 1.7) * 0.5 + Math.sin(a * 13.7 - b * 9.1 + seed * 2.3) * 0.3 + Math.sin(a * 23.3 + b * 17.9) * 0.2;
}

// ---------- línea de pelo: altura (marco del peinado) según el ángulo alrededor de la cabeza (0 = frente) ----------
function hairlineZ(theta, style) {
  const a = Math.abs(theta) / Math.PI; // 0 frente .. 1 nuca
  const keys = [ // [a, z]: frente, entradas, sien, patilla, arriba de la oreja, detrás de la oreja, nuca
    [0, 0.243], [0.1, 0.247], [0.2, 0.232], [0.38, 0.2], [0.44, 0.15], [0.5, 0.152], [0.56, 0.192], [0.64, 0.17], [0.8, 0.09], [1, 0.075],
  ];
  let z = keys[keys.length - 1][1];
  for (let i = 1; i < keys.length; i++) if (a <= keys[i][0]) { z = lerp(keys[i - 1][1], keys[i][1], smooth(0, 1, (a - keys[i - 1][0]) / (keys[i][0] - keys[i - 1][0]))); break; }
  if (style.patillas === false && a > 0.36 && a < 0.6) z = Math.max(z, 0.2);
  return z + (style.hairlineUp || 0) * (1 - a);
}
// ángulo vertical donde la superficie de la cabeza está a esa altura, sobre ese meridiano
function phiAtZ(theta, z) {
  let a = -1.4, b = Math.PI / 2;
  for (let i = 0; i < 30; i++) { const m = (a + b) / 2; if (H.surface(dirOf(theta, m))[2] < z) a = m; else b = m; }
  return a;
}

// ---------- cáscara del cuero cabelludo ----------
const COLS = 40, ROWS = 13;
function scalp(style) {
  const m = { v: [], f: [], uv: [] };
  for (let i = 0; i <= COLS; i++) {
    const theta = -Math.PI + (2 * Math.PI * i) / COLS;
    const phi0 = phiAtZ(theta, hairlineZ(theta, style));
    for (let j = 0; j <= ROWS; j++) {
      const t = j / ROWS, phi = lerp(phi0, Math.PI / 2, 1 - (1 - t) ** 1.4); // más filas cerca del borde
      const base = H.surface(dirOf(theta, phi)), n = normalAt(base);
      const edge = smooth(0, style.taper || 0.22, t);
      const th = 0.0012 + style.thickness(theta, t, base) * edge;
      m.v.push(add(base, mul(n, th)));
      m.uv.push([(theta / (2 * Math.PI)) * 5, t * 2.5]);
    }
  }
  const id = (i, j) => i * (ROWS + 1) + j;
  for (let i = 0; i < COLS; i++) for (let j = 0; j < ROWS; j++) {
    const a = id(i, j), b = id(i + 1, j), c = id(i, j + 1), d = id(i + 1, j + 1);
    m.f.push([a, b, d]);
    if (j < ROWS - 1) m.f.push([a, d, c]);
  }
  return m;
}

// ---------- piezas sueltas ----------
function blob(center, radius, segs = 12, rings = 8, squash = [1, 1, 1], bumps = 0) {
  const m = { v: [], f: [], uv: [] };
  for (let j = 0; j <= rings; j++) for (let i = 0; i <= segs; i++) {
    const th = (i / segs) * Math.PI * 2, ph = -Math.PI / 2 + (j / rings) * Math.PI;
    const r = radius * (1 + bumps * noise(th, ph, 3));
    m.v.push([center[0] + Math.cos(th) * Math.cos(ph) * r * squash[0], center[1] + Math.sin(th) * Math.cos(ph) * r * squash[1], center[2] + Math.sin(ph) * r * squash[2]]);
    m.uv.push([i / segs * 2, j / rings * 2]);
  }
  for (let j = 0; j < rings; j++) for (let i = 0; i < segs; i++) {
    const a = j * (segs + 1) + i, b = a + 1, c = a + segs + 1, d = c + 1;
    if (j > 0) m.f.push([a, d, b]);
    if (j < rings - 1) m.f.push([a, c, d]);
  }
  return orient(m, center);
}
// tubo que cuelga (colita, rastas): puntos de una curva y radios
function rope(points, radii, segs = 8) {
  const m = { v: [], f: [], uv: [] };
  points.forEach((p, k) => {
    const d = ase.norm(ase.sub(points[Math.min(k + 1, points.length - 1)], points[Math.max(k - 1, 0)]));
    let s = ase.norm(ase.cross(d, [0, 0, 1])); if (!isFinite(s[0]) || Math.hypot(...ase.cross(d, [0, 0, 1])) < 1e-4) s = [1, 0, 0];
    const u = ase.norm(ase.cross(s, d));
    for (let i = 0; i < segs; i++) { const a = (i / segs) * Math.PI * 2; m.v.push(add(p, add(mul(s, Math.cos(a) * radii[k]), mul(u, Math.sin(a) * radii[k])))); m.uv.push([i / segs, k / points.length * 3]); }
  });
  for (let k = 0; k < points.length - 1; k++) for (let i = 0; i < segs; i++) {
    const a = k * segs + i, b = k * segs + ((i + 1) % segs);
    m.f.push([a, b, b + segs], [a, b + segs, a + segs]);
  }
  const tip = m.v.length; m.v.push(points[points.length - 1]); m.uv.push([0, 0]);
  for (let i = 0; i < segs; i++) m.f.push([(points.length - 1) * segs + i, (points.length - 1) * segs + ((i + 1) % segs), tip]);
  m.f.forEach((t, fi) => { // hacia afuera del eje
    const k = Math.min(Math.floor(t[0] / segs), points.length - 1), c = points[k];
    const n = ase.cross(ase.sub(m.v[t[1]], m.v[t[0]]), ase.sub(m.v[t[2]], m.v[t[0]]));
    const cen = mul(add(add(m.v[t[0]], m.v[t[1]]), m.v[t[2]]), 1 / 3);
    if (n[0] * (cen[0] - c[0]) + n[1] * (cen[1] - c[1]) + n[2] * (cen[2] - c[2]) < 0) t.reverse();
    void fi;
  });
  return m;
}
// melena: cortina que baja desde la línea de pelo de los costados y la nuca, separada del cuello
function curtain(fromA, toZ, thick) {
  const m = { v: [], f: [], uv: [] };
  const cols = 30, rows = 6, range = Math.PI - fromA;
  for (let i = 0; i <= cols; i++) {
    const s = -1 + (2 * i) / cols, theta = Math.sign(s) * (fromA + Math.abs(s) * range) * (s === 0 ? 0 : 1) || Math.PI;
    const th = s === 0 ? Math.PI : theta;
    const z0 = hairlineZ(th, {}) + 0.012, top = H.surface(dirOf(th, phiAtZ(th, z0)));
    for (let j = 0; j <= rows; j++) {
      const t = j / rows, z = lerp(z0, toZ, t);
      const out = 0.004 + thick * (0.6 + 0.4 * t) + 0.012 * t; // se abre un poco hacia abajo
      const r = Math.max(Math.hypot(top[0], top[1] - 0.004) + out, 0.072 + out);
      m.v.push([Math.sin(th) * r, -Math.cos(th) * r + 0.004, z]);
      m.uv.push([i / cols * 4, t * 2]);
    }
  }
  for (let i = 0; i < cols; i++) for (let j = 0; j < rows; j++) {
    const a = i * (rows + 1) + j, b = a + rows + 1;
    m.f.push([a, b, b + 1], [a, b + 1, a + 1]);
  }
  // doble cara: por fuera y por dentro (se ve desde abajo y de atrás)
  const n = m.f.length;
  for (let k = 0; k < n; k++) m.f.push(m.f[k].slice().reverse());
  return m;
}
function orient(m, inner) {
  m.f.forEach((t) => {
    const n = ase.cross(ase.sub(m.v[t[1]], m.v[t[0]]), ase.sub(m.v[t[2]], m.v[t[0]]));
    const cen = mul(add(add(m.v[t[0]], m.v[t[1]]), m.v[t[2]]), 1 / 3);
    if (n[0] * (cen[0] - inner[0]) + n[1] * (cen[1] - inner[1]) + n[2] * (cen[2] - inner[2]) < 0) t.reverse();
  });
  return m;
}
function scalpOriented(style) { return orient(scalp(style), H.CENTER); }

// ---------- peinados ----------
const front = (theta) => Math.cos(theta) * 0.5 + 0.5; // 1 adelante, 0 atrás
const top = (t) => smooth(0.3, 1, t);
const STYLES = {
  // los nombres viejos (los que ya tienen los jugadores en la base) ahora son versiones nuevas
  short01: { name: "Corto", parts: () => [scalpOriented({ thickness: (th, t) => 0.006 + 0.002 * top(t) })] },
  short02: { name: "Corto al costado", parts: () => [scalpOriented({ thickness: (th, t) => 0.006 + 0.005 * top(t) * smooth(-0.5, 1.2, Math.sin(th + 0.4)) + 0.003 * front(th) * top(t) })] },
  medium01: { name: "Medio", parts: () => [scalpOriented({ hairlineUp: -0.006, thickness: (th, t, p) => 0.011 + 0.006 * top(t) + 0.0025 * noise(th * 2, t * 3, 1) })] },
  medium02: { name: "Medio despeinado", parts: () => [scalpOriented({ hairlineUp: -0.006, thickness: (th, t) => 0.012 + 0.007 * top(t) + 0.006 * Math.max(0, noise(th * 3, t * 4, 7)) })] },
  long01: { name: "Melena", parts: () => [scalpOriented({ hairlineUp: -0.01, thickness: (th, t) => 0.013 + 0.006 * top(t) }), curtain(0.42 * Math.PI, 0.03, 0.012)] },
  rapado: { name: "Rapado al ras", parts: () => [scalpOriented({ taper: 0.12, thickness: () => 0.0022 })] },
  degrade: { name: "Degradé", parts: () => [scalpOriented({ patillas: false, thickness: (th, t, p) => 0.0016 + 0.012 * smooth(0.205, 0.24, p[2]) + 0.004 * front(th) * smooth(0.22, 0.26, p[2]) })] },
  jopo: { name: "Jopo", parts: () => [scalpOriented({ patillas: false, thickness: (th, t, p) => 0.002 + 0.008 * smooth(0.2, 0.235, p[2]) + 0.024 * Math.max(0, Math.cos(th)) ** 2 * smooth(0.2, 0.27, p[2]) * smooth(1.05, 0.6, t) })] },
  cresta: { name: "Cresta", parts: () => [scalpOriented({ patillas: false, taper: 0.12, thickness: (th, t, p) => 0.0018 + 0.032 * smooth(0.024, 0.012, Math.abs(p[0])) * smooth(0.18, 0.23, p[2]) })] },
  afro: { name: "Afro", parts: () => [scalpOriented({ hairlineUp: -0.004, taper: 0.35, thickness: (th, t) => 0.04 + 0.03 * top(t) + 0.004 * noise(th * 4, t * 5, 2) })] },
  rulos: { name: "Rulos", parts: () => [scalpOriented({ taper: 0.3, thickness: (th, t) => 0.014 + 0.006 * top(t) + 0.007 * Math.abs(noise(th * 6, t * 7, 5)) })] },
  rodete: {
    name: "Rodete",
    parts: () => [scalpOriented({ hairlineUp: -0.004, thickness: () => 0.005 }), blob([0, 0.075, 0.27], 0.03, 12, 8, [1, 0.9, 0.85], 0.08)],
  },
  colita: {
    name: "Colita",
    parts: () => [scalpOriented({ hairlineUp: -0.004, thickness: () => 0.005 }), blob([0, 0.098, 0.2], 0.016, 10, 6), rope([[0, 0.1, 0.2], [0, 0.118, 0.17], [0, 0.12, 0.12], [0, 0.112, 0.07]], [0.016, 0.015, 0.012, 0.006])],
  },
  rastas: {
    name: "Rastas",
    parts: () => {
      const out = [scalpOriented({ hairlineUp: -0.004, thickness: () => 0.009 })];
      for (let k = 0; k < 14; k++) { // de los costados a la nuca
        const th = (k % 2 ? 1 : -1) * (0.4 + (Math.floor(k / 2) / 6) * 0.6) * Math.PI;
        const z0 = hairlineZ(th, {}) + 0.03, p0 = H.surface(dirOf(th, phiAtZ(th, z0))), n = normalAt(p0), s = add(p0, mul(n, 0.006));
        const L = 0.09 + 0.02 * ((k * 7) % 3);
        out.push(rope([s, add(s, add(mul(n, 0.012), [0, 0, -L * 0.3])), add(s, add(mul(n, 0.02), [0, 0, -L * 0.65])), add(s, add(mul(n, 0.026), [0, 0, -L]))], [0.0065, 0.006, 0.0055, 0.004], 6));
      }
      return out;
    },
  },
};

// ---------- barbas: máscara sobre la cara (marco del peinado) y espesor ----------
const lipGap = (x, z) => 1 - smooth(0.85, 1.2, Math.hypot(x / 0.026, (z - H.MOUTH_Z + 0.001) / 0.009)); // 1 en los labios (óvalo de la boca)
const BEARDS = {
  // barba completa: bigote debajo de la nariz; el borde de arriba baja en diagonal desde la patilla hasta la comisura (no una
  // línea recta por la nariz), más volumen en la pera y una leve variación de espesor para que no parezca una máscara
  barba: { name: "Barba", thick: 0.0052, rough: 0.0012,
    extra: (x, y, z) => 0.0035 * smooth(0.085, 0.045, z) * smooth(0.055, 0.0, Math.abs(x)),
    mask: (x, y, z) => {
      const top = 0.111 + 0.056 * smooth(0.03, 0.078, Math.abs(x));
      return smooth(top + 0.005, top - 0.004, z) * smooth(0.03, 0.005, y) * smooth(0.018, 0.034, z) * (1 - lipGap(x, z));
    } },
  candado: { name: "Candado", thick: 0.005, mask: (x, y, z) => smooth(0.036, 0.028, Math.abs(x)) * smooth(0.124, 0.118, z) * smooth(0.04, 0.055, z) * smooth(-0.05, -0.07, y) * (1 - lipGap(x, z)) },
  bigote: { name: "Bigote", thick: 0.0045, mask: (x, y, z) => smooth(0.031, 0.025, Math.abs(x)) * smooth(0.124, 0.119, z) * smooth(H.MOUTH_Z + 0.004, H.MOUTH_Z + 0.008, z) * smooth(-0.05, -0.07, y) },
  chivita: { name: "Chivita", thick: 0.005, mask: (x, y, z) => smooth(0.022, 0.015, Math.abs(x)) * smooth(H.MOUTH_Z - 0.011, H.MOUTH_Z - 0.016, z) * smooth(0.045, 0.058, z) * smooth(-0.05, -0.07, y) },
  barbon: { name: "Barba larga", thick: 0.007, extra: (x, y, z) => 0.016 * smooth(0.11, 0.06, z) * smooth(0.06, 0.0, Math.abs(x)), mask: (x, y, z) => smooth(0.137, 0.127, z - 0.06 * smooth(0.03, 0.075, Math.abs(x))) * smooth(0.03, 0.005, y) * smooth(0.015, 0.03, z) * (1 - lipGap(x, z)) },
};
function beard(def) {
  const m = { v: [], f: [], uv: [] }, cols = 64, rows = 36, keep = []; // más fino que antes (48x26) para el borde y la textura, sin inflar los .ase
  for (let i = 0; i <= cols; i++) for (let j = 0; j <= rows; j++) {
    const theta = -0.62 * Math.PI + (1.24 * Math.PI * i) / cols, phi = -1.3 + (1.2 * j) / rows;
    const base = H.surface(dirOf(theta, phi)), n = normalAt(base);
    const k = clamp(def.mask(base[0], base[1], base[2]), 0, 1);
    keep.push(k > 0.03);
    const rough = def.rough ? def.rough * noise(theta * 14, phi * 14, 11) : 0; // textura: mechones más y menos tupidos
    const th = 0.0011 + (def.thick + (def.extra ? def.extra(...base) : 0) + rough) * k; // en el borde (k 0) queda pegada a la piel
    m.v.push(add(base, mul(n, th)));
    m.uv.push([theta * 3, phi * 3]);
  }
  const id = (i, j) => i * (rows + 1) + j;
  for (let i = 0; i < cols; i++) for (let j = 0; j < rows; j++) {
    const q = [id(i, j), id(i + 1, j), id(i + 1, j + 1), id(i, j + 1)];
    if (q.some((v) => keep[v])) m.f.push([q[0], q[1], q[2]], [q[0], q[2], q[3]]); // borde suave (sin dientes): el anillo de afuera baja a la piel
  }
  // sin vértices sueltos
  const used = [...new Set(m.f.flat())].sort((a, b) => a - b), map = new Map(used.map((v, i) => [v, i]));
  const out = { v: used.map((v) => m.v[v]), uv: used.map((v) => m.uv[v]), f: m.f.map((t) => t.map((v) => map.get(v))) };
  return orient(out, H.CENTER);
}

// ---------- archivos ----------
const HEADER = fs.readFileSync(path.join(__dirname, "fuente", "hairstyles_gf", "short01.ase"), "utf8").split("*GEOMOBJECT")[0];
function file(meshes, name) {
  const objs = meshes.map((m, i) => ase.write({ name: `${name}_${i}`, v: m.v, f: m.f, uv: m.uv, fuv: m.f.map((t) => t.slice()), col: [], fcol: [], mtl: 0 }));
  return HEADER.replace(/\*SCENE_FILENAME "[^"]*"/, `*SCENE_FILENAME "${name}.max"`) + objs.join("\n") + "\n";
}
// peinado pelado: el objeto mínimo que ya traía bald.ase (el motor necesita algo que cargar)
const BALD = fs.readFileSync(path.join(__dirname, "fuente", "hairstyles_gf", "bald.ase"), "utf8");

function build(dirs, only) {
  const browMesh = H.brows(), browObject = ase.write({ name: "brows", ...browMesh, fuv: browMesh.f.map((t) => t.slice()), col: [], fcol: [], mtl: 0 });
  const beardMeshes = Object.fromEntries(Object.entries(BEARDS).map(([k, d]) => [k, beard(d)]));
  const styles = Object.entries(STYLES).filter(([k]) => !only || only.includes(k));
  const all = [["bald", null], ...styles];
  for (const [key, st] of all) {
    const parts = st ? st.parts() : [];
    const text = parts.length ? file([...parts, browMesh], key) : BALD + "\n" + browObject + "\n"; // pelado: el objeto de GF más las cejas
    for (const d of dirs) fs.writeFileSync(path.join(d, key + ".ase"), text);
  }
  if (!only) for (const [b, m] of Object.entries(beardMeshes)) for (const d of dirs) {
    fs.mkdirSync(path.join(d, "barbas"), { recursive: true });
    fs.writeFileSync(path.join(d, "barbas", b + ".ase"), file([m], "barba_" + b));
  }
}

if (require.main === module) {
  const dirs = ["data", "out"].map((d) => path.join(E.ROOT, d, "media", "objects", "players", "hairstyles"));
  // los archivos viejos de peinado+barba ya no hacen falta: el juego los junta al cargar
  for (const d of dirs) for (const f of fs.readdirSync(d)) if (/\+/.test(f)) fs.unlinkSync(path.join(d, f));
  build(dirs);
  console.log("ok", Object.keys(STYLES).length, "peinados x", Object.keys(BEARDS).length + 1, "barbas");
}
module.exports = { STYLES, BEARDS, build };
