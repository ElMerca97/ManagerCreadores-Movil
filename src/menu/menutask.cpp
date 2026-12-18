// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "menutask.hpp"
void BenchPanelToggle2D(); // menu/gameplan.cpp
void ShowFoulCard(int, int, bool); // menu/ingame/scoreboard.cpp

#include "../onthepitch/match.hpp"
#include "../hid/keyboard.hpp"

#include "pagefactory.hpp"
#include "career.hpp"
#include "matchbridge.hpp"
#include "../lang.hpp"

#include "mainmenu.hpp"
#include "playerpreview.hpp"
#include "../onthepitch/drill.hpp"
#include "../onthepitch/aim.hpp"
#include "../onthepitch/goalcard.hpp"
#include "../onthepitch/team.hpp"
#include "../onthepitch/ball.hpp"
#include "../onthepitch/officials.hpp"
#include "../onthepitch/player/playerofficial.hpp"
#include "../onthepitch/player/player.hpp"
#include "../data/playerdata.hpp"
#include <cmath>
#include "ingame/ingame.hpp"
#include "ingame/replaymenu.hpp"
#include "ingame/phasemenu.hpp"
#include "ingame/gameover.hpp"

#include "gametask.hpp"

#include "main.hpp"

#include "framework/scheduler.hpp"
#include "managers/resourcemanagerpool.hpp"

#include "managers/usereventmanager.hpp"
#include "managers/environmentmanager.hpp"
#include <fstream>
#include <boost/thread/mutex.hpp>
#include "legend.hpp"

extern boost::mutex creadoresShotMutex; // systems/graphics/rendering/opengl_renderer3d.cpp
extern std::string creadoresShotPath;

using namespace blunted;
extern int forcedCpuShotType; // onthepitch/player/humanoid/humanoid_utils.cpp: orden de prueba "tirocpu"
void SetScriptCamera(const Vector3 &eye, const Vector3 &look, float fov); // match.cpp: cámara fija para las fotos de los guiones

void SetActiveController(int side, bool keyboard) {
  bool keyboardActive = true;
  const std::vector<SideSelection> sides = GetMenuTask()->GetControllerSetup();
  int menuControllerID = -1;
  for (unsigned int i = 0; i < sides.size(); i++) {
    if (sides.at(i).side == side) {
      if (GetControllers().at(sides.at(i).controllerID)->GetDeviceType() == e_HIDeviceType_Gamepad) {
        menuControllerID = static_cast<HIDGamepad*>(GetControllers().at(sides.at(i).controllerID))->GetGamepadID();
        keyboardActive = false;
      }
      break;
    }
    if (i == sides.size() - 1) menuControllerID = 0; // AI opponent, so allow choosing their team with controller
  }

  GetMenuTask()->SetActiveJoystickID(menuControllerID);
  if (keyboard) {
    if (keyboardActive) {
      GetMenuTask()->EnableKeyboard();
    } else {
      GetMenuTask()->DisableKeyboard();
    }
  } else {
    GetMenuTask()->EnableKeyboard();
  }
}

MenuTask::MenuTask(float aspectRatio, float margin, TTF_Font *defaultFont, TTF_Font *defaultOutlineFont) : Gui2Task(GetScene2D(), aspectRatio, margin) {

  Gui2Style *style = windowManager->GetStyle();

  style->SetFont(e_TextType_Default, defaultFont);
  style->SetFont(e_TextType_DefaultOutline, defaultOutlineFont);
  style->SetFont(e_TextType_Caption, defaultFont);
  style->SetFont(e_TextType_Title, defaultFont);
  style->SetFont(e_TextType_ToolTip, defaultFont);

/* previous colorset
  style->SetColor(e_DecorationType_Dark1, Vector3(0, 0, 0));
  style->SetColor(e_DecorationType_Dark2, Vector3(63, 63, 63));
  style->SetColor(e_DecorationType_Bright1, Vector3(240, 255, 210));
  style->SetColor(e_DecorationType_Bright2, Vector3(214, 194, 154));
  style->SetColor(e_DecorationType_Toggled, Vector3(255, 20, 70));
*/

  // huisstijl:
  // blauw: 0, 100, 220
  // orange: 240, 100, 0
  // paleta de ManagerCreadores_Final (scripts/ui/UITheme.gd): fondo, texto apagado, texto, oro, oro oscuro
  style->SetColor(e_DecorationType_Dark1, Vector3(10, 11, 15));
  style->SetColor(e_DecorationType_Dark2, Vector3(102, 109, 122));
  style->SetColor(e_DecorationType_Bright1, Vector3(244, 245, 247));
  style->SetColor(e_DecorationType_Bright2, Vector3(212, 167, 58));
  style->SetColor(e_DecorationType_Toggled, Vector3(125, 95, 28));

  windowManager->SetTimeStep_ms(10);

  Gui2Root *root = windowManager->GetRoot();
  root->Show();

  PageFactory *pageFactory = new PageFactory();
  windowManager->SetPageFactory(pageFactory);

  if (!QuickStart()) {

    queuedFixture->team1KitNum = 1;
    queuedFixture->team2KitNum = 2;

    menuAction = e_MenuAction_Menu;

  } else {

    int size = GetControllers().size();
    for (int i = 0; i < size; i++) {
      SideSelection side;
      side.controllerID = i;
      if ((size > 1 && i == 1) || (size == 1 && i == 0)) {
        side.side = -1;
      } else {
        side.side = 0;
      }
      queuedFixture->sides.push_back(side);
    }

    // 1 == ajax
    // 2 == arsenal
    // 3 == barcelona
    // 4 == bayern
    // 5 == borussia
    // 6 == man utd
    // 7 == psv
    // 8 == real madrid
    queuedFixture->teamID1 = "3";
    queuedFixture->teamID2 = "8";
    queuedFixture->team1KitNum = 2;
    queuedFixture->team2KitNum = 2;

    menuAction = e_MenuAction_Menu;

  }

}

MenuTask::~MenuTask() {
  if (Verbose()) printf("exiting menutask.. ");

  delete windowManager->GetPageFactory();

  if (Verbose()) printf("done\n");
}

extern bool forceHalftimePage; // ingame/gamepage.cpp

// Modo guion para probar sin nadie delante: CREADORES_SCRIPT=<archivo>, una orden por línea:
//   wait <ms> · key <tecla SDL: Return, Escape, Down, F2, 3...> · down/up <tecla> · type <texto> · shot <ruta.bmp> · log <texto> · quit
//   girar <grados|libre> · kit <0|1|2> (vista previa del editor) · drill <0 penales|1 tiros libres|2 córners> (antes de empezar el partido)
// Las teclas entran como si se pulsaran (aunque la ventana no tenga el foco) y las capturas salen del propio render.
namespace {
  struct Script {
    std::vector<std::string> lines;
    size_t next = 0;
    unsigned long waitUntil = 0;
    unsigned long cardUntil = 0; // esperarcarta: hasta que salga la carta del gol o se acabe el plazo
    SDL_Keycode held = 0;
    bool loaded = false;
  } script;

  void ScriptKey(SDL_Keycode key, bool down) {
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.keysym.sym = key;
    UserEventManager::GetInstance().InputSDLEvent(e);
  }

  void RunScript() {
    if (!script.loaded) {
      script.loaded = true;
      const char *path = getenv("CREADORES_SCRIPT");
      if (!path) return;
      std::ifstream f(path);
      for (std::string line; std::getline(f, line);) if (!line.empty() && line[0] != '#') script.lines.push_back(line);
      Log(e_Notice, "script", "load", std::string(path) + ": " + int_to_str(script.lines.size()) + " órdenes");
    }
    unsigned long now = EnvironmentManager::GetInstance().GetTime_ms();
    if (now < script.waitUntil) return;
    if (script.cardUntil) { if (now < script.cardUntil && !GoalCard::Showing()) return; script.cardUntil = 0; }
    if (script.held) { ScriptKey(script.held, false); script.held = 0; script.waitUntil = now + 150; return; } // soltar y dejar un respiro
    if (script.next >= script.lines.size()) return;
    std::string line = script.lines[script.next++];
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    size_t space = line.find(' ');
    std::string cmd = line.substr(0, space), arg = space == std::string::npos ? "" : line.substr(space + 1);
    if (cmd == "wait") script.waitUntil = now + atoi(arg.c_str());
    else if (cmd == "vista2d") { ::BenchPanelToggle2D(); } // menu/gameplan.cpp
    else if (cmd == "esperarcarta") script.cardUntil = now + atoi(arg.c_str()); // esperarcarta <ms máx>
    else if (cmd == "key") {
      SDL_Keycode key = SDL_GetKeyFromName(arg.c_str());
      if (key == SDLK_UNKNOWN) { Log(e_Warning, "script", "key", "tecla desconocida: " + arg); return; }
      ScriptKey(key, true); script.held = key; script.waitUntil = now + 120; // sostenida unos fotogramas para que el menú la vea
    } else if (cmd == "down" || cmd == "up") { // mantener una tecla (carga del tiro): down d · wait 600 · up d
      SDL_Keycode key = SDL_GetKeyFromName(arg.c_str());
      if (key != SDLK_UNKNOWN) ScriptKey(key, cmd == "down");
    } else if (cmd == "type") {
      // una letra por vuelta: se reinyecta como "key" para cada carácter
      std::vector<std::string> keys;
      for (char c : arg) keys.push_back(c == ' ' ? "key Space" : std::string("key ") + c);
      script.lines.insert(script.lines.begin() + script.next, keys.begin(), keys.end());
    } else if (cmd == "shot") {
      creadoresShotMutex.lock(); creadoresShotPath = arg; creadoresShotMutex.unlock();
      script.waitUntil = now + 300;
    } else if (cmd == "girar") PlayerPreview::fixedSpinDeg = arg == "libre" ? NAN : (float)atof(arg.c_str());
    else if (cmd == "kit") PlayerPreview::forcedKit = atoi(arg.c_str());
    else if (cmd == "acercar") PlayerPreview::closeUpMeters = (float)atof(arg.c_str());
    else if (cmd == "camara") { // camara ojo_x ojo_y ojo_z mira_x mira_y mira_z fov (fov 0: la cámara normal)
      float v[7] = { 0 };
      sscanf(arg.c_str(), "%f %f %f %f %f %f %f", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6);
      SetScriptCamera(Vector3(v[0], v[1], v[2]), Vector3(v[3], v[4], v[5]), v[6]);
    }
    else if (cmd == "drill") Drill::Start((Drill::Kind)atoi(arg.c_str()));
    else if (cmd == "tirocpu") forcedCpuShotType = atoi(arg.c_str()); // tirocpu 2: la CPU tira colocado (humanoid_utils.cpp)
    else if (cmd == "golcarta" && GetGameTask()->GetMatch()) { // golcarta <0|1>: la carta 3D del gol de un jugador de ese equipo, sin esperar un gol
      Match *m = GetGameTask()->GetMatch();
      std::vector<Player*> players;
      m->GetTeam(atoi(arg.c_str()) & 1)->GetActivePlayers(players);
      if (!players.empty()) { GoalCard::Scored(players.back()->GetPlayerData()->GetDatabaseID(), atoi(arg.c_str()) & 1); GoalCard::Kickoff(m); }
    }
    else if (cmd == "golforzado" && GetGameTask()->GetMatch()) { // golforzado <0|1>: gol de su último jugador activo (prueba de la selfie del hat-trick)
      Match *m = GetGameTask()->GetMatch();
      int t = atoi(arg.c_str()) & 1;
      if (arg.compare(0, 2, "dt") == 0 && m->GetOfficials()->GetManager()) t = m->GetOfficials()->GetManager()->GetTeamIndex(); // el equipo del DT (carrera)
      int cap = arg.size() > 3 ? atoi(arg.c_str() + 3) : 99; // "dt 3": no pasar de 3 goles (se puede repetir la orden hasta que entre)
      std::vector<Player*> players;
      m->GetTeam(t)->GetActivePlayers(players);
      if (!players.empty() && m->IsInPlay() && m->GetScore(t) < cap) {
        float side = m->GetTeam(1 - t)->GetSide();
        m->GetTeam(t)->SetLastTouchPlayer(players.back());
        m->GetBall()->SetPosition(Vector3(side * (pitchHalfW - 0.4f), 0, 0.5f));
        m->GetBall()->SetMomentum(Vector3(side * 20.0f, 0, 0));
      }
    }
    else if (cmd == "cartel" && GetGameTask()->GetMatch()) { // cartel <0|1>[r]: el cartel de tarjeta de un jugador de ese equipo (amarilla, o roja con r)
      Match *m = GetGameTask()->GetMatch();
      int t = atoi(arg.c_str()) & 1;
      std::vector<Player*> players;
      m->GetTeam(t)->GetActivePlayers(players);

      if (!players.empty()) ::ShowFoulCard(players.front()->GetPlayerData()->GetDatabaseID(), m->GetTeam(t)->GetSide(), arg.find('r') != std::string::npos);
    }
    else if (cmd == "simular") { // simular N fechas de la carrera abierta (la pantalla se actualiza al volver a ella)
      for (int i = atoi(arg.c_str()); i > 0 && Career::IsActive() && !Career::SeasonOver(); i--) Career::SimulateMatchday();
    }
    else if (cmd == "temporada" && Career::IsActive()) Career::NewSeason();
    else if (cmd == "entretiempo") forceHalftimePage = true; // ingame/gamepage.cpp
    else if (cmd == "f11") GetConfiguration()->Set("match_format", 11); // las opciones del partido arrancan en Fútbol 11
    else if (cmd == "log") Log(e_Notice, "script", "log", arg);
    else if (cmd == "quit") EnvironmentManager::GetInstance().SignalQuit();
    else Log(e_Warning, "script", "run", "orden desconocida: " + line);
  }
}

void MenuTask::ProcessPhase() {

  Gui2Task::ProcessPhase();
#ifdef __ANDROID__
  { // controles táctiles: solo con el partido andando y una persona manejando un equipo; ataque o defensa según quién tocó la pelota último
    // si el pase al 3D tiene el partido tomado, queda lo que había (antes se mostraba 0 y los controles no aparecían)
    if (GetGameTask()->matchLifetimeMutex.try_lock()) {
      int mode = 0;
      Match *m = GetGameTask()->GetMatch();
      int userTeam = -1;
      for (const SideSelection &s : GetControllerSetup()) if (s.side != 0) userTeam = s.side < 0 ? 0 : 1;
      if (m && userTeam >= 0 && !m->GetPause()) mode = m->GetLastTouchTeamID() == 1 - userTeam ? 2 : 1;
      // botón EFECTO: 8 = tiro libre con aro (se puede prender el modo efecto), 16 = ya prendido
      if (mode == 1 && Aim::Active() && Aim::FreeKick() && !Aim::Ground()) mode |= Aim::SpinView() ? 24 : 8;
      else if (m && userTeam < 0) mode = 3; // desde el banco: sin controles, los botones de las esquinas suben (abajo están los recuadros)
      GetGameTask()->matchLifetimeMutex.unlock();
      SetTouchPadMode(mode);
    }
  }
#endif
  RunScript();
  SyncGamepads();

  if (menuAction == e_MenuAction_Menu) {

    windowManager->GetPagePath()->Clear();

    GetGameTask()->Action(e_GameTaskMessage_StopMatch);
    GetGameTask()->Action(e_GameTaskMessage_StartMenuScene);

    Properties properties;
    if (MatchBridge::Active()) {
      // modo partido (lo abre ManagerCreadores_Final): directo a la carga; al volver, el partido ya terminó o se abandonó
      if (MatchBridge::StartIfPending()) {
        windowManager->GetPageFactory()->CreatePage((int)e_PageID_LoadingMatch, properties, 0);
      } else {
        QuitGame();
      }
    } else if (Legend::IsActive()) {
      // Ser Leyenda: a la pantalla de la leyenda; si el partido se abandonó, no cuenta
      Legend::CancelMatch();
      windowManager->GetPageFactory()->CreatePage((int)e_PageID_Legend, properties, 0);
    } else if (Career::IsActive()) {
      // volver al centro de mando; si el partido se abandonó antes del final, no cuenta
      Career::CancelUserMatch();
      windowManager->GetPageFactory()->CreatePage((int)e_PageID_Career, properties, 0);
    } else if (!LanguageChosen()) {
      // primera vez: elegir idioma antes del menú
      properties.SetBool("firstrun", true);
      windowManager->GetPageFactory()->CreatePage((int)e_PageID_Language, properties, 0);
    } else if (!QuickStart()) {
      if (!IsReleaseVersion()) {
        windowManager->GetPageFactory()->CreatePage((int)e_PageID_MainMenu, properties, 0);
      } else {
        windowManager->GetPageFactory()->CreatePage((int)e_PageID_Intro, properties, 0);
      }
    } else {
      windowManager->GetPageFactory()->CreatePage((int)e_PageID_LoadingMatch, properties, 0);
    }

  } else if (menuAction == e_MenuAction_Game) {

    GetGameTask()->Action(e_GameTaskMessage_StopMenuScene);
    GetGameTask()->Action(e_GameTaskMessage_StartMatch);

  }

  menuAction = e_MenuAction_None;
}

bool MenuTask::QuickStart() {
  return !IsReleaseVersion() && EnvironmentManager::GetInstance().GetTime_ms() < 10000; // after 5 seconds, quickstart disabled (== after > 0 matches have been played)
}

void MenuTask::QuitGame() {
  EnvironmentManager::GetInstance().SignalQuit();
}

void MenuTask::ReleaseAllButtons() {
  // when going back to game, depress all buttons, so we don't go around doing passes we don't want
  for (int joyID = 0; joyID < UserEventManager::GetInstance().GetJoystickCount(); joyID++) {
    for (unsigned int buttonID = 0; buttonID < blunted::_JOYSTICK_MAXBUTTONS; buttonID++) {
      UserEventManager::GetInstance().SetJoyButtonState(joyID, buttonID, false);
    }
  }
  UserEventManager::GetInstance().SetKeyboardState(SDLK_ESCAPE, false);
}
