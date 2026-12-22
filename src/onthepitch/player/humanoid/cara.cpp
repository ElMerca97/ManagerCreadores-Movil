#include "cara.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <mutex>

#include "base/log.hpp"
#include "base/math/bluntmath.hpp"
#include "base/sdl_surface.hpp"
#include "base/utils.hpp"

#include <boost/filesystem.hpp>

using namespace blunted;

namespace Cara {

  namespace {

    const std::string DIR = "media/objects/players/textures/";

    struct Atlas { SDL_Surface *img = 0; int x = 0, y = 0, w = 0, h = 0, rows = 0, cols = 0; };
    Atlas eyeAtlas, lipAtlas;
    int textureSize = 512;
    bool loaded = false;
    std::mutex mutex; // partido y editor componen desde hilos distintos

    SDL_Surface *LoadRGBA(const std::string &file) {
      SDL_Surface *s = IMG_Load(file.c_str());
      if (!s) { Log(e_Error, "Cara", "LoadRGBA", "no se pudo leer " + file); return 0; }
      SDL_Surface *c = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_RGBA32, 0);
      SDL_FreeSurface(s);
      return c;
    }

    void Load() {
      if (loaded) return;
      loaded = true;
      FILE *f = fopen((DIR + "caras/caras.txt").c_str(), "r");
      if (!f) { Log(e_Error, "Cara", "Load", "falta caras/caras.txt: caras sin ojos ni labios"); return; }
      char name[32];
      int v[6];
      if (fscanf(f, "%31s %d", name, &textureSize) != 2) textureSize = 512;
      while (fscanf(f, "%31s %d %d %d %d %d %d", name, &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) == 7) {
        Atlas &a = std::string(name) == "ojos" ? eyeAtlas : lipAtlas;
        a.x = v[0]; a.y = v[1]; a.w = v[2]; a.h = v[3]; a.rows = v[4]; a.cols = v[5];
      }
      fclose(f);
      eyeAtlas.img = LoadRGBA(DIR + "caras/ojos.png");
      lipAtlas.img = LoadRGBA(DIR + "caras/labios.png");
    }

    // pega el recorte (fila, columna) del atlas sobre la cara; espejado (u -> 1 - u) para el ojo derecho
    void Stamp(SDL_Surface *face, const Atlas &a, int row, int col, bool mirror) {
      if (!a.img || row < 0 || col < 0 || row >= a.rows || col >= a.cols) return;
      // shortcut: los recortes están medidos para la textura de caras.txt; con otra medida se escalan al vecino más cercano
      float k = face->w / float(textureSize);
      for (int y = 0; y < a.h; y++) for (int x = 0; x < a.w; x++) {
        const Uint8 *s = (const Uint8*)a.img->pixels + (row * a.h + y) * a.img->pitch + (col * a.w + x) * 4;
        if (s[3] == 0) continue;
        int tx = int((mirror ? textureSize - 1 - (a.x + x) : a.x + x) * k), ty = int((a.y + y) * k);
        if (tx < 0 || ty < 0 || tx >= face->w || ty >= face->h) continue;
        Uint8 r, g, b;
        SDL_GetRGB(sdl_getpixel(face, tx, ty), face->format, &r, &g, &b);
        float al = s[3] / 255.0f;
        sdl_putpixel(face, tx, ty, SDL_MapRGB(face->format, Uint8(r + (s[0] - r) * al + 0.5f), Uint8(g + (s[1] - g) * al + 0.5f), Uint8(b + (s[2] - b) * al + 0.5f)));
      }
    }

    // tipos de nariz (como NARICES del editor): ancho, cuánto sale, largo, punta arriba (+) o abajo (-) en metros
    struct Nose { float width, out, length, tip; };
    const Nose NOSES[] = {
      { 1.00f, 1.00f, 1.00f, 0.000f }, // Normal
      { 1.35f, 1.00f, 1.00f, 0.000f }, // Ancha
      { 0.75f, 1.05f, 1.02f, 0.000f }, // Fina
      { 0.95f, 0.95f, 0.92f, 0.004f }, // Respingada
      { 1.20f, 0.70f, 0.90f, 0.000f }, // Chata
      { 1.20f, 1.20f, 1.12f, -0.001f }, // Grande
      { 0.85f, 0.85f, 0.88f, 0.001f }, // Chica
      { 0.95f, 1.05f, 1.18f, -0.002f }, // Larga
      { 0.95f, 1.20f, 1.08f, -0.004f }, // Aguileña
      { 1.30f, 0.80f, 0.95f, -0.001f }, // Boxeador
    };

  }

  boost::intrusive_ptr< Resource<Surface> > Texture(int skin, int eyes, int eyeColor, int lips) {
    std::lock_guard<std::mutex> lock(mutex);
    Load();
    skin = std::max(1, std::min(4, skin));
    std::string key = "cara_" + int_to_str(skin) + "_" + int_to_str(eyes) + "_" + int_to_str(eyeColor) + "_" + int_to_str(lips);
    bool there = false;
    boost::intrusive_ptr< Resource<Surface> > res = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch(key, false, there, true);
    res->resourceMutex.lock();
    bool ready = res->GetResource()->GetData() != 0;
    res->resourceMutex.unlock();
    if (ready) return res;

    std::string file = DIR + "face0" + int_to_str(skin) + ".png";
    SDL_Surface *face = IMG_Load(file.c_str());
    if (!face) {
      Log(e_Error, "Cara", "Texture", "no se pudo leer " + file);
      return ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch(file, true, true);
    }
    Stamp(face, eyeAtlas, eyes, eyeColor, false);
    Stamp(face, eyeAtlas, eyes, eyeColor, true);
    Stamp(face, lipAtlas, lips, skin - 1, false);
    res->resourceMutex.lock();
    res->GetResource()->SetData(face);
    res->resourceMutex.unlock();
    return res;
  }

  namespace {
    // marco del peinado (x izquierda, -y adelante, z arriba) <-> marco del modelo: esqueleto.js hairToMesh
    const float HP[3] = { 0, -0.2400330f, 1.5496408f }, HA = 0.8910080f, HB = 0.4539876f;
    void ToHair(const float *m, float *h) { float dy = m[1] - HP[1], dz = m[2] - HP[2]; h[0] = m[0]; h[1] = HA * dy + HB * dz; h[2] = -HB * dy + HA * dz; }
    void ToModel(const float *h, float *m) { m[0] = h[0]; m[1] = HP[1] + HA * h[1] - HB * h[2]; m[2] = HP[2] + HB * h[1] + HA * h[2]; }
    // 1 hasta el 60 % del elipsoide, 0 afuera
    float Falloff(float dx, float dy, float dz, float rx, float ry, float rz) {
      float d = std::sqrt((dx / rx) * (dx / rx) + (dy / ry) * (dy / ry) + (dz / rz) * (dz / rz)), t = clamp((1.0f - d) / 0.4f, 0.0f, 1.0f);
      return t * t * (3 - 2 * t);
    }
    // centros en el marco del peinado (node tools/creadores/cuerpo/cabeza_q.js --centros)
    const float EYE[3] = { 0.0338f, -0.1053f, 0.172f }, NOSE_TIP[3] = { 0, -0.1509f, 0.1305f }, MOUTH[3] = { 0, -0.127f, 0.098f };
    const float NOSE_BASE_Y = -0.122f, NOSE_TOP_Z = 0.165f;

    // tipos de ojo (como OJOS del editor): tamaño, giro (rad, + la punta de afuera sube), hundido (m, + atrás), separación (m)
    struct Eye { float size, tilt, depth, spread; };
    const Eye EYES[] = {
      { 1.00f, 0.00f, 0.0000f, 0.000f }, // Almendra
      { 1.08f, 0.00f, -0.0008f, 0.000f }, // Redondos
      { 1.00f, 0.18f, 0.0000f, 0.000f }, // Rasgados
      { 1.00f, -0.15f, 0.0000f, 0.000f }, // Caídos
      { 0.90f, 0.12f, 0.0012f, 0.000f }, // Achinados
      { 1.15f, 0.00f, -0.0008f, 0.000f }, // Grandes
      { 0.85f, 0.00f, 0.0008f, 0.000f }, // Chicos
      { 1.00f, 0.00f, 0.0025f, 0.000f }, // Hundidos
      { 1.05f, 0.00f, -0.0025f, 0.000f }, // Saltones
      { 0.95f, -0.05f, 0.0015f, 0.000f }, // Encapotados
      { 0.97f, 0.25f, 0.0000f, 0.000f }, // Felinos
      { 1.00f, -0.25f, 0.0000f, 0.000f }, // Tristes
      { 1.00f, 0.00f, 0.0000f, -0.003f }, // Juntos
      { 1.00f, 0.00f, 0.0000f, 0.003f }, // Separados
      { 0.90f, -0.08f, 0.0012f, 0.000f }, // Dormidos
      { 1.10f, 0.05f, -0.0012f, 0.000f }, // Despiertos
      { 1.00f, -0.05f, 0.0018f, 0.000f }, // Ojerosos
      { 0.92f, 0.10f, 0.0000f, 0.000f }, // Finos
      { 1.00f, 0.00f, 0.0040f, 0.000f }, // Profundos
      { 0.95f, -0.10f, 0.0010f, 0.001f }, // Rodrigo
    };
    // tipos de labios (como LABIOS del editor): ancho, alto del de arriba, alto del de abajo, comisuras (m, + arriba), cuánto salen
    struct Lip { float width, upper, lower, corners, out; };
    const Lip LIPS[] = {
      { 1.00f, 1.00f, 1.00f, 0.000f, 1.00f }, // Normales
      { 1.00f, 0.60f, 0.65f, 0.000f, 0.90f }, // Finos
      { 1.03f, 1.40f, 1.40f, 0.000f, 1.15f }, // Gruesos
      { 1.20f, 1.00f, 1.00f, 0.000f, 1.00f }, // Anchos
      { 0.82f, 0.90f, 0.90f, 0.000f, 1.00f }, // Chicos
      { 0.90f, 1.35f, 1.10f, 0.000f, 1.05f }, // Corazón
      { 1.00f, 0.55f, 1.00f, 0.000f, 1.00f }, // Sup. fino
      { 1.00f, 1.00f, 1.50f, 0.000f, 1.05f }, // Inf. grueso
      { 1.05f, 0.80f, 0.80f, 0.000f, 1.00f }, // Rectos
      { 1.06f, 1.00f, 1.00f, 0.004f, 1.00f }, // Sonrisa
      { 1.00f, 0.90f, 0.90f, -0.003f, 1.00f }, // Serios
      { 1.08f, 1.35f, 1.40f, 0.000f, 1.20f }, // Carnosos
    };
    template <typename T, int N> int Count(const T (&)[N]) { return N; }
  }

  void ShapeHead(float *p, int count, int eyes, int nose, int lips, bool eyeballs) {
    const Eye &e = EYES[std::max(0, std::min(eyes, Count(EYES) - 1))];
    const Nose &n = NOSES[std::max(0, std::min(nose, Count(NOSES) - 1))];
    const Lip &l = LIPS[std::max(0, std::min(lips, Count(LIPS) - 1))];
    for (int i = 0; i < count; i++) {
      float h[3];
      ToHair(p + i * 3, h);
      // ojos: cada lado alrededor de su centro; los globos se mueven enteros con su lado
      for (int s = -1; s <= 1; s += 2) {
        float c[3] = { s * EYE[0], EYE[1], EYE[2] }, r[3] = { h[0] - c[0], h[1] - c[1], h[2] - c[2] };
        float w = eyeballs ? (h[0] * s > 0 ? 1.0f : 0.0f) : Falloff(r[0], r[1], r[2], 0.026f, 0.03f, 0.02f);
        if (w <= 0) continue;
        float k = 1 + (e.size - 1) * w, a = e.tilt * s * w, ca = std::cos(a), sa = std::sin(a);
        float x = r[0] * k, z = r[2] * k;
        r[0] = x * ca - z * sa + e.spread * s * w;
        r[2] = x * sa + z * ca;
        r[1] = r[1] * k + e.depth * w;
        for (int t = 0; t < 3; t++) h[t] = c[t] + r[t];
      }
      if (!eyeballs) {
        // nariz: lo que sale de la cara (t: 0 en la base, 1 en la punta), como ShapeNose
        float w = Falloff(h[0], h[1] - (-0.135f), h[2] - 0.14f, 0.022f, 0.03f, 0.04f);
        if (w > 0) {
          float t = clamp((NOSE_BASE_Y - h[1]) / (NOSE_BASE_Y - NOSE_TIP[1]), 0.0f, 1.0f);
          h[0] *= 1 + (n.width - 1) * t * w;
          if (h[1] < NOSE_BASE_Y) h[1] = NOSE_BASE_Y - (NOSE_BASE_Y - h[1]) * (1 + (n.out - 1) * w);
          h[2] = NOSE_TOP_Z + (h[2] - NOSE_TOP_Z) * (1 + (n.length - 1) * t * w) + n.tip * t * t * w;
        }
        // labios: alrededor de la ranura de la boca
        float rx = h[0] - MOUTH[0], ry = h[1] - MOUTH[1], rz = h[2] - MOUTH[2];
        w = Falloff(rx, ry, rz, 0.032f, 0.025f, 0.022f);
        if (w > 0) {
          h[0] = MOUTH[0] + rx * (1 + (l.width - 1) * w);
          h[2] = MOUTH[2] + rz * (1 + ((rz > 0 ? l.upper : l.lower) - 1) * w) + l.corners * w * std::min(1.0f, (rx / 0.025f) * (rx / 0.025f));
          h[1] -= (l.out - 1) * 0.004f * w;
        }
      }
      ToModel(h, p + i * 3);
    }
  }

  void ShapeNose(float *p, int count, int nose) {
    if (count <= 0 || nose <= 0 || nose >= int(sizeof(NOSES) / sizeof(NOSES[0]))) return;
    const Nose &n = NOSES[nose];
    // ejes de la cabeza en el marco del modelo: en la pose base mira 27 grados hacia abajo (esqueleto.js hairToMesh)
    const float fwd[3] = { 0, -0.891f, -0.454f }, up[3] = { 0, -0.454f, 0.891f };
    auto dot = [](const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    float cx = 0, backF = 1e9f, frontF = -1e9f, topU = -1e9f;
    for (int i = 0; i < count; i++) {
      cx += p[i * 3] / count;
      float f = dot(p + i * 3, fwd), u = dot(p + i * 3, up);
      backF = std::min(backF, f); frontF = std::max(frontF, f); topU = std::max(topU, u);
    }
    float depth = std::max(frontF - backF, 0.001f);
    for (int i = 0; i < count; i++) {
      float *v = p + i * 3, f = dot(v, fwd), u = dot(v, up);
      float t = clamp((f - backF) / depth, 0.0f, 1.0f); // 0 en la base (hundida en la cara), 1 en la punta
      float x = cx + (v[0] - cx) * (1 + (n.width - 1) * t);
      float f2 = backF + (f - backF) * n.out;
      float u2 = topU + (u - topU) * (1 + (n.length - 1) * t) + n.tip * t * t;
      v[0] = x;
      for (int k = 1; k < 3; k++) v[k] = v[k] + fwd[k] * (f2 - f) + up[k] * (u2 - u);
    }
  }

  const Scan *FindScan(const std::string &first, const std::string &last) {
    static std::map<std::string, Scan> scans;
    static std::map<std::string, bool> missing;
    std::string slug = first + "_" + last;
    for (char &c : slug) c = c == ' ' ? '_' : (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c;
    std::lock_guard<std::mutex> lock(mutex);
    auto it = scans.find(slug);
    if (it != scans.end()) return &it->second;
    if (missing.count(slug)) return 0;
    const std::string base = "media/objects/players/caras3d/" + slug;
    std::ifstream in(base + ".txt");
    if (!in) { missing[slug] = true; return 0; }
    Scan s;
    s.texture = base + ".png";
    std::string line, key;
    while (std::getline(in, line)) {
      std::istringstream l(line);
      l >> key;
      if (key == "piel") l >> s.skin;
      else if (key == "peinado") l >> s.hairstyle;
      else if (key == "pelo") l >> s.haircolor;
      else if (key == "ojos") l >> s.eyeColor;
      else if (key == "v") {
        float v[6];
        if (!(l >> v[0] >> v[1] >> v[2] >> v[3] >> v[4] >> v[5])) continue;
        s.from.insert(s.from.end(), v, v + 3);
        s.to.insert(s.to.end(), v + 3, v + 6);
      }
    }
    if (s.hairstyle.empty() || s.haircolor.empty()) { Log(e_Error, "Cara", "FindScan", "faltan datos en " + base + ".txt"); missing[slug] = true; return 0; }
    s.skin = std::max(1, std::min(4, s.skin));
    return &(scans[slug] = s);
  }

  void ShapeScan(float *p, int count, const Scan &scan) {
    const int n = (int)scan.from.size() / 3;
    for (int i = 0; i < count; i++) {
      float h[3];
      ToHair(p + i * 3, h);
      int best = -1;
      float bestD = 0.0015f * 0.0015f; // el vértice del archivo es este mismo: los de al lado están a varios mm
      for (int j = 0; j < n; j++) {
        const float *f = &scan.from[j * 3];
        float d = (h[0] - f[0]) * (h[0] - f[0]) + (h[1] - f[1]) * (h[1] - f[1]) + (h[2] - f[2]) * (h[2] - f[2]);
        if (d < bestD) { bestD = d; best = j; }
      }
      if (best < 0) continue;
      for (int k = 0; k < 3; k++) h[k] += scan.to[best * 3 + k] - scan.from[best * 3 + k];
      ToModel(h, p + i * 3);
    }
  }


  boost::intrusive_ptr< Resource<GeometryData> > HairStyle(const std::string &style) {
    boost::shared_ptr< ResourceManager<GeometryData> > manager = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData);
    const std::string dir = "media/objects/players/hairstyles/", file = dir + style + ".ase";
    size_t plus = style.find('+');
    if (plus == std::string::npos || boost::filesystem::exists(file)) return manager->Fetch(file, true, true);
    static std::mutex mutex; // dos hilos armando la misma combinación
    std::lock_guard<std::mutex> lock(mutex);
    bool alreadyThere = false;
    // sin cargar: si no estaba, queda registrada vacía con la clave de siempre y se llena acá
    boost::intrusive_ptr< Resource<GeometryData> > combo = manager->Fetch(file, false, alreadyThere, true);
    if (alreadyThere) return combo;
    GeometryData *target = combo->GetResource();
    for (const std::string &part : { dir + style.substr(0, plus) + ".ase", dir + "barbas/" + style.substr(plus + 1) + ".ase" }) {
      GeometryData copy(*manager->Fetch(part, true, true)->GetResource()); // copia profunda: los vértices pasan a la combinación
      for (const MaterializedTriangleMesh &mesh : copy.GetTriangleMeshesRef()) target->GetTriangleMeshesRef().push_back(mesh);
      copy.GetTriangleMeshesRef().clear(); // que el destructor de la copia no los borre
    }
    target->InvalidateAABB();
    return combo;
  }

}
