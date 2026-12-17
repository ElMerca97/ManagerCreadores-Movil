// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#ifdef WIN32
#define NOMINMAX
#include <windows.h>
#undef NOMINMAX
#endif

#include "main.hpp"
#include "gamedefines.hpp"
#include "menu/matchbridge.hpp"
#include "onthepitch/aim.hpp"
#include <boost/filesystem.hpp>
#include <exception>
#include <typeinfo>

#include "base/utils.hpp"
#include "base/math/bluntmath.hpp"

#include "scene/scene2d/scene2d.hpp"
#include "scene/scene3d/scene3d.hpp"

#include "managers/resourcemanagerpool.hpp"
#include "utils/objectloader.hpp"
#include "scene/objectfactory.hpp"

#include "systems/audio/audio_system.hpp"

#include "framework/scheduler.hpp"

#include "managers/systemmanager.hpp"
#include "managers/scenemanager.hpp"

#include "base/log.hpp"

#include "types/thread.hpp"
#include "utils/threadhud.hpp"

#include "utils/orbitcamera.hpp"

#include "SDL2/SDL_ttf.h"
#ifdef __ANDROID__
#include <SDL2/SDL_system.h>
#include <fstream>
#include <sstream>
// Android: los datos vienen dentro del APK (assets/). El juego los lee como archivos normales, así que el primer
// arranque (y cada versión nueva) los copia a la memoria interna. assets.txt: 1.ª línea la versión, después un archivo por línea.
// La configuración y las partidas (saves/) del jugador no se pisan.
static void ExtractAssets() {
  // en una subcarpeta: SDL_RWFromFile con ruta relativa mira primero en la memoria interna y leería la copia vieja en vez del APK
  std::string dir = std::string(SDL_AndroidGetInternalStoragePath()) + "/game";
  boost::filesystem::create_directories(dir);
  boost::filesystem::current_path(dir);
  SDL_RWops *in = SDL_RWFromFile("assets.txt", "rb");
  if (!in) { SDL_Log("assets.txt no encontrado: %s", SDL_GetError()); return; }
  std::string list((size_t)SDL_RWsize(in), 0);
  SDL_RWread(in, &list[0], 1, list.size());
  SDL_RWclose(in);
  std::istringstream lines(list);
  std::string version, have, path;
  std::getline(lines, version);
  std::ifstream("assets_version") >> have;
  if (!version.empty() && have == version) return;
  SDL_Log("Copiando datos del juego (%s)...", version.c_str());
  // versión nueva: media/ se copia de cero (los modelos .ase ya no se copian, se leen del APK; borra los de antes)
  boost::system::error_code ec;
  boost::filesystem::remove_all("media", ec);
  std::vector<char> buf(1 << 20);
  while (std::getline(lines, path)) {
    if (!path.empty() && path.back() == '\r') path.pop_back();
    if (path.empty()) continue;
    if ((path == "football.config" || path.compare(0, 6, "saves/") == 0) && boost::filesystem::exists(path)) continue;
    boost::filesystem::path p(path);
    if (p.has_parent_path()) boost::filesystem::create_directories(p.parent_path());
    SDL_RWops *src = SDL_RWFromFile(path.c_str(), "rb");
    if (!src) { SDL_Log("falta %s en el APK", path.c_str()); continue; }
    FILE *dst = fopen((path + ".tmp").c_str(), "wb");
    size_t n;
    while (dst && (n = SDL_RWread(src, buf.data(), 1, buf.size())) > 0) fwrite(buf.data(), 1, n, dst);
    SDL_RWclose(src);
    if (dst) { fclose(dst); boost::filesystem::rename(path + ".tmp", path); }
  }
  std::ofstream("assets_version") << version;
}
#endif

// VK: TODO Update sqlite3
#include "libs/sqlite3/sqlite3.h"

#if defined(WIN32) && defined(__MINGW32__)
#undef main
#endif

using namespace blunted;

GraphicsSystem *graphicsSystem;
AudioSystem *audioSystem;

boost::shared_ptr<Scene2D> scene2D;
boost::shared_ptr<Scene3D> scene3D;

boost::shared_ptr<TaskSequence> graphicsSequence;
boost::shared_ptr<TaskSequence> gameSequence;

boost::shared_ptr<GameTask> gameTask;
boost::shared_ptr<MenuTask> menuTask;

boost::intrusive_ptr<Geometry> greenPilon;
boost::intrusive_ptr<Geometry> bluePilon;
boost::intrusive_ptr<Geometry> yellowPilon;
boost::intrusive_ptr<Geometry> redPilon;

boost::intrusive_ptr<Geometry> smallDebugCircle1;
boost::intrusive_ptr<Geometry> smallDebugCircle2;
boost::intrusive_ptr<Geometry> largeDebugCircle;

void SetGreenDebugPilon(const Vector3 &pos) { greenPilon->SetPosition(pos, false); }
void SetBlueDebugPilon(const Vector3 &pos) { bluePilon->SetPosition(pos, false); }
void SetYellowDebugPilon(const Vector3 &pos) { yellowPilon->SetPosition(pos, false); }
void SetRedDebugPilon(const Vector3 &pos) { redPilon->SetPosition(pos, false); }

void SetSmallDebugCircle1(const Vector3 &pos) { smallDebugCircle1->SetPosition(pos, false); }
void SetSmallDebugCircle2(const Vector3 &pos) { smallDebugCircle2->SetPosition(pos, false); }
void SetLargeDebugCircle(const Vector3 &pos) { largeDebugCircle->SetPosition(pos, false); }

boost::intrusive_ptr<Geometry> GetGreenDebugPilon() { return greenPilon; }
boost::intrusive_ptr<Geometry> GetBlueDebugPilon() { return bluePilon; }
boost::intrusive_ptr<Geometry> GetYellowDebugPilon() { return yellowPilon; }
boost::intrusive_ptr<Geometry> GetRedDebugPilon() { return redPilon; }

boost::intrusive_ptr<Geometry> GetSmallDebugCircle1() { return smallDebugCircle1; }
boost::intrusive_ptr<Geometry> GetSmallDebugCircle2() { return smallDebugCircle2; }
boost::intrusive_ptr<Geometry> GetLargeDebugCircle() { return largeDebugCircle; }

Database *db;

Properties *config;

boost::intrusive_ptr<Image2D> debugImage;
boost::intrusive_ptr<Image2D> debugOverlay;

std::vector<IHIDevice*> controllers;

bool superDebug = false;
e_DebugMode debugMode = e_DebugMode_Off;

std::string activeSaveDirectory;

std::string configFile = "football.config";
std::string GetConfigFilename() {
  return configFile;
}

boost::shared_ptr<Scene2D> GetScene2D() {
  return scene2D;
}

boost::shared_ptr<Scene3D> GetScene3D() {
  return scene3D;
}

GraphicsSystem *GetGraphicsSystem() {
  return graphicsSystem;
}

boost::shared_ptr<GameTask> GetGameTask() {
  return gameTask;
}

boost::shared_ptr<MenuTask> GetMenuTask() {
  return menuTask;
}

Database *GetDB() {
  return db;
}

bool IsReleaseVersion() {
  if (GetConfiguration()->GetBool("debug", false)) return false; else return true;
}

bool Verbose() {
  return !IsReleaseVersion();
}

bool UpdateNonImportableDB() {
  if (IsReleaseVersion()) return false;
  else return true;
}

Properties *GetConfiguration() {
  return config;
}

std::string GetActiveSaveDirectory() {
  return activeSaveDirectory;
}

void SetActiveSaveDirectory(const std::string &dir) {
  activeSaveDirectory = dir;
}

bool SuperDebug() {
  return superDebug;
}

e_DebugMode GetDebugMode() {
  return debugMode;
}

boost::intrusive_ptr<Image2D> GetDebugImage() {
  return debugImage;
}

boost::intrusive_ptr<Image2D> GetDebugOverlay() {
  return debugOverlay;
}

void GetDebugOverlayCoord(Match *match, const Vector3 &worldPos, int &x, int &y) {
  Vector3 proj = GetProjectedCoord(worldPos, match->GetCamera());
  int dud1, dud2;
  GetMenuTask()->GetWindowManager()->GetCoordinates(proj.coords[0], proj.coords[1], 1, 1, x, y, dud1, dud2);

  int contextW, contextH, bpp;
  GetScene2D()->GetContextSize(contextW, contextH, bpp);
  x = clamp(x, 0, contextW - 1);
  y = clamp(y, 0, contextH - 1);
}

int PredictFrameTimeToGo_ms(int frameCount) {
  int averageFrameTime_ms = GetGraphicsSystem()->GetAverageFrameTime_ms(frameCount);
  int timeSinceLastSwap_ms = GetGraphicsSystem()->GetTimeSinceLastSwap_ms();
  int timeToNextSwapPrediction_ms = averageFrameTime_ms - timeSinceLastSwap_ms;
  //printf("super prediction! %i - %i = %i\n", averageFrameTime_ms, timeSinceLastSwap_ms, timeToNextSwapPrediction_ms);
  timeToNextSwapPrediction_ms = clamp(timeToNextSwapPrediction_ms, 0, 1000);
  return timeToNextSwapPrediction_ms;
}

void InitDebugImage() {
  SDL_Surface *sdlSurface = CreateSDLSurface(200, 150);

  boost::intrusive_ptr < Resource <Surface> > resource = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch("debugimage", false, true);
  Surface *surface = resource->GetResource();

  surface->SetData(sdlSurface);

  debugImage = boost::static_pointer_cast<Image2D>(ObjectFactory::GetInstance().CreateObject("debugimage", e_ObjectType_Image2D));
  scene2D->CreateSystemObjects(debugImage);
  debugImage->SetImage(resource);

  int contextW, contextH, bpp; // context
  scene2D->GetContextSize(contextW, contextH, bpp);
  debugImage->SetPosition(contextW - 210, contextH - 160);

  scene2D->AddObject(debugImage);

  debugImage->DrawRectangle(0, 0, 200, 150, Vector3(40, 20, 20), 100);
  debugImage->OnChange();
}

void InitDebugOverlay() {
  int contextW, contextH, bpp; // context
  scene2D->GetContextSize(contextW, contextH, bpp);

  SDL_Surface *sdlSurface = CreateSDLSurface(contextW, contextH);

  boost::intrusive_ptr < Resource <Surface> > resource = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch("debugoverlay", false, true);
  Surface *surface = resource->GetResource();

  surface->SetData(sdlSurface);

  debugOverlay = boost::static_pointer_cast<Image2D>(ObjectFactory::GetInstance().CreateObject("debugoverlay", e_ObjectType_Image2D));
  scene2D->CreateSystemObjects(debugOverlay);
  debugOverlay->SetImage(resource);

  debugOverlay->SetPosition(0, 0);

  scene2D->AddObject(debugOverlay);

  debugOverlay->DrawRectangle(0, 0, contextW, contextH, Vector3(0, 0, 0), 0);
  debugOverlay->OnChange();
}

const std::vector<IHIDevice*> &GetControllers() {
  return controllers;
}

// un mando enchufado con el juego abierto: UserEventManager ya le dio casillero, acá se suma a la lista de controles
// (solo se agregan, nunca se sacan: uno desenchufado conserva su lugar y lo recupera al volver)
void SyncGamepads() {
  while ((int)controllers.size() - 1 < UserEventManager::GetInstance().GetJoystickCount()) {
    HIDGamepad *gamepad = new HIDGamepad(controllers.size() - 1);
    controllers.push_back(gamepad);
    Log(e_Notice, "main", "mando", "nuevo control: " + gamepad->GetIdentifier());
  }
}

class ThreadHudThread : public Thread {
  public:
    ThreadHudThread() {
      hud = new ThreadHud(GetScene2D());
    }
    virtual ~ThreadHudThread() {
      delete hud;
    }

    virtual void operator()() {
      bool quit = false;
      while (!quit) {

        SetState(e_ThreadState_Busy);

        bool isMessage = false;
        boost::intrusive_ptr<Command> message = boost::intrusive_ptr<Command>();
        message = messageQueue.GetMessage(isMessage);
        if (isMessage) {
          if (!message->Handle(this)) quit = true;
          message.reset();
        }

        hud->Execute();

        SetState(e_ThreadState_Idle);

        boost::this_thread::yield();
      }
    }

  protected:
    ThreadHud *hud;

};


#ifdef WIN32
// si el juego se cae, deja crash.txt con la dirección del fallo y las direcciones del exe que hay en la pila
// (relativas al inicio del exe: se buscan en ManagerCreadores.map)
static LONG WINAPI CrashLog(EXCEPTION_POINTERS *e) {
  FILE *f = fopen("crash.txt", "w");
  if (!f) return EXCEPTION_CONTINUE_SEARCH;
  HMODULE exe = GetModuleHandle(NULL);
  unsigned long base = (unsigned long)exe;
  IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)exe)->e_lfanew);
  unsigned long end = base + nt->OptionalHeader.SizeOfImage;
  unsigned long pc = (unsigned long)e->ExceptionRecord->ExceptionAddress;
  fprintf(f, "codigo %08lx  direccion %08lx (exe+%08lx)  hilo %lu\n", (unsigned long)e->ExceptionRecord->ExceptionCode, pc, pc - base, GetCurrentThreadId());
#ifdef _M_IX86
  unsigned long *sp = (unsigned long*)e->ContextRecord->Esp;
  MEMORY_BASIC_INFORMATION mbi;
  if (VirtualQuery(sp, &mbi, sizeof(mbi))) {
    unsigned long *top = (unsigned long*)((char*)mbi.BaseAddress + mbi.RegionSize);
    for (int n = 0; sp < top && n < 40; sp++) if (*sp > base + 0x1000 && *sp < end) { fprintf(f, "pila exe+%08lx\n", *sp - base); n++; }
  }
#endif
  fclose(f);
  CopyFileA("log.txt", "crash_log.txt", FALSE); // log.txt se pisa al volver a abrir el juego: queda lo que pasó justo antes del cierre
  return EXCEPTION_CONTINUE_SEARCH;
}
#endif

int main(int argc, char** argv) {

#ifdef WIN32
  SetUnhandledExceptionFilter(CrashLog);
  // excepción de C++ sin atrapar (p. ej. std::bad_alloc al quedarse sin memoria): no pasa por CrashLog, terminaba sin dejar rastro
  std::set_terminate([] {
    std::string what = "sin excepción";
    try { if (std::current_exception()) std::rethrow_exception(std::current_exception()); }
    catch (const std::exception &e) { what = std::string(typeid(e).name()) + ": " + e.what(); } catch (...) { what = "excepción desconocida"; }
    if (FILE *f = fopen("crash.txt", "w")) { fprintf(f, "terminate: %s\n", what.c_str()); fclose(f); }
    CopyFileA("log.txt", "crash_log.txt", FALSE);
    abort();
  });
#endif

#ifdef __ANDROID__
  ExtractAssets();
#else
  // si lo abre ManagerCreadores_Final, el directorio de trabajo no es el del juego: las rutas son relativas al exe
  boost::filesystem::path exeDir = boost::filesystem::system_complete(argv[0]).parent_path();
  if (boost::filesystem::exists(exeDir / "databases")) boost::filesystem::current_path(exeDir);
#endif

  config = new Properties();
  if (argc > 1 && argv[1][0] != '-') configFile = argv[1];
  MatchBridge::ParseArgs(argc, argv);
  config->LoadFile(configFile.c_str());

  // v1.3: partido más fluido y teclado con la cruz del mando. Sólo cambia lo que sigue con el valor de fábrica anterior.
  if (config->GetInt("ajustes_version", 0) < 13) {
    struct { const char *key; float old, now; } gp[] = {
      { "gameplay_agilityfactor", 0.5f, _default_AgilityFactor }, { "gameplay_accelerationfactor", 0.5f, _default_AccelerationFactor },
      { "gameplay_shortpass_autodirection", 0.4f, _default_ShortPass_AutoDirection }, { "gameplay_shortpass_autopower", 0.45f, _default_ShortPass_AutoPower },
      { "gameplay_throughpass_autodirection", 0.2f, _default_ThroughPass_AutoDirection }, { "gameplay_throughpass_autopower", 0.4f, _default_ThroughPass_AutoPower },
      { "gameplay_highpass_autodirection", 0.2f, _default_HighPass_AutoDirection }, { "gameplay_highpass_autopower", 0.3f, _default_HighPass_AutoPower },
      { "gameplay_shot_autodirection", 0.2f, _default_Shot_AutoDirection } };
    for (auto &g : gp) if (fabs(config->GetReal(g.key, g.old) - g.old) < 0.001f) config->Set(g.key, (real)g.now);
    for (int f : { 5, 9 }) { // pase alto/barrida en A y tiro/presión de equipo en D -> al revés, como B y X del mando
      std::string a = "input_keyboard_" + int_to_str(f), d = "input_keyboard_" + int_to_str(f + 2);
      if (config->GetInt(a.c_str(), SDLK_a) == SDLK_a && config->GetInt(d.c_str(), SDLK_d) == SDLK_d) { config->SetInt(a.c_str(), SDLK_d); config->SetInt(d.c_str(), SDLK_a); }
    }
    config->SetInt("ajustes_version", 13);
    config->SaveFile(configFile);
  }

  // sin esto, con la escala de Windows en 125% el juego recibe una resolución achicada y Windows lo estira (borroso)
#ifdef WIN32
  SetProcessDPIAware();
#endif
#ifdef __ANDROID__
  config->SetBool("context_fullscreen", true);
  // versión lite: gráficos de celular la primera vez (después se cambian en Ajustes). 3D al 75% de la pantalla, sombras
  // chicas y sin oclusión ambiental: rinde más y calienta menos el teléfono
  if (!config->Exists("movil_lite")) {
    config->SetBool("movil_lite", true);
    config->SetInt("graphics_quality", 5); // 5 = personalizada (claves gfx_*)
    config->Set("gfx_render_scale", (real)0.75f);
    config->SetInt("gfx_shadow_size", 1024);
    config->SetInt("gfx_shadow_samples", 1);
    config->SetBool("gfx_ssao", false);
    config->SetInt("gfx_pitch_size", 2048);
    config->Set("gfx_anisotropy", (real)4.0f);
  }
#endif
  // la resolución del monitor la primera vez (recién instalado) y, en pantalla completa, nunca menos que la del monitor:
  // con la de la laptop guardada y jugando en un monitor más grande, la imagen se estiraba y se veía pixelada
  bool fullscreen = config->GetBool("context_fullscreen", false);
  if (!config->Exists("context_x") || fullscreen) {
    SDL_DisplayMode desktop;
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) == 0 && SDL_GetDesktopDisplayMode(0, &desktop) == 0 &&
        (!config->Exists("context_x") || config->GetInt("context_x", 0) < desktop.w || config->GetInt("context_y", 0) < desktop.h)) {
      config->SetInt("context_x", desktop.w);
      config->SetInt("context_y", desktop.h);
    }
  }

  Initialize(*config);

  srand(time(NULL));
  rand(); // mingw32? buggy compiler? first value seems bogus
  randomseed(); // for the boost random
  fastrandomseed();

  int timeStep_ms = config->GetInt("physics_frametime_ms", 10);


  // database

  db = new Database();
  bool dbSuccess = db->Load("databases/default/database.sqlite");
  if (!dbSuccess) Log(e_FatalError, "main", "()", "Could not open database");
  if (MatchBridge::Active() && !MatchBridge::Load()) Log(e_FatalError, "main", "()", "MatchInput no válido (ver el log)");


  // initialize systems

  SystemManager *systemManager = SystemManager::GetInstancePtr();

  graphicsSystem = new GraphicsSystem();
  bool returnvalue = systemManager->RegisterSystem("GraphicsSystem", graphicsSystem);
  if (!returnvalue) Log(e_FatalError, "football", "main", "Could not register GraphicsSystem");

  audioSystem = new AudioSystem();
  returnvalue = systemManager->RegisterSystem("AudioSystem", audioSystem);
  if (!returnvalue) Log(e_FatalError, "football", "main", "Could not register AudioSystem");

  // todo: let systemmanager init systems?
  graphicsSystem->Initialize(*config);
  audioSystem->Initialize(*config);


  // init scenes

  scene2D = boost::shared_ptr<Scene2D>(new Scene2D("scene2D", *config));
  SceneManager::GetInstance().RegisterScene(scene2D);

  scene3D = boost::shared_ptr<Scene3D>(new Scene3D("scene3D"));
  SceneManager::GetInstance().RegisterScene(scene3D);

  if (SuperDebug()) InitDebugImage();
  if (GetDebugMode() == e_DebugMode_AI) InitDebugOverlay();

  ThreadHudThread *threadHudThread = 0;
  if (!IsReleaseVersion() && 1 == 2) {
    threadHudThread = new ThreadHudThread();
    threadHudThread->Run();
  } else {
    threadHudThread = 0;
  }


  // debug pilons

  boost::intrusive_ptr < Resource<GeometryData> > geometry = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch("media/objects/helpers/green.ase", true);
  greenPilon = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("greenPilon", e_ObjectType_Geometry));
  scene3D->CreateSystemObjects(greenPilon);
  greenPilon->SetGeometryData(geometry);
  greenPilon->SetLocalMode(e_LocalMode_Absolute);
  greenPilon->SetPosition(Vector3(0, 0, -10));
  //greenPilon->Disable();

  geometry = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch("media/objects/helpers/blue.ase", true);
  bluePilon = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("bluePilon", e_ObjectType_Geometry));
  scene3D->CreateSystemObjects(bluePilon);
  bluePilon->SetGeometryData(geometry);
  bluePilon->SetLocalMode(e_LocalMode_Absolute);
  bluePilon->SetPosition(Vector3(0, 0, -10));
  //bluePilon->Disable();

  geometry = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch("media/objects/helpers/yellow.ase", true);
  yellowPilon = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("yellowPilon", e_ObjectType_Geometry));
  scene3D->CreateSystemObjects(yellowPilon);
  yellowPilon->SetGeometryData(geometry);
  yellowPilon->SetLocalMode(e_LocalMode_Absolute);
  yellowPilon->SetPosition(Vector3(0, 0, -10));
  //yellowPilon->Disable();

  geometry = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch("media/objects/helpers/red.ase", true);
  redPilon = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("redPilon", e_ObjectType_Geometry));
  scene3D->CreateSystemObjects(redPilon);
  redPilon->SetGeometryData(geometry);
  redPilon->SetLocalMode(e_LocalMode_Absolute);
  redPilon->SetPosition(Vector3(0, 0, -10));
  //redPilon->Disable();

  geometry = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch("media/objects/helpers/smalldebugcircle.ase", true);
  smallDebugCircle1 = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("smallDebugCircle1", e_ObjectType_Geometry));
  scene3D->CreateSystemObjects(smallDebugCircle1);
  smallDebugCircle1->SetGeometryData(geometry);
  smallDebugCircle1->SetLocalMode(e_LocalMode_Absolute);
  smallDebugCircle1->SetPosition(Vector3(0, 0, -10));
//  smallDebugCircle1->Disable();

  geometry = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch("media/objects/helpers/smalldebugcircle.ase", true);
  smallDebugCircle2 = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("smallDebugCircle2", e_ObjectType_Geometry));
  scene3D->CreateSystemObjects(smallDebugCircle2);
  smallDebugCircle2->SetGeometryData(geometry);
  smallDebugCircle2->SetLocalMode(e_LocalMode_Absolute);
  smallDebugCircle2->SetPosition(Vector3(0, 0, -10));
//  smallDebugCircle2->Disable();

  geometry = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch("media/objects/helpers/largedebugcircle.ase", true);
  largeDebugCircle = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("largeDebugCircle", e_ObjectType_Geometry));
  scene3D->CreateSystemObjects(largeDebugCircle);
  largeDebugCircle->SetGeometryData(geometry);
  largeDebugCircle->SetLocalMode(e_LocalMode_Absolute);
  largeDebugCircle->SetPosition(Vector3(0, 0, -10));
//  largeDebugCircle->Disable();

  geometry.reset();


  // controllers

  controllers.reserve(1 + _JOYSTICK_MAX); // los mandos nuevos se agregan desde el menú mientras otros hilos leen la lista: que no se mueva
  HIDKeyboard *keyboard = new HIDKeyboard();
  controllers.push_back(keyboard);
  SyncGamepads();


  // sequences

  boost::mutex graphicsGameMutex; // todo: this mutex seems necessary for visual fluency, doesn't this imply that i'm setting positional stuff during something else than gametask put? (or reading during something else than graphics get)

  gameTask = boost::shared_ptr<GameTask>(new GameTask());

  // TTF_Font *defaultFont = TTF_OpenFont("media/fonts/archivonarrow/ArchivoNarrow-Regular.ttf", 28);
  // TTF_Font *defaultOutlineFont = TTF_OpenFont("media/fonts/archivonarrow/ArchivoNarrow-Regular.ttf", 28);
  // menús con la fuente de Final (Bahnschrift, de Windows); si falta, Segoe UI y luego la de siempre
  // la letra se dibuja al tamaño de la pantalla (32 px en 1080p, 64 en 4K): estirada desde 32 se veía borrosa en monitores grandes
  int uiH = config->GetInt("context_y", 1080);
  SDL_DisplayMode uiMode;
  if (SDL_GetDesktopDisplayMode(0, &uiMode) == 0) uiH = std::max(uiH, uiMode.h);
  int fontPx = std::min(std::max(uiH * 32 / 1080, 32), 80);
  float uiAspect = 5.0f / 4.0f;
#ifdef __ANDROID__
  fontPx = 56; // en el celular los textos van más grandes: con 32 px se veían borrosos
  { int cw, ch, bpp; GetScene2D()->GetContextSize(cw, ch, bpp); if (ch > 0 && cw > ch) uiAspect = (float)cw / ch; } // el menú usa todo el ancho de la pantalla
#endif
  std::string fontfilename = config->Get("ui_font_filename", "C:/Windows/Fonts/bahnschrift.ttf");
  TTF_Font *defaultFont = TTF_OpenFont(fontfilename.c_str(), fontPx);
  if (!defaultFont) defaultFont = TTF_OpenFont((fontfilename = "C:/Windows/Fonts/segoeuib.ttf").c_str(), fontPx);
  if (!defaultFont) defaultFont = TTF_OpenFont((fontfilename = config->Get("font_filename", "media/fonts/alegreya/AlegreyaSansSC-ExtraBold.ttf")).c_str(), fontPx);
  if (!defaultFont) Log(e_FatalError, "football", "main", "Could not load font " + fontfilename);
  TTF_Font *defaultOutlineFont = TTF_OpenFont(fontfilename.c_str(), fontPx);
  TTF_SetFontOutline(defaultOutlineFont, std::max(2, fontPx / 16));
  menuTask = boost::shared_ptr<MenuTask>(new MenuTask(uiAspect, 0, defaultFont, defaultOutlineFont));
  if (controllers.size() > 1) menuTask->SetEventJoyButtons(static_cast<HIDGamepad*>(controllers.at(1))->GetControllerMapping(e_ControllerButton_A), static_cast<HIDGamepad*>(controllers.at(1))->GetControllerMapping(e_ControllerButton_B));


  gameSequence = boost::shared_ptr<TaskSequence>(new TaskSequence("game", timeStep_ms, false));

  // note: the whole locking stuff is now happening from within some of the code, iirc, 't is all very ugly and unclear. sorry

  //gameSequence->AddLockEntry(graphicsGameMutex, e_LockAction_Lock);   // ---------- lock -----

  gameSequence->AddUserTaskEntry(menuTask, e_TaskPhase_Get);
  gameSequence->AddUserTaskEntry(menuTask, e_TaskPhase_Process);
  gameSequence->AddUserTaskEntry(menuTask, e_TaskPhase_Put);

  //gameSequence->AddLockEntry(graphicsGameMutex, e_LockAction_Unlock); // ---------- unlock ---

  gameSequence->AddUserTaskEntry(gameTask, e_TaskPhase_Get);
  gameSequence->AddUserTaskEntry(gameTask, e_TaskPhase_Process);

//  gameSequence->AddLockEntry(graphicsGameMutex, e_LockAction_Unlock); // ---------- unlock ---

  GetScheduler()->RegisterTaskSequence(gameSequence);



  graphicsSequence = boost::shared_ptr<TaskSequence>(new TaskSequence("graphics", config->GetInt("graphics3d_frametime_ms", 0), true));

  graphicsSequence->AddUserTaskEntry(gameTask, e_TaskPhase_Put);

  //graphicsSequence->AddLockEntry(graphicsGameMutex, e_LockAction_Lock);   // ---------- lock -----

  graphicsSequence->AddSystemTaskEntry(graphicsSystem, e_TaskPhase_Get);

  //graphicsSequence->AddLockEntry(graphicsGameMutex, e_LockAction_Unlock); // ---------- unlock ---

  graphicsSequence->AddSystemTaskEntry(graphicsSystem, e_TaskPhase_Process);
  graphicsSequence->AddSystemTaskEntry(graphicsSystem, e_TaskPhase_Put);

  GetScheduler()->RegisterTaskSequence(graphicsSequence);


  // fire!

  Run();


  // exit

  if (SuperDebug()) scene2D->DeleteObject(debugImage);
  if (GetDebugMode() == e_DebugMode_AI) scene2D->DeleteObject(debugOverlay);

  gameTask.reset();
  menuTask.reset();

  gameSequence.reset();
  graphicsSequence.reset();

  greenPilon->Exit();
  greenPilon.reset();
  bluePilon->Exit();
  bluePilon.reset();
  yellowPilon->Exit();
  yellowPilon.reset();
  redPilon->Exit();
  redPilon.reset();
  smallDebugCircle1->Exit();
  smallDebugCircle1.reset();
  Aim::Shutdown();
  smallDebugCircle2->Exit();
  smallDebugCircle2.reset();
  largeDebugCircle->Exit();
  largeDebugCircle.reset();

  if (threadHudThread) {
    boost::intrusive_ptr<Message_Shutdown> shutdownMessage = new Message_Shutdown();
    threadHudThread->messageQueue.PushMessage(shutdownMessage);
    threadHudThread->Join();
    delete threadHudThread;
    shutdownMessage.reset();
  }

  scene2D.reset();
  scene3D.reset();

  for (unsigned int i = 0; i < controllers.size(); i++) {
    delete controllers.at(i);
  }
  controllers.clear();

  TTF_CloseFont(defaultFont); // todo: better timed closefont?
  TTF_CloseFont(defaultOutlineFont); // todo: better timed closefont?

  delete db;
  delete config;

  Exit();

  return 0;
}

