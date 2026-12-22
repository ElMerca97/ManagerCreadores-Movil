// Exporta el jugador en una pose a .obj (+ .mtl) para mirarlo en Blender (render.py).
// Uso: node pose.js <salida.obj> [--anim archivo.anim] [--frame N] [--hair short01+barba] [--body fullbody.ase] [--skin 1] [--haircolor black] [--facetex cara.png]
const fs = require("fs");
const path = require("path");
const ase = require("./ase");
const E = require("./esqueleto");

function arg(name, def) { const i = process.argv.indexOf("--" + name); return i > 0 ? process.argv[i + 1] : def; }

const PLAYERS = path.join(E.DATA, "objects", "players");
const COLORS = { // color plano por textura (el render no usa las texturas salvo la cara)
  "kit_template.png": [0.85, 0.15, 0.45], "shoe.jpg": [0.95, 0.95, 0.95], "shoe_sole.jpg": [0.2, 0.2, 0.2],
  "view_front.png": [0.5, 0.5, 0.5], "view_side.png": [0.5, 0.5, 0.5],
};
const SKINS = [null, [0.87, 0.69, 0.57], [0.78, 0.57, 0.42], [0.6, 0.42, 0.29], [0.36, 0.24, 0.17]];
const HAIR = { black: [0.06, 0.05, 0.05], brown: [0.25, 0.15, 0.08], darkblonde: [0.5, 0.38, 0.2], blonde: [0.85, 0.72, 0.4], red: [0.6, 0.22, 0.08], gray: [0.55, 0.55, 0.55], white: [0.9, 0.9, 0.88] };

function textures(file) {
  const text = fs.readFileSync(file, "utf8");
  return [...text.matchAll(/\*MATERIAL \d+ \{[\s\S]*?\*BITMAP "([^"]+)"/g)].map((m) => path.basename(m[1]));
}

function exportPose(out, opts = {}) {
  const bodyFile = opts.body || path.join(PLAYERS, "models", "fullbody.ase");
  const anim = opts.anim ? (typeof opts.anim === "string" ? E.loadAnim(opts.anim) : opts.anim) : E.loadAnim(path.join(E.DATA, "animations", "straight.anim.util"));
  const pose = E.forward(anim, opts.frame || 0);
  const skin = +(opts.skin || 1);
  const tex = textures(bodyFile);
  const body = ase.read(bodyFile).objects;
  let obj = `mtllib ${path.basename(out, ".obj")}.mtl\n`, mtl = "", vbase = 1, tbase = 1;
  const mats = new Set();
  const addMat = (name, color, map) => {
    if (mats.has(name)) return;
    mats.add(name);
    mtl += `newmtl ${name}\nKd ${color.map((x) => x.toFixed(3)).join(" ")}\n${map ? `map_Kd ${map.replace(/\\/g, "/")}\n` : ""}`;
  };
  for (const o of body) {
    const t = tex[o.mtl] || "";
    let mat = t.replace(/\W/g, "_"), color = COLORS[t] || [0.5, 0.5, 0.5], map = null;
    if (t === "skin.jpg") { mat = "skin"; color = SKINS[skin]; }
    if (/^(face|nose)/.test(t)) { mat = "face" + skin; color = SKINS[skin]; map = opts.facetex || path.join(PLAYERS, "textures", `face0${skin}.png`); }
    addMat(mat, color, map);
    const cols = ase.vertexColors(o);
    obj += `o ${o.name}\nusemtl ${mat}\n`;
    // un vértice sin caras no tiene color ni se dibuja: queda donde está
    o.v.forEach((p, i) => { const q = cols[i] ? E.skinPoint(p, E.bonesOf(cols[i]), pose) : p; obj += `v ${q.map((x) => x.toFixed(5)).join(" ")}\n`; });
    o.uv.forEach((u) => (obj += `vt ${u[0].toFixed(4)} ${u[1].toFixed(4)}\n`));
    o.f.forEach((t, i) => { const tu = o.fuv[i] || t; obj += `f ${t.map((v, k) => `${v + vbase}/${tu[k] + tbase}`).join(" ")}\n`; });
    vbase += o.v.length; tbase += Math.max(o.uv.length, 1);
    if (!o.uv.length) obj += "vt 0 0\n";
  }
  const hairName = opts.hair || "short01";
  // "<peinado>+<barba>": peinado y barbas/<barba>.ase por separado (pelo.js), como los junta el juego
  const hairDir = opts.hairdir || path.join(PLAYERS, "hairstyles"), [style, beardName] = hairName.split("+");
  const hairFiles = [path.join(hairDir, style + ".ase"), ...(beardName ? [path.join(hairDir, "barbas", beardName + ".ase")] : [])].filter((f) => fs.existsSync(f));
  if (hairName !== "bald" && hairFiles.length) {
    addMat("hair", HAIR[opts.haircolor || "black"] || HAIR.black);
    for (const o of hairFiles.flatMap((f) => ase.read(f).objects)) {
      obj += `o hair_${o.name}\nusemtl hair\n`;
      o.v.forEach((p) => { const q = E.qrot(pose.R[2], p); obj += `v ${q.map((x, k) => (x + pose.P[2][k]).toFixed(5)).join(" ")}\n`; });
      obj += "vt 0 0\n";
      o.f.forEach((t) => (obj += `f ${t.map((v) => `${v + vbase}/${tbase}`).join(" ")}\n`));
      vbase += o.v.length; tbase += 1;
    }
  }
  fs.writeFileSync(out, obj);
  fs.writeFileSync(out.replace(/\.obj$/, ".mtl"), mtl);
}

if (require.main === module) {
  exportPose(process.argv[2], { hairdir: arg("hairdir"), anim: arg("anim"), frame: +arg("frame", 0), hair: arg("hair"), body: arg("body"), skin: arg("skin", 1), haircolor: arg("haircolor"), facetex: arg("facetex") });
}
module.exports = { exportPose };
