// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "radar.hpp"

#include "utils/gui2/windowmanager.hpp"

#include <SDL2/SDL.h>
#include <SDL2/SDL2_rotozoom.h>

#include "../../gamedefines.hpp"

#include "../../onthepitch/match.hpp"

namespace blunted {

  Gui2Radar::Gui2Radar(Gui2WindowManager *windowManager, const std::string &name, float x_percent, float y_percent, float width_percent, float height_percent, Match *match, const Vector3 &color1_1, const Vector3 &color1_2, const Vector3 &color2_1, const Vector3 &color2_2) : Gui2View(windowManager, name, x_percent, y_percent, width_percent, height_percent), match(match), color1_1(color1_1), color1_2(color1_2), color2_1(color2_1), color2_2(color2_2) {

    // todo: use colors!

    bg = new Gui2Image(windowManager, "bg_radar", 0, 0, width_percent, height_percent);
    this->AddView(bg);
    bg->LoadImage("media/menu/radar/radar.png");
    bg->Show();

    ball = new Gui2Image(windowManager, "radar_ball", 0, 0, 1.25f / windowManager->GetAspectRatio(), 1.2); // redondos en cualquier pantalla (en 5:4, 1 x 1,2)
    this->AddView(ball);
    ball->LoadImage("media/menu/radar/ball.png");
    ball->Show();

    // los puntitos se crean una sola vez, acá (hilo del menú): recrearlos en Put (hilo del partido) cambiaba el árbol de la
    // interfaz mientras el menú lo recorría, y el juego se cerraba al empezar el partido o con una expulsión
    ReloadAvatars(0, 11);
    ReloadAvatars(1, 11);

    this->Show();
  }

  Gui2Radar::~Gui2Radar() {
  }

  // ancho de los puntos de los jugadores: 1,2 en 5:4, más angosto en pantallas más anchas, así quedan redondos
  float Gui2Radar::DotW() const { return 1.5f / windowManager->GetAspectRatio(); }

  void Gui2Radar::ReloadAvatars(int teamID, unsigned int playerCount) {

    if (teamID == 0) {
      for (unsigned int i = 0; i < team1avatars.size(); i++) {
        team1avatars.at(i)->Exit();
        delete team1avatars.at(i);
      }
      team1avatars.clear();
      for (unsigned int i = 0; i < playerCount; i++) {
        Gui2Image *avatar = new Gui2Image(windowManager, "radar_avatar_" + int_to_str(teamID) + "_" + int_to_str(i), 0, 0, DotW(), 1.6);
        this->AddView(avatar);
        avatar->LoadImage("media/menu/radar/p1.png");
        avatar->Show();
        team1avatars.push_back(avatar);
      }
    }

    // oof ugly c/p'ed code
    if (teamID == 1) {
      for (unsigned int i = 0; i < team2avatars.size(); i++) {
        team2avatars.at(i)->Exit();
        delete team2avatars.at(i);
      }
      team2avatars.clear();
      for (unsigned int i = 0; i < playerCount; i++) {
        Gui2Image *avatar = new Gui2Image(windowManager, "radar_avatar_" + int_to_str(teamID) + "_" + int_to_str(i), 0, 0, DotW(), 1.6);
        this->AddView(avatar);
        avatar->LoadImage("media/menu/radar/p2.png");
        avatar->Show();
        team2avatars.push_back(avatar);
      }
    }

  }

  void Gui2Radar::Process() {
  }

  void Gui2Radar::Put() {

    Vector3 position = match->GetBall()->Predict(0).Get2D();
    Vector3 pos2d = position * Vector3(1 / (pitchHalfW * 2), - (1 / (pitchHalfH * 2)), 0);
    pos2d = pos2d + Vector3(0.5, 0.5, 0);
    pos2d = pos2d * Vector3(0.96f, 0.96f, 0) + Vector3(0.02f, 0.02f, 0); // margin
    ball->SetPosition(pos2d.coords[0] * width_percent - 0.625f / windowManager->GetAspectRatio(), pos2d.coords[1] * height_percent - 0.6f);

    // get player positions
    std::vector<Player*> team1players;
    match->GetActiveTeamPlayers(0, team1players);
    std::vector<Player*> team2players;
    match->GetActiveTeamPlayers(1, team2players);

    if (team1players.size() > team1avatars.size()) team1players.resize(team1avatars.size());
    if (team2players.size() > team2avatars.size()) team2players.resize(team2avatars.size());
    for (unsigned int i = 0; i < team1avatars.size(); i++) if (i < team1players.size()) team1avatars[i]->Show(); else team1avatars[i]->Hide();
    for (unsigned int i = 0; i < team2avatars.size(); i++) if (i < team2players.size()) team2avatars[i]->Show(); else team2avatars[i]->Hide();
    ball->SetZPriority(1); // ball on top

    for (unsigned int i = 0; i < team1players.size(); i++) {
      Vector3 position = team1players.at(i)->GetPosition();
      Vector3 pos2d = position * Vector3(1 / (pitchHalfW * 2), - (1 / (pitchHalfH * 2)), 0);
      pos2d = pos2d + Vector3(0.5, 0.5, 0);
      pos2d = pos2d * Vector3(0.96f, 0.96f, 0) + Vector3(0.02f, 0.02f, 0); // margin

      team1avatars.at(i)->SetPosition(pos2d.coords[0] * width_percent - DotW() * 0.5f, pos2d.coords[1] * height_percent - 0.8f);
    }

    for (unsigned int i = 0; i < team2players.size(); i++) {
      Vector3 position = team2players.at(i)->GetPosition();
      Vector3 pos2d = position * Vector3(1 / (pitchHalfW * 2), - (1 / (pitchHalfH * 2)), 0);
      pos2d = pos2d + Vector3(0.5, 0.5, 0);
      pos2d = pos2d * Vector3(0.96f, 0.96f, 0) + Vector3(0.02f, 0.02f, 0); // margin

      team2avatars.at(i)->SetPosition(pos2d.coords[0] * width_percent - DotW() * 0.5f, pos2d.coords[1] * height_percent - 0.8f);
    }

  }

}
