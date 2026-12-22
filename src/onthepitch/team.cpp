// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "team.hpp"

#include "match.hpp"

#include "../gamedefines.hpp"
#include "../utils.hpp"
#include "../main.hpp"

#include "AIsupport/AIfunctions.hpp"

#include "managers/resourcemanagerpool.hpp"
#include "../menu/matchbridge.hpp"
#include "utils/database.hpp"
#include "SDL2/SDL_ttf.h"
#include <boost/thread/mutex.hpp>

namespace blunted { extern boost::mutex textMutex; } // utils/gui2/widgets/caption.cpp: FreeType no es seguro entre hilos

namespace {

  // dorsal: el que manda ManagerCreadores_Final, el de la base (players.nationalteamformationorder, sin uso en F8)
  // o, si no tiene, el orden en la alineación
  int ShirtNumber(Player *player, int index) {
    int id = player->GetPlayerData()->GetDatabaseID();
    int n = MatchBridge::ShirtNumber(id);
    if (n > 0) return n;
    DatabaseResult *r = GetDB()->Query("select nationalteamformationorder from players where id = " + int_to_str(id));
    if (!r->data.empty() && !r->data[0].empty()) n = atoi(r->data[0][0].c_str());
    delete r;
    return n > 0 ? n : index + 1;
  }

  // el arquero se pone la otra camiseta del club (la 2 si los demás usan la 1 y al revés); sin ella, la de arquero
  std::string GoalieKitFile(Team *team, int kitNum) {
    std::string other = team->GetTeamData()->GetKitUrl() + "_kit_0" + int_to_str(kitNum == 1 ? 2 : 1) + ".png";
    return boost::filesystem::exists(other) ? other : "media/objects/players/textures/goalie_kit.png";
  }

  // camiseta del puesto: arquero o la del club (con la de reserva si falta el archivo)
  std::string KitFile(Team *team, Player *player) {
    int kitNum = GetMenuTask()->GetTeamKitNum(team->GetID());
    if (team->GetFormationEntry(player->GetID()).role == e_PlayerRole_GK) return GoalieKitFile(team, kitNum);
    std::string kitFilename = team->GetTeamData()->GetKitUrl() + "_kit_0" + int_to_str(kitNum) + ".png";
    if (!boost::filesystem::exists(kitFilename)) kitFilename = (team->GetID() == 0) ? "media/textures/almost_white.png" : "media/textures/almost_black.png";
    return kitFilename;
  }

  Uint32 ReadPixel(SDL_Surface *s, int x, int y) {
    Uint8 *p = (Uint8*)s->pixels + y * s->pitch + x * s->format->BytesPerPixel;
    Uint32 v = 0;
    memcpy(&v, p, s->format->BytesPerPixel);
    return v;
  }

  // Copia de la camiseta con el número pintado en la espalda (atlas de 1024: espalda en x 620-916, y 0-420).
  // Se guarda con nombre propio, así cada jugador tiene su textura y la misma camiseta+número se reutiliza.
  boost::intrusive_ptr < Resource<Surface> > NumberedKit(const std::string &kitFilename, int number) {
    // caché propia: FetchCopy no encuentra después las copias (las busca sin la carpeta) y devuelve una textura vacía
    static std::map < std::string, boost::intrusive_ptr < Resource<Surface> > > cache;
    std::string name = kitFilename + "#" + int_to_str(number);
    if (cache.count(name)) return cache[name];
    boost::intrusive_ptr < Resource<Surface> > kit = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->FetchCopy(kitFilename, name);
    cache[name] = kit;
    if (number <= 0) return kit;
    static TTF_Font *font = TTF_OpenFont(GetConfiguration()->Get("font_filename", "media/fonts/alegreya/AlegreyaSansSC-ExtraBold.ttf").c_str(), 150);
    if (!font) return kit;
    SDL_Surface *s = kit->GetResource()->GetData();
    float k = s->h / 1024.0f;
    int cx = int(768 * k), cy = int(180 * k);

    // color del número según la camiseta: oscuro sobre claro, blanco sobre oscuro
    SDL_LockSurface(s);
    float luma = 0; int n = 0;
    for (int y = int(110 * k); y < int(250 * k); y += 4) for (int x = int(680 * k); x < int(856 * k); x += 4) {
      Uint8 r, g, b, a;
      SDL_GetRGBA(ReadPixel(s, x, y), s->format, &r, &g, &b, &a);
      luma += 0.299f * r + 0.587f * g + 0.114f * b; n++;
    }
    SDL_UnlockSurface(s);
    bool lightShirt = n > 0 && luma / n > 128;
    SDL_Color fill = lightShirt ? SDL_Color{ 20, 24, 40, 255 } : SDL_Color{ 245, 245, 245, 255 };
    SDL_Color edge = lightShirt ? SDL_Color{ 245, 240, 230, 255 } : SDL_Color{ 15, 15, 20, 255 };

    std::string text = number == 100 ? "00" : int_to_str(number); // 100 guarda el "00" (no hay dorsal 0)
    const int outline = 5;
    blunted::textMutex.lock();
    TTF_SetFontOutline(font, outline);
    SDL_Surface *back = TTF_RenderUTF8_Blended(font, text.c_str(), edge);
    TTF_SetFontOutline(font, 0);
    SDL_Surface *front = TTF_RenderUTF8_Blended(font, text.c_str(), fill);
    blunted::textMutex.unlock();
    if (back && front) {
      float fit = std::min(1.0f, 190.0f / back->w); // "369" no cabe a tamaño completo
      k *= fit;
      SDL_Rect rb = { cx - int(back->w * k) / 2, cy - int(back->h * k) / 2, int(back->w * k), int(back->h * k) };
      SDL_Rect rf = { rb.x + int(outline * k), rb.y + int(outline * k), int(front->w * k), int(front->h * k) };
      SDL_BlitScaled(back, 0, s, &rb);
      SDL_BlitScaled(front, 0, s, &rf);
    }
    if (back) SDL_FreeSurface(back);
    if (front) SDL_FreeSurface(front);
    return kit;
  }

}

Team::Team(int id, Match *match, TeamData *teamData) : id(id), match(match), teamData(teamData) {
  assert(id == 0 || id == 1);
  assert(teamData->GetPlayerNum() >= playerNum); // does team have enough players?

  teamNode = boost::intrusive_ptr<Node>(new Node("team node #" + int_to_str(id)));
  teamNode->SetLocalMode(e_LocalMode_Absolute);
  match->GetDynamicNode()->AddNode(teamNode);

  teamController = new TeamAIController(this);

  timeNeededToGetToBall_ms = 100;
  hasPossession = false;

  teamPossessionAmount = 1.0;
  fadingTeamPossessionAmount = 1.0;

  for (unsigned int i = 0; i < e_TouchType_SIZE; i++) {
    lastTouchPlayers[i] = 0;
  }
  lastTouchPlayer = 0;
  lastTouchType = e_TouchType_None;
}

Team::~Team() {
}

void Team::Exit() {

  Hide2D();

  for (unsigned int i = 0; i < humanGamers.size(); i++) {
    delete humanGamers.at(i);
  }
  for (unsigned int i = 0; i < players.size(); i++) {
    delete players.at(i);
  }

  delete teamController;

  playerNode->Exit();
  playerNode.reset();

  match->GetDynamicNode()->DeleteNode(teamNode);
}

void Team::InitPlayers(boost::intrusive_ptr<Node> fullbodyNode, std::map<Vector3, Vector3> &colorCoords) {

  // first, load 1 instance of a player

  Log(e_Notice, "Team", "InitPlayers", "Loading player template instance");

  ObjectLoader loader;
  playerNode = loader.LoadObject(GetScene3D(), "media/objects/players/player.object");
  playerNode->SetName("player");
  playerNode->SetLocalMode(e_LocalMode_Absolute);

  activePlayerCount = playerNum;
  this->fullbodyNode = fullbodyNode;
  this->colorCoords = &colorCoords;

  Log(e_Notice, "Team", "Team", "Creating players");

  // load all players in the team, even the players who sit on the bench. aww.
  for (int i = 0; i < (signed int)teamData->GetPlayerNum(); i++) {
    PlayerData *playerData = teamData->GetPlayerData(i);
    Player *player = new Player(this, playerData);
    players.push_back(player);

    if (i < activePlayerCount) {
      // activate playerCount players (the starting eleven, usually)
      std::string kitFilename = KitFile(this, player);
      if (GetFormationEntry(player->GetID()).role != e_PlayerRole_GK) kit = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch(kitFilename); // la del equipo, no la del arquero
      player->Activate(playerNode, fullbodyNode, colorCoords, NumberedKit(kitFilename, ShirtNumber(player, i)), match->GetAnimCollection());
    }
  }

  designatedTeamPossessionPlayer = players.at(0);

}

bool Team::Substitute(Player *out, Player *in) {
  int a = -1, b = -1;
  for (int i = 0; i < (signed int)players.size(); i++) {
    if (players.at(i) == out) a = i;
    if (players.at(i) == in) b = i;
  }
  if (a == -1 || b == -1 || !out->IsActive() || in->IsActive()) return false;
  out->Deactivate();
  // el puesto (formación) va por índice: se intercambian jugador y ficha, y el que entra hereda el puesto
  std::swap(players.at(a), players.at(b));
  teamData->SwitchPlayers(out->GetPlayerData()->GetDatabaseID(), in->GetPlayerData()->GetDatabaseID());
  in->Activate(playerNode, fullbodyNode, *colorCoords, NumberedKit(KitFile(this, in), ShirtNumber(in, a)), match->GetAnimCollection());
  if (designatedTeamPossessionPlayer == out) designatedTeamPossessionPlayer = in;
  MatchBridge::OnSubstitution(id, out->GetPlayerData()->GetDatabaseID(), in->GetPlayerData()->GetDatabaseID(), match->GetMatchTime_ms());
  return true;
}

signed int Team::GetSide() {
  signed int side;
  if (id == 0) side = -1;
  if (id == 1) side = 1;

  // -1 == left, 1 == right
  e_MatchPhase phase = match->GetMatchPhase();
  if (phase == e_MatchPhase_2ndHalf || phase == e_MatchPhase_2ndExtraTime) side *= -1;

  return side;
}

Player *Team::GetPlayer(int player_id) {
  for (int i = 0; i < (signed int)players.size(); i++) {
    if (players.at(i)->GetID() == player_id) {
      return players.at(i);
    }
  }

  // id not found
  return 0;
}

PlayerData *Team::GetPlayerData(int playerID) {
  for (int i = 0; i < (signed int)players.size(); i++) {
    if (players.at(i)->GetID() == playerID) {
      return teamData->GetPlayerData(i);
    }
  }

  assert(1 == 2);
  return 0;
}

FormationEntry Team::GetFormationEntry(int playerID) {
  for (int i = 0; i < (signed int)players.size(); i++) {
    if (players.at(i)->GetID() == playerID) {
      return teamData->GetFormationEntry(i);
    }
  }

  assert(1 == 2);
  FormationEntry fail;
  return fail;
}

void Team::SetFormationEntry(int playerID, FormationEntry entry) {
  for (int i = 0; i < (signed int)players.size(); i++) {
    if (players.at(i)->GetID() == playerID) {
      teamData->SetFormationEntry(i, entry);
    }
  }
}

void Team::GetActivePlayers(std::vector<Player*> &activePlayers) {
  for (auto player : players) {
    if (player->IsActive()) activePlayers.push_back(player);
  }
}

void Team::AddHumanGamer(IHIDevice *hid, e_PlayerColor color) {
  HumanGamer *humanGamer = new HumanGamer(this, hid, color);

  humanGamers.push_back(humanGamer);

  humanGamer->SetSelectedPlayerID(AI_GetClosestPlayer(this, match->GetBall()->Predict(0).Get2D(), true)->GetID());

  switchPriority.push_back(humanGamers.size() - 1);
  designatedTeamPossessionPlayer = AI_GetClosestPlayer(this, match->GetBall()->Predict(0).Get2D(), false);
}

void Team::DeleteHumanGamers() {
  for (unsigned int i = 0; i < humanGamers.size(); i++) {
    delete humanGamers.at(i);
  }
  humanGamers.clear();
  switchPriority.clear();
}

e_PlayerColor Team::GetPlayerColor(int playerID) {
  for (unsigned int h = 0; h < humanGamers.size(); h++) {
    if (humanGamers.at(h)->GetSelectedPlayerID() == playerID) return humanGamers.at(h)->GetPlayerColor();
  }
  return e_PlayerColor_Default;
}

bool Team::IsHumanControlled(int playerID) {
  for (unsigned int h = 0; h < humanGamers.size(); h++) {
    if (humanGamers.at(h)->GetSelectedPlayerID() == playerID) return true;
  }
  return false;
}

bool Team::HasPossession() const {
  return hasPossession;
}

bool Team::HasUniquePossession() const {
  return HasPossession() && !match->GetTeam(abs(id - 1))->HasPossession();
}

int Team::GetTimeNeededToGetToBall_ms() const {
  return timeNeededToGetToBall_ms;
}

signed int Team::GetBestPossessionPlayerID() {
  return GetBestPossessionPlayer()->GetID();
}

Player *Team::GetBestPossessionPlayer() {
  int bestTime_ms = 10000000;
  Player *bestPlayer = 0;
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      int time_ms = players.at(i)->GetTimeNeededToGetToBall_ms();
      if (time_ms < bestTime_ms) {
        bestTime_ms = time_ms;
        bestPlayer = players.at(i);
      }
    }
  }

  assert(bestPlayer);

  return bestPlayer;
}

float Team::GetTeamPossessionAmount() const {
  return teamPossessionAmount;
}

float Team::GetFadingTeamPossessionAmount() const {
  return fadingTeamPossessionAmount;
}

void Team::SetFadingTeamPossessionAmount(float value) {
  fadingTeamPossessionAmount = clamp(value, 0.5, 1.5);
}

void Team::SetLastTouchPlayer(Player *player, e_TouchType touchType) {
  lastTouchPlayers[touchType] = player;
  lastTouchPlayer = player;
  lastTouchType = touchType;
  player->SetLastTouchTime_ms(match->GetActualTime_ms());
  player->SetLastTouchType(lastTouchType);
  match->SetLastTouchTeamID(GetID(), touchType);
}

void Team::ResetSituation(const Vector3 &focusPos) {
  timeNeededToGetToBall_ms = 100;
  hasPossession = false;

  teamPossessionAmount = 1.0f;
  fadingTeamPossessionAmount = 1.0f;

  for (unsigned int i = 0; i < e_TouchType_SIZE; i++) {
    lastTouchPlayers[i] = 0;
  }
  lastTouchPlayer = 0;
  lastTouchType = e_TouchType_None;

  designatedTeamPossessionPlayer = players.at(0);

  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      players.at(i)->ResetSituation(focusPos);
    }
  }

  GetController()->Reset();
}

void Team::HumanGamersSelectAnyone() {
  // make sure all human gamers have a player selected

  if (match->IsInPlay()) {
    for (unsigned int i = 0; i < humanGamers.size(); i++) {
      if (humanGamers.at(i)->GetSelectedPlayerID() == -1) {
        int playerID = AI_GetClosestPlayer(this, match->GetBall()->Predict(0).Get2D(), true)->GetID();
        humanGamers.at(i)->SetSelectedPlayerID(playerID);
      }
    }
  }
}

void Team::SelectPlayer(Player *player) {
  //printf("trying to switch to %s\n", player->GetPlayerData()->GetLastName().c_str());
  if (!IsHumanControlled(player->GetID()) && humanGamers.size() != 0) { // already selected
    humanGamers.at(*switchPriority.begin())->SetSelectedPlayerID(player->GetID());
    switchPriority.push_back(*switchPriority.begin());
    switchPriority.pop_front();
    if (Verbose()) printf("switched player to %s\n", player->GetPlayerData()->GetLastName().c_str());
  }
  designatedTeamPossessionPlayer = player;
}

void Team::DeselectPlayer(Player *player) {
  for (unsigned int i = 0; i < humanGamers.size(); i++) {
    int selectedPlayerID = humanGamers.at(i)->GetSelectedPlayerID();
    if (selectedPlayerID == player->GetID()) {
      Player *somePlayer = AI_GetClosestPlayer(this, player->GetPosition(), true, player);
      if (somePlayer) {
        humanGamers.at(i)->SetSelectedPlayerID(somePlayer->GetID());
      } else {
        humanGamers.at(i)->SetSelectedPlayerID(-1);
      }
    }
  }
}

void Team::RelaxFatigue(float howMuch) {
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      players.at(i)->RelaxFatigue(howMuch);
    }
  }
}

void Team::Process() {

  if (!match->GetPause()) {

    teamPossessionAmount = (float)(match->GetTeam(abs(GetID() - 1))->GetTimeNeededToGetToBall_ms() + 1500) / (float)(GetTimeNeededToGetToBall_ms() + 1500);
    float tmpFadingTeamPossessionAmount = fadingTeamPossessionAmount * 0.995f + clamp(teamPossessionAmount, 0.5f, 1.5f) * 0.005f;
    fadingTeamPossessionAmount += clamp(tmpFadingTeamPossessionAmount - fadingTeamPossessionAmount, -0.005f, 0.005f); // maximum change per 10ms

    if (!match->IsInPlay() || match->IsInSetPiece() || match->GetBallRetainer() != 0) {
      if (match->GetBallRetainer() != 0) {
        fadingTeamPossessionAmount = teamPossessionAmount = (match->GetBallRetainer()->GetTeamID() == GetID()) ? 1.5f : 0.5f;
      } else {
        fadingTeamPossessionAmount = teamPossessionAmount = (match->GetBestPossessionTeamID() == GetID()) ? 1.5f : 0.5f;
      }
    }

    HumanGamersSelectAnyone();

    if (match->IsInPlay() && !match->IsInSetPiece()) {
      teamController->Process();

      if ((match->GetActualTime_ms() + 200 * id) % 400 == 0) {
        teamController->CalculateDynamicRoles();
        //printf("dynamic roles calc team %i\n", id);
      }

      if ((match->GetActualTime_ms() + 200 * id + 100) % 400 == 0) {
        teamController->CalculateManMarking();
        //printf("man marking calc team %i\n", id);
      }
    }

    for (unsigned int i = 0; i < players.size(); i++) {
      if (players.at(i)->IsActive()) {
        players.at(i)->Process();
      }
    }

    if (match->IsInPlay()) {

      for (unsigned int i = 0; i < humanGamers.size(); i++) {

        // switch button
        int selectedPlayerID = humanGamers.at(i)->GetSelectedPlayerID();
        Player *selectedPlayer = 0;
        selectedPlayer = GetPlayer(selectedPlayerID);
        if (!selectedPlayer) continue; // Ser Leyenda con tu jugador fuera de la cancha: no hay a quién cambiar

        if (humanGamers.at(i)->GetHIDevice()->GetButton(e_ButtonFunction_Switch) &&
            !humanGamers.at(i)->GetHIDevice()->GetPreviousButtonState(e_ButtonFunction_Switch) &&
            // don't switch if we are both best AND designated possession player. unless opponent team has ball.
            (!(selectedPlayerID == GetBestPossessionPlayerID() && selectedPlayerID == designatedTeamPossessionPlayer->GetID()) || GetTeamPossessionAmount() < 1.0f) &&
            !selectedPlayer->HasUniquePossession() &&
            // con la pelota en el pie Q no cambia de jugador (Q + E + D es el tiro potente), aunque la posesión esté disputada
            !(selectedPlayer->HasPossession() && selectedPlayerID == designatedTeamPossessionPlayer->GetID())) {

          int targetPlayerID = -1;
          Player *targetPlayer = 0;

          if (!IsHumanControlled(designatedTeamPossessionPlayer->GetID()) && match->GetBestPossessionTeamID() == GetID()) {
            targetPlayer = designatedTeamPossessionPlayer;
          } else if (!IsHumanControlled(GetBestPossessionPlayer()->GetID()) && match->GetBestPossessionTeamID() == GetID()) {
            targetPlayer = GetBestPossessionPlayer();
          } else {
            targetPlayer = AI_GetBestSwitchTargetPlayer(match, this, humanGamers.at(i)->GetHIDevice()->GetDirection());
            if (targetPlayer)
              if (IsHumanControlled(targetPlayer->GetID())) targetPlayer = 0;
          }
          if (targetPlayer == GetGoalie()) targetPlayer = 0; // can not be goalie in current version, at least not during play, unless being directly passed to by teammate

          if (targetPlayer) {
            targetPlayerID = targetPlayer->GetID();
          }
          if (targetPlayerID != -1) humanGamers.at(i)->SetSelectedPlayerID(targetPlayerID);
        }

      }

    } else {

      // make sure all human gamers don't have a player selected

      for (unsigned int i = 0; i < humanGamers.size(); i++) {
        if (humanGamers.at(i)->GetSelectedPlayerID() != -1) {
          humanGamers.at(i)->SetSelectedPlayerID(-1);
        }
      }

    }

    int designatedPlayerTime_ms = designatedTeamPossessionPlayer->GetTimeNeededToGetToBall_ms();
    Player *bestPlayer = GetBestPossessionPlayer();
    int oppTime_ms = match->GetTeam(abs(GetID() - 1))->GetTimeNeededToGetToBall_ms();
    if (designatedTeamPossessionPlayer != bestPlayer) {
      // switch only if other player is somewhat better, to overcome possession-chaos
      int bestPlayerTime_ms = bestPlayer->GetTimeNeededToGetToBall_ms();
      float timeRating = (float)(bestPlayerTime_ms + 500) / (float)(designatedPlayerTime_ms + 500);

      if (bestPlayer->HasPossession()) timeRating *= 0.5f;
      if (designatedTeamPossessionPlayer->HasPossession()) timeRating /= 0.5f;

      if (IsHumanControlled(bestPlayer->GetID())) timeRating *= 0.8f;
      if (IsHumanControlled(designatedTeamPossessionPlayer->GetID())) timeRating /= 0.8f;

      // current player can get to the ball before the closest opponent: less need to switch
      //if (GetID() == 0) printf("opptime: %i, designated time: %i\n", oppTime_ms, designatedPlayerTime_ms);
      if (IsHumanControlled(bestPlayer->GetID()) == false && designatedPlayerTime_ms < oppTime_ms - 100) {
        timeRating += 0.2f;
        timeRating *= 1.2f;
      }

      if (timeRating < 0.8f) {
        designatedTeamPossessionPlayer = bestPlayer;
      }
    }

    //printf("team id: %i, time: %i, other team id: %i, time: %i\n", GetID(), GetTimeNeededToGetToBall_ms(), match->GetTeam(abs(GetID() - 1))->GetID(), match->GetTeam(abs(GetID() - 1))->GetTimeNeededToGetToBall_ms());

  /*
    if (id == 0) {
      GetSmallDebugCircle1()->SetPosition(designatedTeamPossessionPlayer->GetPosition());
    } else {
      GetSmallDebugCircle2()->SetPosition(designatedTeamPossessionPlayer->GetPosition());
    }
  */

  }

}

void Team::PreparePutBuffers(unsigned long snapshotTime_ms) {
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      players.at(i)->PreparePutBuffers(snapshotTime_ms);
    }
  }
}

void Team::FetchPutBuffers(unsigned long putTime_ms) {
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      players.at(i)->FetchPutBuffers(putTime_ms);
    }
  }
}

void Team::Put() {
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      players.at(i)->Put();
    }
  }
}

void Team::Put2D() {
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      players.at(i)->Put2D();
    }
  }
}

void Team::Hide2D() {
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      players.at(i)->Hide2D();
    }
  }
}

void Team::UpdatePossessionStats(bool stagger) {
  // con stagger, quien está a más de 1,5 s de la pelota se recalcula un paso sí y otro no (alternados): queda a lo sumo
  // 10 ms atrasado y para él no cambia ninguna decisión; era la parte más cara de la simulación
  int parity = (match->GetActualTime_ms() / 10) & 1;
  for (unsigned int i = 0; i < players.size(); i++) {
    Player *p = players.at(i);
    if (!p->IsActive()) continue;
    if (stagger && p->GetTimeNeededToGetToBall_ms() > 1500 && !p->HasPossession() && match->GetBallRetainer() != p && (int)((p->GetID() + parity) & 1)) continue;
    p->UpdatePossessionStats();
  }


  // possession?

  hasPossession = false;
  timeNeededToGetToBall_ms = 100000;
  for (int i = 0; i < (signed int)players.size(); i++) {
    if (players.at(i)->IsActive()) {
      if (players.at(i)->HasPossession()) hasPossession = true;
      if (players.at(i)->GetTimeNeededToGetToBall_ms() < timeNeededToGetToBall_ms) timeNeededToGetToBall_ms = players.at(i)->GetTimeNeededToGetToBall_ms();
    }
  }
}

void Team::UpdateSwitch() {

  // lose turn on ball possession

  if (match->IsInPlay() && humanGamers.size() > 1) {
    int myTurn = *switchPriority.begin();
    if (humanGamers.at(myTurn)->GetSelectedPlayerID() == match->GetDesignatedPossessionPlayer()->GetID()) {
      switchPriority.pop_front();
      switchPriority.push_back(myTurn);
    }
  }


  // autoswitch on proximity

/* recently disabled
  if (match->IsInPlay() && humanGamers.size() > 0) {
    if (!IsHumanControlled(designatedTeamPossessionPlayer->GetID()) &&
        designatedTeamPossessionPlayer->GetTimeNeededToGetToBall_ms() < 2000 && // proximity
        designatedTeamPossessionPlayer->GetTimeNeededToGetToBall_ms() <= this->GetTimeNeededToGetToBall_ms() && // sometimes, the designated team possession player is not the player quickest to ball. don't autoswitch then
        GetTeamPossessionAmount() > 1.3f) SelectPlayer(designatedTeamPossessionPlayer);
  }
*/

  //if (GetID() == 0) printf("teamposs %f\n", GetTeamPossessionAmount());


  // team player in possession is not human selected

  if (match->IsInPlay() && humanGamers.size() > 0) {
    if (!IsHumanControlled(designatedTeamPossessionPlayer->GetID()) && (designatedTeamPossessionPlayer->HasUniquePossession() || match->IsInSetPiece())) {
      if (designatedTeamPossessionPlayer != GetGoalie()) {
        SelectPlayer(designatedTeamPossessionPlayer);
      }
    }
  }

}

Player *Team::GetGoalie() {
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      if (players.at(i)->GetFormationEntry().role == e_PlayerRole_GK) return players.at(i);
    }
  }

  return 0;
}

void Team::SetKitNumber(int num) {
  std::string kitNumberString = int_to_str(num);
  if (kitNumberString.size() < 2) kitNumberString = "0" + kitNumberString;
  std::string kitFilename = GetTeamData()->GetKitUrl() + "_kit_" + kitNumberString + ".png";
  if (!boost::filesystem::exists(kitFilename)) kitFilename = GetID() == 0 ? "media/textures/white.png" : "media/textures/black.png";

  // new kits on the block!
  boost::intrusive_ptr < Resource<Surface> > newKit = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch(kitFilename);

  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i)->IsActive()) {
      bool gk = players.at(i)->GetFormationEntry().role == e_PlayerRole_GK;
      players.at(i)->SetKit(NumberedKit(gk ? GoalieKitFile(this, num) : kitFilename, ShirtNumber(players.at(i), i)));
    }
  }

  kit = newKit;
}

void Team::Disguise(const std::string &kitUrl, int kitNum, const std::vector<int> &numbers) {
  if (kitUrl.empty()) { SetKitNumber(GetMenuTask()->GetTeamKitNum(GetID())); return; }
  std::string shirt = kitUrl + "_kit_0" + int_to_str(kitNum) + ".png", goalie = kitUrl + "_kit_0" + int_to_str(kitNum == 1 ? 2 : 1) + ".png";
  if (!boost::filesystem::exists(shirt)) return;
  if (!boost::filesystem::exists(goalie)) goalie = "media/objects/players/textures/goalie_kit.png";
  unsigned int n = 1; // numbers[0] es el del arquero (la lista va en el orden del plantel, arquero primero)
  for (unsigned int i = 0; i < players.size(); i++) {
    if (!players.at(i)->IsActive()) continue;
    bool gk = players.at(i)->GetFormationEntry().role == e_PlayerRole_GK;
    unsigned int k = gk ? 0 : n++;
    players.at(i)->SetKit(NumberedKit(gk ? goalie : shirt, k < numbers.size() ? numbers[k] : 0));
  }
}

std::string Team::GetShirtNumberText(Player *player) {
  for (unsigned int i = 0; i < players.size(); i++) {
    if (players.at(i) != player) continue;
    int n = ShirtNumber(player, i);
    return n == 100 ? "00" : int_to_str(n);
  }
  return "";
}
