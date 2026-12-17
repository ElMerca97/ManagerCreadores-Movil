// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "gameover.hpp"
#include "../../lang.hpp"

#include "main.hpp"

#include "../pagefactory.hpp"
#include "../career.hpp"
#include "../legend.hpp"
#include "../gameplan.hpp"
#include "../matchbridge.hpp"
#include "../uistyle.hpp"

namespace {
  float shownRating = 6.0f; // la nota que se muestra al final es la que se guarda (después del pitazo la cuenta seguía)
  // el jugador de la leyenda y su equipo (0 local, 1 visitante)
  Player *LegendPlayer(Match *match, int *side = 0) {
    for (int t = 0; t < 2; t++)
      for (Player *p : match->GetTeam(t)->GetAllPlayers())
        if (p->GetPlayerData()->GetDatabaseID() == Legend::PlayerID()) { if (side) *side = t; return p; }
    return 0;
  }
}
#include "../../onthepitch/drill.hpp"

using namespace blunted;

GameOverPage::GameOverPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  match = GetGameTask()->GetMatch();
  match->Pause(true);
  MatchBridge::WriteResult(); // modo partido: el resultado se guarda ya, aunque luego se cierre la ventana

  Gui2Image *bg1 = new Gui2Image(windowManager, "image_gameover_bg", 10, 10, 80, 80);
  this->AddView(bg1);
  bg1->LoadImage("media/menu/backgrounds/black.png");
  bg1->Show();

  std::string scoreStr = match->GetTeam(0)->GetTeamData()->GetName() + " " + int_to_str(match->GetMatchData()->GetGoalCount(0)) + " - " + int_to_str(match->GetMatchData()->GetGoalCount(1)) + " " + match->GetTeam(1)->GetTeamData()->GetName();
  if (Drill::Active() != Drill::None) scoreStr = Tr("Entrenamiento: ", "Training: ") + int_to_str(Drill::Score(match)) + Tr(" de ", " of ") + int_to_str(Drill::ATTEMPTS);
  Gui2Caption *header = new Gui2Caption(windowManager, "caption_gameover_header", 0, 15, 80, 4, scoreStr);
  header->SetPosition(50 - header->GetTextWidthPercent() / 2, 15);
  this->AddView(header);
  header->Show();

  if (Legend::MatchPending() && LegendPlayer(match)) { // Ser Leyenda: la nota de tu jugador
    char buf[16];
    shownRating = MatchRating(LegendPlayer(match));
    snprintf(buf, sizeof(buf), "%.1f", shownRating);
    Gui2Caption *note = new Gui2Caption(windowManager, "caption_gameover_legend", 0, 20, 80, 3, Tr("Tu nota: ", "Your rating: ") + std::string(buf));
    note->SetPosition(50 - note->GetTextWidthPercent() / 2, 20);
    note->SetColor(Vector3(240, 205, 114));
    this->AddView(note);
    note->Show();
  }

  buttonOkay = UiStyle::MOBILE ? new Gui2Button(windowManager, "button_gameover_ok", 38, 82, 24, 10, Tr("Continuar", "Continue")) // celular: grande para tocar
                                : new Gui2Button(windowManager, "button_gameover_ok", 40, 82, 20, 3, Tr("Continuar", "Continue"));
  this->AddView(buttonOkay);
  buttonOkay->Show();
  if (UiStyle::MOBILE) buttonOkay->SetTextSize(5);
  buttonOkay->sig_OnClick.connect(boost::bind(&GameOverPage::GoMainMenu, this));

  float possession1 = match->GetMatchData()->GetPossessionTime_ms(0);
  float possession2 = match->GetMatchData()->GetPossessionTime_ms(1);
  int shots1 = match->GetMatchData()->GetShots(0);
  int shots2 = match->GetMatchData()->GetShots(1);

  Gui2Grid *grid = new Gui2Grid(windowManager, "grid_gameover_stats", 15, 25, 70, 50);

  grid->AddView(new Gui2Caption(windowManager, "caption_possession_t1", 0, 0, 25, 3, int_to_str(round(possession1 / (possession1 + possession2) * 100)) + "%"), 0, 0);
  grid->AddView(new Gui2Caption(windowManager, "caption_possession_header", 0, 0, 35, 3, Tr("posesión", "possession")), 0, 1);
  grid->AddView(new Gui2Caption(windowManager, "caption_possession_t2", 0, 0, 10, 3, int_to_str(round(possession2 / (possession1 + possession2) * 100)) + "%"), 0, 2);

  grid->AddView(new Gui2Caption(windowManager, "caption_shots_t1", 0, 0, 25, 3, int_to_str(shots1)), 1, 0);
  grid->AddView(new Gui2Caption(windowManager, "caption_shots_header", 0, 0, 35, 3, Tr("tiros", "shots")), 1, 1);
  grid->AddView(new Gui2Caption(windowManager, "caption_shots_t2", 0, 0, 10, 3, int_to_str(shots2)), 1, 2);

  grid->UpdateLayout(0.5);

  this->AddView(grid);
  grid->Show();

  // goleadores debajo de cada equipo, como en el resumen del FIFA/PES
  const std::vector<std::string> &MatchGoalLog(int team); // onthepitch/match.cpp
  if (Drill::Active() == Drill::None) for (int t = 0; t < 2; t++) {
    const std::vector<std::string> &log = MatchGoalLog(t);
    for (size_t i = 0; i < log.size() && i < 8; i++) {
      Gui2Caption *c = new Gui2Caption(windowManager, "caption_gameover_goal" + int_to_str(t) + "_" + int_to_str(i), 0, 0, 34, 2.6, log[i]);
      c->SetPosition(t == 0 ? 48 - c->GetTextWidthPercent() : 52, 50 + i * 3.4f);
      c->SetColor(Vector3(220, 222, 228));
      this->AddView(c);
      c->Show();
    }
  }


  buttonOkay->SetFocus();

  this->Show();
}

GameOverPage::~GameOverPage() {
}

void GameOverPage::GoRematch() {
  windowManager->GetPagePath()->Clear();

  GetGameTask()->Action(e_GameTaskMessage_StopMatch);
  GetGameTask()->Action(e_GameTaskMessage_StartMatch);

  this->Exit();
  Properties properties;
  windowManager->GetPageFactory()->CreatePage((int)e_PageID_Game, properties, 0);
  delete this;
}

void GameOverPage::GoMainMenu() {
  // modo carrera: el resultado cuenta para la liga (el equipo 0 es siempre el local)
  if (Drill::Active() != Drill::None) Career::FinishDrill(Drill::Score(match));
  if (Legend::MatchPending()) {
    int goals = 0, side = 0;
    Player *legend = LegendPlayer(match, &side);
    if (legend) MatchRating(legend, &goals);
    float rating = legend ? shownRating : 6.0f;
    Legend::FinishMatch(match->GetMatchData()->GetGoalCount(side), match->GetMatchData()->GetGoalCount(1 - side), rating, goals);
  }
  if (Career::IsActive() && Career::PendingUserMatch() >= 0) Career::FinishUserMatch(match->GetMatchData()->GetGoalCount(0), match->GetMatchData()->GetGoalCount(1));
  this->Exit();
  GetMenuTask()->SetMenuAction(e_MenuAction_Menu);
  delete this;
}
