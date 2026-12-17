// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "gameplan.hpp"
#include "../lang.hpp"

#include "../main.hpp"

#include "mainmenu.hpp"
#include "../systems/graphics/graphics_system.hpp"

using namespace blunted;

GamePlanPage::GamePlanPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  teamID = pageData.properties->GetInt("teamID", 0);

  int xOffset = 32.5;//14;
  teamData = GetGameTask()->GetMatch()->GetTeam(teamID)->GetTeamData();

  Gui2Image *bg1 = new Gui2Image(windowManager, "gameplan_image_bg", xOffset, 15, 35, 72);
  this->AddView(bg1);
  bg1->LoadImage("media/menu/backgrounds/black.png");
  bg1->Show();

  Gui2Caption *header = new Gui2Caption(windowManager, "gameplan_header", xOffset, 11, 35, 3, Tr("Plan de juego - equipo ", "Team ") + int_to_str(teamID + 1) + Tr("", " game plan"));
  grid = new Gui2Grid(windowManager, "gameplan_grid", xOffset, 15, 0, 0);
  gridNav = new Gui2Grid(windowManager, "gameplan_grid_navigation", xOffset, 0, 0, 0);

  map = new Gui2PlanMap(windowManager, "gameplan_planmap", 0, 0, 35, 28, teamData);
  buttonLineup = new Gui2Button(windowManager, "gameplan_button_lineup", 0, 0, 34, 3, Tr("Alineación", "Line-up"));
  buttonTactics = new Gui2Button(windowManager, "gameplan_button_tactics", 0, 0, 34, 3, Tr("Táctica", "Tactics"));
  Gui2Button *buttonFormation = new Gui2Button(windowManager, "gameplan_button_formation", 0, 0, 34, 3, Tr("Formación", "Formation"));

  buttonLineup->sig_OnClick.connect(boost::bind(&GamePlanPage::GoLineupMenu, this));
  buttonTactics->sig_OnClick.connect(boost::bind(&GamePlanPage::GoTacticsMenu, this));


  if (IsReleaseVersion()) {
    buttonLineup->SetActive(false);
    buttonFormation->SetActive(false);
  }

  this->sig_OnClose.connect(boost::bind(&GamePlanPage::OnClose, this));

  this->AddView(header);
  header->Show();

  this->AddView(grid);
  gridNav->AddView(buttonLineup, 0, 0);
  gridNav->AddView(buttonTactics, 1, 0);
  gridNav->AddView(buttonFormation, 2, 0);
  gridNav->UpdateLayout(0.5);
  grid->AddView(map, 0, 0);
  grid->AddView(gridNav, 1, 0);

  grid->UpdateLayout(0.0);
  grid->Show();

  buttonTactics->SetFocus();

  this->Show();

  if (UpdateNonImportableDB()) {
    namedb = new Database();
    bool dbSuccess = namedb->Load("databases/names.sqlite");
    if (!dbSuccess) Log(e_FatalError, "MainMenuPage", "GoImportDB", "Could not open database");
  } else {
    namedb = 0;
  }
}

GamePlanPage::~GamePlanPage() {
}

void GamePlanPage::OnClose() {
  if (namedb) delete namedb;
}

void GamePlanPage::Deactivate() {
  grid->RemoveView(1, 0);
}

void GamePlanPage::Reactivate() {
  grid->AddView(gridNav, 1, 0);
  grid->UpdateLayout(0.0);
  gridNav->Show();
}

Vector3 GamePlanPage::GetButtonColor(int id) {
  Vector3 color = windowManager->GetStyle()->GetColor(e_DecorationType_Bright1);
  if (id > 10) color = Vector3(240, 205, 114);
  if (id > 21) color = Vector3(154, 161, 174);
  return color;
}

void GamePlanPage::GoLineupMenu() {
  Deactivate();

  lineupMenu = new GamePlanSubMenu(windowManager, buttonLineup, grid, "lineup_submenu");
  lineupMenu->sig_OnClose.connect(boost::bind(&GamePlanPage::SaveLineup, this));
  lineupMenu->sig_OnClose.connect(boost::bind(&GamePlanPage::Reactivate, this));

  const std::vector<PlayerData*> &playerData = teamData->GetPlayerData();
  for (unsigned int i = 0; i < playerData.size(); i++) {
    Vector3 color = GetButtonColor(i);
    Gui2Button *button = lineupMenu->AddButton("playerbutton_id" + int_to_str(playerData.at(i)->GetDatabaseID()), playerData.at(i)->GetLastName(), i, 0, color);
    button->sig_OnClick.connect(boost::bind(&GamePlanPage::LineupMenuOnClick, this, _1));
    button->SetToggleable(true);
    if (i == 0) button->SetFocus();
  }

  lineupMenu->Show();
}

void GamePlanPage::LineupMenuOnClick(Gui2Button *button) {
  Gui2Button *selected = lineupMenu->GetToggledButton(button);
  if (selected) {
    // switch players
    selected->SetToggled(false);
    button->SetToggled(false);

    int rowSelected = lineupMenu->GetGrid()->GetRow(selected);
    int rowButton = lineupMenu->GetGrid()->GetRow(button);
    assert(rowSelected != -1 && rowButton != -1);
    lineupMenu->GetGrid()->RemoveView(rowSelected, 0);
    lineupMenu->GetGrid()->RemoveView(rowButton, 0);
    lineupMenu->GetGrid()->AddView(button, rowSelected, 0);
    button->Show();
    button->SetColor(GetButtonColor(rowSelected));
    lineupMenu->GetGrid()->AddView(selected, rowButton, 0);
    selected->Show();
    selected->SetColor(GetButtonColor(rowButton));
    lineupMenu->GetGrid()->UpdateLayout(0.5);
    selected->SetFocus();

    int id1 = atoi(selected->GetName().substr(selected->GetName().rfind("id") + 2, std::string::npos).c_str());
    int id2 = atoi(  button->GetName().substr(  button->GetName().rfind("id") + 2, std::string::npos).c_str());
    teamData->SwitchPlayers(id1, id2);
  }
}

void GamePlanPage::SaveLineup() {

  if (UpdateNonImportableDB()) {
    // saves to temp names db, which is used when importing the actual db.

    const std::vector<Gui2Button*> &allButtons = lineupMenu->GetAllButtons();

    for (unsigned int i = 0; i < allButtons.size(); i++) {
      Gui2View *button = lineupMenu->GetGrid()->FindView(i, 0);
      int id = atoi(button->GetName().substr(button->GetName().rfind("id") + 2, std::string::npos).c_str());
      PlayerData* playerData = teamData->GetPlayerDataByDatabaseID(id);
      unsigned int formationorder = i;

      // find player
      DatabaseResult *result = namedb->Query("select id from playernames where fakefirstname = \"" + playerData->GetFirstName() + "\" and fakelastname = \"" + playerData->GetLastName() + "\" limit 1;");
      int playerDatabaseID = -1;
      if (result->data.size() > 0) {
        playerDatabaseID = atoi(result->data.at(0).at(0).c_str());
        delete result;
        result = namedb->Query("update playernames set formationorder = " + int_to_str(formationorder) + " where id = " + int_to_str(playerDatabaseID) + ";");
        delete result;
      } else { // player does not yet exist in namedb
        if (Verbose()) printf("WARNING: player does not exist in namedb: %s %s\n", playerData->GetFirstName().c_str(), playerData->GetLastName().c_str());
        delete result;
      }
    }
  }

  teamData->SaveLineup();
}


void GamePlanPage::GoTacticsMenu() {
  Deactivate();

  tacticsSliders.clear(); // could still be here from previous tactics subpage visit. should clear this on leaving page but we have no mechanism to do so (<- todo, could use onclose probably)

  tacticsMenu = new GamePlanSubMenu(windowManager, buttonTactics, grid, "tactics_submenu");
  tacticsMenu->sig_OnClose.connect(boost::bind(&GamePlanPage::SaveTactics, this));
  tacticsMenu->sig_OnClose.connect(boost::bind(&GamePlanPage::Reactivate, this));

  const Properties &userProps = teamData->GetTactics().userProperties;
  const map_Properties *userPropMap = userProps.GetProperties();
  const Properties &factoryProps = teamData->GetTactics().factoryProperties;
  const map_Properties *factoryPropMap = factoryProps.GetProperties();

  map_Properties::const_iterator iter = userPropMap->begin();
  int i = 0;
  while (iter != userPropMap->end()) {
    const std::string &tacticName = (*iter).first;
    if (Verbose()) printf("adding %s\n", tacticName.c_str());
    TacticsSlider slider;
    slider.id = i;
    slider.tacticName = tacticName;
    slider.widget = tacticsMenu->AddSlider("tacticsslider_" + slider.tacticName, teamData->GetTactics().humanReadableNames.Get(slider.tacticName.c_str(), slider.tacticName), i, 0);
    slider.widget->AddHelperValue(Vector3(80, 80, 250), Tr("valor original del equipo", "factory default for this team"), factoryProps.GetReal(slider.tacticName.c_str()));
    slider.widget->SetValue(userProps.GetReal(slider.tacticName.c_str()));
    slider.widget->sig_OnChange.connect(boost::bind(&GamePlanPage::TacticsMenuOnChange, this, _1, slider.id));
    if (i == 0) slider.widget->SetFocus();
    tacticsSliders.push_back(slider);
    i++;
    iter++;
  }

  tacticsMenu->Show();
}

void GamePlanPage::SaveTactics() {

  if (UpdateNonImportableDB()) {
    // saves to temp names db, which is used when importing the actual db.

    std::string tactics_xml;

    for (unsigned int i = 0; i < tacticsSliders.size(); i++) {
      tactics_xml += "<" + tacticsSliders.at(i).tacticName + ">" + real_to_str(tacticsSliders.at(i).widget->GetValue()) + "</" + tacticsSliders.at(i).tacticName + ">\n";
    }
    printf("tactics:\n%s\n", tactics_xml.c_str());

    // find club
    DatabaseResult *result = namedb->Query("select id from clubnames where faketargetname = \"" + teamData->GetName() + "\" limit 1;");
    int teamDatabaseID = -1;
    if (result->data.size() > 0) {
      teamDatabaseID = atoi(result->data.at(0).at(0).c_str());
      delete result;
      result = namedb->Query("update clubnames set tactics_xml = \"" + tactics_xml + "\" where id = " + int_to_str(teamDatabaseID) + ";");
      delete result;
    } else { // team does not yet exist in namedb
      if (Verbose()) printf("WARNING: team does not exist in namedb: %s\n", teamData->GetName().c_str());
      delete result;
    }
  }

  teamData->SaveTactics();
}

void GamePlanPage::TacticsMenuOnChange(Gui2Slider *slider, int id) {
  //printf("slider %i (%s) altered\n", id, slider->GetName().c_str());
  Properties &userProps = teamData->GetTacticsWritable().userProperties;
  userProps.Set(tacticsSliders.at(id).tacticName.c_str(), tacticsSliders.at(id).widget->GetValue());
}


// --- Tácticas y cambios durante el partido, como en ManagerCreadores_Final ------------------------------------------

#include "matchbridge.hpp"
#include "career.hpp"
#include "pagefactory.hpp"
#include "utils/gui2/widgets/caption.hpp"
#include "../onthepitch/player/player.hpp"

#include <set>

namespace {

  const Vector3 GOLD(240, 205, 114), MUTED(154, 161, 174);

  struct TacticOption { const char *value, *es, *en; };
  struct TacticRow { const char *key, *es, *en; std::vector<TacticOption> options; };

  // las de TacticsSystem.OPTIONS de Final que la IA de GF sabe usar (MatchBridge::TacticParams)
  const std::vector<TacticRow> &TacticRows() {
    static const std::vector<TacticRow> rows = {
      { "style", "Estilo de juego", "Playing style", { { "possession", "Posesión", "Possession" }, { "counter", "Contraataque", "Counter" },
                                                       { "direct", "Directo", "Direct" }, { "balanced", "Equilibrado", "Balanced" } } },
      { "pressing", "Presión", "Pressing", { { "low", "Baja", "Low" }, { "medium", "Media", "Medium" }, { "high", "Alta", "High" } } },
      { "defensive_line", "Línea defensiva", "Defensive line", { { "low", "Baja", "Low" }, { "medium", "Media", "Medium" }, { "high", "Alta", "High" } } },
      { "tempo", "Velocidad de juego", "Tempo", { { "slow", "Lenta", "Slow" }, { "normal", "Normal", "Normal" }, { "fast", "Rápida", "Fast" } } },
      { "attack_width", "Zona de ataque", "Attack width", { { "wings", "Bandas", "Wings" }, { "center", "Centro", "Center" }, { "both", "Ambas", "Both" } } },
      { "shooting", "Disparar", "Shooting", { { "outside", "Desde fuera", "From outside" }, { "inside", "Desde dentro", "From inside" }, { "any", "Cuando se pueda", "Whenever" } } },
      { "mentality", "Mentalidad", "Mentality", { { "adventurous", "Aventureros", "Adventurous" }, { "disciplined", "Disciplinados", "Disciplined" }, { "balanced", "Equilibrados", "Balanced" } } },
    };
    return rows;
  }

  // shortcut: estado global al archivo (un partido por proceso); pasarlo a Match si alguna vez hay varios
  MatchBridge::Tactics tacticsState[2];
  bool tacticsLoaded[2] = { false, false };
  std::set<Player*> subbedOff;

  // la formación marcada (pausa y panel del banco); en cada partido arranca con la de la carrera
  int formationShown = -1;
  Match *formationMatch = 0;
  int &FormationShown(Match *m) {
    if (formationMatch != m) { formationMatch = m; formationShown = Career::IsActive() ? Career::Formation() : -1; }
    return formationShown;
  }
  void ApplyFormation(Team *team, int index); // más abajo, con el panel del banco

  MatchBridge::Tactics &TacticsOf(int team) {
    if (!tacticsLoaded[team]) {
      tacticsState[team] = MatchBridge::TeamTactics(team);
      tacticsLoaded[team] = true;
    }
    return tacticsState[team];
  }

  Gui2Caption *AddCaption(Gui2WindowManager *wm, Gui2Page *page, const std::string &name, float x, float y, float h, const std::string &text, const Vector3 &color) {
    Gui2Caption *caption = new Gui2Caption(wm, name, x, y, 60, h, text);
    caption->SetColor(color);
    page->AddView(caption);
    caption->Show();
    return caption;
  }

  void AddBackground(Gui2WindowManager *wm, Gui2Page *page, const std::string &name, float x = 10, float w = 80) {
    Gui2Image *bg = new Gui2Image(wm, name, x, 10, w, 76);
    bg->LoadImage("media/menu/backgrounds/black.png");
    page->AddView(bg);
    bg->Show();
  }

  std::string RoleName(e_PlayerRole role) {
    if (role == e_PlayerRole_GK) return Tr("POR", "GK");
    if (role == e_PlayerRole_CB || role == e_PlayerRole_LB || role == e_PlayerRole_RB) return "DEF";
    if (role == e_PlayerRole_CF) return Tr("DEL", "FW");
    return Tr("MED", "MF");
  }

  std::string PlayerLabel(Player *p) {
    std::string number = p->GetTeam()->GetShirtNumberText(p);
    std::string name = p->GetPlayerData()->GetFirstName();
    name += (name.empty() ? "" : " ") + p->GetPlayerData()->GetLastName();
    return (number.empty() ? "" : number + "   ") + name;
  }

}

MatchTacticsPage::MatchTacticsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  teamID = pageData.properties->GetInt("teamID", 0);
  AddBackground(windowManager, this, "mtactics_bg", 3, 94);
  AddCaption(windowManager, this, "mtactics_title", 6, 12, 4, Tr("Formación y tácticas", "Formation and tactics"), GOLD);

  Gui2Grid *grid = new Gui2Grid(windowManager, "mtactics_grid", 6, 18.5, 0, 0);
  Gui2Button *focus = 0;
  // primero la formación (como el plan de juego del PES); la elegida queda marcada
  Match *match = GetGameTask()->GetMatch();
  Gui2Caption *formationLabel = new Gui2Caption(windowManager, "mtactics_flabel", 0, 0, 15, 3, Tr("Formación", "Formation"));
  formationLabel->SetColor(MUTED);
  grid->AddView(formationLabel, 0, 0);
  for (int i = 0; i < Career::FORMATION_COUNT; i++) {
    Gui2Button *b = new Gui2Button(windowManager, "mtactics_f" + int_to_str(i), 0, 0, 14, 2.9, Career::FormationName(i, matchF11));
    b->SetToggleable(true);
    b->SetToggled(i == FormationShown(match));
    b->sig_OnClick.connect(boost::bind(&MatchTacticsPage::PickFormation, this, i));
    grid->AddView(b, 0, i + 1);
    formationButtons.push_back(b);
    if (!focus || b->IsToggled()) focus = b;
  }
  MatchBridge::Tactics &state = TacticsOf(teamID);
  const std::vector<TacticRow> &rows = TacticRows();
  buttons.resize(rows.size());
  for (unsigned int r = 0; r < rows.size(); r++) {
    Gui2Caption *label = new Gui2Caption(windowManager, "mtactics_label" + int_to_str(r), 0, 0, 15, 3, Tr(rows[r].es, rows[r].en));
    label->SetColor(MUTED);
    grid->AddView(label, r + 1, 0);
    for (unsigned int o = 0; o < rows[r].options.size(); o++) {
      const TacticOption &option = rows[r].options[o];
      Gui2Button *b = new Gui2Button(windowManager, "mtactics_b" + int_to_str(r) + "_" + int_to_str(o), 0, 0, 14, 2.9, Tr(option.es, option.en));
      b->SetToggleable(true);
      b->SetToggled(state[rows[r].key] == option.value);
      b->sig_OnClick.connect(boost::bind(&MatchTacticsPage::Pick, this, r, o));
      grid->AddView(b, r + 1, o + 1);
      buttons[r].push_back(b);
    }
  }
  grid->UpdateLayout(0.5, 0.5, 1.2, 1.2);
  this->AddView(grid);
  grid->Show();

  AddCaption(windowManager, this, "mtactics_hint", 8, 80, 2.5, Tr("Se aplican al momento  ·  ESC para volver", "Applied right away  ·  ESC to go back"), MUTED);

  if (focus) focus->SetFocus();
  this->Show();
}

namespace {
  void ApplyTactic(int teamID, int row, int option) {
    const TacticRow &r = TacticRows()[row];
    TacticsOf(teamID)[r.key] = r.options[option].value;
    // la IA relee userProperties cada segundo (TeamAIController::UpdateTactics)
    Properties &props = GetGameTask()->GetMatch()->GetTeam(teamID)->GetTeamData()->GetTacticsWritable().userProperties;
    for (auto &p : MatchBridge::TacticParams(TacticsOf(teamID))) props.Set(p.first.c_str(), p.second);
  }
}

void MatchTacticsPage::PickFormation(int index) {
  Match *match = GetGameTask()->GetMatch();
  ApplyFormation(match->GetTeam(teamID), index);
  FormationShown(match) = index;
  for (unsigned int i = 0; i < formationButtons.size(); i++) formationButtons[i]->SetToggled((int)i == index);
}

void MatchTacticsPage::Pick(int row, int option) {
  ApplyTactic(teamID, row, option);
  for (unsigned int o = 0; o < buttons[row].size(); o++) buttons[row][o]->SetToggled((int)o == option);
}

bool MatchSubstitute(int teamID, Player *out, Player *in) {
  if (MatchBridge::SubstitutionsLeft(teamID) <= 0) return false;
  // el que entra crea su modelo 3D: que el hilo de gráficos no lo dibuje a medio hacer (mismo orden de candados que StartMatch)
  boost::shared_ptr<GameTask> game = GetGameTask();
  GetGraphicsSystem()->getPhaseMutex.lock();
  game->matchLifetimeMutex.lock();
  game->matchPutBufferMutex.lock();
  bool done = game->GetMatch()->GetTeam(teamID)->Substitute(out, in);
  if (done) game->GetMatch()->PreparePutBuffers();
  game->matchPutBufferMutex.unlock();
  game->matchLifetimeMutex.unlock();
  GetGraphicsSystem()->getPhaseMutex.unlock();
  if (!done) return false;
  subbedOff.insert(out);
  game->GetMatch()->SpamMessage(Tr("Cambio: entra ", "Substitution: ") + in->GetPlayerData()->GetLastName() + Tr(", sale ", " on, ") + out->GetPlayerData()->GetLastName() + Tr("", " off"), 3000);
  return true;
}

MatchSubsPage::MatchSubsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData), selectedOut(-1) {
  teamID = pageData.properties->GetInt("teamID", 0);
  Team *team = GetGameTask()->GetMatch()->GetTeam(teamID);
  for (Player *p : team->GetAllPlayers()) {
    if (p->IsActive()) onPitch.push_back(p);
    else if (p->GetCards() < 3 && !subbedOff.count(p)) bench.push_back(p); // ni expulsados ni los que ya salieron
  }
  int left = MatchBridge::SubstitutionsLeft(teamID);

  AddBackground(windowManager, this, "msubs_bg");
  AddCaption(windowManager, this, "msubs_title", 13, 12, 4, Tr("Cambios", "Substitutions") + "   " + Tr("(quedan ", "(") + int_to_str(left) + Tr(")", " left)"), GOLD);

  Gui2Grid *grid = new Gui2Grid(windowManager, "msubs_grid", 13, 20, 0, 0);
  // planteles largos (23 en Garra Fútbol): las filas se achican para no salirse del panel
  float rowH = std::min(3.4f, 58.0f / (std::max(onPitch.size(), bench.size()) + 1) - 1.2f);
  grid->AddView(new Gui2Caption(windowManager, "msubs_head_out", 0, 0, 34, 2.6, Tr("EN LA CANCHA", "ON THE PITCH")), 0, 0);
  grid->AddView(new Gui2Caption(windowManager, "msubs_head_in", 0, 0, 34, 2.6, Tr("SUPLENTES", "BENCH")), 0, 1);
  for (unsigned int i = 0; i < onPitch.size(); i++) {
    Player *p = onPitch[i];
    Gui2Button *b = new Gui2Button(windowManager, "msubs_out" + int_to_str(i), 0, 0, 34, rowH, PlayerLabel(p) + "  ·  " + RoleName(team->GetFormationEntry(p->GetID()).role));
    b->SetToggleable(true);
    b->sig_OnClick.connect(boost::bind(&MatchSubsPage::PickOut, this, i));
    grid->AddView(b, i + 1, 0);
    outButtons.push_back(b);
  }
  for (unsigned int i = 0; i < bench.size(); i++) {
    Gui2Button *b = new Gui2Button(windowManager, "msubs_in" + int_to_str(i), 0, 0, 34, rowH, PlayerLabel(bench[i]));
    b->sig_OnClick.connect(boost::bind(&MatchSubsPage::PickIn, this, i));
    if (left <= 0) b->SetActive(false);
    grid->AddView(b, i + 1, 1);
  }
  grid->UpdateLayout(0.5, 0.5, 0.6, 0.6);
  this->AddView(grid);
  grid->Show();

  hint = AddCaption(windowManager, this, "msubs_hint", 13, 80, 2.5, left > 0 ? Tr("Elegí quién sale y después quién entra  ·  ESC para volver", "Pick who comes off, then who comes on  ·  ESC to go back")
                                                              : Tr("Ya no quedan cambios  ·  ESC para volver", "No substitutions left  ·  ESC to go back"), MUTED);

  if (!outButtons.empty()) outButtons[0]->SetFocus();
  this->Show();
}

void MatchSubsPage::PickOut(int index) {
  selectedOut = index;
  for (unsigned int i = 0; i < outButtons.size(); i++) outButtons[i]->SetToggled((int)i == index);
}

void MatchSubsPage::PickIn(int index) {
  if (selectedOut < 0) {
    hint->SetCaption(Tr("Primero elegí quién sale (columna de la izquierda)", "First pick who comes off (left column)"));
    return;
  }
  if (!MatchSubstitute(teamID, onPitch[selectedOut], bench[index])) return;
  Properties properties;
  properties.Set("teamID", teamID);
  windowManager->GetPagePath()->Pop(); // la nueva reemplaza a esta: un solo ESC para volver
  CreatePage(e_PageID_MatchSubs, properties); // se vuelve a armar con la cancha y el banco nuevos
}

// ---------------------------------------------------------------------------------------------------------------
// Dirigir desde el banco

#include "career.hpp"
#include <SDL2/SDL.h>
#include "../onthepitch/intro.hpp"
#include "uistyle.hpp"
#include "managers/usereventmanager.hpp"
#include <algorithm>
#include <map>

Vector3 GetDefaultRolePosition(e_PlayerRole role); // data/teamdata.cpp

namespace {

  const float PX = 59, PW = 40, PY = 9.5f, PH = 80; // panel de la derecha
  const float BW = 9.6f, BH = UiStyle::MOBILE ? 6.5f : 2.5f; // botones de vista y pestañas (en el celular, altos para tocar)
  const float MW = BW * 1.15f, MH = BH * 1.15f;        // celular: desplegados desde el botón Menú, un 15% más grandes
  const float K = UiStyle::MOBILE ? 1.45f : 1.0f;    // celular: letra y renglones del panel más grandes
  bool view2D = false;
  int openTab = -1; // 0 tácticas, 1 formación, 2 cambios; -1 cerrado (sólo en 3D)

  // nota del partido: arranca en 6; suman los toques y los goles, restan las pérdidas y los goles en contra
  struct Rating { int touches = 0, lost = 0, goals = 0, conceded = 0; };
  Match *ratingMatch = 0;
  std::map<Player*, Rating> ratings;
  Player *lastToucher = 0;
  int goalsSeen[2] = { 0, 0 };

  float RatingOf(Player *p) {
    auto it = ratings.find(p);
    if (it == ratings.end()) return 6.0f;
    const Rating &r = it->second;
    return clamp(6.0f + r.touches * 0.05f - r.lost * 0.12f + r.goals * 1.2f - r.conceded * 0.3f, 3.0f, 10.0f);
  }

  std::string ShortLabel(Player *p) {
    std::string number = p->GetTeam()->GetShirtNumberText(p);
    return (number.empty() ? "" : number + "  ") + p->GetPlayerData()->GetLastName();
  }

  // los de campo (7 u 10) de la formación de la carrera (Career::FORMATIONS); cada uno va al puesto de su misma línea y lado
  void ApplyFormation(Team *team, int index) {
    std::vector<Player*> field;
    for (Player *p : team->GetAllPlayers()) if (p->IsActive() && team->GetFormationEntry(p->GetID()).role != e_PlayerRole_GK) field.push_back(p);
    auto key = [](float x, float y) { return std::make_pair(int(std::floor((x + 1.0f) * 3.0f)), -y); }; // líneas de atrás hacia adelante, de izq. a der.
    std::sort(field.begin(), field.end(), [&](Player *a, Player *b) {
      Vector3 pa = team->GetFormationEntry(a->GetID()).databasePosition, pb = team->GetFormationEntry(b->GetID()).databasePosition;
      return key(pa.coords[0], pa.coords[1]) < key(pb.coords[0], pb.coords[1]);
    });
    std::vector<FormationEntry> slots;
    for (int i = 0; i < Career::Outfield(matchF11); i++) {
      float sx, sy;
      Career::FormationSlot(index, i, sx, sy, matchF11);
      FormationEntry e;
      e.role = GetRoleFromString(Career::FormationRole(index, i, matchF11));
      e.databasePosition = Vector3((sx - 0.2f) / 0.55f * 2.0f - 1.0f, (0.5f - sy) * 2.0f, 0); // como Career::SetFormation
      e.position = e.databasePosition * 0.6f + GetDefaultRolePosition(e.role) * 0.4f;
      slots.push_back(e);
    }
    std::sort(slots.begin(), slots.end(), [&](const FormationEntry &a, const FormationEntry &b) {
      return key(a.databasePosition.coords[0], a.databasePosition.coords[1]) < key(b.databasePosition.coords[0], b.databasePosition.coords[1]);
    });
    for (unsigned int i = 0; i < field.size() && i < slots.size(); i++) team->SetFormationEntry(field[i]->GetID(), slots[i]);
  }

}

namespace { BenchPanel *alivePanel = 0; }

bool BenchPanelShows2D() { return alivePanel && view2D; }
void BenchPanelToggle2D() { if (alivePanel) alivePanel->Toggle2D(); } // comando de guion vista2d

BenchPanel::~BenchPanel() {
  if (alivePanel == this) alivePanel = 0;
}

int BenchPanel::BenchTeam() {
  if (MatchBridge::Active()) return MatchBridge::UserControls() ? -1 : MatchBridge::UserTeam();
  for (const SideSelection &s : GetMenuTask()->GetControllerSetup()) if (s.side != 0) return -1;
  Match *m = GetGameTask()->GetMatch();
  if (m && Career::IsActive() && m->GetTeam(1)->GetTeamData()->GetDatabaseID() == Career::ClubID()) return 1;
  return 0; // nadie maneja jugadores: se dirige al local
}

BenchPanel::BenchPanel(Gui2WindowManager *windowManager, Match *match, int teamID) : Gui2View(windowManager, "bench_panel", 0, 0, 100, 100),
    match(match), teamID(teamID), menuButton(0), pauseButton(0), menuOpen(false), buttonsShown(-1), selectedOut(-1), rebuild(true), lastMove_ms(0), lastRefresh_ms(0) {
  int px, py, pw, ph;
  windowManager->GetCoordinates(0, 0, 100, 100, px, py, pw, ph);
  side = pw > 0 ? px * 100.0f / pw : 0;
  alivePanel = this;

  backdrop = NewImage("bench_backdrop", -side, 0, 100 + side * 2, 100, "media/menu/ui/bench2d.png", false); // opaco: tapa la vista 3D
  // cancha 2D a la izquierda, con la proporción de radar.png (550 x 360)
  float pitchW = 57, pitchH = pitchW * windowManager->GetAspectRatio() * 360.0f / 550.0f;
  pitch = NewImage("bench_pitch", 1, 49 - pitchH * 0.5f, pitchW, pitchH, "media/menu/radar/radar.png", false);
  ball = NewImage("bench_ball", 0, 0, 1.0f, 1.0f * windowManager->GetAspectRatio(), "media/menu/radar/ball.png", false);
  panelBg = NewImage("bench_panelbg", PX, PY, PW, PH, "media/menu/ui/panel.png", false);

  const float bw = UiStyle::MOBILE ? MW : BW, bh = UiStyle::MOBILE ? MH : BH;
  if (UiStyle::MOBILE) {
    menuButton = NewButton("bench_menu", 0, 0, BW, BH, Tr("Acciones", "Actions"), false);
    menuButton->SetToggleable(true);
    menuButton->sig_OnClick.connect(boost::bind(&BenchPanel::ToggleMenu, this));
    pauseButton = NewButton("bench_pause", 0, 0, MW, MH, Tr("Pausa", "Pause"), false);
    pauseButton->sig_OnClick.connect(boost::bind(&BenchPanel::Pause, this));
  }
  viewButton = NewButton("bench_view", 0, 0, bw, bh, "", false);
  viewButton->sig_OnClick.connect(boost::bind(&BenchPanel::Toggle2D, this));
  const char *tabs[3][2] = { { "Tácticas", "Tactics" }, { "Formación", "Formation" }, { "Cambios", "Subs" } };
  for (int i = 0; i < 3; i++) {
    tabButtons[i] = NewButton("bench_tab" + int_to_str(i), 0, 0, bw, bh, Tr(tabs[i][0], tabs[i][1]), false);
    tabButtons[i]->SetToggleable(true);
    tabButtons[i]->sig_OnClick.connect(boost::bind(&BenchPanel::OpenTab, this, i));
  }
  hint = NewCaption("bench_hint", PX + 1, PY + PH - 3.2f * K, 2.2f * K, "", MUTED, false);

  Show();
  Layout();
  (menuButton ? menuButton : viewButton)->SetFocus();
}

Gui2Button *BenchPanel::NewButton(const std::string &name, float x, float y, float w, float h, const std::string &text, bool isContent) {
  Gui2Button *b = new Gui2Button(windowManager, name, x, y, w, h, text);
  AddView(b);
  b->Show();
  navigable.push_back(b);
  if (isContent) content.push_back(b);
  return b;
}

Gui2Caption *BenchPanel::NewCaption(const std::string &name, float x, float y, float h, const std::string &text, const Vector3 &color, bool isContent) {
  Gui2Caption *c = new Gui2Caption(windowManager, name, x, y, PW - 2, h, text);
  c->SetColor(color);
  c->SetOutlineColor(Vector3(10, 11, 15));
  AddView(c);
  c->Show();
  if (isContent) content.push_back(c);
  return c;
}

Gui2Image *BenchPanel::NewImage(const std::string &name, float x, float y, float w, float h, const std::string &file, bool isContent) {
  Gui2Image *i = new Gui2Image(windowManager, name, x, y, w, h);
  i->LoadImage(file);
  AddView(i);
  i->Show();
  if (isContent) content.push_back(i);
  return i;
}

void BenchPanel::Layout() {
  bool panel = view2D || openTab >= 0;
  for (Gui2View *v : std::vector<Gui2View*>{ backdrop, pitch, ball }) { if (view2D) v->Show(); else v->Hide(); }
  for (int t = 0; t < 2; t++) {
    for (Gui2Image *d : dots[t]) { if (view2D) d->Show(); else d->Hide(); }
    for (Gui2Caption *n : numbers[t]) { if (view2D) n->Show(); else n->Hide(); }
  }
  if (panel) { panelBg->Show(); hint->Show(); } else { panelBg->Hide(); hint->Hide(); }
  viewButton->SetCaption(view2D ? Tr("Vista 3D", "3D view") : Tr("Vista 2D", "2D view"));
  Gui2Button *row[4] = { viewButton, tabButtons[0], tabButtons[1], tabButtons[2] };
  for (int i = 0; i < 4; i++) {
    // celular: debajo del botón Acciones, arriba a la izquierda; PC: 2D en fila arriba del panel, 3D en columna a la izquierda
    if (menuButton) row[i]->SetPosition(1.0f - side, 2.5f + BH + 1.0f + (i + 1) * (MH + 0.8f)); // el primero es Pausa
    else if (view2D) row[i]->SetPosition(PX + 0.2f + i * (BW + 0.3f), PY + 0.8f);
    else row[i]->SetPosition(1.0f - side, 34 + i * (BH + 1.0f));
  }
  if (menuButton) { // letra centrada y a la medida del botón (si no, ocupa todo el alto y "Formación" se sale)
    menuButton->SetPosition(1.0f - side, 2.5f);
    menuButton->SetToggled(menuOpen);
    menuButton->SetTextSize(BH * 0.6f);
    for (int i = 0; i < 4; i++) row[i]->SetTextSize(MH * 0.6f);
    pauseButton->SetPosition(1.0f - side, 2.5f + BH + 1.0f);
    pauseButton->SetTextSize(MH * 0.6f);
  }
  for (int i = 0; i < 3; i++) tabButtons[i]->SetToggled(i == openTab);
  buttonsShown = -1;
}

void BenchPanel::ToggleMenu() {
  menuOpen = !menuOpen;
  Layout();
}

// como el Esc o el botón de volver: GamePage abre el menú de pausa
void BenchPanel::Pause() {
  menuOpen = false;
  Layout();
  UserEventManager::GetInstance().PressKey(SDLK_ESCAPE);
}

void BenchPanel::Toggle2D() {
  view2D = !view2D;
  openTab = view2D ? (openTab < 0 ? 2 : openTab) : -1; // en 2D el panel siempre está; al volver a 3D se cierra
  rebuild = true;
  Layout();
}

void BenchPanel::OpenTab(int tab) {
  openTab = (!view2D && openTab == tab) ? -1 : tab; // en 3D, la misma pestaña otra vez la cierra
  rebuild = true;
  Layout();
}

void BenchPanel::BuildTab() {
  // el foco no puede quedar en algo que se borra
  Gui2View *focus = windowManager->GetFocus();
  if (!focus || std::find(content.begin(), content.end(), focus) != content.end() || std::find(content.begin(), content.end(), focus->GetParent()) != content.end())
    (openTab >= 0 ? tabButtons[openTab] : menuButton ? menuButton : viewButton)->SetFocus();
  for (Gui2View *v : content) { v->Exit(); delete v; }
  content.clear();
  navigable.assign({ viewButton, tabButtons[0], tabButtons[1], tabButtons[2] });
  if (menuButton) { navigable.push_back(menuButton); navigable.push_back(pauseButton); }
  tacticButtons.clear(); formationButtons.clear(); outButtons.clear(); energyBars.clear(); energyTier.clear(); ratingCaptions.clear();
  onPitch.clear(); bench.clear();
  selectedOut = -1;
  hint->SetCaption("");
  if (openTab < 0) return;

  const float x = PX + 1, w = PW - 2;
  float y = PY + (UiStyle::MOBILE ? 3.0f : 5.5f); // celular: las pestañas ya no van arriba del panel
  if (openTab == 0) {
    MatchBridge::Tactics &state = TacticsOf(teamID);
    const std::vector<TacticRow> &rows = TacticRows();
    tacticButtons.resize(rows.size());
    for (unsigned int r = 0; r < rows.size(); r++) {
      NewCaption("bench_tl" + int_to_str(r), x, y, (2.2f * K), Tr(rows[r].es, rows[r].en), MUTED, true);
      y += (2.5f * K);
      int n = rows[r].options.size();
      float bw = (w - (n - 1) * 0.4f) / n;
      for (int o = 0; o < n; o++) {
        const TacticOption &option = rows[r].options[o];
        float bh = n > 3 ? (2.4f * K) : (2.8f * K); // con 4 opciones la letra va más chica ("Contraataque" no entra)
        Gui2Button *b = NewButton("bench_t" + int_to_str(r) + "_" + int_to_str(o), x + o * (bw + 0.4f), y + ((2.8f * K) - bh) * 0.5f, bw, bh, Tr(option.es, option.en), true);
        b->SetToggleable(true);
        b->SetToggled(state[rows[r].key] == option.value);
        b->sig_OnClick.connect(boost::bind(&BenchPanel::PickTactic, this, r, o));
        tacticButtons[r].push_back(b);
      }
      y += (3.6f * K);
    }
    hint->SetCaption(Tr("Se aplican al momento", "Applied right away"));
  } else if (openTab == 1) {
    NewCaption("bench_fhead", x, y, (2.4f * K), (matchF11 ? Tr("Formación (10 de campo + arquero)", "Formation (10 outfield + keeper)") : Tr("Formación (7 de campo + arquero)", "Formation (7 outfield + keeper)")), GOLD, true);
    y += (3.6f * K);
    for (int i = 0; i < Career::FORMATION_COUNT; i++) {
      Gui2Button *b = NewButton("bench_f" + int_to_str(i), x, y + i * (4.2f * K), 14, (3.4f * K), Career::FormationName(i, matchF11), true);
      b->SetToggleable(true);
      b->SetToggled(i == FormationShown(match));
      b->sig_OnClick.connect(boost::bind(&BenchPanel::PickFormation, this, i));
      formationButtons.push_back(b);
    }
    hint->SetCaption(Tr("Los jugadores toman su puesto nuevo en la próxima jugada", "Players move to their new spots right away"));
  } else {
    Team *team = match->GetTeam(teamID);
    for (Player *p : team->GetAllPlayers()) {
      if (p->IsActive()) onPitch.push_back(p);
      else if (p->GetCards() < 3 && !subbedOff.count(p)) bench.push_back(p);
    }
    int left = MatchBridge::SubstitutionsLeft(teamID);
    NewCaption("bench_shead", x, y, (2.4f * K), Tr("En la cancha", "On the pitch"), GOLD, true);
    NewCaption("bench_sen", x + 22.5f, y + 0.4f, (1.8f * K), Tr("ENERGÍA", "ENERGY"), MUTED, true);
    NewCaption("bench_srt", x + 32.0f, y + 0.4f, (1.8f * K), Tr("NOTA", "RATING"), MUTED, true);
    y += (3.2f * K);
    for (unsigned int i = 0; i < onPitch.size(); i++) {
      Player *p = onPitch[i];
      Gui2Button *b = NewButton("bench_out" + int_to_str(i), x, y, 21.5f, (2.8f * K), ShortLabel(p) + "  " + RoleName(team->GetFormationEntry(p->GetID()).role), true);
      b->SetToggleable(true);
      b->sig_OnClick.connect(boost::bind(&BenchPanel::PickOut, this, i));
      outButtons.push_back(b);
      NewImage("bench_eb" + int_to_str(i), x + 22.5f, y + (0.9f * K), 8, (1.0f * K), "media/menu/ui/grey.png", true);
      energyBars.push_back(NewImage("bench_ef" + int_to_str(i), x + 22.5f, y + (0.9f * K), 8, (1.0f * K), "media/menu/ui/green.png", true));
      energyTier.push_back(2);
      ratingCaptions.push_back(NewCaption("bench_r" + int_to_str(i), x + 32.0f, y + 0.2f, (2.4f * K), "", Vector3(244, 245, 247), true));
      y += (3.3f * K);
    }
    y += (0.6f * K);
    NewCaption("bench_bhead", x, y, (2.4f * K), Tr("Suplentes", "Bench") + "   ·   " + Tr("quedan ", "") + int_to_str(left) + Tr(" cambios", " subs left"), GOLD, true);
    y += (3.0f * K);
    float rowH = std::min((3.3f * K), (PY + PH - (4.0f * K) - y) / std::max(1.0f, std::ceil(bench.size() / 2.0f)));
    for (unsigned int i = 0; i < bench.size(); i++) {
      Gui2Button *b = NewButton("bench_in" + int_to_str(i), x + (i % 2) * (w * 0.5f + 0.2f), y + (i / 2) * rowH, w * 0.5f - 0.2f, std::min((2.8f * K), rowH - 0.4f), ShortLabel(bench[i]) + "  " + RoleName(team->GetFormationEntry(bench[i]->GetID()).role), true);
      b->sig_OnClick.connect(boost::bind(&BenchPanel::PickIn, this, i));
      if (left <= 0) b->SetActive(false);
    }
    hint->SetCaption(left > 0 ? Tr("Elegí quién sale y después quién entra", "Pick who comes off, then who comes on") : Tr("Ya no quedan cambios", "No substitutions left"));
    lastRefresh_ms = 0; // energía y nota enseguida
  }
}

void BenchPanel::PickTactic(int row, int option) {
  ApplyTactic(teamID, row, option);
  for (unsigned int o = 0; o < tacticButtons[row].size(); o++) tacticButtons[row][o]->SetToggled((int)o == option);
}

void BenchPanel::PickFormation(int index) {
  ApplyFormation(match->GetTeam(teamID), index);
  FormationShown(match) = index;
  for (unsigned int i = 0; i < formationButtons.size(); i++) formationButtons[i]->SetToggled((int)i == index);
  match->SpamMessage(Tr("Nueva formación: ", "New formation: ") + Career::FormationName(index, matchF11), 2500);
}

void BenchPanel::PickOut(int index) {
  selectedOut = index;
  for (unsigned int i = 0; i < outButtons.size(); i++) outButtons[i]->SetToggled((int)i == index);
  hint->SetCaption(Tr("Ahora elegí quién entra (suplentes)", "Now pick who comes on (bench)"));
}

void BenchPanel::PickIn(int index) {
  if (selectedOut < 0) { hint->SetCaption(Tr("Primero elegí quién sale", "First pick who comes off")); return; }
  if (MatchSubstitute(teamID, onPitch[selectedOut], bench[index])) rebuild = true; // se rehace en Process: este botón se borra
}

void BenchPanel::UpdateRatings() { MatchRatingsTick(match); }

float MatchRating(Player *player, int *goals) {
  if (goals) { auto it = ratings.find(player); *goals = it == ratings.end() ? 0 : it->second.goals; }
  return RatingOf(player);
}

void MatchRatingsTick(Match *match) {
  if (ratingMatch != match) {
    ratingMatch = match;
    ratings.clear();
    lastToucher = 0;
    for (int t = 0; t < 2; t++) goalsSeen[t] = match->GetMatchData()->GetGoalCount(t);
  }
  Player *toucher = match->GetLastTouchPlayer();
  if (toucher && toucher != lastToucher) {
    if (lastToucher && lastToucher->GetTeam() != toucher->GetTeam()) ratings[lastToucher].lost++;
    ratings[toucher].touches++;
    lastToucher = toucher;
  }
  for (int t = 0; t < 2; t++) {
    int goals = match->GetMatchData()->GetGoalCount(t);
    for (; goalsSeen[t] < goals; goalsSeen[t]++) {
      Player *scorer = match->GetTeam(t)->GetLastTouchPlayer();
      if (scorer && scorer->IsActive()) ratings[scorer].goals++;
      for (Player *p : match->GetTeam(1 - t)->GetAllPlayers()) if (p->IsActive()) ratings[p].conceded++;
    }
  }
}

void BenchPanel::UpdatePitch() {
  float px, py, pw, ph;
  pitch->GetPosition(px, py);
  pitch->GetSize(pw, ph);
  auto place = [&](const Vector3 &pos, float w, float h, Gui2View *v) {
    float u = (pos.coords[0] / (pitchHalfW * 2) + 0.5f) * 0.96f + 0.02f, t = (-pos.coords[1] / (pitchHalfH * 2) + 0.5f) * 0.96f + 0.02f;
    v->SetPosition(px + u * pw - w * 0.5f, py + t * ph - h * 0.5f);
  };
  float aspect = windowManager->GetAspectRatio(), dotW = 2.0f, dotH = dotW * aspect;
  place(match->GetBall()->Predict(0).Get2D(), 1.0f, aspect, ball);
  for (int t = 0; t < 2; t++) {
    std::vector<Player*> players;
    match->GetActiveTeamPlayers(t, players);
    while (dots[t].size() < players.size()) {
      std::string id = "bench_dot" + int_to_str(t) + "_" + int_to_str(dots[t].size());
      dots[t].push_back(NewImage(id, 0, 0, dotW, dotH, t == 0 ? "media/menu/radar/p1.png" : "media/menu/radar/p2.png", false));
      numbers[t].push_back(NewCaption(id + "n", 0, 0, 1.9f, "", Vector3(255, 255, 255), false));
      dotPlayers[t].push_back(0);
    }
    for (unsigned int i = 0; i < dots[t].size(); i++) {
      if (i >= players.size()) { dots[t][i]->Hide(); numbers[t][i]->Hide(); continue; }
      dots[t][i]->Show();
      numbers[t][i]->Show();
      if (dotPlayers[t][i] != players[i]) {
        dotPlayers[t][i] = players[i];
        numbers[t][i]->SetCaption(match->GetTeam(t)->GetShirtNumberText(players[i]));
      }
      Vector3 pos = players[i]->GetPosition();
      place(pos, dotW, dotH, dots[t][i]);
      float tw = numbers[t][i]->GetTextWidthPercent();
      place(pos, tw, 1.9f, numbers[t][i]);
      float nx, ny;
      numbers[t][i]->GetPosition(nx, ny);
      numbers[t][i]->SetPosition(nx, ny - dotH * 0.75f); // el dorsal arriba del punto
    }
  }
  ball->SetZPriority(1);
}

void BenchPanel::Process() {
  UpdateRatings();
  if (rebuild) { rebuild = false; BuildTab(); }
  if (view2D) UpdatePitch();

  // en la presentación (hinchas, túnel) no se ven los botones del banco, como en el FIFA/PES
  bool intro = Intro::Active() && !view2D;
  if (menuButton) { // celular: 0 nada, 1 solo el botón Acciones, 2 desplegado
    int shown = intro ? 0 : menuOpen ? 2 : 1;
    if (shown != buttonsShown) {
      buttonsShown = shown;
      if (shown) menuButton->Show(); else menuButton->Hide();
      for (Gui2Button *b : { pauseButton, viewButton, tabButtons[0], tabButtons[1], tabButtons[2] }) { if (shown == 2) b->Show(); else b->Hide(); }
      if (shown != 2 && windowManager->GetFocus() != menuButton && std::find(content.begin(), content.end(), windowManager->GetFocus()) == content.end()) menuButton->SetFocus();
    }
  } else if (intro == viewButton->IsVisible()) for (Gui2Button *b : { viewButton, tabButtons[0], tabButtons[1], tabButtons[2] }) { if (intro) b->Hide(); else b->Show(); }

  unsigned int now = SDL_GetTicks();
  if (openTab == 2 && now - lastRefresh_ms > 1000) {
    lastRefresh_ms = now;
    const char *colors[3] = { "red", "gold", "green" };
    for (unsigned int i = 0; i < onPitch.size() && i < energyBars.size(); i++) {
      float energy = clamp(onPitch[i]->GetFatigueFactorInv(), 0.0f, 1.0f);
      int tier = energy >= 0.6f ? 2 : energy >= 0.35f ? 1 : 0;
      if (tier != energyTier[i]) { energyTier[i] = tier; energyBars[i]->LoadImage(std::string("media/menu/ui/") + colors[tier] + ".png"); }
      energyBars[i]->SetSize(std::max(0.2f, 8 * energy), 1.0f * K);
      float rating = RatingOf(onPitch[i]);
      char buf[8];
      snprintf(buf, sizeof(buf), "%.1f", rating);
      ratingCaptions[i]->SetCaption(buf);
      ratingCaptions[i]->SetColor(rating >= 7.0f ? Vector3(120, 220, 120) : rating >= 6.0f ? GOLD : Vector3(230, 110, 100));
    }
  }

  // con flechas / stick el foco tiene que estar en el panel (si quedó en la página, vuelve)
  bool inside = false;
  for (Gui2View *v = windowManager->GetFocus(); v; v = v->GetParent()) if (v == this) { inside = true; break; }
  if (!inside) viewButton->SetFocus();

  Gui2View::Process();
}

void BenchPanel::ProcessWindowingEvent(WindowingEvent *event) {
  // como Gui2Grid: solo cuenta un eje bien inclinado (un stick que no vuelve justo al centro no mueve el foco)
  Vector3 raw = event->GetDirection(), d(std::fabs(raw.coords[0]) > 0.75f ? signSide(raw.coords[0]) : 0, std::fabs(raw.coords[1]) > 0.75f ? signSide(raw.coords[1]) : 0, 0);
  if (d.GetLength() < 0.5f) { event->Ignore(); return; }
  event->Accept();
  unsigned int now = SDL_GetTicks();
  if (now - lastMove_ms < 180) return; // el stick manda un evento por cuadro
  lastMove_ms = now;
  d = d.GetNormalized(0);
  float aspect = windowManager->GetAspectRatio();
  auto center = [&](Gui2View *v) {
    float x, y, w, h;
    v->GetDerivedPosition(x, y);
    v->GetSize(w, h);
    return Vector3((x + w * 0.5f) * aspect, y + h * 0.5f, 0); // en unidades parejas (el alto de la pantalla)
  };
  Gui2View *focus = windowManager->GetFocus();
  if (!focus) return;
  Vector3 from = center(focus);
  Gui2Button *best = 0;
  float bestScore = 1e9f;
  for (Gui2Button *b : navigable) {
    if (b == focus || !b->IsVisible()) continue;
    Vector3 delta = center(b) - from;
    float along = delta.GetDotProduct(d), len = delta.GetLength();
    if (along < len * 0.35f) continue; // tiene que estar hacia ese lado
    float score = along + (len * len - along * along > 0 ? std::sqrt(len * len - along * along) : 0) * 2.5f;
    if (score < bestScore) { bestScore = score; best = b; }
  }
  if (best) best->SetFocus();
}
