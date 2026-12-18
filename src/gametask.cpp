// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "gametask.hpp"

#include "main.hpp"

#include "framework/scheduler.hpp"
#include "managers/taskmanager.hpp"
#include "managers/resourcemanagerpool.hpp"

#include "blunted.hpp"
#include "lang.hpp"
#include "managers/usereventmanager.hpp"
#include "onthepitch/intro.hpp"
#include "menu/music.hpp"
#include "managers/environmentmanager.hpp"
#include <chrono>

// Velocidad del partido como en ManagerCreadores_Final (MatchConfig.SPEEDS, teclas 1-5): se procesan varios pasos
// de 10 ms del partido por cada paso real. La lee match.cpp para mostrarla en el marcador.
int creadoresSpeed = 1;
extern int creadoresPadSpeed, creadoresPadCamera, creadoresPadCameraReset; // del mando: stick derecho a los costados, R3 y L3 (UserEventManager)

void UploadFullbodyModel::Update() {
  for (unsigned int i = 0; i < geometryToUpload.size(); i++) {
    geometryToUpload.at(i)->OnUpdateGeometryData(false);
  }
}

GameTask::GameTask() {

  match = 0;
  menuScene = 0;

  // prohibits deletion of the scene before this object is dead
  scene3D = GetScene3D();
}

GameTask::~GameTask() {
  if (Verbose()) printf("exiting gametask.. ");
  Exit();
  if (Verbose()) printf("done\n");
}

void GameTask::Exit() {

  Action(e_GameTaskMessage_StopMatch);
  Action(e_GameTaskMessage_StopMenuScene);
  Music::Shutdown();

  ResourceManagerPool::GetInstance().CleanUp();

  scene3D.reset();
}

void GameTask::Action(e_GameTaskMessage message) {

  switch (message) {

    case e_GameTaskMessage_StartMatch:
      {
        if (Verbose()) printf("*gametaskmessage: starting match\n");

        GetGraphicsSystem()->getPhaseMutex.lock();
        MatchData *matchData = GetMenuTask()->GetMatchData();
        assert(matchData);
        Match *tmpMatch = new Match(matchData, GetControllers());

        matchLifetimeMutex.lock();
        matchPutBufferMutex.lock();
        assert(!match);
        match = tmpMatch;
        GetScheduler()->ResetTaskSequenceTime("game");
        matchPutBufferMutex.unlock();
        matchLifetimeMutex.unlock();
        GetGraphicsSystem()->getPhaseMutex.unlock();
      }
      break;

    case e_GameTaskMessage_StopMatch:
      if (Verbose()) printf("*gametaskmessage: stopping match\n");

      GetGraphicsSystem()->getPhaseMutex.lock();
      matchLifetimeMutex.lock();
      matchPutBufferMutex.lock();
      //assert(match);
      if (match) {
        match->Exit();
        delete match;
        match = 0;
      }
      SetMatchFormat(false); // los menús (planteles, pizarra) son de F8
      matchPutBufferMutex.unlock();
      matchLifetimeMutex.unlock();
      GetGraphicsSystem()->getPhaseMutex.unlock();
      break;

    case e_GameTaskMessage_StartMenuScene:
      if (Verbose()) printf("*gametaskmessage: starting menu scene\n");

      GetGraphicsSystem()->getPhaseMutex.lock();
      menuSceneLifetimeMutex.lock();
      assert(!menuScene);
      menuScene = new MenuScene();
      GetScheduler()->ResetTaskSequenceTime("game");
      menuSceneLifetimeMutex.unlock();
      GetGraphicsSystem()->getPhaseMutex.unlock();
      break;

    case e_GameTaskMessage_StopMenuScene:
      if (Verbose()) printf("*gametaskmessage: stopping menu scene\n");

      GetGraphicsSystem()->getPhaseMutex.lock();
      menuSceneLifetimeMutex.lock();
      //assert(menuScene);
      if (menuScene) {
        delete menuScene;
        menuScene = 0;
      }
      menuSceneLifetimeMutex.unlock();
      GetGraphicsSystem()->getPhaseMutex.unlock();
      break;

    default:
      break;

  }
}

void GameTask::GetPhase() {

  // process messageQueue
  if (match) match->Get();
  if (menuScene) menuScene->Get();
}

static double measurePut_ms = 0; // medición: cuánto ocupa el pase al 3D (mismo hilo que la simulación)
static unsigned long measurePuts = 0;

void GameTask::ProcessPhase() {

  for (unsigned int i = 0; i < GetControllers().size(); i++) {
    GetControllers().at(i)->Process();
  }

  if (!match) creadoresPadSpeed = creadoresPadCamera = creadoresPadCameraReset = 0; // en los menús no se acumulan
  if (match) {
    const int speeds[5] = { 1, 2, 4, 6, 16 };
    for (int i = 0; i < 5; i++) {
      if (!UserEventManager::GetInstance().GetKeyboardState(SDLK_1 + i)) continue;
      UserEventManager::GetInstance().SetKeyboardState(SDLK_1 + i, false);
      creadoresSpeed = speeds[i];
      match->SpamMessage(Tr("Velocidad x", "Speed x") + int_to_str(creadoresSpeed), 1000);
    }
    if (creadoresPadSpeed) {
      int i = 0;
      while (i < 4 && speeds[i] < creadoresSpeed) i++;
      i = clamp(i + creadoresPadSpeed, 0, 4);
      creadoresPadSpeed = 0;
      creadoresSpeed = speeds[i];
      match->SpamMessage(Tr("Velocidad x", "Speed x") + int_to_str(creadoresSpeed), 1000);
    }
    // Enter, espacio o el botón de pase saltean la presentación del partido
    if (Intro::Active() && !match->GetPause()) { // con un menú abierto (pausa, entretiempo) el Enter es del menú
      bool skip = false;
      for (int key : { SDLK_RETURN, SDLK_SPACE }) {
        if (!UserEventManager::GetInstance().GetKeyboardState(key)) continue;
        UserEventManager::GetInstance().SetKeyboardState(key, false);
        skip = true;
      }
      for (IHIDevice *c : GetControllers()) skip |= c->GetButton(e_ButtonFunction_ShortPass) && !c->GetPreviousButtonState(e_ButtonFunction_ShortPass);
      if (skip) Intro::Skip(match);
    }
    // en pausa (menús, repeticiones) un solo paso: el partido no avanza y no hace falta repetir
    static unsigned long measureStart_ms = 0, measureSteps = 0, measureTicks = 0;
    static double measureBusy_ms = 0;
    unsigned long t0 = EnvironmentManager::GetInstance().GetTime_ms();
    auto c0 = std::chrono::steady_clock::now();
    // a velocidad normal el partido sigue al reloj: si el ciclo llegó tarde (en el celular cada ciclo, con el menú 2D y
    // el pase al 3D, tarda más de los 10 ms de un paso) se hacen pasos de más para alcanzarlo; si no, se veía en cámara lenta
    static unsigned long lastCycle_ms = 0;
    static long debt_ms = 0;
    int baseSteps = 1;
    if (creadoresSpeed == 1 && !match->GetPause()) {
      long elapsed = lastCycle_ms ? (long)(t0 - lastCycle_ms) : 10;
      debt_ms = elapsed > 250 ? 10 : debt_ms + elapsed; // un tirón largo (carga, menú) no se recupera de golpe
      baseSteps = std::max(1, std::min(3, (int)(debt_ms / 10)));
      debt_ms = std::max(-20L, debt_ms - baseSteps * 10); // siempre al menos un paso; adelantado no se acumula
    } else debt_ms = 0;
    lastCycle_ms = t0;
    if (match->GetPause()) baseSteps = 1;
    for (int step = 0; step < creadoresSpeed * baseSteps; step++) {
      match->Process();
      measureSteps++;
      if (match->GetPause()) break;
    }
    // medición: pasos de simulación por segundo (deberían ser 100 x velocidad) y cuánto tarda cada uno
    measureBusy_ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - c0).count();
    measureTicks++;
    if (!measureStart_ms) measureStart_ms = t0;
    if (t0 - measureStart_ms >= 5000) {
      Log(e_Notice, "GameTask", "Simulacion", "pasos/s " + int_to_str(measureSteps * 1000 / (t0 - measureStart_ms)) + "  ciclos/s " + int_to_str(measureTicks * 1000 / (t0 - measureStart_ms)) +
          "  ms/paso " + real_to_str(measureSteps ? measureBusy_ms / measureSteps : 0) + "  velocidad x" + int_to_str(creadoresSpeed) +
          "  put/s " + int_to_str(measurePuts * 1000 / (t0 - measureStart_ms)) + "  ms/put " + real_to_str(measurePuts ? measurePut_ms / measurePuts : 0));
      measurePut_ms = 0; measurePuts = 0;
      measureStart_ms = t0; measureSteps = 0; measureTicks = 0; measureBusy_ms = 0;
    }

    matchPutBufferMutex.lock();
    match->PreparePutBuffers();
    matchPutBufferMutex.unlock();
  }

  if (menuScene) {
    menuScene->Process();
  }

  // sin partido ni escena de menú es la intro (con su propio audio): música apagada
  Music::Update(match ? Music::C_None : menuScene ? Music::C_Menu : Music::C_None); // en el partido, sin música: la hinchada y el relator

}

void GameTask::PutPhase() {
  auto putStart = std::chrono::steady_clock::now();

  std::vector < boost::intrusive_ptr<UpdateFullbodyModel> > updateFullbodyModels;
  std::vector < boost::intrusive_ptr<UploadFullbodyModel> > uploadFullbodyModels;
  std::vector<PlayerBase*> playersToProcess;

  matchLifetimeMutex.lock();

  if (match) {

    matchPutBufferMutex.lock();
    match->FetchPutBuffers();
    matchPutBufferMutex.unlock();

    match->Put();

    std::vector<Player*> players;
    match->GetActiveTeamPlayers(0, players);
    match->GetActiveTeamPlayers(1, players);
    std::vector<PlayerBase*> officials;
    match->GetOfficialPlayers(officials);

    for (unsigned int i = 0; i < players.size(); i++) {
      if (match->GetPause() || players.at(i)->NeedsModelUpdate()) playersToProcess.push_back(players.at(i));
    }
    for (unsigned int i = 0; i < officials.size(); i++) {
      playersToProcess.push_back(officials.at(i));
    }

    //printf("%i players, %i threads.\n", playersToProcess.size(), threadCount);
    unsigned int playersPerThread = 2; // de a 2 por tarea: en el celular la mitad de los núcleos son lentos y se esperaba al que tocaba uno de esos
    unsigned int playerStartIndex = 0;
    while (playerStartIndex < playersToProcess.size()) {
      std::vector<PlayerBase*> playersToProcessInThread;
      for (unsigned int p = 0; p < playersPerThread; p++) {
        if (playerStartIndex + p >= playersToProcess.size()) break;
        playersToProcessInThread.push_back(playersToProcess.at(playerStartIndex + p));
        //printf("adding player %i\n", playerStartIndex + p);
        // unthreaded version: playersToProcess.at(playerStartIndex + p)->UpdateFullbodyModel();
      }
      playerStartIndex += playersPerThread;

      boost::intrusive_ptr<UpdateFullbodyModel> updateFullbodyModel(new UpdateFullbodyModel(playersToProcessInThread));
      updateFullbodyModels.push_back(updateFullbodyModel);
      TaskManager::GetInstance().EnqueueWork(updateFullbodyModel, true);
    }

    match->UploadGoalNetting(); // won't this block the whole process thing too? (opengl busy == wait, while mutex locked == no process)

  }


  for (unsigned int t = 0; t < updateFullbodyModels.size(); t++) {
    updateFullbodyModels.at(t)->Wait();
  }

  if (match) {

    unsigned int playersPerThread = 7;
    unsigned int playerStartIndex = 0;
    while (playerStartIndex < playersToProcess.size()) {
      std::vector < boost::intrusive_ptr<Geometry> > geometryToUploadInThread;
      for (unsigned int p = 0; p < playersPerThread; p++) {
        if (playerStartIndex + p >= playersToProcess.size()) break;
        geometryToUploadInThread.push_back(boost::static_pointer_cast<Geometry>(playersToProcess.at(playerStartIndex + p)->GetFullbodyNode()->GetObject("fullbody")));
      }
      playerStartIndex += playersPerThread;

      boost::intrusive_ptr<UploadFullbodyModel> uploadFullbodyModel(new UploadFullbodyModel(geometryToUploadInThread));
      uploadFullbodyModels.push_back(uploadFullbodyModel);
      TaskManager::GetInstance().EnqueueWork(uploadFullbodyModel, true);

      //working on: maybe we need to use the gfx system get pointer somewhere here? too tired to analyse this now :p
    }

  } // !match

  matchLifetimeMutex.unlock();

  menuSceneLifetimeMutex.lock();
  if (menuScene) menuScene->Put();
  menuSceneLifetimeMutex.unlock();
  measurePut_ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - putStart).count();
  measurePuts++;
}
