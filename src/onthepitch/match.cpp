// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "match.hpp"
#include <fstream>

#include "../main.hpp"

#include "proceduralpitch.hpp"
#include "systems/graphics/graphics_system.hpp" // blobShadows

#include "scene/objectfactory.hpp"
#include "utils/splitgeometry.hpp"
#include "utils/directoryparser.hpp"
#include "AIsupport/AIfunctions.hpp"
#include "scene/objects/light.hpp"

#include "managers/resourcemanagerpool.hpp"
#include "scene/resources/soundbuffer.hpp"

#include "base/geometry/triangle.hpp"

#include "player/playerofficial.hpp"

#include "base/log.hpp"

#include "menu/pagefactory.hpp"
#include "menu/startmatch/loadingmatch.hpp"
#include "menu/matchbridge.hpp"
#include "menu/career.hpp"
#include "menu/legend.hpp"
#include "menu/ingame/matchhud.hpp"
#include "aim.hpp"
#include "intro.hpp"
#include "cinematic.hpp"
#include "goalcard.hpp"
#include "hinchada.hpp"
#include "relator.hpp"
#include "lang.hpp"

extern int creadoresMouseWheel; // vueltas de la rueda del ratón, las suma UserEventManager
extern int creadoresPadCamera, creadoresPadCameraReset; // R3 / L3 del mando
extern int creadoresSpeed;      // velocidad x1..x16 (teclas 1-5), gametask.cpp

const unsigned int replaySize_ms = 10000;
const unsigned int camPosSize = 150;//180; //130

// goles del partido para la pantalla final ("Apellido 23'"), por equipo
namespace { std::vector<std::string> goalLog[2]; }
const std::vector<std::string> &MatchGoalLog(int team) { return goalLog[team & 1]; }

Match::Match(MatchData *matchData, const std::vector<IHIDevice*> &controllers) : matchData(matchData), controllers(controllers) {
  goalLog[0].clear(); goalLog[1].clear();

  Log(e_Notice, "Match", "Match", "Starting Match");

  _positionLogging = false;

  // shared ptr to menutask, because menutask shouldn't die before match does
  menuTask = GetMenuTask();

  iterations.SetData(0);
  actualTime_ms = 0;
  buf_matchTime_ms = 0;
  buf_actualTime_ms = 0;
  goalScoredTimer = 0;

  replayState->dirty = false;

  resetNetting = false;
  nettingHasChanged = false;

  matchDurationFactor = GetConfiguration()->GetReal("match_duration", 1.0) * 0.2f + 0.05f;
  matchDifficulty = GetConfiguration()->GetReal("match_difficulty", 0.8f);

  Log(e_Notice, "Match", "Match", "Creating dynamicNode");

  dynamicNode = boost::intrusive_ptr<Node>(new Node("dynamicNode"));
  GetScene3D()->AddNode(dynamicNode);

  Log(e_Notice, "Match", "Match", "Adding debugpilons");

  dynamicNode->AddObject(GetGreenDebugPilon());
  dynamicNode->AddObject(GetBlueDebugPilon());
  dynamicNode->AddObject(GetYellowDebugPilon());
  dynamicNode->AddObject(GetRedDebugPilon());
  dynamicNode->AddObject(GetSmallDebugCircle1());
  dynamicNode->AddObject(GetSmallDebugCircle2());
  Aim::Attach(this);
  dynamicNode->AddObject(GetLargeDebugCircle());


  // ball

  Log(e_Notice, "Match", "Match", "Creating a ball");

  ball = new Ball(this);


  // animation database

  Log(e_Notice, "Match", "Match", "Loading player animations");

  anims = boost::shared_ptr<AnimCollection>(new AnimCollection(GetScene3D()));
  anims->Load("media/animations");


  // cache animation positions

  Log(e_Notice, "Match", "Match", "Caching animation positions");

  const std::vector < Animation* > &animationsTmp = anims->GetAnimations();
  for (unsigned int i = 0; i < animationsTmp.size(); i++) {
    std::vector<Vector3> positions;
    Animation *someAnim = animationsTmp.at(i);
    Quaternion dud;
    Vector3 position;
    //printf("name: %s\n", someAnim->GetName().c_str());
    for (int frame = 0; frame < someAnim->GetFrameCount(); frame++) {
      someAnim->GetKeyFrame("player", frame, dud, position, false, true);
      position.coords[2] = 0.0f;
      positions.push_back(position);
      //position.Print();
    }
    //printf("\n");
    animPositionCache.insert(std::pair < Animation*, std::vector<Vector3> >(someAnim, positions));
  }


  // full body model template

  Log(e_Notice, "Match", "Match", "Loading fullbody object");

  ObjectLoader loader;
  fullbodyNode = loader.LoadObject(GetScene3D(), "media/objects/players/fullbody.object");

  Log(e_Notice, "Match", "Match", "Fullbody object: getting vertex colors");

  GetVertexColors(colorCoords);

  designatedPossessionPlayer = 0;


  // teams

  Log(e_Notice, "Match", "Match", "Creating teams/players");

  assert(matchData != 0);

  teams[0] = 0;
  teams[1] = 0;
  teams[0] = new Team(0, this, matchData->GetTeamData(0));
  teams[1] = new Team(1, this, matchData->GetTeamData(1));
  teams[0]->InitPlayers(fullbodyNode, colorCoords);
  teams[1]->InitPlayers(fullbodyNode, colorCoords);

  std::vector<Player*> activePlayers;
  teams[0]->GetActivePlayers(activePlayers);
  designatedPossessionPlayer = activePlayers.at(0);
  ballRetainer = 0;


  // officials

  Log(e_Notice, "Match", "Match", "Creating referee/linesmen models");

  std::string kitFilename = "media/objects/players/textures/referee_kit.png";
  boost::intrusive_ptr < Resource<Surface> > kit = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch(kitFilename);
  officials = new Officials(this, fullbodyNode, colorCoords, kit, anims);

  dynamicNode->AddObject(officials->GetYellowCardGeom());
  { boost::intrusive_ptr<Geometry> OfficialsPhone(); if (OfficialsPhone()) dynamicNode->AddObject(OfficialsPhone()); } // sólo con el DT (carrera)
  dynamicNode->AddObject(officials->GetRedCardGeom());


  // camera

  Log(e_Notice, "Match", "Match", "Creating camera objects");

  camera = static_pointer_cast<Camera>(ObjectFactory::GetInstance().CreateObject("camera", e_ObjectType_Camera));
  GetScene3D()->CreateSystemObjects(camera);
  camera->Init();

  camera->SetFOV(25);
  cameraNode = boost::intrusive_ptr<Node>(new Node("cameraNode"));
  cameraNode->AddObject(camera);
  cameraNode->SetPosition(Vector3(40, 0, 100));
  GetDynamicNode()->AddNode(cameraNode);

  cameraUserZoom = GetConfiguration()->GetReal("camera_zoom", _default_CameraZoom);
  cameraUserHeight = GetConfiguration()->GetReal("camera_height", _default_CameraHeight);
  cameraUserFOV = GetConfiguration()->GetReal("camera_fov", _default_CameraFOV);
  cameraUserAngleFactor = GetConfiguration()->GetReal("camera_anglefactor", _default_CameraAngleFactor);

  autoUpdateIngameCamera = true;


  // stadium

  Log(e_Notice, "Match", "Match", "Loading stadium");

  boost::intrusive_ptr<Node> tmpStadiumNode;
  // estadios hechos a medida de la cancha de 60 x 40 (tools/blender/bombonera_gf.py, siglo_gf.py), el que se eligió en
  // las opciones del partido; si falta, la Bombonera, y si tampoco está, el viejo
  std::string stadium = GetConfiguration()->Get("match_stadium", "bombonera");
  if (!Career::MatchStadium().empty()) stadium = Career::MatchStadium(); // carrera: la cancha del club de local, la del rival de visitante
  if (!asset_exists("media/objects/stadiums/" + stadium + "/" + stadium + ".ase")) stadium = "bombonera";
  // "test" es el estadio original del juego (110 x 72 m): en F8 se achica entero, en F11 va tal cual
  const bool custom = stadium != "test" && asset_exists("media/objects/stadiums/" + stadium + "/" + stadium + ".ase");
  stadiumDir = custom && !matchF11 ? "media/objects/stadiums/" + stadium : ""; // F11: el túnel y los hinchas del intro quedan fuera de lugar
  if (!SuperDebug()) {
    tmpStadiumNode = loader.LoadObject(GetScene3D(), custom ? "media/objects/stadiums/" + stadium + "/" + stadium + ".object" : "media/objects/stadiums/test/test.object");
    RandomizeAdboards(tmpStadiumNode);
  }
  if (SuperDebug()) tmpStadiumNode = loader.LoadObject(GetScene3D(), "media/objects/stadiums/test/pitchonly.object");
  std::list < boost::intrusive_ptr<Geometry> > stadiumGeoms;

  // split stadium geometry into multiple geometry objects, for more efficient culling
  tmpStadiumNode->GetObjects<Geometry>(e_ObjectType_Geometry, stadiumGeoms);
  assert(stadiumGeoms.size() != 0);

  stadiumNode = boost::intrusive_ptr<Node>(new Node("stadium"));

  // F8: el estadio está modelado para la cancha grande; se escala entero para rodear la de 60 x 40 m
  // F11 en un estadio hecho para F8: se estira a lo largo y a lo ancho (no en altura) hasta rodear la cancha grande
  const float stadiumScale = custom ? 1.0f : pitchHalfW / origPitchHalfW;
  const Vector3 stadiumScaleXYZ = custom && matchF11 ? Vector3(pitchFullHalfW / 33.0f, pitchFullHalfH / 22.5f, 1.0f) : Vector3(stadiumScale);
  std::list < boost::intrusive_ptr<Geometry> >::iterator iter = stadiumGeoms.begin();
  while (iter != stadiumGeoms.end()) {
    std::vector < MaterializedTriangleMesh > &stadiumMesh = (*iter)->GetGeometryData()->GetResource()->GetTriangleMeshesRef();
    for (unsigned int m = 0; m < stadiumMesh.size(); m++) {
      int n = stadiumMesh.at(m).verticesDataSize / GetTriangleMeshElementCount();
      for (int i = 0; i < n; i++) stadiumMesh.at(m).vertices[i] *= stadiumScaleXYZ.coords[i % 3];
    }
    iter++;
  }
  iter = stadiumGeoms.begin();
  while (iter != stadiumGeoms.end()) {
    boost::intrusive_ptr<Node> tmpNode = SplitGeometry(GetScene3D(), *iter, 24);
    tmpNode->SetLocalMode(e_LocalMode_Absolute);
    stadiumNode->AddNode(tmpNode);

    iter++;
  }
  tmpStadiumNode->Exit();
  tmpStadiumNode.reset();

  stadiumNode->SetLocalMode(e_LocalMode_Absolute);
  GetScene3D()->AddNode(stadiumNode);


  // goal netting

  Log(e_Notice, "Match", "Match", "Preparing goal netting");

  goalsNode = loader.LoadObject(GetScene3D(), "media/objects/stadiums/goals.object");
  goalsNode->SetLocalMode(e_LocalMode_Absolute);
  {
    // F8: arcos de 6 x 2 m sobre las líneas de fondo de la cancha chica (la profundidad no cambia)
    std::vector < MaterializedTriangleMesh > &goalMesh = boost::static_pointer_cast<Geometry>(goalsNode->GetObject("goals"))->GetGeometryData()->GetResource()->GetTriangleMeshesRef();
    for (unsigned int m = 0; m < goalMesh.size(); m++) {
      int n = goalMesh.at(m).verticesDataSize / GetTriangleMeshElementCount();
      for (int i = 0; i < n; i += 3) {
        float &x = goalMesh.at(m).vertices[i + 0];
        x += (x > 0 ? -1.0f : 1.0f) * (origPitchHalfW - pitchHalfW);
        goalMesh.at(m).vertices[i + 1] *= goalHalfWidth / origGoalHalfWidth;
        goalMesh.at(m).vertices[i + 2] *= goalHeight / origGoalHeight;
      }
    }
    boost::static_pointer_cast<Geometry>(goalsNode->GetObject("goals"))->OnUpdateGeometryData(false);
  }
  GetScene3D()->AddNode(goalsNode);
  PrepareGoalNetting();


  // pitch

  Log(e_Notice, "Match", "Match", "Generating pitch");

  int pitchSize = IsReleaseVersion() ? GetGraphicsPreset().pitchSize : 1024;
  GeneratePitch(pitchSize, pitchSize / 2, pitchSize / 2, pitchSize / 4, std::max(pitchSize, 2048), std::max(pitchSize, 2048) / 2);


  // sun

  Log(e_Notice, "Match", "Match", "Loading sun object");

  sunNode = loader.LoadObject(GetScene3D(), "media/objects/lighting/generic.object");
  GetDynamicNode()->AddNode(sunNode);
  if (GetGraphicsPreset().shadowMapSize == 0) static_pointer_cast<Light>(sunNode->GetObject("sun"))->SetShadow(false);
  SetRandomSunParams();


  // human gamers

  Log(e_Notice, "Match", "Match", "Human gamer controller init");

  UpdateControllerSetup();


  // 12th man sound

  Log(e_Notice, "Match", "Match", "Loading crowd sounds");

  boost::intrusive_ptr < Resource<SoundBuffer> > soundBufferRes = ResourceManagerPool::GetInstance().GetManager<SoundBuffer>(e_ResourceType_SoundBuffer)->Fetch("media/sounds/crowd01.wav", true, true);
  crowd01 = boost::static_pointer_cast<Sound>(ObjectFactory::GetInstance().CreateObject("crowd01sound", e_ObjectType_Sound));
  GetScene3D()->CreateSystemObjects(crowd01);
  crowd01->SetSoundBuffer(soundBufferRes);
  crowd01->SetGain(0.0f);
  crowd01->SetLoop(true);
  crowd01->Poke(e_SystemType_Audio);
  GetScene3D()->AddObject(crowd01);

  soundBufferRes = ResourceManagerPool::GetInstance().GetManager<SoundBuffer>(e_ResourceType_SoundBuffer)->Fetch("media/sounds/crowd02.wav", true, true);
  crowd02 = boost::static_pointer_cast<Sound>(ObjectFactory::GetInstance().CreateObject("crowd02sound", e_ObjectType_Sound));
  GetScene3D()->CreateSystemObjects(crowd02);
  crowd02->SetSoundBuffer(soundBufferRes);
  crowd02->SetGain(0.0f);
  crowd02->SetLoop(true);
  crowd02->Poke(e_SystemType_Audio);
  GetScene3D()->AddObject(crowd02);


  // match params

  matchTime_ms = 0;
  pause = false;
  inPlay = false;
  inSetPiece = false;
  goalScored = false;
  ballIsInGoal = false;
  lastGoalTeamID = 0;
  for (unsigned int i = 0; i < e_TouchType_SIZE; i++) {
    lastTouchTeamIDs[i] = -1;
  }
  lastTouchTeamID = -1;
  lastGoalScorer = 0;
  bestPossessionTeamID = -1;
  SetMatchPhase(e_MatchPhase_PreMatch);

  gameSequenceInfo = GetScheduler()->GetTaskSequenceInfo("game");

  previousProcessTime_ms = EnvironmentManager::GetInstance().GetTime_ms() - gameSequenceInfo.startTime_ms;
  previousPutTime_ms = EnvironmentManager::GetInstance().GetTime_ms() - gameSequenceInfo.startTime_ms;
  timeSincePreviousProcess_ms = 0;
  timeSincePreviousPut_ms = 0;


  // everybody hates him, this poor bloke

  Log(e_Notice, "Match", "Match", "Creating referee functionality");

  referee = new Referee(this);


  // GUI

  Log(e_Notice, "Match", "Match", "Creating GUI elements");

  Gui2Root *root = menuTask->GetWindowManager()->GetRoot();

  // con la proporción de radar.png (550 x 360) en cualquier pantalla: en el celular (más ancha que 5:4) se veía estirado
  float radarW = 18.0f * 550.0f / 360.0f / menuTask->GetWindowManager()->GetAspectRatio();
  radar = new Gui2Radar(menuTask->GetWindowManager(), "game_radar", 50.0f - radarW * 0.5f, 78, radarW, 18, this, matchData->GetTeamData(0)->GetColor1(), matchData->GetTeamData(0)->GetColor2(), matchData->GetTeamData(1)->GetColor1(), matchData->GetTeamData(1)->GetColor2());
  root->AddView(radar);
  radar->Show();

  tacticsDebug = 0;
  if (1 == 2) {
    tacticsDebug = new Gui2TacticsDebug(menuTask->GetWindowManager(), "game_tacticsdebug", 22, 1.3f, 56, 26, this);
    root->AddView(tacticsDebug);
    tacticsDebug->Show();

    const TeamTactics &tactics = matchData->GetTeamData(0)->GetTactics();
    const map_Properties *userMods = tactics.userProperties.GetProperties();
    map_Properties::const_iterator tacIter = userMods->begin();
    int i = 0;
    while (tacIter != userMods->end()) {
      printf("adding tactical debug item %s (%s)\n", (*tacIter).first.c_str(), (*tacIter).second.c_str());
      Vector3 color(sin(i * 0.7f) * 0.5 + 0.5, cos(i * 0.9f) * 0.5 + 0.5, sin(i * 1.1f) * 0.5 + 0.5);
      color = color.GetNormalized(0) * 255;
      color = color * 0.7f + Vector3(255, 255, 255) * 0.3f;
      Vector3 color1 = color * 0.6f;
      Vector3 color2 = color * 0.4f;
      Vector3 color3 = color * 1.0f;
      tacticsDebug->AddEntry((*tacIter).first, color1, color2, color3);
      tacIter++;
      i++;
    }
    tacticsDebug->Redraw();
  }

  scoreboard = new Gui2ScoreBoard(menuTask->GetWindowManager(), this);
  root->AddView(scoreboard);
  scoreboard->Show();

  hud = new Gui2MatchHud(menuTask->GetWindowManager(), this);
  root->AddView(hud);

  messageCaption = new Gui2Caption(menuTask->GetWindowManager(), "game_messages", 0, 0, 80, 8, "");
  messageCaption->SetTransparency(0.3f);
  root->AddView(messageCaption);
  messageCaptionRemoveTime_ms = actualTime_ms + 5000;
  Cinematic::Start(this); // antes que la intro: en el recorrido del estadio no hay salida de los equipos
  Intro::Start(this);
  GoalCard::Start(this);
  Selfie::Reset(this);
  Hinchada::Start(this);
  Relator::Start(this);

  // for usage in destructor
  scene3D = GetScene3D();


  // replays

  Log(e_Notice, "Match", "Match", "Initialising replay data array");

  std::list < boost::intrusive_ptr<Spatial> > spatials;
  GetReplaySpatials(spatials);

  std::list < boost::intrusive_ptr<Spatial> >::iterator spatialIter = spatials.begin();
  while (spatialIter != spatials.end()) {
    ReplaySpatial *spatial = new ReplaySpatial(GetReplaySize_ms() / 10);
    spatial->spatial = *spatialIter;
    replay.push_back(spatial);
    spatialIter++;
  }
  replayBallTouchesNetFrames = boost::circular_buffer<ReplayBallTouchesNetFrame>(GetReplaySize_ms() / 10);

  excitement = 0.0f;

  lastBodyBallCollisionTime_ms = 0;

  gameOver = false;

  possessionSideHistory = new ValueHistory<float>(6000);

  Log(e_Notice, "Match", "Match", "Done creating match!");


  // light test

  int maxTestLights = 0;
  if (maxTestLights > 0) {
    std::vector<boost::intrusive_ptr<Light>> lightTest(maxTestLights);
    for (int li = 0; li < maxTestLights; li++) {
      lightTest[li] = static_pointer_cast<Light>(ObjectFactory::GetInstance().CreateObject("testLight #" + int_to_str(li), e_ObjectType_Light));
      scene3D->CreateSystemObjects(lightTest[li]);
      lightTest[li]->SetShadow(false);
      lightTest[li]->SetType(e_LightType_Point);
      lightTest[li]->SetColor(Vector3(sin(li) * 0.5f + 0.5f, sin(li + 0.66f * pi) * 0.5f + 0.5f, sin(li * 1.33f * pi) * 0.5f + 0.5f));
      lightTest[li]->SetPosition(Vector3(sin(li / (float)maxTestLights * 2 * pi) * 40, cos(li / (float)maxTestLights * 2 * pi) * 30, 0.5f));
      lightTest[li]->SetRadius(8.0f);
      scene3D->AddObject(lightTest[li]);
    }
  }


  if (_positionLogging) positionLogFile.open("positions.log", std::ios::out);

  if (Verbose()) printf("ready..\n");
  sig_OnCreatedMatch(this);
  if (Verbose()) printf("set..\n");
  LoadingMatchPage *loadingMatchPage = static_cast<LoadingMatchPage*>(menuTask->GetWindowManager()->GetPageFactory()->GetMostRecentlyCreatedPage());
  loadingMatchPage->Close();
  if (Verbose()) printf("loadingmatchpage closed\n");
}

Match::~Match() {
}

void Match::Exit() {
  if (Verbose()) printf("exiting match.. ");

  if (Verbose()) printf("\nscene3D tree before match Exit():\n");
  if (Verbose()) scene3D->PrintTree();


  delete possessionSideHistory;

  anims.reset();
  teams[0]->Exit();
  teams[1]->Exit();
  delete teams[0];
  delete teams[1];
  delete officials;
  delete ball;
  delete referee;
  delete matchData;
  menuTask->SetMatchData(0);

  for (unsigned int i = 0; i < mentalImages.size(); i++) {
    delete mentalImages.at(i);
  }
  mentalImages.clear();

  for (unsigned int i = 0; i < replay.size(); i++) {
    delete replay.at(i);
  }

  fullbodyNode->Exit();
  fullbodyNode.reset();

  messageCaption->Hide();
  Intro::Stop(this);
  Cinematic::Stop(this);
  GoalCard::Stop(this);
  Hinchada::Stop(this);
  Relator::Stop(this);

  // remove, don't delete, because main.cpp is owner
  GetDynamicNode()->RemoveObject(GetGreenDebugPilon());
  GetDynamicNode()->RemoveObject(GetBlueDebugPilon());
  GetDynamicNode()->RemoveObject(GetYellowDebugPilon());
  GetDynamicNode()->RemoveObject(GetRedDebugPilon());
  GetDynamicNode()->RemoveObject(GetSmallDebugCircle1());
  GetDynamicNode()->RemoveObject(GetSmallDebugCircle2());
  Aim::Detach(this);
  GetDynamicNode()->RemoveObject(GetLargeDebugCircle());

  scene3D->DeleteNode(GetDynamicNode());
  scene3D->DeleteNode(stadiumNode);
  scene3D->DeleteNode(goalsNode);

  scene3D->DeleteObject(crowd01);
  scene3D->DeleteObject(crowd02);

  radar->Exit();
  delete radar;
  if (tacticsDebug) {
    tacticsDebug->Exit();
    delete tacticsDebug;
  }

  scoreboard->Exit();
  delete scoreboard;
  hud->Exit();
  delete hud;

  animPositionCache.clear();

  menuTask.reset();
  if (Verbose()) printf("remaining tree (should be none):\n");
  if (Verbose()) scene3D->PrintTree();
  if (Verbose()) printf("done printing\n");

  if (Verbose()) printf("done\n");

/*
  if (missingAnims.size() > 0) {
    printf("*** MISSING ANIMS ***\n");
    std::sort(missingAnims.begin(), missingAnims.end());
    for (unsigned int i = 0; i < missingAnims.size(); i++) {
      //printf("[%i times] dir %f, %f, %f; velo %i; bodydir(abs) %f, %f, %f\n", missingAnims.at(i).timesMissed, missingAnims.at(i).outgoingDirection.coords[0], missingAnims.at(i).outgoingDirection.coords[1], missingAnims.at(i).outgoingDirection.coords[2], missingAnims.at(i).outgoingVelocity, missingAnims.at(i).outgoingBodyDirectionAbs.coords[0], missingAnims.at(i).outgoingBodyDirectionAbs.coords[1], missingAnims.at(i).outgoingBodyDirectionAbs.coords[2]);
      printf("[%i times] dir %i; velo %i; bodydir(rel) %i; average difference: %i\n", missingAnims.at(i).timesMissed, int(round(missingAnims.at(i).outgoingDirection.GetAngle2D(Vector3(0, -1, 0)) / pi * 180.0f)), missingAnims.at(i).outgoingVelocity, int(round(missingAnims.at(i).outgoingBodyDirection.GetAngle2D(Vector3(0, -1, 0)) / pi * 180.0f)), int(round(missingAnims.at(i).angleDifference / pi * 180.0f)));
    }
    printf("*********************\n");
    missingAnims.clear();
  }
*/

  if (_positionLogging) positionLogFile.close();

  sig_OnExitedMatch(this);
}

void Match::SetRandomSunParams() {

  if (Verbose()) printf("setting random sun params\n");

  float brightness = 1.0f;

  Vector3 sunPos = Vector3(-1.2f, 0.4f, 1.0f); // sane default
  float averageHeightMultiplier = 1.3f;
  sunPos = Vector3(clamp(random(-1.7f, 1.7f), -1.0, 1.0), clamp(random(-1.7f, 1.7f), -1.0, 1.0), averageHeightMultiplier);
  sunPos.Normalize();
  if (random(0, 1) > 0.5f && sunPos.coords[1] > 0.25f) sunPos.coords[1] = -sunPos.coords[1]; // sun more often on (default) camera side (coming from front == clearer lighting on players)
  sunNode->GetObject("sun")->SetPosition(sunPos * 10000.0f);

  float defaultRadius = 1000000.0f;
  float sunRadius = defaultRadius;
  static_pointer_cast<Light>(sunNode->GetObject("sun"))->SetRadius(sunRadius);

  Vector3 sunColorNoon(0.9, 0.8, 1.0); sunColorNoon *= 1.4f;
  Vector3 sunColorDusk(1.4, 0.9, 0.7); sunColorDusk *= 1.2f;

  float noonBias = pow(NormalizedClamp(sunPos.coords[2], 0.5f, 1.0f), 1.2f);
  Vector3 sunColor = sunColorNoon * noonBias + sunColorDusk * (1.0f - noonBias);

  Vector3 randomAddition(random(-0.1, 0.1), random(-0.1, 0.1), random(-0.1, 0.1));
  randomAddition *= 1.2f;
  sunColor += randomAddition;

  if (Verbose()) printf("sunlight noonbias: %f, random addition: ", noonBias);
  if (Verbose()) randomAddition.Print();

  static_pointer_cast<Light>(sunNode->GetObject("sun"))->SetColor(sunColor * brightness);
  if (Cinematic::Enabled()) { // partido de noche: la luz viene de arriba y es blanca fría, como la de los focos
    sunNode->GetObject("sun")->SetPosition(Vector3(0.25f, -0.45f, 1.0f).GetNormalized() * 10000.0f);
    static_pointer_cast<Light>(sunNode->GetObject("sun"))->SetColor(Vector3(0.9f, 0.97f, 1.12f) * 0.85f);
  }
}

void Match::RandomizeAdboards(boost::intrusive_ptr<Node> stadiumNode) {

  if (Verbose()) printf("randomizing adboards..\n");


  // collect texture files

  DirectoryParser parser;
  std::vector<std::string> files;
  if (boost::filesystem::exists("media/textures/adboards_creadores")) parser.Parse("media/textures/adboards_creadores", "png", files, false); // sponsors de Maldonado Creadores
  if (files.empty()) parser.Parse("media/textures/adboards", "png", files, false);

  std::vector < boost::intrusive_ptr < Resource<Surface> > > adboardSurfaces;
  for (unsigned int i = 0; i < files.size(); i++) {
    Log(e_Notice, "Match", "RandomizeAdboards", "loading adboard file " + files.at(i));
    adboardSurfaces.push_back(ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch(files.at(i)));
  }
  if (Verbose()) printf("%lu adboards loaded (out of %lu files)\n", adboardSurfaces.size(), files.size());
  if (adboardSurfaces.empty()) return;


  // collect adboard geoms

  std::list < boost::intrusive_ptr<Geometry> > stadiumGeoms;
  stadiumNode->GetObjects<Geometry>(e_ObjectType_Geometry, stadiumGeoms, true);
  if (Verbose()) printf("number of stadium objects: %lu\n", stadiumGeoms.size());


  // replace

  unsigned int nextAdboard = 0;

  std::list < boost::intrusive_ptr<Geometry> >::const_iterator stadiumGeomsIter = stadiumGeoms.begin();
  while (stadiumGeomsIter != stadiumGeoms.end()) {

    boost::intrusive_ptr<Geometry> geomObject = *stadiumGeomsIter;
    assert(geomObject != boost::intrusive_ptr<Object>());
    boost::intrusive_ptr< Resource<GeometryData> > adboardGeom = geomObject->GetGeometryData();

    adboardGeom->resourceMutex.lock();

    std::vector < MaterializedTriangleMesh > &tmesh = adboardGeom->GetResource()->GetTriangleMeshesRef();

    for (unsigned int i = 0; i < tmesh.size(); i++) {
      if (tmesh.at(i).material.diffuseTexture != boost::intrusive_ptr< Resource<Surface> >()) {
        std::string identString = tmesh.at(i).material.diffuseTexture->GetIdentString();
        //printf("%s\n", identString.c_str());
        if (identString.find("ad_placeholder") == 0) {
          tmesh.at(i).material.diffuseTexture = adboardSurfaces.at(nextAdboard++ % adboardSurfaces.size()); // de a uno, para que no se repitan al lado
          tmesh.at(i).material.specular_amount = 0.2f;
          tmesh.at(i).material.shininess = 0.1f;
        }
      } else if (Verbose()) printf("no diffuse texture\n");
    }

    adboardGeom->resourceMutex.unlock();

    geomObject->OnUpdateGeometryData();

    stadiumGeomsIter++;
  }

}

void Match::UpdateControllerSetup() {

  // remove current gamers
  teams[0]->DeleteHumanGamers();
  teams[1]->DeleteHumanGamers();

  // add new
  const std::vector<SideSelection> sides = menuTask->GetControllerSetup();
  for (unsigned int i = 0; i < sides.size(); i++) {
    if (sides.at(i).side != 0) {
      int teamID = int(round(sides.at(i).side * 0.5 + 0.5));
      teams[teamID]->AddHumanGamer(controllers.at(sides.at(i).controllerID), (e_PlayerColor)i); // todo: proper color
      //printf("team id %i, %i\n", teamID, sides.at(i).controllerID);
    }
  }

  // Ser Leyenda: el humano queda fijo en el jugador de la leyenda
  int legendID = Legend::LockedPlayerID();
  for (int t = 0; t < 2; t++) {
    teams[t]->SetLockedPlayer(-1);
    if (legendID < 0) continue;
    for (Player *p : teams[t]->GetAllPlayers()) if (p->GetPlayerData()->GetDatabaseID() == legendID) teams[t]->SetLockedPlayer(p->GetID());
    for (HumanGamer *h : teams[t]->GetHumanGamers()) if (h->GetSelectedPlayerID() != -1) h->SetSelectedPlayerID(h->GetSelectedPlayerID());
  }
}

void Match::SpamMessage(const std::string &msg, int time_ms) {
  messageCaption->SetCaption(msg);
  float w = messageCaption->GetTextWidthPercent();
  messageCaption->SetPosition(50 - w * 0.5f, 10); // debajo del marcador
  messageCaption->Show();
  messageCaptionRemoveTime_ms = actualTime_ms + time_ms * creadoresSpeed; // el aviso dura lo mismo en tiempo real a cualquier velocidad
}

Player *Match::GetPlayer(int playerID) {
  for (int t = 0; t < 2; t++) {
    for (unsigned int p = 0; p < teams[t]->GetAllPlayers().size(); p++) {
      if (teams[t]->GetAllPlayers().at(p)->GetID() == playerID) {
        return teams[t]->GetAllPlayers().at(p);
      }
    }
  }

  assert(1 == 2); // shouldn't be here ;)
  return 0;
}

void Match::GetAllTeamPlayers(int teamID, std::vector<Player*> &players) {
  teams[teamID]->GetAllPlayers(players);
}

void Match::GetActiveTeamPlayers(int teamID, std::vector<Player*> &players) {
  teams[teamID]->GetActivePlayers(players);
}

void Match::GetOfficialPlayers(std::vector<PlayerBase*> &players) {
  officials->GetPlayers(players);
}

const MentalImage *Match::GetMentalImage(int history_ms) {
  int index = int(round((float)history_ms / 10.0));
  if (index >= (signed int)mentalImages.size()) index = mentalImages.size() - 1;
  if (index < 0) index = 0;

  mentalImages.at(index)->SetTimeStampNeg_ms(index * 10.0f);

  return mentalImages.at(index);
}

void Match::UpdateLatestMentalImageBallPredictions() {
  if (mentalImages.size() > 0) mentalImages.at(0)->UpdateBallPredictions();
}

void Match::ResetSituation(const Vector3 &focusPos) {
  camPos.clear();
  SetBallRetainer(0);
  if (goalScored) GoalCard::Kickoff(this); // antes de borrar el gol: los jugadores ya quedan ubicados para sacar del medio
  SetGoalScored(false);
  for (unsigned int i = 0; i < mentalImages.size(); i++) {
    delete mentalImages[i];
  }
  mentalImages.clear();
  goalScored = false;
  ballIsInGoal = false;
  for (unsigned int i = 0; i < e_TouchType_SIZE; i++) {
    lastTouchTeamIDs[i] = -1;
  }
  lastTouchTeamID = -1;
  lastGoalScorer = 0;
  bestPossessionTeamID = -1;

  mentalImages.clear();
  possessionSideHistory->Clear();

  lastBodyBallCollisionTime_ms = 0;

  ball->ResetSituation(focusPos);
  teams[0]->ResetSituation(focusPos);
  teams[1]->ResetSituation(focusPos);

  // reset temporalsmoother vars
  // todo: not sure if we may access buf_ vars here
/*
  buf_cameraOrientation.Clear();
  buf_cameraNodeOrientation.Clear();
  buf_cameraNodePosition.Clear();
  buf_cameraFOV.Clear();
*/
}

unsigned long Match::PhaseEnd_ms() const {
  unsigned long end = matchPhase == e_MatchPhase_1stHalf ? 2700000 : matchPhase == e_MatchPhase_2ndHalf ? 5400000 :
                      matchPhase == e_MatchPhase_1stExtraTime ? 6300000 : matchPhase == e_MatchPhase_2ndExtraTime ? 7200000 : 0;
  return end ? end + addedMinutes * 60000 : 0;
}

void Match::SetMatchPhase(e_MatchPhase newMatchPhase) {
  matchPhase = newMatchPhase;
  addedMinutes = 0;
  if (matchPhase == e_MatchPhase_1stHalf)           matchTime_ms = 0;
  else if (matchPhase == e_MatchPhase_2ndHalf)      matchTime_ms = 2700000;
  else if (matchPhase == e_MatchPhase_1stExtraTime) matchTime_ms = 5400000;
  else if (matchPhase == e_MatchPhase_2ndExtraTime) matchTime_ms = 6300000;
  else if (matchPhase == e_MatchPhase_Penalties)    matchTime_ms = 7200000;

  if (matchPhase == e_MatchPhase_2ndHalf) {
    teams[0]->RelaxFatigue(0.05f);
    teams[1]->RelaxFatigue(0.05f);
  }
}

signed int Match::GetBestPossessionTeamID() {
  return bestPossessionTeamID;
}

void Match::GameOver() {
  gameOver = true;
}

void Match::GetCameraParams(float &zoom, float &height, float &fov, float &angleFactor) {
  zoom = cameraUserZoom;
  height = cameraUserHeight;
  fov = cameraUserFOV;
  angleFactor = cameraUserAngleFactor;
}

void Match::SetCameraParams(float zoom, float height, float fov, float angleFactor) {
  cameraUserZoom = zoom;
  cameraUserHeight = height;
  cameraUserFOV = fov;
  cameraUserAngleFactor = angleFactor;
}

// Cámaras al estilo de FIFA/FC (F1-F5) y PES/eFootball (F6-F10), en metros de GF (x a lo largo, -y la tribuna principal):
// C siguiente (solo desde el banco; jugando la C es del control), +/- o rueda zoom, Retroceso restablece.
// shortcut: estado de cámara global al archivo (hay un solo partido a la vez); pasarlo a Match si algún día hay dos
namespace {
  enum { e_Cam_FcTele, e_Cam_FcCoop, e_Cam_FcDynamic, e_Cam_FcEnd, e_Cam_FcPro,
         e_Cam_PesWide, e_Cam_PesLong, e_Cam_PesDynWide, e_Cam_PesFan, e_Cam_PesLive, e_Cam_Custom, e_Cam_Count };
  const char *camNames[e_Cam_Count][2] = { { "FC Tele retransmisión", "FC Tele Broadcast" }, { "FC Cooperativa", "FC Co-op" }, { "FC Dinámica", "FC Dynamic" },
                                           { "FC De fondo a fondo", "FC End to End" }, { "FC Pro (jugador)", "FC Pro" },
                                           { "PES Ancha", "PES Wide" }, { "PES Larga", "PES Long" }, { "PES Dinámica ancha", "PES Dynamic Wide" },
                                           { "PES Vista de aficionado", "PES Fan View" }, { "PES TV en directo", "PES Live Broadcast" },
                                           { "Personalizada", "Custom" } };
  int camMode = e_Cam_FcTele;
  Match *camMatch = 0;     // Ser Leyenda: la cámara pasa a detrás de tu jugador cuando el control queda fijo en él
  bool camLegend = false;  // la puso Ser Leyenda: en el próximo partido normal vuelve la de siempre
  float camZoom = 1.0f; // como zoom_factor de Final: < 1 más cerca
  float camHeight = 20.0f; // la cámara personalizada: altura en metros (la elige el menú Cámara)
  bool camCut = true;   // el próximo fotograma salta sin transición
  Vector3 camEye, camLook;
  float camFov = 40.0f;
  Vector3 followDir(1, 0, 0);
  float endYaw = 0.0f;
  float dynX = 0.0f; // PES dinámica ancha: la cámara se desliza por la banda detrás de la pelota

  bool KeyOnce(SDL_Keycode key) {
    if (!UserEventManager::GetInstance().GetKeyboardState(key)) return false;
    UserEventManager::GetInstance().SetKeyboardState(key, false);
    return true;
  }
  bool KeyHeld(SDL_Keycode key) { return UserEventManager::GetInstance().GetKeyboardState(key); }
  Vector3 ViewDir(float yaw, float pitch) { return Vector3(cos(pitch) * cos(yaw), cos(pitch) * sin(yaw), -sin(pitch)); }
  float Damp(float rate) { return 1.0f - exp(-rate * 0.01f); } // UpdateIngameCamera corre cada 10 ms
  float ApproachAngle(float from, float to, float t) {
    float d = fmod(to - from + 3.0f * pi, 2.0f * pi) - pi;
    return from + d * t;
  }
}

// orden "camara" de los guiones de prueba (menutask.cpp): cámara fija para fotos; fov 0 la suelta
namespace { Vector3 scriptEye, scriptLook; float scriptFov = 0; }
bool BenchPanelShows2D(); // menu/gameplan.cpp

void SetScriptCamera(const Vector3 &eye, const Vector3 &look, float fov) { scriptEye = eye; scriptLook = look; scriptFov = fov; }

// menú Cámara (menu/cameramenu.cpp): zoom de todas las cámaras (1 = 100 %, 0,2 = 500 %) y altura de la personalizada
float CameraZoom() { return camZoom; }
void SetCameraZoom(float zoom) { camZoom = clamp(zoom, 0.2f, 1.8f); }
float CameraCustomHeight() { return camHeight; }
void SetCameraCustomHeight(float meters) { camHeight = clamp(meters, 3.0f, 80.0f); }

void Match::UpdateIngameCamera() {
  // camera

  float fov;
  float zoom;
  float height;

  fov = 0.5f + cameraUserFOV * 0.5f;
  zoom = cameraUserZoom;
  height = cameraUserHeight * 1.5f;

  float playerBias = 0.6f;//0.7f;
  Vector3 ballPos = ball->Predict(0) * (1.0f - playerBias) + GetDesignatedPossessionPlayer()->GetPosition() * playerBias;
  // look in possession player's direction
  ballPos += GetDesignatedPossessionPlayer()->GetDirectionVec() * 1.0f;
  // look in possession team's attacking direction
  ballPos += Vector3(((teams[0]->GetFadingTeamPossessionAmount() - 1.0f) * -teams[0]->GetSide() + (teams[1]->GetFadingTeamPossessionAmount() - 1.0f) * -teams[1]->GetSide()) * 4.0f, 0, 0);

  ballPos.coords[2] *= 0.1f;

  float maxW = pitchHalfW * 0.84f * (1.0 / (zoom + 0.01f));// * (height * 0.75f + 0.25f);
  float maxH = pitchHalfH * 0.60f * (1.0 / (zoom + 0.01f)) * (height * 0.75f + 0.25f); // 0.52f
  if (fabs(ballPos.coords[0]) > maxW) ballPos.coords[0] = maxW * signSide(ballPos.coords[0]);
  if (fabs(ballPos.coords[1]) > maxH) ballPos.coords[1] = maxH * signSide(ballPos.coords[1]);

  Vector3 shudder = Vector3(random(-0.1f, 0.1f), random(-0.1f, 0.1f), 0) * (ball->GetMovement().GetLength() * 0.8f + 6.0f);
  shudder *= 0.2f;
  camPos.push_back(ballPos + shudder * ((float)camPos.size() / (float)camPosSize));
  if (camPos.size() > camPosSize) camPos.pop_front();

  Vector3 average;
  std::deque<Vector3>::iterator camIter = camPos.begin();
  float count = 0;
  float indexSize = camPos.size();
  int index = 0;
  while (camIter != camPos.end()) {
    float weight = sin((index / indexSize - 0.3f) * 1.4f * pi) * 0.5f + 0.5f; // healthy mix of latest & middle | wa: sin((x / 100 - 0.3) * 1.4 * pi) * 0.5 + 0.5 | from x = 0 to 100
    weight *= pow(1.0f - index / indexSize, 0.3f); // sharp cutoff @ latest (because cameraperson can't 'foresee' the current moment that fast) | wa: (1.0 - x / 100) ^ 0.3 * (<prev formula>) | from x = 0 to 100
    average += (*camIter) * weight;
    count += weight;
    camIter++;
    index++;
  }

  average /= count;

  radian angleFac = 1.0f - cameraUserAngleFactor * 0.4f; // 0.0 == 90 degrees max, 1.0 == sideline view

  // normal cam

  int camMethod = 4; // 1 == wide, 2 == birds-eye, 3 == tele, 4 == tv (la de ManagerCreadores_Final)

  if (!IsGoalScored() || (IsGoalScored() && goalScoredTimer < 1000)) {

    if (camMethod == 1) {

      // wide cam

      zoom = (0.6f + zoom * 1.0f) * (1.0f / fov);
      height = 4.0f + height * 10;

      float distRot = average.coords[1] / 800.0f;

      cameraOrientation.SetAngleAxis(distRot + (0.42f - height * 0.01f) * pi, Vector3(1, 0, 0));
      cameraNodeOrientation.SetAngleAxis((-average.coords[0] / pitchHalfW) * (1.0f - angleFac) * 0.25f * pi * 1.24f, Vector3(0, 0, 1));
      cameraNodePosition = average * Vector3(1.0f * (1.0f - cameraUserAngleFactor * 0.2f) * (1.0f - cameraUserZoom * 0.3f), 0.9f - cameraUserZoom * 0.3f, 0.2f) + Vector3(0, -41.4f - (cameraUserFOV * 3.7f) + pow(height, 1.2f) * 0.46f, 10.0f + height) * zoom;
      cameraFOV = (fov * 28.0f) - (cameraNodePosition.coords[1] / 30.0f);
      cameraNearCap = cameraNodePosition.coords[2];
      cameraFarCap = 200;

    } else if (camMethod == 2) {

      // birds-eye cam

      cameraOrientation = QUATERNION_IDENTITY;
      cameraNodeOrientation = QUATERNION_IDENTITY;
      cameraNodePosition = average * Vector3(1, 1, 0) + Vector3(0, 0, 50 + zoom * 20.0);
      cameraFOV = 28;
      cameraNearCap = 40 + height - 5;
      cameraFarCap = 250;//65 + height * 1.2; doesn't work wtf?

    } else if (camMethod == 4) {

      // teclas de cámara
      bool bench = MatchBridge::Active() && !MatchBridge::UserControls();
      if (camMatch != this) {
        bool locked = teams[0]->GetLockedPlayer() >= 0 || teams[1]->GetLockedPlayer() >= 0;
        if (locked) { camMatch = this; camMode = e_Cam_FcPro; camLegend = true; }
        else if (camLegend) { camMode = e_Cam_FcTele; camLegend = false; }
      }
      int newMode = camMode;
      for (int m = 0; m < e_Cam_Count; m++) if (KeyOnce(SDLK_F1 + m)) newMode = m;
      if (bench && KeyOnce(SDLK_c)) newMode = (camMode + 1) % e_Cam_Count;
      if (creadoresPadCamera) { newMode = (camMode + creadoresPadCamera) % e_Cam_Count; creadoresPadCamera = 0; }
      if (newMode != camMode) {
        camMode = newMode;
        SpamMessage(Tr("Cámara: ", "Camera: ") + Tr(camNames[camMode][0], camNames[camMode][1]), 1500);
      }
      int zoomSteps = creadoresMouseWheel;
      creadoresMouseWheel = 0;
      if (KeyOnce(SDLK_EQUALS) || KeyOnce(SDLK_PLUS) || KeyOnce(SDLK_KP_PLUS)) zoomSteps++;
      if (KeyOnce(SDLK_MINUS) || KeyOnce(SDLK_KP_MINUS)) zoomSteps--;
      if (zoomSteps != 0) {
        camZoom = clamp(camZoom * pow(0.9f, (float)zoomSteps), 0.2f, 1.8f); // hasta 500 %
        SpamMessage("Zoom " + int_to_str(int(round(100.0f / camZoom))) + "%", 1000);
      }
      bool padReset = creadoresPadCameraReset > 0;
      creadoresPadCameraReset = 0;
      if (KeyOnce(SDLK_BACKSPACE) || padReset) {
        camZoom = 1.0f;
        SpamMessage(Tr("Cámara restablecida", "Camera reset"), 1000);
      }

      // a dónde ataca el equipo con la pelota (el lado de cada equipo es el que defiende)
      Player *carrier = GetDesignatedPossessionPlayer();
      float attack = carrier->GetTeam()->GetSide() > 0 ? -1.0f : 1.0f;

      int shot = camMode;
      Vector3 ballNow = ball->Predict(0).Get2D();
      Vector3 eye, look;
      float fovDeg = 32.0f;
      cameraNearCap = 1.5f;
      float zoomIn = clamp((1.0f - camZoom) / 0.8f, 0.0f, 1.0f); // 0 hasta 100 %, 1 a 500 %: con mucho zoom se centra en la pelota
      if (shot == e_Cam_FcTele) {
        // FC Tele retransmisión (la de por defecto): de costado, plano medio, gira y se desliza con la jugada
        eye = Vector3(clamp(average.coords[0] * 0.75f, -30.0f, 30.0f), -pitchHalfH - 22.0f, 16.0f);
        look = Vector3(average.coords[0] * 0.95f, average.coords[1] * 0.5f, 0.0f);
        fovDeg = 34.0f;
      } else if (shot == e_Cam_FcCoop) {
        // FC Cooperativa: de costado, más alta y más lejos, se ve más cancha
        eye = Vector3(clamp(average.coords[0] * 0.6f, -26.0f, 26.0f), -pitchHalfH - 30.0f, 30.0f);
        look = Vector3(average.coords[0] * 0.9f, average.coords[1] * 0.35f, 0.0f);
        fovDeg = 40.0f;
      } else if (shot == e_Cam_FcDynamic) {
        // FC Dinámica: baja y cerca, pegada a la pelota
        look = ballNow * 0.75f + average.Get2D() * 0.25f;
        look.coords[1] *= 0.7f;
        eye = Vector3(look.coords[0], -pitchHalfH - 12.0f, 9.0f);
        fovDeg = 36.0f;
      } else if (shot == e_Cam_FcEnd) {
        // FC De fondo a fondo: detrás del equipo que ataca, mirando al arco rival
        endYaw = ApproachAngle(endYaw, attack > 0 ? 0.0f : pi, camCut ? 1.0f : Damp(2.6f));
        look = Vector3(clamp(average.coords[0] + attack * 8.0f, -26.0f, 26.0f), average.coords[1] * 0.6f, 0);
        eye = look - ViewDir(endYaw, 0.42f) * 30.0f * camZoom;
        eye.coords[0] = clamp(eye.coords[0], -pitchHalfW - 6.0f, pitchHalfW + 6.0f);
        fovDeg = 46.0f;
      } else if (shot == e_Cam_FcPro) {
        // FC Pro: detrás de tu jugador (o del que lleva la pelota si nadie controla)
        Player *pro = carrier;
        for (int t = 0; t < 2; t++) if (!GetTeam(t)->GetHumanGamers().empty() && GetTeam(t)->GetHumanGamers().at(0)->GetSelectedPlayer()) pro = GetTeam(t)->GetHumanGamers().at(0)->GetSelectedPlayer();
        Vector3 facing = pro->GetDirectionVec().Get2D();
        if (facing.GetLength() <= 0.1f || !IsInPlay()) facing = Vector3(pro->GetTeam()->GetSide() > 0 ? -1.0f : 1.0f, 0, 0); // pelota quieta (saque): mirando hacia donde ataca
        if (facing.GetLength() > 0.1f) followDir = (followDir + (facing.GetNormalized() - followDir) * Damp(1.6f)).GetNormalized(followDir);
        look = pro->GetPosition().Get2D() + followDir * 4.0f + Vector3(0, 0, 1);
        eye = look - Vector3(followDir.coords[0] * cos(0.32f), followDir.coords[1] * cos(0.32f), -sin(0.32f)) * 17.0f * camZoom;
        fovDeg = 50.0f;
      } else if (shot == e_Cam_PesWide) {
        // PES Ancha: la clásica de costado, plano abierto
        eye = Vector3(clamp(average.coords[0] * 0.5f, -24.0f, 24.0f), -pitchHalfH - 42.0f, 25.0f);
        look = Vector3(average.coords[0], average.coords[1] * 0.4f, 0.0f);
        fovDeg = 31.0f;
      } else if (shot == e_Cam_PesLong) {
        // PES Larga: más lejos y con teleobjetivo, perspectiva más plana
        eye = Vector3(clamp(average.coords[0] * 0.45f, -24.0f, 24.0f), -pitchHalfH - 72.0f, 36.0f);
        look = Vector3(average.coords[0], average.coords[1] * 0.4f, 0.0f);
        fovDeg = 21.0f;
      } else if (shot == e_Cam_PesDynWide) {
        // PES Dinámica ancha: no gira, se desliza en paralelo a la banda persiguiendo la pelota
        float target = clamp(ballNow.coords[0] * 0.65f + average.coords[0] * 0.35f, -pitchHalfW + 12.0f, pitchHalfW - 12.0f);
        dynX += (target - dynX) * (camCut ? 1.0f : Damp(3.0f));
        look = Vector3(dynX, average.coords[1] * 0.4f, 0.0f);
        eye = Vector3(dynX, -pitchHalfH - 34.0f, 22.0f);
        fovDeg = 31.0f;
      } else if (shot == e_Cam_PesFan) {
        // PES Vista de aficionado: desde lo más alto de la tribuna, en la mitad de la cancha; sólo gira
        eye = Vector3(0, -pitchHalfH - 48.0f, 40.0f);
        look = Vector3(average.coords[0] * 0.95f, average.coords[1] * 0.4f, 0.0f);
        fovDeg = 30.0f;
      } else if (shot == e_Cam_Custom) {
        // Personalizada: de costado como la Tele retransmisión; más alta, más atrás (así el ángulo no se vuelve vertical)
        eye = Vector3(clamp(average.coords[0] * 0.7f, -30.0f, 30.0f), -pitchHalfH - (10.0f + camHeight * 0.8f), camHeight);
        look = Vector3(average.coords[0] * 0.95f, average.coords[1] * 0.5f, 0.0f);
        fovDeg = 36.0f;
      } else { // e_Cam_PesLive
        // PES Retransmisión en directo: cámara de TV fija en la mitad de la cancha que gira y hace zoom para mantener el encuadre
        eye = Vector3(0, -pitchHalfH - 18.0f, 14.0f);
        look = Vector3(average.coords[0] * 0.95f, average.coords[1] * 0.5f, 0.0f);
        float dist = (look - eye).GetLength();
        fovDeg = clamp(2.0f * atan(20.0f / dist) * 180.0f / pi, 16.0f, 45.0f); // ~40 m de ancho de plano
      }
      if (shot != e_Cam_FcEnd && shot != e_Cam_FcPro) {
        look += (ballNow - look.Get2D()) * zoomIn;
        fovDeg *= camZoom;
        // las cámaras de costado quedan detrás o encima de la tribuna: el plano cercano la recorta
        cameraNearCap = std::max(1.5f, -eye.coords[1] - pitchHalfH - 3.0f);
      }
      // penal / tiro libre con aro (aim.cpp): tercera persona detrás de la pelota mirando al arco, como en el FIFA.
      // Corta al plano al empezar a apuntar; después del tiro se queda 1,5 s siguiendo la pelota y vuelve suave.
      static int aimCamHold_ms = 0;
      static Vector3 aimCamEye;
      static bool aimCamCorner = false; // córner: como en el PES 6, la cámara del saque sólo hasta que se patea; después, corte a la del usuario
      if (Aim::Active()) {
        aimCamCorner = IsInSetPiece() && carrier->GetTeam()->GetController()->GetSetPieceType() == e_SetPiece_Corner;
        Vector3 ballPos = ball->Predict(0).Get2D();
        Vector3 toGoal = (Vector3(Aim::Target().coords[0], 0, 0) - ballPos).GetNormalized(Vector3(attack, 0, 0));
        if (aimCamHold_ms <= 0) camCut = true;
        aimCamHold_ms = 1500;
        Vector3 side(-toGoal.coords[1], toGoal.coords[0], 0); // un poco al costado, así el que patea no tapa el arco
        aimCamEye = ballPos - toGoal * 9.0f + side * 1.3f + Vector3(0, 0, 3.4f);
        eye = aimCamEye;
        look = Vector3(Aim::Target().coords[0], 0, 0.4f);
        fovDeg = 42.0f;
        cameraNearCap = 0.5f;
      } else if (aimCamHold_ms > 0 && aimCamCorner) {
        aimCamHold_ms = 0;
        aimCamCorner = false;
        camCut = true;
      } else if (aimCamHold_ms > 0) {
        aimCamHold_ms -= 10;
        eye = aimCamEye;
        look = ball->Predict(0);
        fovDeg = 42.0f;
        cameraNearCap = 0.5f;
      }
      { // hat-trick: plano de la selfie con el DT (goalcard.cpp); corta al entrar y al salir
        static bool selfieCam = false;
        Vector3 se, sl;
        float sf;
        bool on = Selfie::Camera(se, sl, sf);
        if (on != selfieCam) camCut = true;
        selfieCam = on;
        if (on) { eye = se; look = sl; fovDeg = sf; cameraNearCap = 0.5f; }
      }
      if (eye.coords[2] < 1.0f) eye.coords[2] = 1.0f;

      // transición suave entre cámaras (y entre jugadas); el realizador corta
      float t = camCut ? 1.0f : Damp(shot == e_Cam_FcDynamic || shot == e_Cam_FcPro ? 5.0f : 8.0f);
      camCut = false;
      camEye += (eye - camEye) * t;
      camLook += (look - camLook) * t;
      camFov += (clamp(fovDeg, 7.0f, 75.0f) - camFov) * t; // 7°: el 500 % de la retransmisión (40° x 0,2)

      eye = camEye;
      Vector3 dir = camLook - eye;
      float horizontal = sqrt(dir.coords[0] * dir.coords[0] + dir.coords[1] * dir.coords[1]);
      // la cámara sin rotar mira hacia abajo: se inclina hacia +y (alrededor de x) y el nodo gira hacia la jugada (alrededor de z)
      cameraOrientation.SetAngleAxis(atan2(horizontal, -dir.coords[2]), Vector3(1, 0, 0));
      cameraNodeOrientation.SetAngleAxis(atan2(-dir.coords[0], dir.coords[1]), Vector3(0, 0, 1));
      cameraNodePosition = eye;
      cameraFOV = camFov;
      cameraFarCap = 260;

    } else if (camMethod == 3) {

      // tele cam

      zoom = (0.6f + zoom * 1.0f) * (1.0f / fov);

      cameraOrientation.SetAngleAxis(0.3f * pi * height + 0.4f * pi * (1.0 - height), Vector3(1, 0, 0));
      cameraNodeOrientation = QUATERNION_IDENTITY;
      Vector3 offset = Vector3(0, -175.0f, 125.0f) * height + Vector3(0, -230.0f, 65.0f) * (1.0 - height);
      cameraNodePosition = average * Vector3(0.9f, 0.7f, 0.2f) + offset * zoom * 0.4f;
      cameraFOV = 15.0f;
      cameraNearCap = 50 + zoom * 10.0f;
      cameraFarCap = 300;

    }

  } else {

    // scorer cam

    camCut = true; // al volver del gol, la cámara del usuario entra sin barrido
    Vector3 selfieEye, selfieLook;
    float selfieFov;
    if (Selfie::Camera(selfieEye, selfieLook, selfieFov)) { // hat-trick: la pose con el DT pasa con el gol todavía en pantalla
      Vector3 dir = selfieLook - selfieEye;
      float horizontal = sqrt(dir.coords[0] * dir.coords[0] + dir.coords[1] * dir.coords[1]);
      cameraOrientation.SetAngleAxis(atan2(horizontal, -dir.coords[2]), Vector3(1, 0, 0));
      cameraNodeOrientation.SetAngleAxis(atan2(-dir.coords[0], dir.coords[1]), Vector3(0, 0, 1));
      cameraNodePosition = selfieEye;
      cameraFOV = selfieFov;
      cameraNearCap = 0.5f;
      cameraFarCap = 220;
      return;
    }
    Vector3 targetPos = ball->Predict(0).Get2D();
    if (lastGoalScorer) {
      targetPos = lastGoalScorer->GetPosition();
    }

    radian rot = (float)goalScoredTimer * 0.0005f;
    // cancha de 60 x 40: girando a 15 m del goleador (que festeja en el banderín) la cámara se metía
    // detrás de los carteles y dentro de la tribuna. Se queda dentro de la cancha, a 8 m o más, y mira al goleador.
    targetPos = targetPos.Get2D();
    Vector3 eye = targetPos + Vector3(0, -1, 0).GetRotated2D(rot) * 15.0f;
    eye.coords[0] = clamp(eye.coords[0], -pitchHalfW + 1.0f, pitchHalfW - 1.0f);
    eye.coords[1] = clamp(eye.coords[1], -pitchHalfH + 1.0f, pitchHalfH - 1.0f);
    if ((targetPos - eye).GetLength() < 8.0f) eye = targetPos - targetPos.GetNormalized(Vector3(0, 1, 0)) * 8.0f; // hacia el centro
    static Vector3 smoothEye; // sin saltos cuando el borde corta el giro
    smoothEye = goalScoredTimer <= 1010 ? eye : smoothEye * 0.97f + eye * 0.03f;
    Vector3 look = targetPos - smoothEye;
    if (look.GetLength() > 0.5f) rot = std::atan2(-look.coords[0], look.coords[1]); // (0,-1) girado rot apunta del goleador a la cámara
    cameraOrientation.SetAngleAxis(0.45f * pi, Vector3(1, 0, 0));
    cameraNodeOrientation.SetAngleAxis(rot, Vector3(0, 0, 1));
    cameraNodePosition = smoothEye + Vector3(0, 0, 3);
    cameraFOV = 35.0f;

    cameraNearCap = 1;
    cameraFarCap = 220;

    if (goalScoredTimer == 6000 && !Cinematic::Active() && !Selfie::Active()) { // en el video no: el menú de repetición frenaba todo
      pause = true;
      sig_OnExtendedReplayMoment(this);
    }
  }
}


// THE SPICE

void Match::Get() {
}

void Match::Process() {

  unsigned long time_ms = EnvironmentManager::GetInstance().GetTime_ms() - gameSequenceInfo.startTime_ms;
  timeSincePreviousProcess_ms = time_ms - GetPreviousProcessTime_ms();
  previousProcessTime_ms = time_ms;
  Aim::Tick(this);
  Intro::Tick(this);
  Cinematic::Tick(this);
  GoalCard::Tick(this);
  Selfie::Tick(this);
  Hinchada::Tick(this);
  Relator::Tick(this);

  if (gameOver) {
    // todonow: just once ^
    sig_OnGameOver(this);
  }

  if (!pause) {

    if (IsInPlay()) {
      CheckBallCollisions(); // todo: should not read geoms during process
    }


    // HIJ IS EEN HONDELUUUL

    referee->Process();


    // ball

    previousBallPos = ball->Predict(0);
    ball->Process();


    // create mental images for the AI to use

    MentalImage *mentalImage = new MentalImage(this);
    mentalImage->TakeSnapshot();
    mentalImages.insert(mentalImages.begin(), mentalImage);
    if (mentalImages.size() > 30) {
      MentalImage *mentalImageToDelete = mentalImages.back();
      mentalImages.pop_back();
      delete mentalImageToDelete;
    }


    // obvious

    teams[0]->UpdateSwitch();
    teams[1]->UpdateSwitch();
    teams[0]->Process();
    teams[1]->Process();
    officials->Process();

    teams[0]->UpdatePossessionStats(true);
    teams[1]->UpdatePossessionStats(true);
    CalculateBestPossessionTeamID();

    if (GetBallRetainer() == 0) {
      signed int bestTeamID = GetBestPossessionTeamID();
      if (bestTeamID != -1) {
        Player *candidate = teams[GetBestPossessionTeamID()]->GetDesignatedTeamPossessionPlayer();
        if (candidate != GetDesignatedPossessionPlayer()) {
          unsigned int designatedTime = GetDesignatedPossessionPlayer()->GetTimeNeededToGetToBall_ms();
          unsigned int candidateTime = candidate->GetTimeNeededToGetToBall_ms();
          float timeRating = (float)(candidateTime + 10) / (float)(designatedTime + 10);
          if (timeRating < 0.85f) designatedPossessionPlayer = candidate;
        }
      } else {
        // just stick with current team
        designatedPossessionPlayer = teams[GetDesignatedPossessionPlayer()->GetTeamID()]->GetDesignatedTeamPossessionPlayer();
      }
    } else {
      designatedPossessionPlayer = GetBallRetainer();
    }

    //if (GetDebugMode() == e_DebugMode_Tactical)
    //GetLargeDebugCircle()->SetPosition(designatedPossessionPlayer->GetPosition());

    CheckHumanoidCollisions(); // todo: should not read geoms during process


    // crowd excitement

    if (GetBestPossessionTeamID() != -1) {
      float cur_excitement;
      if (!IsGoalScored()) {
        if (IsInPlay()) {
          float distance = (Vector3(pitchHalfW * -teams[GetBestPossessionTeamID()]->GetSide(), 0, 0) - GetPlayer(teams[GetBestPossessionTeamID()]->GetBestPossessionPlayerID())->GetPosition()).GetLength();
          distance = clamp(distance / 80.0f, 0.3f, 0.7f);
          cur_excitement = 1.0f - distance;
          cur_excitement = pow(cur_excitement, 1.2f);
        } else {
          cur_excitement = 0.2f;
        }
      } else {
        cur_excitement = 1.0f;
      }
      if (cur_excitement > excitement) {
        // fast rise
        excitement = clamp(excitement * 0.98f + cur_excitement * 0.02f, 0.0f, 1.0f);
      } else {
        // slow decay
        excitement = clamp(excitement * 0.998f + cur_excitement * 0.002f, 0.0f, 1.0f);
      }
      crowd01->SetGain((excitement) * 0.5f * GetConfiguration()->GetReal("audio_volume", 0.5f));
      crowd02->SetGain(clamp((excitement - 0.3f) * 1.43f, 0.0f, 1.0f) * 0.5f * GetConfiguration()->GetReal("audio_volume", 0.5f));
    }


    // time

    if (IsInPlay() && !IsInSetPiece()) matchTime_ms += 10 * (1.0f / matchDurationFactor);
    // al cumplirse el tiempo reglamentario se sortea el agregado (1-3 en el 1.º tiempo, 2-5 en el 2.º); el árbitro lo cumple siempre
    if (addedMinutes == 0 && PhaseEnd_ms() && matchTime_ms > PhaseEnd_ms()) {
      bool second = matchPhase == e_MatchPhase_2ndHalf || matchPhase == e_MatchPhase_2ndExtraTime;
      addedMinutes = second ? 2 + rand() % 4 : 1 + rand() % 3;
      Log(e_Notice, "Match", "agregado", "+" + int_to_str(addedMinutes) + " en el minuto " + int_to_str(matchTime_ms / 60000));
    }
    actualTime_ms += 10;
    { // DIAG_QUIETO: pelota en juego clavada 5 s en el mismo lugar, o pelota parada que no se saca en 10 s (CREADORES_DIAG=1)
      static bool diag = getenv("CREADORES_DIAG") != 0;
      static unsigned long since = 0, lastReport = 0, spSince = 0;
      static Vector3 anchor;
      if (diag) {
        Vector3 b = ball->Predict(0);
        bool live = inPlay && !inSetPiece && !IsGoalScored();
        if (!live || (b - anchor).GetLength() > 2.0f) { anchor = b; since = actualTime_ms; }
        if (!(inSetPiece && !inPlay) && !(inPlay && inSetPiece)) spSince = actualTime_ms;
        bool stuck = live && actualTime_ms - since > 5000, spStuck = inSetPiece && actualTime_ms - spSince > 10000;
        if ((stuck || spStuck) && actualTime_ms - lastReport > 5000) {
          lastReport = actualTime_ms;
          Player *d = designatedPossessionPlayer;
          std::string who;
          for (int t = 0; t < 2; t++) for (Player *p : teams[t]->GetAllPlayers()) if (p->IsActive() && (p->GetPosition() - b).GetLength() < 6.0f)
            who += " " + int_to_str(t) + ":" + p->GetPlayerData()->GetLastName() + "(" + real_to_str((p->GetPosition() - b).GetLength()).substr(0, 3) + "m," + real_to_str(p->GetMovement().GetLength()).substr(0, 3) + ")" + (teams[t]->IsHumanControlled(p->GetID()) ? "H" : "");
          Log(e_Notice, "DIAG", stuck ? "pelota_clavada" : "pelota_parada_sin_sacar", "t=" + int_to_str(matchTime_ms / 1000) + " inPlay=" + int_to_str(inPlay) + " setPiece=" + int_to_str(inSetPiece) +
              " pelota=" + real_to_str(b.coords[0]).substr(0, 6) + "," + real_to_str(b.coords[1]).substr(0, 6) + "," + real_to_str(b.coords[2]).substr(0, 5) + " vel=" + real_to_str(ball->GetMovement().GetLength()).substr(0, 4) +
              " designado=" + (d ? int_to_str(d->GetTeamID()) + ":" + d->GetPlayerData()->GetLastName() + (d->HasPossession() ? "(pos)" : "") : std::string("-")) + " cerca:" + who);
          fflush(stdout);
        }
      }
    }
    if (IsGoalScored()) goalScoredTimer += 10; else goalScoredTimer = 0;

    if (IsInPlay() && !IsInSetPiece()) GetMatchData()->AddPossessionTime_10ms(designatedPossessionPlayer->GetTeamID());


    // check for goals

    bool t1goal = CheckForGoal(teams[0]->GetSide());
    bool t2goal = CheckForGoal(teams[1]->GetSide());
    if (t1goal) ballIsInGoal = true;
    if (t2goal) ballIsInGoal = true;
    if (IsInPlay()) {
      if (t1goal) {
        matchData->SetGoalCount(teams[1]->GetID(), matchData->GetGoalCount(1) + 1);
        scoreboard->SetGoalCount(1, matchData->GetGoalCount(1));
        goalScored = true;
        lastGoalTeamID = teams[1]->GetID();
        teams[1]->GetController()->UpdateTactics();
      }
      if (t2goal) {
        matchData->SetGoalCount(teams[0]->GetID(), matchData->GetGoalCount(0) + 1);
        scoreboard->SetGoalCount(0, matchData->GetGoalCount(0));
        goalScored = true;
        lastGoalTeamID = teams[0]->GetID();
        teams[0]->GetController()->UpdateTactics();
      }
      if (t1goal || t2goal) {
        Recorder::Event("gol");
        Hinchada::Goal(GetLastGoalTeamID());

        // find out who scored
        bool ownGoal = true;
        if (GetLastTouchTeamID(e_TouchType_Intentional_Kicked) == GetLastGoalTeamID() || GetLastTouchTeamID(e_TouchType_Intentional_Nonkicked) == GetLastGoalTeamID()) ownGoal = false;

        Log(e_Notice, "Match", "gol", "equipo " + int_to_str(GetLastGoalTeamID()) + " ultimo toque: pie " + int_to_str(GetLastTouchTeamID(e_TouchType_Intentional_Kicked)) + " cabeza " + int_to_str(GetLastTouchTeamID(e_TouchType_Intentional_Nonkicked)) +
            " cualquiera " + int_to_str(GetLastTouchTeamID()) + " jugador " + (teams[GetLastGoalTeamID()]->GetLastTouchPlayer() ? "si" : "no") + (ownGoal ? " en contra" : ""));
        if (!ownGoal) {
          lastGoalScorer = teams[GetLastGoalTeamID()]->GetLastTouchPlayer();
          // sin cartel: la carta del goleador sale en 3D antes del saque del medio (goalcard.cpp)
          if (lastGoalScorer) GoalCard::Scored(lastGoalScorer->GetPlayerData()->GetDatabaseID(), GetLastGoalTeamID());
          Selfie::Goal(this, lastGoalScorer); // el 3.º del mismo jugador: selfie con el DT
        }

        else { // own goal
          lastGoalScorer = teams[abs(GetLastGoalTeamID() - 1)]->GetLastTouchPlayer();
          // sin texto de gol (también en contra)
        }

        Relator::Event(ownGoal ? "gol_en_contra" : "gol", lastGoalScorer);
        MatchBridge::OnGoal(GetLastGoalTeamID(), lastGoalScorer ? lastGoalScorer->GetPlayerData()->GetDatabaseID() : -1, ownGoal, matchTime_ms);
        Career::OnGoal(GetLastGoalTeamID(), lastGoalScorer ? lastGoalScorer->GetPlayerData()->GetDatabaseID() : -1, ownGoal); // goleadores del modo carrera
        goalLog[GetLastGoalTeamID() & 1].push_back((lastGoalScorer ? lastGoalScorer->GetPlayerData()->GetLastName() : std::string("Gol")) + " " + int_to_str(matchTime_ms / 60000 + 1) + "'" + (ownGoal ? " (e/c)" : ""));

      }
    }


    // average possession side

    if (IsInPlay()) {
      if (GetBestPossessionTeamID() >= 0) {
        float sideValue = 0;
        sideValue += (GetTeam(0)->GetFadingTeamPossessionAmount() - 0.5f) * GetTeam(0)->GetSide();
        sideValue += (GetTeam(1)->GetFadingTeamPossessionAmount() - 0.5f) * GetTeam(1)->GetSide();
        possessionSideHistory->Insert(sideValue);
      }
    }


    if (GetReferee()->GetBuffer().active == true &&
        (GetReferee()->GetCurrentFoulType() == 2 || GetReferee()->GetCurrentFoulType() == 3) &&
        GetReferee()->GetBuffer().stopTime < GetActualTime_ms() - 1000) {

      if (GetReferee()->GetBuffer().prepareTime > GetActualTime_ms()) { // FOUL, film referee
        SetAutoUpdateIngameCamera(false);
        FollowCamera(cameraOrientation, cameraNodeOrientation, cameraNodePosition, cameraFOV, officials->GetReferee()->GetPosition() + Vector3(0, 0, 0.8f), 1.5f);
        cameraNearCap = 1;
        cameraFarCap = 220;
        if (officials->GetReferee()->GetCurrentFunctionType() == e_FunctionType_Special) referee->AlterSetPiecePrepareTime(GetActualTime_ms() + 1000);
      } else { // back to normal
        SetAutoUpdateIngameCamera(true);
      }

    }

  } // end if !pause

  if (autoUpdateIngameCamera) UpdateIngameCamera();

  Vector3 introEye, introLook;
  float introFov;
  const bool scripted = scriptFov > 0; // la de los guiones manda sobre todas, también sobre la presentación
  if (scripted) { introEye = scriptEye; introLook = scriptLook; introFov = scriptFov; }
  if (scripted || Cinematic::Camera(this, introEye, introLook, introFov) || Intro::Camera(this, introEye, introLook, introFov)) { // presentación del partido
    Vector3 dir = introLook - introEye;
    float horizontal = sqrt(dir.coords[0] * dir.coords[0] + dir.coords[1] * dir.coords[1]);
    cameraOrientation.SetAngleAxis(atan2(horizontal, -dir.coords[2]), Vector3(1, 0, 0));
    cameraNodeOrientation.SetAngleAxis(atan2(-dir.coords[0], dir.coords[1]), Vector3(0, 0, 1));
    cameraNodePosition = introEye;
    cameraFOV = introFov;
    cameraNearCap = 0.5f;
    cameraFarCap = 700;
  } else if (!pause) {
    unsigned int zoomTime = 2000;
    unsigned int startTime = 0;
    if (actualTime_ms < zoomTime + startTime) { // nice effect at the start

      Quaternion initialOrientation = QUATERNION_IDENTITY;
      initialOrientation.SetAngleAxis(0.0f * pi, Vector3(1, 0, 0));
      Quaternion zOrientation = QUATERNION_IDENTITY;
      initialOrientation = zOrientation * initialOrientation;

      Vector3 initialPosition = Vector3(0.0f, 0.0f, 60.0);

      int subTime = clamp(actualTime_ms - startTime, 0, zoomTime);
      float bias = subTime / (float)(zoomTime);
      bias *= pi;
      bias = sin(bias - 0.5f * pi) * -0.5f + 0.5f;

      cameraOrientation = cameraOrientation.GetSlerped(bias, QUATERNION_IDENTITY);
      cameraNodeOrientation = cameraNodeOrientation.GetSlerped(bias, initialOrientation);
      cameraNodePosition = cameraNodePosition * (1.0f - bias) + initialPosition * bias;
      cameraFOV = cameraFOV * (1.0f - bias) + 40 * bias;
      cameraNearCap = cameraNearCap * (1.0f - bias) + 2.0f * bias;

    }
  } // end if !pause


  // tactics debug

  if (tacticsDebug && actualTime_ms % 1000 == 0) {
    for (unsigned int teamID = 0; teamID < 2; teamID++) {

      const TeamTactics &tactics = matchData->GetTeamData(teamID)->GetTactics();
      const map_Properties *userMods = tactics.userProperties.GetProperties();
      map_Properties::const_iterator tacIter = userMods->begin();
      int i = 0;
      while (tacIter != userMods->end()) {
        //printf("setting tactical debug item %s (%s)\n", (*tacIter).first.c_str(), (*tacIter).second.c_str());
        float userValue = atof((*tacIter).second.c_str());
        float autoValue = 0.0f;//autoTacticsModifiers.GetReal((*tacIter).first.c_str(), 0.5f);
        //float liveValue = liveTacticsModifiers.GetReal((*tacIter).first.c_str(), 0.5f);
        //printf("%s for team %i (entry %i): %f %f %f\n", (*tacIter).first.c_str(), teamID, i, userValue, autoValue, liveValue);
        tacticsDebug->SetValue(i, 0, teamID, userValue);
        tacticsDebug->SetValue(i, 1, teamID, autoValue);
        //tacticsDebug->SetValue(i, 2, teamID, liveValue);
        tacIter++;
        i++;
      }
    }
  }


  // log

  if (!pause && _positionLogging) {
    std::string frame = "frame" + int_to_str(GetActualTime_ms() / 10) + ":\n";
    positionLogFile << frame.c_str();

    Vector3 pos = ball->Predict(0);
    std::string bla = "    ball: " + real_to_str(pos.coords[0]) + ", " + real_to_str(pos.coords[1]) + ", " + real_to_str(pos.coords[2]) + "\n";
    positionLogFile << bla.c_str();

    std::vector<Player*> playas;
    int count = 1;
    for (int teamID = 0; teamID < 2; teamID++) {
      bla = "    team" + int_to_str(teamID + 1) + ":\n";
      positionLogFile << bla.c_str();
      GetActiveTeamPlayers(teamID, playas);
      for (unsigned int i = 0; i < playas.size(); i++) {
        Vector3 pos = playas.at(i)->GetPosition();
        bla = "        player" + int_to_str(count) + ": " + real_to_str(pos.coords[0]) + ", " + real_to_str(pos.coords[1]) + ", 0\n";
        positionLogFile << bla.c_str();
        count++;
      }
      playas.clear();
    }

    positionLogFile << bla.c_str();
  }

  iterations.Lock();
  iterations.data++;
  iterations.Unlock();
}

void Match::PreparePutBuffers() {

  gameSequenceInfo = GetScheduler()->GetTaskSequenceInfo("game");
  unsigned long time_ms = EnvironmentManager::GetInstance().GetTime_ms() - gameSequenceInfo.startTime_ms;
  timeSincePreviousPreparePut_ms = time_ms - GetPreviousPreparePutTime_ms();
  previousPreparePutTime_ms = time_ms;

  // snapshot time is the time that is 'represented' by the snapshot
  unsigned long snapshotTime_ms = gameSequenceInfo.timesRan * gameSequenceInfo.sequenceTime_ms;
  //printf("%lu, %lu\n", (GetIterations() - 1) * 10, gameSequenceInfo.timesRan * gameSequenceInfo.sequenceTime_ms);
  //printf("PREP time: %lu, snapshot time: %lu, actual time: %lu\n", time_ms, snapshotTime_ms, actualTime_ms);

  if (!GetPause()) {
    ball->PreparePutBuffers(snapshotTime_ms);
    teams[0]->PreparePutBuffers(snapshotTime_ms);
    teams[1]->PreparePutBuffers(snapshotTime_ms);
    officials->PreparePutBuffers(snapshotTime_ms);
  }

  buf_cameraOrientation.SetValue(cameraOrientation, snapshotTime_ms);
  buf_cameraNodeOrientation.SetValue(cameraNodeOrientation, snapshotTime_ms);

  // test fun!
  //float xfun = sin((float)EnvironmentManager::GetInstance().GetTime_ms() * 0.001f) * 60;
  //float xfun = sin((float)(EnvironmentManager::GetInstance().GetTime_ms() + PredictFrameTimeToGo_ms(7)) * 0.001f) * 60;
  //float xfun = sin(snapshotTime_ms * 0.001f) * 60.0f;
  //buf_cameraNodePosition.SetValue(cameraNodePosition + Vector3(xfun, 0, 0), snapshotTime_ms);
  buf_cameraNodePosition.SetValue(cameraNodePosition, snapshotTime_ms);

  //printf("timetogo prediction: %i ms\n", PredictFrameTimeToGo_ms(7));

  buf_cameraFOV.SetValue(cameraFOV, snapshotTime_ms);
  buf_cameraNearCap = cameraNearCap;
  buf_cameraFarCap = cameraFarCap;

  buf_matchTime_ms = matchTime_ms;
  buf_actualTime_ms = actualTime_ms;
}

void Match::FetchPutBuffers() {

  if (GetIterations() < 1) return; // no processes done yet

  unsigned long time_ms = EnvironmentManager::GetInstance().GetTime_ms() - gameSequenceInfo.startTime_ms;
  timeSincePreviousPut_ms = time_ms - GetPreviousPutTime_ms();
  previousPutTime_ms = time_ms;
  unsigned long putTime_ms = time_ms;// - gameSequenceInfo.startTime_ms; // test: + PredictFrameTimeToGo_ms(7) - 15;
  //printf("FETCH time: %lu - seqstarttime: %lu = put time: %lu, times ran * 10: %i\n", time_ms, gameSequenceInfo.startTime_ms, putTime_ms, (int)gameSequenceInfo.timesRan * gameSequenceInfo.sequenceTime_ms);
  //printf("FETCH buf - snapshot time delta: %i\n", (int)putTime_ms - (int)gameSequenceInfo.timesRan * gameSequenceInfo.sequenceTime_ms);
  fetchedbuf_timeDelta = (int)putTime_ms - (int)gameSequenceInfo.timesRan * gameSequenceInfo.sequenceTime_ms;

  fetchedbuf_matchTime_ms = buf_matchTime_ms;
  fetchedbuf_actualTime_ms = buf_actualTime_ms;

  fetchedbuf_cameraOrientation = buf_cameraOrientation.GetValue(putTime_ms);
  fetchedbuf_cameraNodeOrientation = buf_cameraNodeOrientation.GetValue(putTime_ms);
  fetchedbuf_cameraNodePosition = buf_cameraNodePosition.GetValue(putTime_ms);
  fetchedbuf_cameraFOV = buf_cameraFOV.GetValue(putTime_ms);
  fetchedbuf_cameraNearCap = buf_cameraNearCap;
  fetchedbuf_cameraFarCap = buf_cameraFarCap;

  if (!GetPause()) {
    ball->FetchPutBuffers(putTime_ms);
    teams[0]->FetchPutBuffers(putTime_ms);
    teams[1]->FetchPutBuffers(putTime_ms);
    officials->FetchPutBuffers(putTime_ms);
  }
}

void Match::Put() {

  if (GetIterations() < 2) return; // no processes done yet (todo: this is not the correct way to measure that :p)

  // fun!
  //sunNode->SetPosition(Vector3(sin(buf_actualTime_ms * 0.001) * 3000, cos(buf_actualTime_ms * 0.001) * 3000, 1000.0));

/*
  unsigned long time_ms = EnvironmentManager::GetInstance().GetTime_ms();
  timeSincePreviousPut_ms = time_ms - GetPreviousPutTime_ms();
  previousPutTime_ms = time_ms;
  unsigned long putTime_ms = time_ms - gameSequenceInfo.startTime_ms; // test: + PredictFrameTimeToGo_ms(7) - 15;
  //printf("PUT time: %lu - seqstarttime: %lu = put time: %lu, times ran * 10: %i\n", time_ms, gameSequenceInfo.startTime_ms, putTime_ms, (int)gameSequenceInfo.timesRan * gameSequenceInfo.sequenceTime_ms);
  //printf("PUT put - snapshot time delta: %i\n", (int)putTime_ms - (int)gameSequenceInfo.timesRan * gameSequenceInfo.sequenceTime_ms);
*/

  camera->SetPosition(Vector3(0, 0, 0), false);
  camera->SetRotation(fetchedbuf_cameraOrientation, false);
  cameraNode->SetPosition(fetchedbuf_cameraNodePosition, false);
/*
  int targetTime = EnvironmentManager::GetInstance().GetTime_ms() - 10;
  float bias = NormalizedClamp(targetTime, buf_testTime[0], buf_testTime[1] + 1);
  //printf("%i (%i - %i)\n", targetTime, buf_testTime[0], buf_testTime[1]);

  unsigned long time_ms = EnvironmentManager::GetInstance().GetTime_ms();
  int diff = buf_testTime[1] - buf_testTime[0];
  printf("%i to %i (%i)\n", buf_testTime[0] - time_ms, buf_testTime[1] - time_ms, diff);

  //printf("%f\n", bias);
  Vector3 resultPos = buf_testPos[0] * (1.0f - bias) + buf_testPos[1] * bias;
  cameraNode->SetPosition(resultPos, false);
*/

  cameraNode->SetRotation(fetchedbuf_cameraNodeOrientation, false);
  camera->SetFOV(fetchedbuf_cameraFOV);
  camera->SetCapping(fetchedbuf_cameraNearCap, fetchedbuf_cameraFarCap);

  if (!GetPause()) {

    if (GetDebugMode() == e_DebugMode_AI) {
      int contextW, contextH, bpp; // context
      GetScene2D()->GetContextSize(contextW, contextH, bpp);
      //fade out effect
      GetDebugOverlay()->SetAlpha(0.5f);
    }

/*
    // side view hack
    Quaternion rot;
    rot.SetAngleAxis(pi * 0.5, Vector3(1, 0, 0));
    camera->SetPosition(Vector3(0, 0, 0), false);
    camera->SetRotation(rot, false);
    cameraNode->SetRotation(QUATERNION_IDENTITY, false);
    cameraNode->SetPosition(Vector3(0, -60, 1), false);
    camera->SetFOV(2);
*/

    ball->Put();
    teams[0]->Put();
    teams[1]->Put();
    officials->Put();

    { // sombras de contacto (sólo se usan sin mapa de sombras): posición dibujada de cada jugador y de la pelota
      int n = 0;
      std::vector<PlayerBase*> all;
      for (int t = 0; t < 2; t++) { std::vector<Player*> ps; teams[t]->GetActivePlayers(ps); all.insert(all.end(), ps.begin(), ps.end()); }
      officials->GetPlayers(all);
      for (unsigned int i = 0; i < all.size() && n < 39; i++) {
        Vector3 p = all[i]->GetHumanoidNode()->GetDerivedPosition();
        float *d = &blunted::blobShadows.data[n++ * 3]; d[0] = p.coords[0]; d[1] = p.coords[1]; d[2] = 1.8f;
      }
      Vector3 b = ball->GetBallGeom()->GetDerivedPosition();
      float *d = &blunted::blobShadows.data[n++ * 3]; d[0] = b.coords[0]; d[1] = b.coords[1]; d[2] = -std::max(b.coords[2] - 0.11f, 0.0f); // negativa = pelota (altura sobre el césped)
      blunted::blobShadows.count = n;
    }

  } else { // pause
    ProcessReplayMessages();
  }

  GetDynamicNode()->RecursiveUpdateSpatialData(e_SpatialDataType_Both);

  if (!pause) {

    teams[0]->Put2D();
    teams[1]->Put2D();

    //if (buf_actualTime_ms % 100 == 0) { // a better way would be to count iterations (this modulo is irregular since not all process runs are put)
      // clock

      int seconds = (int)(fetchedbuf_matchTime_ms / 1000.0) % 60;
      int minutes = (int)(fetchedbuf_matchTime_ms / 60000.0);

      std::string timeStr = "";
      if (minutes < 10) timeStr += "0";
      timeStr += int_to_str(minutes);
      timeStr += ":";
      if (seconds < 10) timeStr += "0";
      timeStr += int_to_str(seconds);
      if (addedMinutes > 0) timeStr += "  +" + int_to_str(addedMinutes);
      if (creadoresSpeed > 1) timeStr += "  x" + int_to_str(creadoresSpeed);
      scoreboard->SetTimeStr(timeStr);
    //}

    if (messageCaptionRemoveTime_ms <= fetchedbuf_actualTime_ms) messageCaption->Hide();
    { void FoulCardTick(); FoulCardTick(); } // menu/ingame/scoreboard.cpp


    // radar: en penales y tiros libres se oculta, como en el FIFA (con la cámara detrás del pateador lo tapaba)
    bool hideRadar = Aim::Active() || Intro::Active() || Cinematic::Active() || BenchPanelShows2D() || Selfie::Active(); // y en la presentación del partido
    if (hideRadar == radar->IsVisible()) { if (hideRadar) radar->Hide(); else radar->Show(); }
    bool hideHud = Intro::Active() || Cinematic::Active() || BenchPanelShows2D();
    if (hideHud == hud->IsVisible()) { if (hideHud) hud->Hide(); else hud->Show(); }
    if (Cinematic::Active()) { if (scoreboard->IsVisible()) scoreboard->Hide(); messageCaption->Hide(); } // el video va limpio
    radar->Put();
    hud->Put();


    if (tacticsDebug) {
      tacticsDebug->Redraw();
    }


    UpdateGoalNetting(GetBall()->BallTouchesNet());

    // replay
    CaptureReplayFrame(fetchedbuf_actualTime_ms + fetchedbuf_timeDelta);

    if (GetDebugMode() == e_DebugMode_AI) GetDebugOverlay()->OnChange();

  } else {
    teams[0]->Hide2D();
    teams[1]->Hide2D();
  }

}

boost::intrusive_ptr<Node> Match::GetDynamicNode() {
  return dynamicNode;
}

void Match::ApplyReplayFrame(unsigned long replayTime_ms) {

  for (unsigned int i = 0; i < replay.size(); i++) {

    /* todo: smoothing
    std::map<unsigned long, ReplayFrame>::iterator iter1 = replay.at(i).frames.find(first_ms);
    if (iter1 == replay.at(i).frames.end()) printf("FRAME NOT FOUND, SHOULD NOT HAPPEN AAARGHH\n");
    std::map<unsigned long, ReplayFrame>::iterator iter2 = replay.at(i).frames.find(last_ms);
    if (iter2 == replay.at(i).frames.end()) printf("FRAME NOT FOUND, SHOULD NOT HAPPEN AAARGHH\n");
    */

    boost::circular_buffer<ReplaySpatialFrame>::iterator iter = replay.at(i)->frames.begin();
    while (iter != replay.at(i)->frames.end()) {
      if (iter->frameTime_ms >= replayTime_ms) {
        boost::circular_buffer<ReplaySpatialFrame>::iterator iterPrev = iter;
        if (iterPrev != replay.at(i)->frames.begin()) iterPrev--;
        const ReplaySpatialFrame &frame1 = *iterPrev;//->frames.at(frame - 1);
        const ReplaySpatialFrame &frame2 = *iter;//->frames.at(frame);
        int count = frame2.frameTime_ms - frame1.frameTime_ms;
        int offset = replayTime_ms - frame1.frameTime_ms;
        if (count == 0) count = 1; // never divide by zero, will implode universe
        float bias = (float)offset / (float)count;
        //printf("bias: %f\n", bias);

        replay.at(i)->spatial->SetPosition(frame1.position * (1.0f - bias) + frame2.position * bias, false);
        //frame1.orientation.MakeSameNeighborhood(frame2.orientation); only needed for Lerp
        replay.at(i)->spatial->SetRotation(frame1.orientation.GetSlerped(bias, frame2.orientation).GetNormalized(), false);
        replay.at(i)->spatial->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
        break;
      }
      iter++;
    }

  }

  std::vector<Player*> players;
  GetActiveTeamPlayers(0, players);
  GetActiveTeamPlayers(1, players);
  for (unsigned int i = 0; i < players.size(); i++) {
    players.at(i)->UpdateFullbodyNodes();
  }
  std::vector<PlayerBase*> playerOfficials;
  GetOfficialPlayers(playerOfficials);
  for (unsigned int i = 0; i < playerOfficials.size(); i++) {
    playerOfficials.at(i)->UpdateFullbodyNodes();
  }

  boost::circular_buffer<ReplayBallTouchesNetFrame>::iterator iter = replayBallTouchesNetFrames.begin();
  while (iter != replayBallTouchesNetFrames.end()) {
    if (iter->frameTime_ms >= replayTime_ms) {
      bool ballTouchesNet = (*iter).ballTouchesNet;
      UpdateGoalNetting(ballTouchesNet);
      break;
    }
    iter++;
  }
}

void Match::GetReplaySpatials(std::list < boost::intrusive_ptr<Spatial> > &spatials) {

  spatials.push_back(teams[0]->GetSceneNode());
  teams[0]->GetSceneNode()->GetSpatials(spatials);
  spatials.push_back(teams[1]->GetSceneNode());
  teams[1]->GetSceneNode()->GetSpatials(spatials);
  spatials.push_back(ball->GetBallGeom());
  spatials.push_back(GetGreenDebugPilon());
  spatials.push_back(GetBlueDebugPilon());
  spatials.push_back(GetYellowDebugPilon());
  spatials.push_back(GetRedDebugPilon());
  spatials.push_back(GetSmallDebugCircle1());
  spatials.push_back(GetSmallDebugCircle2());
  spatials.push_back(GetLargeDebugCircle());
  spatials.push_back(officials->GetYellowCardGeom());
  spatials.push_back(officials->GetRedCardGeom());

  std::vector<Player*> players;
  GetActiveTeamPlayers(0, players);
  GetActiveTeamPlayers(1, players);
  for (unsigned int i = 0; i < players.size(); i++) {
    spatials.push_back(players.at(i)->GetHumanoidNode());
    players.at(i)->GetHumanoidNode()->GetSpatials(spatials);
  }
  std::vector<PlayerBase*> playerOfficials;
  GetOfficialPlayers(playerOfficials);
  for (unsigned int i = 0; i < playerOfficials.size(); i++) {
    spatials.push_back(playerOfficials.at(i)->GetHumanoidNode());
    playerOfficials.at(i)->GetHumanoidNode()->GetSpatials(spatials);
  }

}

void Match::CaptureReplayFrame(unsigned long replayTime_ms) {
  for (unsigned int i = 0; i < replay.size(); i++) {

    Vector3 pos = replay.at(i)->spatial->GetPosition();
    Quaternion orient = replay.at(i)->spatial->GetRotation();

    ReplaySpatialFrame frame;
    frame.frameTime_ms = replayTime_ms;
    frame.position = pos;
    frame.orientation = orient;
    replay.at(i)->frames.push_back(frame);

  }

  ReplayBallTouchesNetFrame ballTouchesNetFrame;
  ballTouchesNetFrame.frameTime_ms = replayTime_ms;
  ballTouchesNetFrame.ballTouchesNet = GetBall()->BallTouchesNet();
  replayBallTouchesNetFrames.push_back(ballTouchesNetFrame);
}

bool Match::CheckForGoal(signed int side) {
  if (fabs(ball->Predict(10).coords[0]) < pitchHalfW - 1.0) return false;

  Line line;
  line.SetVertex(0, previousBallPos);
  line.SetVertex(1, ball->Predict(0));

  Triangle goal1;
  goal1.SetVertex(0, Vector3((pitchHalfW + lineHalfW + 0.11f) * side, 3.7f, 0));
  goal1.SetVertex(1, Vector3((pitchHalfW + lineHalfW + 0.11f) * side, -3.7f, 0));
  goal1.SetVertex(2, Vector3((pitchHalfW + lineHalfW + 0.11f) * side, 3.7f, 2.5f));
  goal1.SetNormals(Vector3(-side, 0, 0));
  Triangle goal2;
  goal2.SetVertex(0, Vector3((pitchHalfW + lineHalfW + 0.11f) * side, -3.7f, 0));
  goal2.SetVertex(1, Vector3((pitchHalfW + lineHalfW + 0.11f) * side, -3.7f, 2.5f));
  goal2.SetVertex(2, Vector3((pitchHalfW + lineHalfW + 0.11f) * side, 3.7f, 2.5f));
  goal2.SetNormals(Vector3(-side, 0, 0));

  //match->SetDebugPilon(Vector3(55 * side, 3.66, 2.44));
  //match->SetDebugPilon2(line.GetVertex(1));

  Vector3 intersectVec;
  bool intersect = goal1.IntersectsLine(line, intersectVec);
  if (!intersect) {
    intersect = goal2.IntersectsLine(line, intersectVec);
  }

  // extra check: ball could have gone 'in' via the side netting, if line begin == inside pitch, but outside of post, and line end == in goal. disallow!
  if (fabs(previousBallPos.coords[1]) > goalHalfWidth && fabs(previousBallPos.coords[0]) > pitchHalfW - lineHalfW - 0.11) return false;

  if (intersect) return true; else return false;
}

void Match::CalculateBestPossessionTeamID() {
  if (GetBallRetainer() != 0) {
    int retainTeamID = GetBallRetainer()->GetTeamID();
    bestPossessionTeamID = retainTeamID;
  } else {
    int bestTime_ms[2] = { 100000, 100000 };
    for (int teamID = 0; teamID < 2; teamID++) {
      bestTime_ms[teamID] = teams[teamID]->GetTimeNeededToGetToBall_ms();
    }

    if (bestTime_ms[0] < bestTime_ms[1]) bestPossessionTeamID = 0;
    else if (bestTime_ms[0] > bestTime_ms[1]) bestPossessionTeamID = 1;
    else if (bestTime_ms[0] == bestTime_ms[1]) bestPossessionTeamID = -1;
  }
}

void Match::CheckHumanoidCollisions() {
  std::vector<Player*> players;

  GetTeam(0)->GetActivePlayers(players);
  GetTeam(1)->GetActivePlayers(players);

  // outer vectors index == players[] index
  std::vector < std::vector<PlayerBounce> > playerBounces;

  // insert an empty entry for every player
  for (unsigned int i1 = 0; i1 < players.size(); i1++) {
    std::vector<PlayerBounce> bounce;
    playerBounces.push_back(bounce);
  }

  // check each combination of humanoids once
  for (unsigned int i1 = 0; i1 < players.size() - 1; i1++) {
    for (unsigned int i2 = i1 + 1; i2 < players.size(); i2++) {
      Vector3 tripVec1, tripVec2;
      CheckHumanoidCollision(players.at(i1), players.at(i2), playerBounces.at(i1), playerBounces.at(i2));
    }
  }

  // do bouncy magic
  for (unsigned int i1 = 0; i1 < players.size(); i1++) {

    float totalForce = 0.0f;

    //if (playerBounces.at(i1).size() > 0) printf("  player %i.. ", players.at(i1)->GetID());

    for (unsigned int i2 = 0; i2 < playerBounces.at(i1).size(); i2++) {

      const PlayerBounce &bounce = playerBounces.at(i1).at(i2);
      totalForce += bounce.force;

    }

    if (totalForce > 0.0f) {

      //if (playerBounces.at(i1).size() > 0) printf("%f, %f; ", totalBias, multiplier);

      Vector3 bounceVec;
      for (unsigned int i2 = 0; i2 < playerBounces.at(i1).size(); i2++) {

        const PlayerBounce &bounce = playerBounces.at(i1).at(i2);
        bounceVec += (bounce.opp->GetMovement() - players.at(i1)->GetMovement()) * bounce.force * (bounce.force / totalForce);

        // //SetGreenDebugPilon(bounce.opp->GetPosition() + bounce.opp->GetMovement());
        // if (players.at(i1)->GetTeamID() == 0) {
        //   SetRedDebugPilon(players.at(i1)->GetPosition() + players.at(i1)->GetMovement());
        // } else {
        //   SetGreenDebugPilon(players.at(i1)->GetPosition() + players.at(i1)->GetMovement());
        // }

      }

      //if (playerBounces.at(i1).size() > 0) printf("\n");
      // okay, accumulated all, now distribute them in normalized fashion
      players.at(i1)->OffsetPosition(bounceVec * 0.01f * 1.0f);
      //printf("moving player %i\n", i1);
    }

  }

}

void Match::CheckHumanoidCollision(Player *p1, Player *p2, std::vector<PlayerBounce> &p1Bounce, std::vector<PlayerBounce> &p2Bounce) {
  float distanceFactor = 0.72f;
  float bouncePlayerRadius = 0.5f * distanceFactor;
  float similarPlayerRadius = 0.8f * distanceFactor;
  float similarExp = 0.2f;//0.8f;
  float similarForceFactor = 0.25f; // 0.5f would be the full effect

  Vector3 p1pos = p1->GetPosition();
  Vector3 p2pos = p2->GetPosition();

  float distance = (p1pos - p2pos).GetLength();

  Vector3 p1movement = p1->GetMovement();
  Vector3 p2movement = p2->GetMovement();
  assert(p1movement.coords[2] == 0.0f);
  assert(p2movement.coords[2] == 0.0f);

  float bounceBias = 0.0f;
  Vector3 bounceVec;
  float p1backFacing = 0.5f;
  float p2backFacing = 0.5f;

  if (distance < bouncePlayerRadius * 2.0f ||
      distance < (bouncePlayerRadius + similarPlayerRadius) * 2.0f) {

    bounceVec = (p1pos - p2pos).GetNormalized(Vector3(0, -1, 0));

/*
    // skew a bit so the bounce is mostly sideways from possession player - this way, players are more likely to walk side by side in ball battles instead of behind each other
    if (p1 == GetDesignatedPossessionPlayer() || p2 == GetDesignatedPossessionPlayer()) {
      //radian angle = GetDesignatedPossessionPlayer()->GetDirectionVec().GetAngle2D();
      radian angle = GetBall()->GetMovement().Get2D().GetNormalized(GetDesignatedPossessionPlayer()->GetDirectionVec()).GetAngle2D();
      bounceVec.Rotate2D(-angle);
      bounceVec.coords[0] *= 0.5f;
      bounceVec.Rotate2D(angle);
      bounceVec.Normalize();
    }
*/

    // back facing
    Vector3 p1facing = p1->GetDirectionVec().GetRotated2D(p1->GetRelBodyAngle() * 0.7f);
    Vector3 p2facing = p2->GetDirectionVec().GetRotated2D(p2->GetRelBodyAngle() * 0.7f);
    p1backFacing = clamp(p1facing.GetDotProduct( bounceVec) * 0.5f + 0.5f, 0.0f, 1.0f); // 0 .. 1 == worst .. best
    p2backFacing = clamp(p2facing.GetDotProduct(-bounceVec) * 0.5f + 0.5f, 0.0f, 1.0f);

    if (distance < bouncePlayerRadius * 2.0f) {

      bounceBias += p1backFacing * 0.8f;
      bounceBias -= p2backFacing * 0.8f;

      // velocity, faster is worse
      float p1velocity = p1->GetFloatVelocity();
      float p2velocity = p2->GetFloatVelocity();
      bounceBias -= clamp(((p1velocity - p2velocity) / sprintVelocity) * 0.2f, -0.2f, 0.2f);

      if (p1->TouchPending() && p1->GetCurrentFunctionType() == e_FunctionType_Interfere) bounceBias += 0.1f + 0.4f * p1->GetStat("technical_standingtackle");
      if (p1->TouchPending() && p1->GetCurrentFunctionType() == e_FunctionType_Sliding)   bounceBias += 0.1f + 0.4f * p1->GetStat("technical_slidingtackle");
      if (p2->TouchPending() && p2->GetCurrentFunctionType() == e_FunctionType_Interfere) bounceBias -= 0.1f + 0.4f * p2->GetStat("technical_standingtackle");
      if (p2->TouchPending() && p2->GetCurrentFunctionType() == e_FunctionType_Sliding)   bounceBias -= 0.1f + 0.4f * p2->GetStat("technical_slidingtackle");

      // problem is, once possession is lost (usually directly after ball is touched), bias may turn around the other way. (well, maybe that's not a problem. dunno.)
      // if (p1->HasPossession() == true) bounceBias -= 0.3f;
      // if (p2->HasPossession() == true) bounceBias += 0.3f;

      if (p1 == GetDesignatedPossessionPlayer()) bounceBias += 0.4f;
      if (p2 == GetDesignatedPossessionPlayer()) bounceBias -= 0.4f;

      // closest to ball
      if (p1 == p1->GetTeam()->GetDesignatedTeamPossessionPlayer() &&
          p2 == p2->GetTeam()->GetDesignatedTeamPossessionPlayer()) {
        float p1BallDistance = (GetBall()->Predict(10).Get2D() - p1->GetPosition()).GetLength();
        float p2BallDistance = (GetBall()->Predict(10).Get2D() - p2->GetPosition()).GetLength();
        float ballDistanceDiffFactor = clamp(std::min(p2BallDistance, 1.2f) - std::min(p1BallDistance, 1.2f), -0.6f, 0.6f) * 1.0f; // std::min is cap so difference won't matter if ball is far away (so only used in battles about the ball)
        bounceBias += ballDistanceDiffFactor;
      }

      bounceBias += p1->GetStat("physical_balance") * 1.0f;
      bounceBias -= p2->GetStat("physical_balance") * 1.0f;

      bounceBias = clamp(bounceBias, -1.0f, 1.0f);
      bounceBias *= 0.5f;

      // convert bounceBias to 0 .. 1 instead of -1 .. 1
      float bounceBias0to1 = bounceBias * 0.5f + 0.5f;
      //bounceBias0to1 = curve(bounceBias0to1, 0.5f); // more binary

      Vector3 offset1 = (p1pos - p2pos).GetNormalized(0) * (bouncePlayerRadius - distance * 0.5f) * (1.0f - bounceBias0to1) * 2.0f;
      Vector3 offset2 = (p2pos - p1pos).GetNormalized(0) * (bouncePlayerRadius - distance * 0.5f) * bounceBias0to1 * 2.0f;

      // slow down on contact
      /*
      Vector3 averageMomentum = (p1movement + p2movement) * 0.5f;
      offset1 -= averageMomentum * 0.001f;
      offset2 -= averageMomentum * 0.001f;
      */

      // make players snap to the side of opponents (rather, just a bit in front of them too)
      // todo: make less binary, and more based on stats. maybe make this whole push/pull thing a separate system?

      if (GetDesignatedPossessionPlayer() == p2 && p2->HasPossession()) {
        Vector3 p2_leftside = p2pos + p2->GetDirectionVec().GetRotated2D(0.3f * pi) * bouncePlayerRadius * 2;
        Vector3 p2_rightside = p2pos + p2->GetDirectionVec().GetRotated2D(-0.3f * pi) * bouncePlayerRadius * 2;
        float p1_to_p2_left = (p1pos - p2_leftside).GetLength();
        float p1_to_p2_right = (p1pos - p2_rightside).GetLength();
        Vector3 p2side = p1_to_p2_left < p1_to_p2_right ? p2_leftside : p2_rightside;
        // SetYellowDebugPilon(p2side);
        offset1 += (p2side - p1pos).GetNormalizedMax(0.01f) * p1->GetStat("physical_balance") * 0.3f;
      }

      else if (GetDesignatedPossessionPlayer() == p1 && p1->HasPossession()) {
        Vector3 p1_leftside = p1pos + p1->GetDirectionVec().GetRotated2D(0.3f * pi) * bouncePlayerRadius * 2;
        Vector3 p1_rightside = p1pos + p1->GetDirectionVec().GetRotated2D(-0.3f * pi) * bouncePlayerRadius * 2;
        float p2_to_p1_left = (p2pos - p1_leftside).GetLength();
        float p2_to_p1_right = (p2pos - p1_rightside).GetLength();
        Vector3 p1side = p2_to_p1_left < p2_to_p1_right ? p1_leftside : p1_rightside;
        // SetRedDebugPilon(p1side);
        offset2 += (p1side - p2pos).GetNormalizedMax(0.01f) * p2->GetStat("physical_balance") * 0.3f;
      }

      // can not bump faster than sprint
      offset1.NormalizeMax(sprintVelocity * 0.01f);
      offset2.NormalizeMax(sprintVelocity * 0.01f);


      p1->OffsetPosition(offset1);
      p2->OffsetPosition(offset2);
    }


    // take over each others movement a bit (precalc phase)

    float similarBias = 0.0f;

    if (similarForceFactor > 0.0f && distance < (bouncePlayerRadius + similarPlayerRadius) * 2.0f) {
      float shellDistance = std::max(0.0f, distance - bouncePlayerRadius * 2.0f);

      bool verbose = false;
      if ((p1->GetDebug() || p2->GetDebug()) && verbose) printf("similarbias: ");

      similarBias += p1backFacing * 0.8f;
      similarBias -= p2backFacing * 0.8f;

      // velocity, faster is worse
      float p1velocity = p1->GetFloatVelocity();
      float p2velocity = p2->GetFloatVelocity();
      similarBias -= clamp(((p1velocity - p2velocity) / sprintVelocity) * 0.2f, -0.2f, 0.2f);

      if ((p1->GetDebug() || p2->GetDebug()) && verbose) printf("backfacing: %f; ", similarBias);

      if (p1 == GetDesignatedPossessionPlayer()) similarBias += 0.6f;
      if (p2 == GetDesignatedPossessionPlayer()) similarBias -= 0.6f;

      if ((p1->GetDebug() || p2->GetDebug()) && verbose) printf("designated: %f; ", similarBias);

      // closest to ball
      if (p1 == p1->GetTeam()->GetDesignatedTeamPossessionPlayer() &&
          p2 == p2->GetTeam()->GetDesignatedTeamPossessionPlayer()) {
        float p1BallDistance = (GetBall()->Predict(10).Get2D() - p1->GetPosition()).GetLength();
        float p2BallDistance = (GetBall()->Predict(10).Get2D() - p2->GetPosition()).GetLength();
        float ballDistanceDiffFactor = clamp(std::min(p2BallDistance, 1.2f) - std::min(p1BallDistance, 1.2f), -0.6f, 0.6f) * 1.0f; // std::min is cap so difference won't matter if ball is far away (so only used in battles about the ball)
        similarBias += ballDistanceDiffFactor;
      }

      if ((p1->GetDebug() || p2->GetDebug()) && verbose) printf("ball closeness: %f; ", similarBias);

      similarBias += p1->GetStat("physical_balance") * 1.0f;
      similarBias -= p2->GetStat("physical_balance") * 1.0f;

      if ((p1->GetDebug() || p2->GetDebug()) && verbose) printf("balance stat: %f; ", similarBias);

      similarBias = clamp(similarBias, -1.0f, 1.0f);
      similarBias *= 0.9f;

      if ((p1->GetDebug() || p2->GetDebug()) && verbose) printf("result: %f\n", similarBias);

      float similarForce = clamp(1.0f - (shellDistance / (similarPlayerRadius * 2.0f)), 0.0f, 1.0f);
      similarForce = pow(similarForce, similarExp);
      similarForce *= similarForceFactor;

      assert(similarForce >= 0.0f && similarForce <= 1.0f);

      float similarBias0to1 = similarBias * 0.5f + 0.5f;


      PlayerBounce player1Bounce;
      player1Bounce.opp = p2;
      player1Bounce.force = similarForce * (1.0f - similarBias0to1);
      p1Bounce.push_back(player1Bounce);

      PlayerBounce player2Bounce;
      player2Bounce.opp = p1;
      player2Bounce.force = similarForce * similarBias0to1;
      p2Bounce.push_back(player2Bounce);
    }


    // u b trippin?

    if (distance < bouncePlayerRadius * 2.0f) {

      bool verbose = false;
      if ((p1->GetDebug() || p2->GetDebug()) && verbose) printf("trip sensitivity: ");

      float p1sensitivity = 0.0f;
      float p2sensitivity = 0.0f;

      p1sensitivity += (1.0f - p1backFacing) * 1.0f;
      p2sensitivity += (1.0f - p2backFacing) * 1.0f;

      if ((p1->GetDebug() || p2->GetDebug()) && verbose) printf("backfacing: %f - %f; ", p1sensitivity, p2sensitivity);

      // velocity, faster is worse
      float p1velocity = p1->GetFloatVelocity();
      float p2velocity = p2->GetFloatVelocity();
      p1sensitivity += NormalizedClamp(p1velocity, idleVelocity, sprintVelocity) * 1.0f;
      p2sensitivity += NormalizedClamp(p2velocity, idleVelocity, sprintVelocity) * 1.0f;

      if ((p1->GetDebug() || p2->GetDebug()) && verbose) printf("velocity: %f - %f; ", p1sensitivity, p2sensitivity);

      if (p1->HasBestPossession() == true) p1sensitivity += 1.0f;
      if (p2->HasBestPossession() == true) p2sensitivity += 1.0f;

      if ((p1->GetDebug() || p2->GetDebug()) && verbose) printf("haspossession: %f - %f; ", p1sensitivity, p2sensitivity);

      float balanceWeight = 3.0f;
      p1sensitivity += (1.0f - p1->GetStat("physical_balance") * 1.0f) * balanceWeight;
      p2sensitivity += (1.0f - p2->GetStat("physical_balance") * 1.0f) * balanceWeight;

      if ((p1->GetDebug() || p2->GetDebug()) && verbose) printf("balance: %f - %f; ", p1sensitivity, p2sensitivity);

      p1sensitivity += clamp(p1->GetDecayingPositionOffsetLength() * 10.0f, 0.0f, 1.0f);
      p2sensitivity += clamp(p2->GetDecayingPositionOffsetLength() * 10.0f, 0.0f, 1.0f);

      if ((p1->GetDebug() || p2->GetDebug()) && verbose) printf("decposoffset: %f - %f", p1sensitivity, p2sensitivity);

      // penetration
      float penetrationWeight = 6.0f;
      float penetration = ( (p1->GetPosition() + p1->GetMovement() * 0.03f) - (p2->GetPosition() + p2->GetMovement() * 0.03f) ).GetLength();
      //if (p1->GetDebug() || p2->GetDebug()) printf("penetration: %f\n", pow(1.0f - NormalizedClamp(penetration, 0.0f, bouncePlayerRadius * 2.0f), 0.4f));
      p1sensitivity += pow(1.0f - NormalizedClamp(penetration, 0.0f, bouncePlayerRadius * 2.0f), 0.4f) * penetrationWeight;
      p2sensitivity += pow(1.0f - NormalizedClamp(penetration, 0.0f, bouncePlayerRadius * 2.0f), 0.4f) * penetrationWeight;

      if ((p1->GetDebug() || p2->GetDebug()) && verbose) printf("penetration: %f - %f\n", p1sensitivity, p2sensitivity);

      // ball proximity (usually means: stability is less because we sacrifice balance to control the ball)
      float p1BallDistance = (GetBall()->Predict(10).Get2D() - p1->GetPosition()).GetLength();
      float p2BallDistance = (GetBall()->Predict(10).Get2D() - p2->GetPosition()).GetLength();
      p1sensitivity += 1.0f - NormalizedClamp(p1BallDistance, 0.0f, 0.7f);
      p2sensitivity += 1.0f - NormalizedClamp(p2BallDistance, 0.0f, 0.7f);

      if ((p1->GetDebug() || p2->GetDebug()) && verbose) printf("ball proximity: %f - %f\n", p1sensitivity, p2sensitivity);

      // divided by elements active
      p1sensitivity /= 5.0f + balanceWeight + penetrationWeight;
      p2sensitivity /= 5.0f + balanceWeight + penetrationWeight;

      float trip0threshold = 0.38f;
      float trip1threshold = 0.48f;
      float trip2threshold = 0.58f;

      if (p1sensitivity > trip0threshold) {
        int tripType = 0;
        if (p1sensitivity > trip1threshold) tripType = 1;
        if (p1sensitivity > trip2threshold) tripType = 2;
        if (tripType > 0) {
          p1->TripMe((p1->GetMovement() * 0.1f + p2->GetMovement() * 0.06f + bounceVec * 1.0f).GetNormalized(bounceVec), tripType);
          referee->TripNotice(p1, p2, tripType);
        }
      }
      if (p2sensitivity > trip0threshold) {
        int tripType = 0;
        if (p2sensitivity > trip1threshold) tripType = 1;
        if (p2sensitivity > trip2threshold) tripType = 2;
        if (tripType > 0) {
          p2->TripMe((p2->GetMovement() * 0.1f + p1->GetMovement() * 0.06f - bounceVec * 1.0f).GetNormalized(-bounceVec), tripType);
          referee->TripNotice(p2, p1, tripType);
        }
      }

    } // within either bump, similar or trip range

  }


  // check for tackling collisions

  int tackle = 0;
  if ((p1->GetCurrentFunctionType() == e_FunctionType_Sliding || p1->GetCurrentFunctionType() == e_FunctionType_Interfere) && p1->GetFrameNum() > 5 && p1->GetFrameNum() < 28) tackle += 1;
  if ((p2->GetCurrentFunctionType() == e_FunctionType_Sliding || p2->GetCurrentFunctionType() == e_FunctionType_Interfere) && p2->GetFrameNum() > 5 && p2->GetFrameNum() < 28) tackle += 2;
  if (distance < 2.0f && tackle > 0 && tackle < 3) { // if tackle is 3, ignore both
    std::list < boost::intrusive_ptr<Geometry> > tacklerObjectList;
    std::list < boost::intrusive_ptr<Geometry> > victimObjectList;
    /*
    if (tackle == 0) { // todo: this way, p1 would have an advantage
      if (p1->GetCurrentFunctionType() == e_FunctionType_Trap ||
          p1->GetCurrentFunctionType() == e_FunctionType_ShortPass ||
          p1->GetCurrentFunctionType() == e_FunctionType_LongPass ||
          p1->GetCurrentFunctionType() == e_FunctionType_HighPass ||
          p1->GetCurrentFunctionType() == e_FunctionType_Shot ||
          p1->GetCurrentFunctionType() == e_FunctionType_Interfere) {
        p1->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, tacklerObjectList);
        p2->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, victimObjectList);
        p1action = true;
      }
      else if (p2->GetCurrentFunctionType() == e_FunctionType_Trap ||
               p2->GetCurrentFunctionType() == e_FunctionType_ShortPass ||
               p2->GetCurrentFunctionType() == e_FunctionType_LongPass ||
               p2->GetCurrentFunctionType() == e_FunctionType_HighPass ||
               p2->GetCurrentFunctionType() == e_FunctionType_Shot ||
               p2->GetCurrentFunctionType() == e_FunctionType_Interfere) {
        p2->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, tacklerObjectList);
        p1->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, victimObjectList);
        p2action = true;
      }
    }
    */
    if (tackle == 1) {
      p1->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, tacklerObjectList);
      p2->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, victimObjectList);
    }
    if (tackle == 2) {
      p2->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, tacklerObjectList);
      p1->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, victimObjectList);
    }

    // iterate through all body parts of tackler
    std::list < boost::intrusive_ptr<Geometry> >::iterator objIter = tacklerObjectList.begin();
    while (objIter != tacklerObjectList.end()) {

      AABB objAABB = (*objIter)->GetAABB();

      // make a tad smaller: AABBs are usually too large.
      objAABB.minxyz += 0.1f;
      objAABB.maxxyz -= 0.1f;

      std::list < boost::intrusive_ptr<Geometry> >::iterator victimIter = victimObjectList.begin();
      while (victimIter != victimObjectList.end()) {

        std::string bodyPartName = (*victimIter)->GetName();
        if (bodyPartName.compare("left_foot") == 0 || bodyPartName.compare("right_foot") == 0 ||
            bodyPartName.compare("left_lowerleg") == 0 || bodyPartName.compare("right_lowerleg") == 0
            /*bodyPartName == "left_upperleg" || bodyPartName == "right_upperleg"*/) {
          if (objAABB.Intersects((*victimIter)->GetAABB())) {
            //printf("HIT: %s hits %s\n", (*objIter)->GetName().c_str(), (*victimIter)->GetName().c_str());

            if (tackle == 1) {
              if (p1->GetFrameNum() > 10 && p1->GetFrameNum() < p1->GetFrameCount() - 6) {
                Vector3 tripVec = p2->GetDirectionVec();
                int tripType = 3; // sliding
                if (p1->GetCurrentFunctionType() == e_FunctionType_Interfere) tripType = 1; // was 2
                p2->TripMe(tripVec, tripType);
                referee->TripNotice(p2, p1, tripType);
              }
            }
            if (tackle == 2) {
              if (p2->GetFrameNum() > 10 && p2->GetFrameNum() < p2->GetFrameCount() - 6) {
                Vector3 tripVec = p1->GetDirectionVec();
                int tripType = 3; // sliding
                if (p2->GetCurrentFunctionType() == e_FunctionType_Interfere) tripType = 1; // was 2
                p1->TripMe(tripVec, tripType);
                referee->TripNotice(p1, p2, tripType);
              }
            }
            break;
          }
        }

        victimIter++;
      }

      objIter++;
    }
  }

}

void Match::CheckBallCollisions() {

  // todo: rewrite this function, this SHIT is UNREADABLE!!!111 olololololo

  //printf("%i - %i hihi\n", actualTime_ms, lastBodyBallCollisionTime_ms + 150);
  if (actualTime_ms <= lastBodyBallCollisionTime_ms + 150) return;

  std::vector<Player*> players;
  GetTeam(0)->GetActivePlayers(players);
  GetTeam(1)->GetActivePlayers(players);

  std::list < boost::intrusive_ptr<Geometry> > objectList;
  Vector3 bounceVec;
  float bias = 0.0;
  int bounceCount = 0; // this shit is shit, average properly in combination with bias or something like that

  //printf("lasttouchbias: %f, isnul?: %s\n", GetLastTouchBias(200), GetLastTouchBias(200) == 0.0f ? "true" : "false");
  for (int i = 0; i < (signed int)players.size(); i++) {

    bool biggestRatio = false;
    int teamID = players[i]->GetTeam()->GetID();

    int touchTimeThreshold_ms = 200;//700;
    float oppLastTouchBias = GetTeam(abs(teamID - 1))->GetLastTouchBias(touchTimeThreshold_ms);
    float lastTouchBias = players[i]->GetLastTouchBias(touchTimeThreshold_ms);
    float oppLastTouchBiasLong = GetTeam(abs(teamID - 1))->GetLastTouchBias(1600);

    if (lastTouchBias <= 0.01f && oppLastTouchBias > 0.01f/* && ballTowardsPlayer*/) { // cannot collide if opp didn't recently touch ball (we would be able to predict ball by then), or if player itself already did (to overcome the 'perpetuum collision' problem, and to allow for 'controlled ball collisions' in humanoid class)

      bool collisionAnim = false;
      if (players[i]->GetCurrentFunctionType() == e_FunctionType_Movement || players[i]->GetCurrentFunctionType() == e_FunctionType_Trip || players[i]->GetCurrentFunctionType() == e_FunctionType_Sliding || players[i]->GetCurrentFunctionType() == e_FunctionType_Interfere || players[i]->GetCurrentFunctionType() == e_FunctionType_Deflect) collisionAnim = true;
      bool onlyWhenDirectionChangedUnexpectedly = false;
      if (players[i]->GetCurrentFunctionType() == e_FunctionType_Interfere || players[i]->GetCurrentFunctionType() == e_FunctionType_Deflect) onlyWhenDirectionChangedUnexpectedly = true;

      bool directionChangedUnexpectedly = false;
      if (onlyWhenDirectionChangedUnexpectedly) {
        float unexpectedDistance = (GetMentalImage(players[i]->GetController()->GetReactionTime_ms() + players[i]->GetFrameNum() * 10)->GetBallPrediction(1000) - GetBall()->Predict(1000)).GetLength(); // mental image from when the anim began
        if (unexpectedDistance > 0.5f) directionChangedUnexpectedly = true;
      }
      // todo: this is the temp workaround version
      //if (onlyWhenDirectionChangedUnexpectedly) directionChangedUnexpectedly = true;

      if (Verbose()) if (players[i]->GetCurrentFunctionType() == e_FunctionType_Deflect) {
        printf("onlyWhenDirectionChangedUnexpectedly: %i, directionChangedUnexpectedly: %i\n", onlyWhenDirectionChangedUnexpectedly, directionChangedUnexpectedly);
      }

      if (collisionAnim && !players[i]->HasUniquePossession() && (onlyWhenDirectionChangedUnexpectedly == directionChangedUnexpectedly)) {

        float boundingBoxSizeOffset = -0.1f; // fake a big AABB for more blocking fun, or a small one for less bouncy bounce
        if (!players[i]->HasPossession()) boundingBoxSizeOffset += 0.03f; else
                                          boundingBoxSizeOffset -= 0.03f;

        if (players[i]->GetCurrentFunctionType() == e_FunctionType_Sliding || players[i]->GetCurrentFunctionType() == e_FunctionType_Interfere) {
          boundingBoxSizeOffset += 0.1f;
        }
        if (players[i]->GetCurrentFunctionType() == e_FunctionType_Deflect) {
          boundingBoxSizeOffset += 0.2f;
        }

        if (((players[i]->GetPosition() + Vector3(0, 0, 0.8f)) - ball->Predict(0)).GetLength() < 2.5f) { // premature optimization is the root of all evil :D
          players[i]->GetHumanoidNode()->GetObjects(e_ObjectType_Geometry, objectList);

          std::list < boost::intrusive_ptr<Geometry> >::iterator objIter = objectList.begin();
          while (objIter != objectList.end()) {

            AABB objAABB = (*objIter)->GetAABB();
            float ballRadius = 0.11f + boundingBoxSizeOffset;
            if (objAABB.Intersects(ball->Predict(0), ballRadius)) {
              if (Verbose()) printf("HIT: %s\n", (*objIter)->GetName().c_str());

              if (players[i] == players[i]->GetTeam()->GetDesignatedTeamPossessionPlayer() && GetLastTouchBias(200) < 0.01f) { // todo: use reaction time stat

                players[i]->TriggerControlledBallCollision();

              } else {

                // todonow: average bouncevec and bias together per hit
                float movementBias = oppLastTouchBias * 0.8f + 0.2f;
                bounceVec += (ball->Predict(0) - (*objIter)->GetDerivedPosition()).GetNormalized(Vector3(0)) * movementBias + players[i]->GetMovement() * (1.0f - movementBias);
                bounceCount++;
                players[i]->GetTeam()->SetLastTouchPlayer(players[i], e_TouchType_Accidental);
                Vector3 aabbCenter;
                objAABB.GetCenter(aabbCenter);
                bias += (1.0f - clamp(((ball->Predict(0) - aabbCenter).GetLength() - ballRadius) / objAABB.GetRadius(), 0.0f, 1.0f)) * 0.9f + 0.1f;

              }

            }

            objIter++;
          }

        }

      }
    }
  }

  if (bias > 0.0f) {
    bounceVec /= (bounceCount * 1.0f);
    bounceVec.coords[2] *= 0.6f;
    bounceVec.Normalize();
    Vector3 currentMovement = ball->GetMovement();
    Vector3 fullCollisionVec = (bounceVec * 6.0f) + (bounceVec * currentMovement.GetLength() * 0.6f) + (currentMovement * -0.2f);
    bias = clamp(bias, 0.0f, 1.0f);
    bias = bias * 0.5f + 0.5f;
    Vector3 resultVector = fullCollisionVec * bias + currentMovement * (1.0f - bias);
    if (resultVector.GetLength() > currentMovement.GetLength()) resultVector = resultVector.GetNormalized(0) * currentMovement.GetLength();
    //resultVector = resultVector.GetNormalized(0) * (currentMovement.GetLength() * 0.7f + resultVector.GetLength() * 0.3f); // EXPERIMENT!
    resultVector *= 0.7f;

    ball->Touch(resultVector);
    ball->SetRotation(random(-30, 30), random(-30, 30), random(-30, 30), 0.5f * bias);
    ball->TriggerBallTouchSound(pow(NormalizedClamp(resultVector.GetLength(), 4.0f, 40.0f), 0.7f));

    lastBodyBallCollisionTime_ms = actualTime_ms;
  }

}

void Match::FollowCamera(Quaternion &orientation, Quaternion &nodeOrientation, Vector3 &position, float &FOV, const Vector3 &targetPosition, float zoom) {
  orientation.SetAngleAxis(0.4f * pi, Vector3(1, 0, 0));
  nodeOrientation.SetAngleAxis(targetPosition.GetAngle2D() + 1.5 * pi, Vector3(0, 0, 1));
  position = targetPosition - targetPosition.Get2D().GetNormalized(Vector3(0, -1, 0)) * 10 * (1.0f / zoom) + Vector3(0, 0, 3);
  FOV = 60.0f;
}

void Match::SetReplayCamera(int camType, const Vector3 &target, float modifierValue) {

  switch (camType) {

    // default wide view
    case 0:
      {
      float zoom = 1.0f + modifierValue * 0.5f;
      cameraFOV = 34 * zoom;
      // las cámaras de repetición venían de la cancha de 110 x 72 y quedaban dentro de la tribuna: esta es la de TV del partido
      Vector3 eye(clamp(target.coords[0] * 0.85f, -22.0f, 22.0f), -pitchHalfH - 20.0f, 17.0f);
      Vector3 dir = Vector3(target.coords[0] * 0.9f, target.coords[1] * 0.4f, 0) - eye;
      cameraNodePosition = eye;
      cameraOrientation.SetAngleAxis(atan2(sqrt(dir.coords[0] * dir.coords[0] + dir.coords[1] * dir.coords[1]), -dir.coords[2]), Vector3(1, 0, 0));
      cameraNodeOrientation.SetAngleAxis(atan2(-dir.coords[0], dir.coords[1]), Vector3(0, 0, 1));
      cameraNearCap = 15.0f; // recorta la tribuna que queda entre la cámara y la cancha
      cameraFarCap = 250.0f;
      }
      break;

    // behind goal
    case 1:
      {
      signed int side = -1;
      if (target.coords[0] > 0) side = 1;
      float zoom = 1.0f + modifierValue * 0.5f;
      cameraNodePosition = Vector3((pitchHalfW - 1) * side, -pitchHalfH - 3, 10); // en alto junto al banderín, del lado de la TV (antes 70, -30: dentro de la tribuna)
      float targetDist = clamp((cameraNodePosition - target).GetLength() / 100.0f, 0.2f, 1.0f);
      cameraFOV = (56 - targetDist * 50) * zoom;
      cameraOrientation.SetAngleAxis((0.3f + targetDist * 0.15f) * pi, Vector3(1, 0, 0));
      cameraNodeOrientation.SetAngleAxis((target - cameraNodePosition).GetAngle2D() + 1.5f * pi, Vector3(0, 0, 1));
      cameraNearCap = 2.0;
      cameraFarCap = 250.0;
      }
      break;

    // close, rotateable
    case 2:
      {
      radian rot = modifierValue * pi;
      cameraNodePosition = target + Vector3(sin(rot), cos(rot), 0.18f) * 10;
      cameraNodePosition.coords[0] = clamp(cameraNodePosition.coords[0], -pitchHalfW - 1.0f, pitchHalfW + 1.0f); // no detrás de los carteles
      cameraNodePosition.coords[1] = clamp(cameraNodePosition.coords[1], -pitchHalfH - 1.0f, pitchHalfH + 1.0f);
      cameraFOV = 30;
      cameraOrientation.SetAngleAxis(0.45f * pi, Vector3(1, 0, 0));
      cameraNodeOrientation.SetAngleAxis((target - cameraNodePosition).GetAngle2D() + 1.5f * pi, Vector3(0, 0, 1));
      cameraNearCap = 1.0;
      cameraFarCap = 250.0;
      }
      break;

    // birds-eye
    case 3:
      {
      cameraNodePosition = target + Vector3(0, 0, 40 + modifierValue * 20);
      cameraFOV = 30;
      cameraOrientation = QUATERNION_IDENTITY;
      cameraNodeOrientation = QUATERNION_IDENTITY;
      cameraNearCap = 10.0;
      cameraFarCap = 100.0;
      }
      break;

    default:
      break;

  }

}

int Match::GetReplaySize_ms() {
  return replaySize_ms;
}

int Match::GetReplayCamCount() {
  return 4;
}

void Match::ProcessReplayMessages() {

  replayState.Lock();
  if (replayState->dirty) {
    //printf("dirty replay state\n");
    ApplyReplayFrame(replayState->viewTime_ms);
    Vector3 replayTarget = GetBall()->GetBallGeom()->GetDerivedPosition();
    SetReplayCamera(replayState->cam, replayTarget, replayState->modifierValue);
    replayState->dirty = false;
  }
  replayState.Unlock();

}

void Match::PrepareGoalNetting() {

  // collect vertices into nettingMeshes[0..1]
  std::vector < MaterializedTriangleMesh > &triangleMesh = boost::static_pointer_cast<Geometry>(goalsNode->GetObject("goals"))->GetGeometryData()->GetResource()->GetTriangleMeshesRef();

  for (unsigned int m = 0; m < triangleMesh.size(); m++) {
    for (int i = 0; i < triangleMesh.at(m).verticesDataSize / GetTriangleMeshElementCount(); i+= 3) {
      int goalID = -1;
      if (triangleMesh.at(m).vertices[i + 0] < -pitchHalfW - 0.06f) goalID = 0; // don't catch woodwork, only netting.. DIRTY HAXX
      if (triangleMesh.at(m).vertices[i + 0] >  pitchHalfW + 0.06f) goalID = 1;
      if (goalID >= 0) {
        nettingMeshesSrc[goalID].push_back(Vector3(triangleMesh.at(m).vertices[i + 0], triangleMesh.at(m).vertices[i + 1], triangleMesh.at(m).vertices[i + 2]));
        nettingMeshes[goalID].push_back(&(triangleMesh.at(m).vertices[i]));
      }
    }
  }

}

void Match::UpdateGoalNetting(bool ballTouchesNet) {

  nettingHasChanged = false;
  int sideID = (ball->GetBallGeom()->GetPosition().coords[0] < 0) ? 0 : 1;
  if (ballTouchesNet) {
    // find vertex closest to ball
    float shortestDistance = 100000.0f;
    //int shortestDistanceID = 0;
    for (unsigned int i = 0; i < nettingMeshes[sideID].size(); i++) {
      Vector3 vertex = nettingMeshesSrc[sideID][i];
      float distance = vertex.GetDistance(ball->GetBallGeom()->GetPosition());
      if (distance < shortestDistance) {
        shortestDistance = distance;
        //shortestDistanceID = i;
      }
    }

    // pull vertices towards ball - the closer, the more intense
    for (unsigned int i = 0; i < nettingMeshes[sideID].size(); i++) {
      const Vector3 &vertex = nettingMeshesSrc[sideID][i];
      float falloffDistance = 4.0f;
      //float influenceBias = clamp(1.0f - (vertex.GetDistance(ball->GetBallGeom()->GetPosition()) - shortestDistance) / falloffDistance, 0.0f, 1.0f);
      float influenceBias = pow(clamp((shortestDistance + 0.0001f) / (vertex.GetDistance(ball->GetBallGeom()->GetPosition()) + 0.0001f), 0.0f, 1.0f), 1.5f);
      // net is stuck to woodwork so lay off there
      float woodworkTensionBiasInv = clamp((fabs(ball->GetBallGeom()->GetPosition().coords[0]) - pitchHalfW) * 2.0f, 0.0f, 1.0f);
      influenceBias *= woodworkTensionBiasInv;
      // http://www.wolframalpha.com/input/?i=sin%28x+*+pi+-+0.5+*+pi%29+*+0.5+%2B+0.5+from+x+%3D+0+to+1
      influenceBias = sin(influenceBias * pi - 0.5f * pi) * 0.5f + 0.5f;
      if (influenceBias > 0.0f) {
        Vector3 result = vertex * (1.0f - influenceBias) + ball->GetBallGeom()->GetPosition() * influenceBias;
        static_cast<float*>(nettingMeshes[sideID][i])[0] = result.coords[0];
        static_cast<float*>(nettingMeshes[sideID][i])[1] = result.coords[1];
        static_cast<float*>(nettingMeshes[sideID][i])[2] = result.coords[2];
      }
    }
    resetNetting = true; // make sure to reset next time
    nettingHasChanged = true;

  } else if (resetNetting) { // ball doesn't touch net (anymore), reset
    for (int sideID = 0; sideID < 2; sideID++) {
      for (unsigned int i = 0; i < nettingMeshes[sideID].size(); i++) {
        static_cast<float*>(nettingMeshes[sideID][i])[0] = nettingMeshesSrc[sideID][i].coords[0];
        static_cast<float*>(nettingMeshes[sideID][i])[1] = nettingMeshesSrc[sideID][i].coords[1];
        static_cast<float*>(nettingMeshes[sideID][i])[2] = nettingMeshesSrc[sideID][i].coords[2];
      }
    }
    resetNetting = false;
    nettingHasChanged = true;
  }

}

void Match::UploadGoalNetting() {
  if (nettingHasChanged) {
    boost::static_pointer_cast<Geometry>(goalsNode->GetObject("goals"))->OnUpdateGeometryData(false);
  }
}

/*
void Match::AddMissingAnim(const MissingAnim &someAnim) {
  bool found = false;
  for (unsigned int i = 0; i < missingAnims.size(); i++) {
    if (someAnim == missingAnims.at(i)) {
      missingAnims.at(i).angleDifference = (missingAnims.at(i).angleDifference * missingAnims.at(i).timesMissed + someAnim.angleDifference) / (missingAnims.at(i).timesMissed + 1.0f);
      missingAnims.at(i).timesMissed++;
      found = true;
      break;
    }
  }
  if (!found) {
    missingAnims.push_back(someAnim);
  }
}
*/

// para la puntería (aim.cpp): el aro gira hacia la cámara, si no con la de costado se ve de canto
Vector3 CreadoresCameraEye() { return camEye; }
