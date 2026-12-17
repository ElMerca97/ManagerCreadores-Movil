// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "phasemenu.hpp"
#include "../../lang.hpp"

#include "main.hpp"

#include "../gameplan.hpp"
#include "../pagefactory.hpp"
#include "../matchbridge.hpp"
#include "../legend.hpp"
#include "../uistyle.hpp"

#include "../../onthepitch/team.hpp"

#include <algorithm>

using namespace blunted;

// Entretiempo al estilo de los juegos de fútbol de consola: marcador arriba, opciones a la izquierda
// y las estadísticas de los dos equipos enfrentadas a la derecha, con una barra que compara cada dato.

MatchPhasePage::MatchPhasePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  Match *match = GetGameTask()->GetMatch();
  match->Pause(true);

  nextPhase = (e_MatchPhase)pageData.properties->GetInt("nextphase");

  std::string phaseName, title, clock, start; // start: corto, entra en el botón
  if (nextPhase == e_MatchPhase_2ndHalf) { phaseName = Tr("segundo tiempo", "second half"); title = Tr("ENTRETIEMPO", "HALF TIME"); clock = "45:00"; start = Tr("Jugar 2.º tiempo", "Play 2nd half"); }
  else if (nextPhase == e_MatchPhase_1stExtraTime) { phaseName = Tr("la prórroga", "extra time"); title = Tr("FINAL DEL TIEMPO REGLAMENTARIO", "FULL TIME"); clock = "90:00"; start = Tr("Jugar prórroga", "Play extra time"); }
  else if (nextPhase == e_MatchPhase_2ndExtraTime) { phaseName = Tr("2.ª parte de la prórroga", "2nd half of extra time"); title = Tr("DESCANSO DE LA PRÓRROGA", "EXTRA TIME BREAK"); clock = "105:00"; start = Tr("Jugar 2.ª parte", "Play 2nd part"); }
  else { phaseName = Tr("los penales", "penalties"); title = Tr("FINAL DE LA PRÓRROGA", "END OF EXTRA TIME"); clock = "120:00"; start = Tr("Ir a los penales", "Go to penalties"); }

  // fondo: el estadio atenuado detrás, de borde a borde (también en pantallas más anchas que 16:9)
  int px, py, pw, ph;
  windowManager->GetCoordinates(0, 0, 100, 100, px, py, pw, ph);
  float side = px * 100.0f / std::max(pw, 1);
  UiStyle::Image(windowManager, this, "phase_dim", -side, 0, 100 + side * 2, 100, "media/menu/ui/dim.png");

  // marcador
  UiStyle::Panel(windowManager, this, "phase_header", 8, 11, 84, 13);
  Gui2Caption *titleCaption = UiStyle::Text(windowManager, this, "phase_title", 0, 12, 2.4f, title, UiStyle::GOLD);
  titleCaption->SetPosition(50 - titleCaption->GetTextWidthPercent() * 0.5f, 12);
  UiStyle::Image(windowManager, this, "phase_score_box", 43, 15, 14, 6.4f, "media/menu/ui/inset.png");
  Gui2Caption *score = UiStyle::Text(windowManager, this, "phase_score", 0, 15.2f, 6, int_to_str(match->GetScore(0)) + " - " + int_to_str(match->GetScore(1)));
  score->SetPosition(50 - score->GetTextWidthPercent() * 0.5f, 15.2f);
  Gui2Caption *home = UiStyle::Text(windowManager, this, "phase_home", 0, 16, 4.2f, match->GetTeam(0)->GetTeamData()->GetName());
  home->SetPosition(41 - home->GetTextWidthPercent(), 16);
  UiStyle::Text(windowManager, this, "phase_away", 59, 16, 4.2f, match->GetTeam(1)->GetTeamData()->GetName());
  Gui2Caption *clockCaption = UiStyle::Text(windowManager, this, "phase_clock", 0, 21.6f, 2.2f, clock, UiStyle::MUTED);
  clockCaption->SetPosition(50 - clockCaption->GetTextWidthPercent() * 0.5f, 21.6f);

  // opciones
  const bool m = UiStyle::MOBILE; // celular: botones más altos para tocar
  const float bh = m ? 6.8f : 4.2f;
  UiStyle::Panel(windowManager, this, "phase_menu_panel", 8, 27, 30, m ? 69 : 63);
  buttonNext = new Gui2Button(windowManager, "button_next", 0, 0, 26, bh, start);
  buttonNext->sig_OnClick.connect(boost::bind(&MatchPhasePage::ContinueGame, this));
  std::vector<Gui2Button*> order = { buttonNext };
  auto addButton = [&](const std::string &name, const std::string &caption) {
    Gui2Button *button = new Gui2Button(windowManager, name, 0, 0, 26, bh, caption);
    order.push_back(button);
    return button;
  };
  auto add = [&](const std::string &name, const std::string &caption, void (MatchPhasePage::*action)()) {
    addButton(name, caption)->sig_OnClick.connect(boost::bind(action, this));
  };
  if (!Legend::MatchPending()) { // Ser Leyenda: sos un jugador, no el DT
    // cambios y tácticas de cada equipo que maneja una persona: con dos jugadores, uno de cada lado
    std::vector<int> teams;
    if (MatchBridge::Active()) teams.push_back(MatchBridge::UserTeam());
    else if (BenchPanel::BenchTeam() >= 0) teams.push_back(BenchPanel::BenchTeam());
    else for (const SideSelection &s : GetMenuTask()->GetControllerSetup()) {
      int t = s.side > 0 ? 1 : 0;
      if (s.side != 0 && std::find(teams.begin(), teams.end(), t) == teams.end()) teams.push_back(t);
    }
    if (teams.empty()) teams.push_back(0);
    std::sort(teams.begin(), teams.end());
    for (int t : teams) {
      std::string who = teams.size() > 1 ? "  ·  " + match->GetTeam(t)->GetTeamData()->GetShortName() : "";
      addButton("button_subs" + int_to_str(t), Tr("Cambios", "Subs") + who)->sig_OnClick.connect(boost::bind(&MatchPhasePage::GoSubstitutions, this, t));
    }
    for (int t : teams) {
      std::string who = teams.size() > 1 ? "  ·  " + match->GetTeam(t)->GetTeamData()->GetShortName() : "";
      addButton("button_tactics" + int_to_str(t), Tr("Tácticas", "Tactics") + who)->sig_OnClick.connect(boost::bind(&MatchPhasePage::GoGamePlan, this, t));
    }
  }
  add("button_replay", Tr("Repetición", "Replay"), &MatchPhasePage::GoReplay);
  add("button_camera", Tr("Cámara", "Camera"), &MatchPhasePage::GoCamera);
  add("button_settings", Tr("Ajustes", "Settings"), &MatchPhasePage::GoSettings);
  add("button_quit", Tr("Abandonar partido", "Forfeit match"), &MatchPhasePage::GoPreQuit);

  grid = new Gui2Grid(windowManager, "grid", 10, 30, 26, order.size() * (bh + 2.0f));
  for (size_t i = 0; i < order.size(); i++) grid->AddView(order[i], i, 0);
  grid->UpdateLayout(m ? 0.35f : 0.5f);
  this->AddView(grid);
  grid->Show();
  if (m) for (Gui2Button *b : order) b->SetTextSize(3.8f);

  // estadísticas
  UiStyle::Panel(windowManager, this, "phase_stats_panel", 41, 27, 51, 63);
  UiStyle::Title(windowManager, this, "phase_stats_title", 44, 28.5f, nextPhase == e_MatchPhase_2ndHalf ? Tr("Primer tiempo", "First half") : Tr("Estadísticas", "Statistics"));
  UiStyle::Text(windowManager, this, "phase_stats_home", 44, 36, 2.4f, match->GetTeam(0)->GetTeamData()->GetShortName(), UiStyle::GOLD);
  Gui2Caption *awayShort = UiStyle::Text(windowManager, this, "phase_stats_away", 0, 36, 2.4f, match->GetTeam(1)->GetTeamData()->GetShortName());
  awayShort->SetPosition(89 - awayShort->GetTextWidthPercent(), 36);

  MatchData *data = match->GetMatchData();
  float p0 = data->GetPossessionTime_ms(0), p1 = data->GetPossessionTime_ms(1);
  int pos0 = p0 + p1 > 0 ? int(round(p0 / (p0 + p1) * 100)) : 50;
  struct Row { std::string label; int a, b; bool percent; };
  const Row rows[] = {
    { Tr("Goles", "Goals"), match->GetScore(0), match->GetScore(1), false },
    { Tr("Posesión", "Possession"), pos0, 100 - pos0, true },
    { Tr("Tiros", "Shots"), data->GetShots(0), data->GetShots(1), false },
    { Tr("Córners", "Corners"), data->GetStat(MatchData::e_Stat_Corners, 0), data->GetStat(MatchData::e_Stat_Corners, 1), false },
    { Tr("Faltas", "Fouls"), data->GetStat(MatchData::e_Stat_Fouls, 0), data->GetStat(MatchData::e_Stat_Fouls, 1), false },
    { Tr("Fueras de juego", "Offsides"), data->GetStat(MatchData::e_Stat_Offsides, 0), data->GetStat(MatchData::e_Stat_Offsides, 1), false },
    { Tr("Amarillas", "Yellow cards"), data->GetStat(MatchData::e_Stat_Yellow, 0), data->GetStat(MatchData::e_Stat_Yellow, 1), false },
    { Tr("Rojas", "Red cards"), data->GetStat(MatchData::e_Stat_Red, 0), data->GetStat(MatchData::e_Stat_Red, 1), false },
  };
  const float x0 = 44, barW = 45, step = 6.2f;
  for (int i = 0; i < 8; i++) {
    const Row &r = rows[i];
    float y = 40 + i * step;
    std::string n = int_to_str(i), sa = int_to_str(r.a) + (r.percent ? "%" : ""), sb = int_to_str(r.b) + (r.percent ? "%" : "");
    UiStyle::Text(windowManager, this, "phase_stat_a" + n, x0, y, 3, sa, r.a > r.b ? UiStyle::GOLD : UiStyle::WHITE);
    Gui2Caption *b = UiStyle::Text(windowManager, this, "phase_stat_b" + n, 0, y, 3, sb, r.b > r.a ? UiStyle::GOLD : UiStyle::WHITE);
    b->SetPosition(x0 + barW - b->GetTextWidthPercent(), y);
    Gui2Caption *label = UiStyle::Text(windowManager, this, "phase_stat_l" + n, 0, y + 0.3f, 2.4f, r.label, UiStyle::MUTED);
    label->SetPosition(x0 + barW * 0.5f - label->GetTextWidthPercent() * 0.5f, y + 0.3f);
    // barra: la parte del local en dorado desde la izquierda, la de la visita en blanco desde la derecha (gris = sin datos)
    float barY = y + 3.6f, total = r.a + r.b, share = total > 0 ? r.a / total : 0.5f;
    UiStyle::Image(windowManager, this, "phase_stat_bar" + n, x0, barY, barW, 0.8f, "media/menu/ui/grey.png");
    if (total > 0) {
      float wa = barW * share, wb = barW - wa, gap = (wa > 0.05f && wb > 0.05f) ? 0.3f : 0.0f;
      if (wa > 0.05f) UiStyle::Image(windowManager, this, "phase_stat_bara" + n, x0, barY, wa - gap, 0.8f, "media/menu/ui/gold.png");
      if (wb > 0.05f) UiStyle::Image(windowManager, this, "phase_stat_barb" + n, x0 + wa + gap, barY, wb - gap, 0.8f, "media/menu/backgrounds/white.png");
    }
  }

  UiStyle::Text(windowManager, this, "phase_help", 8, 93, 2.4f, Tr("Enter: elegir  ·  Esc: empezar ", "Enter: select  ·  Esc: start ") + phaseName, UiStyle::MUTED);

  buttonNext->SetFocus();

  this->Show();
}

MatchPhasePage::~MatchPhasePage() {
}

void MatchPhasePage::GoGamePlan(int teamID) {
  Properties properties;
  properties.Set("teamID", teamID);
  CreatePage(e_PageID_MatchTactics, properties);
}

void MatchPhasePage::GoSubstitutions(int teamID) {
  Properties properties;
  properties.Set("teamID", teamID);
  CreatePage(e_PageID_MatchSubs, properties);
}

void MatchPhasePage::GoReplay() {
  CreatePage(e_PageID_Replay);
}

void MatchPhasePage::GoCamera() {
  CreatePage(e_PageID_Camera);
}

void MatchPhasePage::GoSettings() {
  CreatePage(e_PageID_Settings);
}

void MatchPhasePage::GoPreQuit() {
  CreatePage(e_PageID_PreQuit);
}

void MatchPhasePage::ContinueGame() {
  GetMenuTask()->ReleaseAllButtons();
  GetGameTask()->GetMatch()->Pause(false);
  GoBack(); // back to gamepage
}

void MatchPhasePage::ProcessWindowingEvent(WindowingEvent *event) {
  if (event->IsEscape()) {
    ContinueGame();
    event->Ignore();
  } else {
    Gui2Page::ProcessWindowingEvent(event);
  }
}
