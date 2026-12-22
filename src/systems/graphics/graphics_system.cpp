// written by bastiaan konings schuiling 2008 - 2014
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "graphics_system.hpp"

#include "graphics_scene.hpp"

#include "base/log.hpp"
#include "base/utils.hpp"

#include "managers/resourcemanagerpool.hpp"

#include "rendering/r3d_messages.hpp"

namespace blunted {

  int graphicsQuality = e_Quality_Medium;
  BlobShadows blobShadows = { 0 };

  static const GraphicsPreset presets[e_Quality_Count] = {
    // escala, sombra, muestras, ssao, césped, anisotropía
    // muy baja y baja también a resolución completa: a 0.5/0.75 el juego se veía borroso y pixelado; ahorran en sombras y SSAO
    // filtrado de texturas 8x en todas: casi gratis y deja limpias las líneas de la cancha a lo lejos
    { 1.0f,     0, 1, false, 2048,  8 }, // muy baja: PCs de oficina / gráficos integrados viejos
    { 1.0f,  1024, 1, false, 2048,  8 }, // baja
    { 1.0f,  2048, 4, true,  2048,  8 }, // media
    { 1.0f,  2048, 5, true,  2048,  8 }, // alta (5 lecturas con PCF por hardware: casi igual que 9 y cuesta la mitad)
    { 2.0f,  4096, 9, true,  4096, 16 }, // ultra 4K: en 1080p dibuja 3840x2160 y lo reduce (2x2 exacto, sin dientes); tope ~4K internos
  };
  static GraphicsPreset customPreset = presets[e_Quality_Medium];

  const GraphicsPreset &GetGraphicsPreset() {
    if (graphicsQuality == e_Quality_Custom) return customPreset;
    return presets[std::min(std::max(graphicsQuality, 0), (int)e_Quality_Count - 1)];
  }

  const GraphicsPreset &GetQualityPreset(int quality) {
    return presets[std::min(std::max(quality, 0), (int)e_Quality_Count - 1)];
  }

  void LoadGraphicsQuality(const Properties &config) {
    graphicsQuality = std::min(std::max(config.GetInt("graphics_quality", e_Quality_Medium), 0), (int)e_Quality_Custom);
    const GraphicsPreset &base = presets[e_Quality_Medium];
    customPreset.renderScale = std::min(std::max((float)config.GetReal("gfx_render_scale", base.renderScale), 0.25f), 2.0f);
    customPreset.shadowMapSize = std::min(std::max(config.GetInt("gfx_shadow_size", base.shadowMapSize), 0), 8192);
    customPreset.shadowSamples = std::min(std::max(config.GetInt("gfx_shadow_samples", base.shadowSamples), 1), 9);
    customPreset.ssao = config.GetBool("gfx_ssao", base.ssao);
    customPreset.pitchSize = std::min(std::max(config.GetInt("gfx_pitch_size", base.pitchSize), 512), 4096);
    customPreset.anisotropy = std::min(std::max((float)config.GetReal("gfx_anisotropy", base.anisotropy), 1.0f), 16.0f);
  }

  GraphicsSystem::GraphicsSystem() : systemType(e_SystemType_Graphics) {
    renderer3DTask = NULL;
    task = NULL;
  }

  GraphicsSystem::~GraphicsSystem() {
  }

  void GraphicsSystem::Initialize(const Properties &config) {

    textureResourceManager = boost::shared_ptr < ResourceManager<Texture> > (new ResourceManager<Texture>("texture"));
    vertexBufferResourceManager = boost::shared_ptr < ResourceManager<VertexBuffer> > (new ResourceManager<VertexBuffer>("vertexbuffer"));
    ResourceManagerPool::GetInstance().RegisterManager(e_ResourceType_Texture, textureResourceManager);
    ResourceManagerPool::GetInstance().RegisterManager(e_ResourceType_VertexBuffer, vertexBufferResourceManager);

    LoadGraphicsQuality(config);

    // start thread for renderer
    if (config.Get("graphics3d_renderer", "opengl") == "opengl") renderer3DTask = new OpenGLRenderer3D();
    width = config.GetInt("context_x", 1280);
    height = config.GetInt("context_y", 720);
    bpp = config.GetInt("context_bpp", 32);
    bool fullscreen = config.GetBool("context_fullscreen", false);
    renderer3DTask->Run();

    boost::intrusive_ptr<Renderer3DMessage_CreateContext> createContext(new Renderer3DMessage_CreateContext(width, height, bpp, fullscreen));
    renderer3DTask->messageQueue.PushMessage(createContext);
    createContext->Wait();

    if (!createContext->success) {
      Log(e_FatalError, "GraphicsSystem", "Initialize", "Could not create context");
    } else {
      Log(e_Notice, "GraphicsSystem", "Initialize", "Created context, resolution " + int_to_str(width) + " * " + int_to_str(height) + " @ " + int_to_str(bpp) + " bpp");
    }

    task = new GraphicsTask(this);
    task->Run();
  }

  void GraphicsSystem::Exit() {
    // shutdown system task
    boost::intrusive_ptr<Message_Shutdown> shutdown(new Message_Shutdown());
    task->messageQueue.PushMessage(shutdown);
    shutdown->Wait();

    task->Join();
    delete task;
    task = NULL;

    textureResourceManager.reset();
    vertexBufferResourceManager.reset();

    // shutdown renderer thread
    boost::intrusive_ptr<Message_Shutdown> R3Dshutdown(new Message_Shutdown());
    renderer3DTask->messageQueue.PushMessage(R3Dshutdown);
    R3Dshutdown->Wait();

    renderer3DTask->Join();
    delete renderer3DTask;
    renderer3DTask = NULL;
  }

  e_SystemType GraphicsSystem::GetSystemType() const {
    return systemType;
  }

  ISystemScene *GraphicsSystem::CreateSystemScene(boost::shared_ptr<IScene> scene) {
    if (scene->GetSceneType() == e_SceneType_Scene2D) {
      GraphicsScene *graphicsScene = new GraphicsScene(this);
      scene->Attach(graphicsScene->GetInterpreter(e_SceneType_Scene2D));
      return graphicsScene;
    }
    if (scene->GetSceneType() == e_SceneType_Scene3D) {
      GraphicsScene *graphicsScene = new GraphicsScene(this);
      scene->Attach(graphicsScene->GetInterpreter(e_SceneType_Scene3D));
      return graphicsScene;
    }
    return NULL;
  }

  ISystemTask *GraphicsSystem::GetTask() {
    return task;
  }

  Renderer3D *GraphicsSystem::GetRenderer3D() {
    return renderer3DTask;
  }

  void GraphicsSystem::SetVideoMode(int width, int height, bool fullscreen) {
    boost::intrusive_ptr<Renderer3DMessage_ResizeContext> resize(new Renderer3DMessage_ResizeContext(width, height, fullscreen));
    renderer3DTask->messageQueue.PushMessage(resize);
    resize->Wait();
    this->width = width;
    this->height = height;
  }

  MessageQueue<Overlay2DQueueEntry> &GraphicsSystem::GetOverlay2DQueue() {
    return overlay2DQueue;
  }

}
