// written by bastiaan konings schuiling 2008 - 2014
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#ifndef _HPP_SYSTEMS_GRAPHICS_SYSTEM
#define _HPP_SYSTEMS_GRAPHICS_SYSTEM

#include "defines.hpp"

#include "systems/isystem.hpp"
#include "systems/isystemscene.hpp"
#include "systems/graphics/rendering/opengl_renderer3d.hpp"

#include "scene/iscene.hpp"

#include "graphics_task.hpp"

#include "resources/texture.hpp"
#include "resources/vertexbuffer.hpp"

#include "managers/resourcemanager.hpp"

namespace blunted {

  // Calidad gráfica: clave "graphics_quality" del config (0 muy baja .. 4 ultra), se aplica en caliente (SetVideoMode). 5 = personalizada (claves gfx_*).
  enum { e_Quality_VeryLow, e_Quality_Low, e_Quality_Medium, e_Quality_High, e_Quality_Ultra, e_Quality_Count, e_Quality_Custom = e_Quality_Count };
  struct GraphicsPreset {
    float renderScale;  // resolución interna del 3D respecto de la ventana (<1 más rápido y borroso, >1 supersampling)
    int shadowMapSize;  // 0 = sin sombras
    int shadowSamples;  // 1..9, suavizado del borde de las sombras
    bool ssao;          // oclusión ambiental
    int pitchSize;      // ancho de la textura del césped
    float anisotropy;   // filtrado de texturas en ángulo (1 = no)
  };
  extern int graphicsQuality;
  const GraphicsPreset &GetGraphicsPreset();
  const GraphicsPreset &GetQualityPreset(int quality); // los fijos, para mostrar sus valores
  void LoadGraphicsQuality(const Properties &config); // graphics_quality y, si es personalizada, las claves gfx_*

  // sombras de contacto cuando la luz no tiene mapa de sombras (calidad muy baja): Match::Put carga (x, y, altura) de
  // jugadores y pelota, lighting.frag las dibuja; leerlas a medio escribir sólo corre una sombra un cuadro
  struct BlobShadows { int count; float data[40 * 3]; };
  extern BlobShadows blobShadows;

  class Renderer3D;

  class GraphicsSystem : public ISystem {

    public:
      GraphicsSystem();
      virtual ~GraphicsSystem();

      virtual void Initialize(const Properties &config);
      virtual void Exit();

      e_SystemType GetSystemType() const;

      virtual ISystemScene *CreateSystemScene(boost::shared_ptr<IScene> scene);

      virtual ISystemTask *GetTask();
      virtual Renderer3D *GetRenderer3D();

      boost::shared_ptr < ResourceManager<Texture> > GetTextureResourceManager();
      boost::shared_ptr < ResourceManager<VertexBuffer> > GetVertexBufferResourceManager();

      MessageQueue<Overlay2DQueueEntry> &GetOverlay2DQueue();

      void GetContextSize(int &width, int &height, int &bpp) { width = this->width; height = this->height; bpp = this->bpp; }
      Vector3 GetContextSize() { return Vector3(width, height, bpp); }
      void SetVideoMode(int width, int height, bool fullscreen); // en caliente; también rehace el 3D con la calidad actual

      int GetAverageFrameTime_ms(unsigned int frameCount) const { assert(task); return task->GetAverageFrameTime_ms(frameCount); };
      unsigned long GetLastSwapTime_ms() const { assert(task); return task->GetLastSwapTime_ms(); }
      int GetTimeSinceLastSwap_ms() const { assert(task); return task->GetTimeSinceLastSwap_ms(); }

      virtual std::string GetName() const { return "graphics"; }

      boost::mutex getPhaseMutex;

    protected:
      const e_SystemType systemType;

      Renderer3D *renderer3DTask;

      GraphicsTask *task;

      boost::shared_ptr < ResourceManager<Texture> > textureResourceManager;
      boost::shared_ptr < ResourceManager<VertexBuffer> > vertexBufferResourceManager;

      MessageQueue<Overlay2DQueueEntry> overlay2DQueue;

      int width, height, bpp;

  };

}

#endif
