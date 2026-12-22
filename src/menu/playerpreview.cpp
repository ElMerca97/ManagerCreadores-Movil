#include "playerpreview.hpp"

#include <cmath>
#include <map>
#include <mutex>
#include <vector>

#include "../main.hpp"
#include "../gamedefines.hpp"
#include "../onthepitch/player/humanoid/animcollection.hpp" // FillNodeMap
#include "../onthepitch/player/humanoid/cara.hpp"
#include "base/geometry/trianglemeshutils.hpp"
#include "managers/environmentmanager.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "scene/objectfactory.hpp"
#include "scene/objects/geometry.hpp"
#include "scene/objects/light.hpp"
#include "systems/graphics/graphics_system.hpp"
#include "utils/animation.hpp"
#include "utils/objectloader.hpp"

using namespace blunted;

namespace PlayerPreview {

  float fixedSpinDeg = NAN;
  float closeUpMeters = 0;
  int forcedKit = 0;

  namespace {
    // pedido (hilo del menú)
    std::mutex mutex;
    Look wanted;
    bool visible = false;
    int version = 0;

    // armado (hilo de la escena)
    int built = -1, serial = 0;
    float nearCap = 0.5f;   // corte cercano de la cámara del menú (menuscene.cpp)
    float builtCloseUp = 0; // el "acercar" con el que se armó: si cambia hay que reescalar
    boost::intrusive_ptr<Node> node;
    boost::intrusive_ptr<Geometry> body;
    boost::intrusive_ptr<Light> light;
    struct Bone { int joint; float weight; };
    std::vector<std::vector<float>> raw;               // cuerpo sin deformar, por submalla
    std::vector<std::vector<std::vector<Bone>>> bones; // por submalla y vértice
    std::vector<int> role;                             // por submalla: 1 piel, 2 camiseta, 3 cara, 4 nariz
    std::vector<Vector3> origPos, standPos;
    std::vector<Quaternion> unrotate;
    std::vector<int> armSide; // por articulación: 1 brazo izquierdo, -1 derecho, 0 el resto
    int shoulder[2] = { -1, -1 }; // [0] izquierdo, [1] derecho
    Vector3 neck;
    float scale = 1;

    const float SHOWN_METERS = 2.5f; // alto que representa la zona de pantalla: se notan las diferencias de altura
    const float DEPTH = 0.75f;        // distancia a la cámara del menú (el fondo está a 1 m, el corte cercano a 0.5)

    boost::intrusive_ptr< Resource<Surface> > Texture(const std::string &file) {
      return ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch(file, true, true);
    }

    // como HumanoidBase::PrepareFullbodyModel: pesos por color de vértice, articulaciones en pose base y de pie
    bool BuildBody() {
      ObjectLoader loader;
      boost::intrusive_ptr<Node> source = loader.LoadObject(GetScene3D(), "media/objects/players/fullbody.object");
      node = boost::intrusive_ptr<Node>(new Node(*source, "_preview" + int_to_str(++serial), GetScene3D())); // copia: el original lo usa el partido
      source->Exit();
      node->SetLocalMode(e_LocalMode_Absolute);
      body = boost::static_pointer_cast<Geometry>(node->GetObject("fullbody"));
      if (!body) return false;

      boost::intrusive_ptr<Node> skeleton = loader.LoadObject(GetScene3D(), "media/objects/players/player.object");
      skeleton->SetName("player");
      skeleton->SetLocalMode(e_LocalMode_Absolute);
      std::map < const std::string, boost::intrusive_ptr<Node> > nodeMap;
      FillNodeMap(skeleton, nodeMap);
      std::vector < boost::intrusive_ptr<Node> > joints;
      skeleton->GetNodes(joints, true);
      std::map < std::string, BiasedOffset > offsets;
      Animation baseAnim, standAnim;
      baseAnim.Load("media/animations/base.anim.util");
      baseAnim.Apply(nodeMap, 0, 0, false, 0.0f, Vector3(0), 0, offsets, 0, false, true);
      for (auto &j : joints) {
        origPos.push_back(j->GetDerivedPosition());
        unrotate.push_back(j->GetDerivedRotation().GetInverse().GetNormalized());
      }
      standAnim.Load("media/animations/straight.anim.util");
      standAnim.Apply(nodeMap, 0, 0, false, 0.0f, Vector3(0), 0, offsets, 0, false, true);
      for (auto &j : joints) {
        standPos.push_back(j->GetDerivedPosition());
        std::string n = j->GetName();
        int side = n.compare(0, 5, "left_") == 0 ? 1 : n.compare(0, 6, "right_") == 0 ? -1 : 0;
        bool arm = n.find("shoulder") != std::string::npos || n.find("elbow") != std::string::npos;
        armSide.push_back(arm ? side : 0);
        if (arm && n.find("shoulder") != std::string::npos) shoulder[side > 0 ? 0 : 1] = (int)standPos.size() - 1;
      }
      neck = standPos.size() > 2 ? standPos[2] : Vector3(0, 0, 1.6f); // el peinado cuelga de la articulación 2, como en el partido
      skeleton->Exit();

      std::map<Vector3, Vector3> colors;
      GetVertexColors(colors);
      boost::intrusive_ptr< Resource<GeometryData> > data = body->GetGeometryData();
      data->resourceMutex.lock();
      for (MaterializedTriangleMesh &mesh : data->GetResource()->GetTriangleMeshesRef()) {
        int count = mesh.verticesDataSize / GetTriangleMeshElementCount() / 3;
        raw.push_back(std::vector<float>(mesh.vertices, mesh.vertices + mesh.verticesDataSize));
        std::vector < std::vector<Bone> > vertexBones(count);
        for (int v = 0; v < count; v++) {
          auto c = colors.find(Vector3(mesh.vertices[v * 3], mesh.vertices[v * 3 + 1], mesh.vertices[v * 3 + 2]));
          if (c == colors.end()) continue; // sin pesos: queda como viene
          float total = 0;
          for (int k = 0; k < 3; k++) {
            int id = int(floor(c->second.coords[k] * 0.1f));
            float w = (c->second.coords[k] - id * 10.0f) / 9.0f;
            total += w;
            if (w > 0.01f && id >= 0 && id < (int)joints.size()) vertexBones[v].push_back({ id, w });
          }
          for (Bone &b : vertexBones[v]) b.weight /= total;
        }
        bones.push_back(vertexBones);
        std::string texture = mesh.material.diffuseTexture ? mesh.material.diffuseTexture->GetIdentString() : "";
        role.push_back(texture == "skin.jpg" ? 1 : texture == "kit_template.png" ? 2 : texture == "face.png" ? 3 : texture == "nose.png" ? 4 : texture == "qhead.png" ? 5 : texture == "qeye.png" ? 6 : 0);
      }
      data->resourceMutex.unlock();
      return true;
    }

    void PoseBody(const Look &look) {
      boost::intrusive_ptr< Resource<GeometryData> > data = body->GetGeometryData();
      boost::intrusive_ptr< Resource<Surface> > skin = Texture("media/objects/players/textures/skin0" + int_to_str(clamp(look.skin, 1, 4)) + ".png");
      boost::intrusive_ptr< Resource<Surface> > face = Cara::Texture(int(clamp(look.skin, 1, 4)), look.eyes, look.eyeColor, look.lips);
      boost::intrusive_ptr< Resource<Surface> > kit = Texture(look.kit.empty() ? "media/objects/players/textures/kit_template.png" : look.kit);
      data->resourceMutex.lock();
      std::vector < MaterializedTriangleMesh > &meshes = data->GetResource()->GetTriangleMeshesRef();
      for (size_t m = 0; m < meshes.size() && m < raw.size(); m++) {
        float *out = meshes[m].vertices;
        int block = meshes[m].verticesDataSize / GetTriangleMeshElementCount();
        std::vector<float> shaped;
        if (role[m] == 4) { shaped = raw[m]; Cara::ShapeNose(shaped.data(), block / 3, look.nose); } // los pesos ya salieron de la posición original
        if (role[m] == 5 && look.scan) { shaped = raw[m]; Cara::ShapeScan(shaped.data(), block / 3, *look.scan); } // los ojos quedan como vienen
        else if ((role[m] == 5 || role[m] == 6) && !look.scan) { shaped = raw[m]; Cara::ShapeHead(shaped.data(), block / 3, look.eyes, look.nose, look.lips, role[m] == 6); }
        const float *in = shaped.empty() ? raw[m].data() : shaped.data();
        const int dirBlocks[3] = { 1, 3, 4 }; // normal, tangente, bitangente
        for (int v = 0; v < block / 3; v++) {
          const std::vector<Bone> &vb = bones[m][v];
          if (vb.empty()) continue;
          Vector3 pos(in[v * 3], in[v * 3 + 1], in[v * 3 + 2]), result(0), dirs[3];
          for (const Bone &b : vb) {
            Vector3 p = pos - origPos[b.joint];
            p.Rotate(unrotate[b.joint]);
            Vector3 w = p + standPos[b.joint];
            // brazos un poco abiertos desde el hombro: en la pose de pie las manos atravesaban el muslo y la camiseta
            int side = armSide[b.joint], pivot = side == 0 ? -1 : shoulder[side > 0 ? 0 : 1];
            float s = side * 0.14f, c = 0.990f; // ~8 grados
            if (pivot >= 0) {
              Vector3 d = w - standPos[pivot];
              w = standPos[pivot] + Vector3(d.coords[0] * c - d.coords[2] * s, d.coords[1], d.coords[0] * s + d.coords[2] * c);
            }
            result += w * b.weight;
            for (int k = 0; k < 3; k++) {
              const float *src = in + dirBlocks[k] * block + v * 3;
              Vector3 d(src[0], src[1], src[2]);
              d.Rotate(unrotate[b.joint]);
              if (pivot >= 0) d = Vector3(d.coords[0] * c - d.coords[2] * s, d.coords[1], d.coords[0] * s + d.coords[2] * c);
              dirs[k] += d * b.weight;
            }
          }
          result *= scale;
          memcpy(out + v * 3, result.coords, 3 * sizeof(float));
          for (int k = 0; k < 3; k++) {
            dirs[k].FastNormalize();
            memcpy(out + dirBlocks[k] * block + v * 3, dirs[k].coords, 3 * sizeof(float));
          }
        }
        if (role[m] == 1) meshes[m].material.diffuseTexture = skin;
        if (role[m] == 2) meshes[m].material.diffuseTexture = kit;
        if (role[m] == 3 || role[m] == 4) meshes[m].material.diffuseTexture = face;
        if (role[m] == 5) meshes[m].material.diffuseTexture = Texture(look.scan ? look.scan->texture : "media/objects/players/textures/qhead0" + int_to_str(clamp(look.skin, 1, 4)) + ".png"); // cabeza de Quaternius
        if (role[m] == 6) meshes[m].material.diffuseTexture = Texture("media/objects/players/textures/qeye0" + int_to_str(clamp(look.eyeColor, 0, 7) + 1) + ".png");
      }
      data->GetResource()->InvalidateAABB(); // si no, el recorte usa el tamaño de antes (de cerca no se dibujaba)
      data->resourceMutex.unlock();
      body->OnUpdateGeometryData();
    }

    // un objeto por peinado, creado una vez: se esconden y se muestran, nunca se borran mientras se dibujan
    struct Hair { boost::intrusive_ptr<Geometry> object; std::vector < std::vector<float> > raw; float scale = 0; std::string color; };
    std::map<std::string, Hair> hairs;

    void ShowHair(const Look &look) {
      for (auto &h : hairs) if (h.first != look.hairstyle) h.second.object->SetPosition(Vector3(0, 0, -1000), false);
      Hair &h = hairs[look.hairstyle];
      if (!h.object) {
        // copia propia: el original lo comparten los jugadores del partido
        Cara::HairStyle(look.hairstyle); // con barba, la combinación tiene que existir antes de copiarla
        boost::intrusive_ptr< Resource<GeometryData> > data = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->FetchCopy("media/objects/players/hairstyles/" + look.hairstyle + ".ase", "preview_hair_" + look.hairstyle + "_" + int_to_str(++serial));
        data->resourceMutex.lock();
        for (MaterializedTriangleMesh &mesh : data->GetResource()->GetTriangleMeshesRef()) h.raw.push_back(std::vector<float>(mesh.vertices, mesh.vertices + mesh.verticesDataSize / GetTriangleMeshElementCount()));
        data->resourceMutex.unlock();
        h.object = boost::static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("preview_hair", e_ObjectType_Geometry));
        GetScene3D()->CreateSystemObjects(h.object);
        h.object->SetGeometryData(data);
        node->AddObject(h.object);
      }
      if (h.scale != scale || h.color != look.haircolor) {
        boost::intrusive_ptr< Resource<GeometryData> > data = h.object->GetGeometryData();
        boost::intrusive_ptr< Resource<Surface> > color = Texture("media/objects/players/textures/hair/" + look.haircolor + ".png");
        data->resourceMutex.lock();
        std::vector < MaterializedTriangleMesh > &meshes = data->GetResource()->GetTriangleMeshesRef();
        for (size_t m = 0; m < meshes.size() && m < h.raw.size(); m++) {
          for (size_t i = 0; i < h.raw[m].size(); i++) meshes[m].vertices[i] = h.raw[m][i] * scale;
          if (meshes[m].material.diffuseTexture) {
            meshes[m].material.diffuseTexture = color;
            meshes[m].material.specular_amount = 0.01f;
            meshes[m].material.shininess = 0.05f;
          }
        }
        data->GetResource()->InvalidateAABB();
        data->resourceMutex.unlock();
        h.object->OnUpdateGeometryData();
        h.scale = scale;
        h.color = look.haircolor;
      }
      h.object->SetPosition(neck * scale, false);
    }
  }

  void Show(const Look &look) {
    std::lock_guard<std::mutex> lock(mutex);
    wanted = look;
    visible = true;
    version++;
  }

  void Hide() {
    std::lock_guard<std::mutex> lock(mutex);
    visible = false;
  }

  bool Process(boost::intrusive_ptr<Camera> camera, boost::intrusive_ptr<Node> container) {
    Look look;
    bool show;
    int ver;
    {
      std::lock_guard<std::mutex> lock(mutex);
      look = wanted; show = visible; ver = version;
    }
    // de cerca la cabeza agrandada se acerca más que el corte de 0.5 m: se lo baja mientras dure el primer plano
    float wantedNear = closeUpMeters > 0 ? 0.05f : 0.5f;
    if (wantedNear != nearCap) { camera->SetCapping(wantedNear, 2.0f); nearCap = wantedNear; }
    if (!show) {
      if (node) { node->SetPosition(Vector3(0, 0, -50)); light->SetColor(Vector3(0)); }
      return false;
    }
    if (!node) {
      if (!BuildBody()) { node.reset(); return false; }
      container->AddNode(node);
      light = boost::static_pointer_cast<Light>(ObjectFactory::GetInstance().CreateObject("preview_light", e_ObjectType_Light));
      GetScene3D()->CreateSystemObjects(light);
      light->SetShadow(false);
      light->SetType(e_LightType_Point);
      light->SetRadius(2.0f);
      container->AddObject(light);
    }

    Vector3 context = GetGraphicsSystem()->GetContextSize();
    float W = context.coords[0], H = context.coords[1];
    if (look.y1 <= look.y0 || H <= 0) return true;
    float halfFov = std::tan(camera->GetFOV() * pi / 360.0f);
    if (ver != built || closeUpMeters != builtCloseUp) {
      scale = (look.y1 - look.y0) / H * 2.0f * DEPTH * halfFov / (closeUpMeters > 0 ? closeUpMeters : SHOWN_METERS) * look.height / defaultPlayerHeight;
      PoseBody(look);
      ShowHair(look);
      built = ver;
      builtCloseUp = closeUpMeters;
    }

    // pies abajo y al centro de la zona; parado de frente a la cámara (el modelo mira a -y con +z arriba), girando de a poco
    float ndcX = (look.x0 + look.x1) / W - 1.0f, ndcY = 1.0f - 2.0f * (look.y1 - 0.06f * (look.y1 - look.y0)) / H; // un poco arriba: las puntas de los botines vienen hacia la cámara
    if (closeUpMeters > 0) ndcY = 1.0f - (look.y0 + look.y1) / H; // de cerca: la cara al centro de la zona
    // de cerca, el cuerpo va más atrás: la cara (unos 11 cm delante del eje) queda en el plano DEPTH, donde scale da el tamaño justo
    float depth = closeUpMeters > 0 ? DEPTH + 0.11f * scale : DEPTH;
    Vector3 feet(ndcX * depth * halfFov * W / H, ndcY * depth * halfFov, -depth);
    if (closeUpMeters > 0) feet.coords[1] -= (neck.coords[2] + 0.17f) * scale; // el centro de la cara (la articulación 2 está a la altura del cuello), al centro de la zona
    Quaternion camRot = camera->GetDerivedRotation(), stand, spin;
    stand.SetAngleAxis(-0.5f * pi, Vector3(1, 0, 0));
    float angle = std::isnan(fixedSpinDeg) ? std::sin(EnvironmentManager::GetInstance().GetTime_ms() / 1300.0f) * 1.1f : fixedSpinDeg * pi / 180.0f;
    spin.SetAngleAxis(angle, Vector3(0, 0, 1));
    Vector3 camPos = camera->GetDerivedPosition();
    node->SetRotation(camRot * stand * spin, false);
    node->SetPosition(camPos + camRot * feet, false);
    node->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
    light->SetColor(Vector3(1.0f));
    light->SetPosition(camPos + camRot * (feet + Vector3(0, neck.coords[2] * scale, 0.45f)));
    return true;
  }

  void Destroy(boost::intrusive_ptr<Node> container) {
    if (node) container->DeleteNode(node);
    if (light) { container->RemoveObject(light); light->Exit(); }
    node.reset(); body.reset(); light.reset();
    hairs.clear();
    raw.clear(); bones.clear(); role.clear(); origPos.clear(); standPos.clear(); unrotate.clear();
    built = -1;
  }

}
