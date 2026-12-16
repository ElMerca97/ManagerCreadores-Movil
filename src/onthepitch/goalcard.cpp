#include "goalcard.hpp"
void ShowHatTrick(int playerDatabaseID); // menu/ingame/scoreboard.cpp

#include "match.hpp"
#include "drill.hpp"
#include "../menu/widgets/playercard.hpp"

#include "managers/resourcemanagerpool.hpp"
#include "scene/objectfactory.hpp"
#include "scene/objects/geometry.hpp"
#include "systems/graphics/resources/texture.hpp"

#include "../main.hpp"
#include "intro.hpp"
#include "officials.hpp"
#include "referee.hpp"
#include "player/player.hpp"
#include "player/playerofficial.hpp"
#include "../data/playerdata.hpp"

#include <map>

#include <cmath>

using namespace blunted;

namespace GoalCard {

  namespace {

    const char *TEXTURE = "media/objects/helpers/goalcard.png";
    const unsigned long SHOW_MS = 2000, RISE_MS = 450, SPIN_MS = 700, SINK_MS = 300;
    const float HEIGHT = 5.95f; // alto de la carta en goalcard.ase
    const Vector3 HIDDEN(0, 0, -10);

    Match *match = 0;
    boost::intrusive_ptr<Geometry> card;
    SDL_Surface *surface = 0; // queda viva: el renderizador la copia después (UpdateTexture no espera)
    int pendingPlayer = -1, pendingTeam = 0;
    bool showing = false;
    unsigned long shownAt = 0;
    Vector3 at;
    float facingYaw = 0;

    float Ease(float u) { u = clamp(u, 0.0f, 1.0f); return 1 - (1 - u) * (1 - u) * (1 - u); }

    void Hide() {
      showing = false;
      if (card) card->SetPosition(HIDDEN, false);
    }
  }

  void Start(Match *m) {
    match = m;
    pendingPlayer = -1;
    showing = false;
    card = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("goalcard", e_ObjectType_Geometry));
    GetScene3D()->CreateSystemObjects(card);
    card->SetGeometryData(ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch("media/objects/helpers/goalcard.ase", true));
    card->SetLocalMode(e_LocalMode_Absolute);
    card->SetPosition(HIDDEN, false);
    m->GetDynamicNode()->AddObject(card);
  }

  void Stop(Match *m) {
    if (m != match) return;
    if (card) { m->GetDynamicNode()->RemoveObject(card); card->Exit(); card.reset(); }
    match = 0;
    showing = false;
    pendingPlayer = -1;
  }

  bool Showing() { return showing; }

  void Scored(int playerDatabaseID, int teamIndex) {
    Log(e_Notice, "GoalCard", "Scored", "gol de " + int_to_str(playerDatabaseID) + " (equipo " + int_to_str(teamIndex) + ")");
    pendingPlayer = playerDatabaseID;
    pendingTeam = teamIndex;
  }

  void Kickoff(Match *m) {
    if (m != match || pendingPlayer < 0 || !card) return;
    int player = pendingPlayer;
    pendingPlayer = -1;
    if (Drill::Active() != Drill::None) return; // en los entrenamientos no

    bool alreadyThere = false;
    boost::intrusive_ptr < Resource<Texture> > texture = ResourceManagerPool::GetInstance().GetManager<Texture>(e_ResourceType_Texture)->Fetch(TEXTURE, false, alreadyThere, true);
    if (!alreadyThere) return; // la carta todavía no llegó a la placa de video
    SDL_Surface *fresh = RenderCardSurface(player);
    if (!fresh) return;
    if (fresh->w != 480 || fresh->h != 680) { SDL_FreeSurface(fresh); return; } // del tamaño de goalcard.png: se pisa sin crear otra
    if (surface) SDL_FreeSurface(surface); // la del gol anterior ya se copió hace rato
    surface = fresh;
    texture->resourceMutex.lock();
    texture->GetResource()->UpdateTexture(surface, true, true);
    texture->resourceMutex.unlock();

    // en la mitad de su equipo, un poco hacia la tribuna de enfrente para no tapar a los que sacan, de cara a la tele
    float side = (float)m->GetTeam(pendingTeam)->GetSide();
    at = Vector3(side * pitchHalfW * 0.4f, pitchHalfH * 0.3f, 0);
    Vector3 toCamera = Vector3(0, -pitchHalfH - 30.0f, 0) - at;
    facingYaw = std::atan2(toCamera.coords[0], -toCamera.coords[1]);
    shownAt = m->GetActualTime_ms();
    Log(e_Notice, "GoalCard", "Kickoff", "carta del gol en la cancha: " + int_to_str(player));
    showing = true;
    Tick(m);
  }

  void Tick(Match *m) {
    if (!showing || m != match || !card) return;
    unsigned long e = m->GetActualTime_ms() - shownAt;
    if (e >= SHOW_MS) { Hide(); return; }
    // sale del pasto dando una vuelta entera y al final se vuelve a hundir
    float rise = Ease(e / (float)RISE_MS) - (e > SHOW_MS - SINK_MS ? Ease((e - (SHOW_MS - SINK_MS)) / (float)SINK_MS) : 0.0f);
    float spin = (1 - Ease(e / (float)SPIN_MS)) * 2 * pi;
    Quaternion q;
    q.SetAngleAxis(facingYaw + spin, Vector3(0, 0, 1));
    card->SetRotation(q, false);
    card->SetPosition(at + Vector3(0, 0, (rise - 1) * HEIGHT), false);
  }

}

namespace Selfie {

  namespace {
    const unsigned long RUN_MAX = 8000;   // si no llegó al banco en este tiempo, posan igual donde estén
    const unsigned long POSE_MS = 4300;   // largo de selfie_jugador / selfie_dt (410 cuadros)
    const unsigned long FLASH_AT = 2200;  // desde que empiezan a posar
    const unsigned long START_WINDOW = 600; // tiempo para pedir la animación (entra cuando termina la del paso)

    Match *match = 0;
    std::map<Player*, int> goals;
    Player *scorer = 0;
    PlayerOfficial *dt = 0;
    unsigned long goalAt = 0, poseAt = 0;
    bool flashed = false, dead = false; // dead: ya se vio la pelota parada (justo después del gol todavía figura en juego)

    Vector3 Bench() { return Intro::BenchSpot(dt->GetTeamIndex()); }
    Vector3 Spot() { return Bench() + Vector3(0.75f, 0, 0); } // a la izquierda del DT, que mira a la cancha (-y)
    unsigned long Now() { return match->GetActualTime_ms(); }

    // caminar/correr hasta 'target' y quedarse mirando a la cancha; con 'pose', pedir la animación de la selfie
    void Push(PlayerBase *p, const Vector3 &target, int specialvar2, PlayerCommandQueue &queue) {
      if (poseAt && Now() < poseAt + START_WINDOW) {
        ::PlayerCommand c;
        c.desiredFunctionType = e_FunctionType_Special;
        c.useSpecialVar1 = true;
        c.specialVar1 = 1;
        c.useSpecialVar2 = true;
        c.specialVar2 = specialvar2;
        c.useDesiredMovement = false;
        c.useDesiredLookAt = false;
        queue.push_back(c);
      }
      Vector3 position = p->GetPosition().Get2D(), toTarget = target - position, facing(0, -1, 0);
      float distance = toTarget.GetLength();
      ::PlayerCommand c;
      c.desiredFunctionType = e_FunctionType_Movement;
      c.useDesiredMovement = true;
      c.useDesiredLookAt = true;
      if (distance > 0.3f && !poseAt) {
        c.desiredDirection = toTarget.GetNormalized(facing);
        c.desiredVelocityFloat = distance > 6.0f ? sprintVelocity : distance > 1.5f ? dribbleVelocity : walkVelocity * 0.3f;
        c.desiredLookAt = distance > 1.5f ? position + c.desiredDirection * 10.0f : position + facing * 10.0f;
      } else {
        c.desiredDirection = facing;
        c.desiredVelocityFloat = idleVelocity;
        c.desiredLookAt = position + facing * 10.0f;
      }
      queue.push_back(c);
    }
  }

  void Reset(Match *m) { match = m; goals.clear(); scorer = 0; dt = 0; }

  void Goal(Match *m, Player *p) {
    if (m != match) Reset(m);
    if (!p) return;
    int n = ++goals[p];
    PlayerOfficial *manager = m->GetOfficials() ? m->GetOfficials()->GetManager() : 0;
    if (n != 3 || !manager || manager->GetTeamIndex() != p->GetTeamID()) return;
    scorer = p;
    dt = manager;
    goalAt = Now();
    poseAt = 0;
    flashed = false;
    dead = false;
    Log(e_Notice, "Selfie", "Goal", "hat-trick de " + p->GetPlayerData()->GetLastName() + ": selfie con el DT");
  }

  bool Active() { return scorer != 0; }

  void Tick(Match *m) {
    if (!scorer || m != match) return;
    unsigned long now = Now(), t = now - goalAt;
    if (!m->IsInPlay()) dead = true;
    if ((dead && m->IsInPlay()) || !scorer->IsActive() || t > 30000) { scorer = 0; return; } // ya se sacó del medio
    // más tiempo antes del saque: llegar al banco, posar y volver
    unsigned long needed = goalAt + RUN_MAX + POSE_MS + 1500;
    if (m->GetReferee()->GetBuffer().active && m->GetReferee()->GetBuffer().prepareTime < needed) m->GetReferee()->AlterSetPiecePrepareTime(needed);
    if (!poseAt) {
      bool arrived = (scorer->GetPosition().Get2D() - Spot()).GetLength() < 1.0f && scorer->GetMovement().GetLength() < 0.6f &&
                     (dt->GetPosition().Get2D() - Bench()).GetLength() < 0.7f;
      if ((arrived && t > 1500) || t > RUN_MAX) poseAt = now;
    } else {
      if (!flashed && now > poseAt + FLASH_AT) {
        flashed = true;

        ::ShowHatTrick(scorer->GetPlayerData()->GetDatabaseID());
      }
      if (now > poseAt + POSE_MS + 600) scorer = 0; // listo: vuelven para el saque
    }
  }

  bool PlayerCommand(Player *player, PlayerCommandQueue &queue) {
    if (!scorer || player != scorer) return false;
    Push(player, Spot(), 20, queue);
    return true;
  }

  bool ManagerCommand(PlayerOfficial *manager, PlayerCommandQueue &queue) {
    if (!scorer || manager != dt) return false;
    Push(manager, Bench(), 21, queue);
    return true;
  }

  bool PhoneInHand(PlayerOfficial *manager) {
    return scorer && manager == dt && poseAt && Now() > poseAt + 350 && Now() < poseAt + POSE_MS - 450;
  }

  bool Camera(Vector3 &eye, Vector3 &look, float &fovDeg) {
    if (!scorer || !poseAt) return false;
    Vector3 middle = (Bench() + Spot()) * 0.5f;
    eye = middle + Vector3(0, -6.0f, 1.7f);
    look = middle + Vector3(0, 0, 1.35f);
    fovDeg = 30.0f;
    return true;
  }

}
