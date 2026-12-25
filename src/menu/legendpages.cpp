#include "legendpages.hpp"
#include "legend.hpp"
#include "career.hpp"
#include "careerpages.hpp"
#include "pagefactory.hpp"
#include "menutask.hpp"
#include "uistyle.hpp"
#include "startmatch/matchoptions.hpp"
#include "widgets/playercard.hpp"
#include "../main.hpp"
#include "../lang.hpp"
#include "utils/gui2/widgets/grid.hpp"
#include "utils/database.hpp"
#include "base/utils.hpp"

#include <sstream>

namespace {

  const char *ROLES[3] = { "CB", "CM", "CF" }; // sin arquero: el motor no deja manejar al arquero en juego
  const char *ROLE_NAMES[3][2] = { { "Defensor", "Defender" }, { "Mediocampista", "Midfielder" }, { "Delantero", "Forward" } };
  const char *HAIRS[9] = { "bald", "rapado", "short01", "short02", "degrade", "jopo", "medium01", "rulos", "long01" };
  const char *HAIR_NAMES[9] = { "Pelado", "Rapado", "Corto", "Corto costado", "Degradé", "Jopo", "Medio", "Rulos", "Melena" };
  const char *HAIRCOLORS[5] = { "black", "brown", "darkblonde", "blonde", "red" };
  const char *HAIRCOLOR_NAMES[5] = { "Negro", "Castaño", "Rubio oscuro", "Rubio", "Pelirrojo" };

  std::string RoleName(const std::string &role) {
    for (int i = 0; i < 3; i++) if (role == ROLES[i]) return Tr(ROLE_NAMES[i][0], ROLE_NAMES[i][1]);
    return role;
  }

  std::string Logo(int teamID) {
    DatabaseResult *r = GetDB()->Query("select logo_url from teams where id = " + int_to_str(teamID));
    std::string url = r->data.empty() ? "" : "databases/default/" + r->data[0][0];
    delete r;
    return url;
  }

  std::vector<std::string> Wrap(const std::string &text, size_t width) {
    std::vector<std::string> out;
    std::string line, word;
    std::istringstream in(text);
    while (in >> word) {
      if (!line.empty() && line.size() + 1 + word.size() > width) { out.push_back(line); line.clear(); }
      line += (line.empty() ? "" : " ") + word;
    }
    if (!line.empty()) out.push_back(line);
    return out;
  }

  std::string OneDecimal(float f) { char b[16]; snprintf(b, sizeof(b), "%.1f", f); return b; }

  Gui2Button *AddButton(Gui2WindowManager *wm, Gui2Grid *grid, std::vector<Gui2Button*> &list, const std::string &name, const std::string &text) {
    Gui2Button *b = new Gui2Button(wm, name, 0, 0, 44, 4, text);
    grid->AddView(b, list.size(), 0);
    list.push_back(b);
    return b;
  }
}

// ---------- inicio ----------

LegendStartPage::LegendStartPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  if (Career::IsActive()) Career::Close(); // una partida a la vez
  UiStyle::Panel(windowManager, this, "legendstart_bg", 25, 25, 50, 46);
  UiStyle::Title(windowManager, this, "legendstart_title", 28, 28, Tr("Ser Leyenda", "Become a Legend"));
  UiStyle::Text(windowManager, this, "legendstart_sub", 28, 34, 2.4, Tr("Creá tu jugador: de agente libre a la gloria", "Create your player: from free agent to glory"), UiStyle::MUTED);
  Gui2Grid *grid = new Gui2Grid(windowManager, "legendstart_grid", 28, 40, 44, 26);
  std::vector<Gui2Button*> buttons;
  if (Legend::SaveExists()) AddButton(windowManager, grid, buttons, "legendstart_continue", Tr("Continuar leyenda", "Continue legend"))->sig_OnClick.connect(boost::bind(&LegendStartPage::Continue, this));
  AddButton(windowManager, grid, buttons, "legendstart_new", Tr("Nueva leyenda", "New legend"))->sig_OnClick.connect(boost::bind(&LegendStartPage::NewLegend, this));
  grid->UpdateLayout(0.5);
  this->AddView(grid);
  grid->Show();
  if (Legend::SaveExists()) UiStyle::Text(windowManager, this, "legendstart_warn", 28, 66, 2.1, Tr("Nueva leyenda borra la que tenés guardada.", "A new legend replaces the saved one."), UiStyle::MUTED);
  buttons[0]->SetFocus();
  this->Show();
}

void LegendStartPage::Continue() {
  Legend::Open();
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_Legend);
}

void LegendStartPage::NewLegend() { CreatePage(e_PageID_Legend_New); }

// ---------- crear jugador ----------

LegendNewPage::LegendNewPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  UiStyle::Panel(windowManager, this, "legendnew_bg", 20, 8, 60, 84);
  UiStyle::Title(windowManager, this, "legendnew_title", 23, 11, Tr("Crear jugador", "Create player"));
  UiStyle::Text(windowManager, this, "legendnew_help", 23, 87.5, 2.2, Tr("Arriba / abajo: elegir  ·  Izquierda / derecha: cambiar  ·  Esc: volver", "Up / down: select  ·  Left / right: change  ·  Esc: back"), UiStyle::MUTED);
  Gui2Grid *grid = new Gui2Grid(windowManager, "legendnew_grid", 23, 19, 54, 66);
  UiStyle::Text(windowManager, this, "legendnew_l1", 23, 16.3, 2.2, Tr("Nombre y apellido (escribí y Enter)", "First and last name (type, then Enter)"), UiStyle::MUTED);
  firstName = new Gui2EditLine(windowManager, "legendnew_first", 0, 0, 26, 4.2, "");
  lastName = new Gui2EditLine(windowManager, "legendnew_last", 0, 0, 26, 4.2, "");
  firstName->SetMaxLength(14);
  lastName->SetMaxLength(16);
  grid->AddView(firstName, 0, 0);
  grid->AddView(lastName, 1, 0);
  auto choice = [&](const std::string &name, const std::string &label) { return new Gui2Choice(windowManager, name, 0, 0, 54, 4.6, label); };
  position = choice("legendnew_pos", Tr("Puesto", "Position"));
  for (int i = 0; i < 3; i++) position->AddOption(Tr(ROLE_NAMES[i][0], ROLE_NAMES[i][1]));
  position->SetIndex(2);
  age = choice("legendnew_age", Tr("Edad", "Age"));
  for (int a = 16; a <= 22; a++) age->AddOption(int_to_str(a));
  age->SetIndex(2);
  skin = choice("legendnew_skin", Tr("Piel", "Skin"));
  const char *skins[4][2] = { { "Clara", "Light" }, { "Trigueña", "Tan" }, { "Morena", "Brown" }, { "Negra", "Dark" } };
  for (int i = 0; i < 4; i++) skin->AddOption(Tr(skins[i][0], skins[i][1]));
  hair = choice("legendnew_hair", Tr("Pelo", "Hair"));
  for (int i = 0; i < 9; i++) hair->AddOption(HAIR_NAMES[i]);
  hair->SetIndex(2);
  hairColor = choice("legendnew_haircolor", Tr("Color de pelo", "Hair colour"));
  for (int i = 0; i < 5; i++) hairColor->AddOption(HAIRCOLOR_NAMES[i]);
  height = choice("legendnew_height", Tr("Altura", "Height"));
  for (int cm = 165; cm <= 195; cm += 5) height->AddOption(int_to_str(cm) + " cm");
  height->SetIndex(3);
  Gui2Choice *rows[6] = { position, age, skin, hair, hairColor, height };
  for (int i = 0; i < 6; i++) grid->AddView(rows[i], i + 2, 0);
  Gui2Button *create = new Gui2Button(windowManager, "legendnew_create", 0, 0, 54, 4.6, Tr("Crear leyenda", "Create legend"));
  create->sig_OnClick.connect(boost::bind(&LegendNewPage::Create, this));
  grid->AddView(create, 8, 0);
  grid->UpdateLayout(0.4);
  this->AddView(grid);
  grid->Show();
  firstName->SetFocus();
  this->Show();
}

void LegendNewPage::Create() {
  std::string first = firstName->GetText(), last = lastName->GetText();
  if (last.empty()) { last = first.empty() ? Tr("Leyenda", "Legend") : first; first = ""; }
  Legend::New(first, last, ROLES[position->GetIndex()], 16 + age->GetIndex(), skin->GetIndex() + 1, HAIRS[hair->GetIndex()],
              HAIRCOLORS[hairColor->GetIndex()], (165 + height->GetIndex() * 5) / 100.0f);
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_Legend);
}

// ---------- la leyenda ----------

LegendPage::LegendPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  Legend::Info info = Legend::Get();
  UiStyle::Panel(windowManager, this, "legend_bg", 3, 4, 94, 92);
  UiStyle::Title(windowManager, this, "legend_title", 6, 6, Tr("Ser Leyenda", "Become a Legend"));

  PlayerCard *card = new PlayerCard(windowManager, "legend_card", 6, 14, 34, Legend::PlayerID());
  this->AddView(card);
  card->Show();

  float x = 36;
  std::string name = info.firstName.empty() ? info.lastName : info.firstName + " " + info.lastName;
  UiStyle::Text(windowManager, this, "legend_name", x, 14, 5, name);
  UiStyle::Text(windowManager, this, "legend_role", x, 20.5, 2.6, RoleName(info.role) + "  ·  " + int_to_str(info.age) + Tr(" años", " years") + "  ·  " +
                Tr("Media ", "Overall ") + int_to_str(int(info.stat * 100 + 0.5f)), UiStyle::MUTED);

  std::string status, detail;
  if (info.state == Legend::FreeAgent) status = Tr("Agente libre", "Free agent");
  else if (info.state == Legend::Trial) {
    status = Tr("A prueba en ", "On trial at ") + Legend::TeamName(info.club);
    detail = Tr("Partidos de prueba: ", "Trial matches: ") + int_to_str(info.trialPlayed) + "/" + int_to_str(Legend::TRIAL_MATCHES) +
             (info.trialPlayed > 0 ? Tr("   ·   nota media ", "   ·   average ") + OneDecimal(info.trialAverage) : "") +
             Tr("   ·   para firmar: ", "   ·   to sign: ") + OneDecimal(Legend::SIGN_RATING);
  } else if (info.state == Legend::Offer) status = Tr("Oferta de contrato de ", "Contract offer from ") + Legend::TeamName(info.club);
  Legend::Next next;
  if (info.state == Legend::Signed) {
    next = Legend::NextMatch();
    Legend::SeasonStats st = Legend::Stats(info.season);
    status = Tr("Jugador de ", "Player of ") + Legend::TeamName(info.club);
    detail = Tr("Temporada ", "Season ") + int_to_str(info.season) + "   ·   " + Tr("PJ ", "Apps ") + int_to_str(st.matches) + " (" + int_to_str(st.starts) +
             Tr(" de titular)", " starts)") + Tr("   ·   goles ", "   ·   goals ") + int_to_str(st.goals) +
             (st.matches > 0 ? Tr("   ·   nota media ", "   ·   average ") + OneDecimal(st.average) : "");
  }
  if (info.club >= 0) {
    Gui2Image *logo = new Gui2Image(windowManager, "legend_logo", x, 25.5, 6, 7.5);
    this->AddView(logo);
    logo->LoadLogo(Logo(info.club));
    logo->Show();
  }
  float sx = info.club >= 0 ? x + 7.5f : x;
  UiStyle::Text(windowManager, this, "legend_status", sx, 26.5, 3.4, status, UiStyle::GOLD);
  if (!detail.empty()) UiStyle::Text(windowManager, this, "legend_detail", sx, 30.6, 2.3, detail, UiStyle::MUTED);

  std::vector<std::string> lines = Wrap(Legend::News(), 64);
  for (size_t i = 0; i < lines.size() && i < 4; i++) UiStyle::Text(windowManager, this, "legend_news" + int_to_str(i), x, 37 + i * 3.2f, 2.6, lines[i]);

  if (info.state == Legend::Signed) { // la próxima fecha y lo que piensa el DT
    std::string line = next.seasonOver ? Tr("Temporada terminada.", "Season over.")
      : Tr("Fecha ", "Round ") + int_to_str(next.round) + "/" + int_to_str(next.rounds) + ": " + (next.home ? Tr("vs. ", "vs. ") : Tr("en cancha de ", "at ")) + Legend::TeamName(next.rival) +
        "   ·   " + (next.starter ? Tr("Titular", "Starting") : Tr("Suplente", "On the bench"));
    UiStyle::Text(windowManager, this, "legend_next", x, 50, 2.8, line, next.starter || next.seasonOver ? UiStyle::GOLD : UiStyle::MUTED);
    UiStyle::Text(windowManager, this, "legend_trust", 6, 72, 2.4, Tr("Confianza del DT: ", "Coach's trust: ") + int_to_str(info.trust) + "/100", UiStyle::MUTED);
    UiStyle::Text(windowManager, this, "legend_trust2", 6, 75.5, 2.1, Tr("Titular desde ", "Starter from ") + int_to_str(Legend::STARTER_TRUST), UiStyle::MUTED);
  }

  Gui2Grid *grid = new Gui2Grid(windowManager, "legend_grid", x, 54, 44, 34);
  std::vector<Gui2Button*> buttons;
  if (info.state == Legend::FreeAgent)
    AddButton(windowManager, grid, buttons, "legend_wait", Tr("Esperar el llamado de un club", "Wait for a club to call"))->sig_OnClick.connect(boost::bind(&LegendPage::CallTrial, this));
  else if (info.state == Legend::Trial)
    AddButton(windowManager, grid, buttons, "legend_play", Tr("Jugar partido de prueba ", "Play trial match ") + int_to_str(info.trialPlayed + 1) + "/" + int_to_str(Legend::TRIAL_MATCHES))->sig_OnClick.connect(boost::bind(&LegendPage::Play, this));
  else if (info.state == Legend::Offer) {
    AddButton(windowManager, grid, buttons, "legend_sign", Tr("Firmar contrato", "Sign contract"))->sig_OnClick.connect(boost::bind(&LegendPage::Sign, this));
    AddButton(windowManager, grid, buttons, "legend_reject", Tr("Rechazar", "Turn down"))->sig_OnClick.connect(boost::bind(&LegendPage::Reject, this));
  } else if (next.seasonOver)
    AddButton(windowManager, grid, buttons, "legend_season", Tr("Empezar la temporada ", "Start season ") + int_to_str(info.season + 1))->sig_OnClick.connect(boost::bind(&LegendPage::NewSeason, this));
  else {
    if (next.starter) AddButton(windowManager, grid, buttons, "legend_play", Tr("Jugar el partido", "Play the match"))->sig_OnClick.connect(boost::bind(&LegendPage::Play, this));
    AddButton(windowManager, grid, buttons, "legend_sim", next.starter ? Tr("Simular el partido", "Simulate the match") : Tr("Simular la fecha (suplente)", "Simulate the round (bench)"))
      ->sig_OnClick.connect(boost::bind(&LegendPage::Simulate, this));
  }
  if (info.state == Legend::Signed)
    AddButton(windowManager, grid, buttons, "legend_table", Tr("Tabla de posiciones", "League table"))->sig_OnClick.connect(boost::bind(&LegendPage::ShowTable, this));
  AddButton(windowManager, grid, buttons, "legend_menu", Tr("Guardar y salir al menú", "Save and exit to menu"))->sig_OnClick.connect(boost::bind(&LegendPage::GoMainMenu, this));
  grid->UpdateLayout(0.5);
  this->AddView(grid);
  grid->Show();
  if (info.state == Legend::Signed)
    UiStyle::Text(windowManager, this, "legend_soon", x, 89, 2.2, Tr("Próximamente: crecimiento, retiro, traspasos y la Selección.", "Coming soon: growth, retirement, transfers and the national team."), UiStyle::MUTED);
  UiStyle::Text(windowManager, this, "legend_help", 6, 92, 2.1, Tr("En los partidos manejás sólo a tu jugador.", "In matches you control only your player."), UiStyle::MUTED);
  buttons[0]->SetFocus();
  this->Show();
}

void LegendPage::Reload() {
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_Legend);
}

void LegendPage::CallTrial() { Legend::CallTrial(); Reload(); }
void LegendPage::Sign() { Legend::Sign(); Reload(); }
void LegendPage::Reject() { Legend::Reject(); Reload(); }
void LegendPage::Simulate() { Legend::SimulateMatch(); Reload(); }
void LegendPage::NewSeason() { Legend::NewSeason(); Reload(); }
void LegendPage::ShowTable() { CreatePage(e_PageID_Legend_Table); }

void LegendPage::Play() {
  bool home = true;
  int club = Legend::Get().club, rival = Legend::StartMatch(&home);
  if (rival < 0) return;
  GetMenuTask()->SetTeamIDs(int_to_str(home ? club : rival), int_to_str(home ? rival : club));
  AvoidKitClash();
  // como la carrera: el teclado (o el segundo mando, si hay) maneja al club de la leyenda
  const std::vector<IHIDevice*> &controllers = GetControllers();
  int size = controllers.size();
  std::vector<SideSelection> sides;
  for (int i = 0; i < size; i++) {
    SideSelection side;
    side.controllerID = i;
    side.controllerImage = 0;
    side.side = ((size > 1 && i == 1) || (size == 1 && i == 0)) ? (home ? -1 : 1) : 0;
    sides.push_back(side);
  }
  GetMenuTask()->SetControllerSetup(sides);
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_LoadingMatch);
}

void LegendPage::GoMainMenu() {
  Legend::Close(); // todo se guarda al momento en la partida
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_MainMenu);
}

// ---------- tabla ----------

LegendTablePage::LegendTablePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  Legend::Info info = Legend::Get();
  UiStyle::Panel(windowManager, this, "legendtable_bg", 5, 4, 90, 92);
  UiStyle::Title(windowManager, this, "legendtable_title", 8, 6, Tr("Liga Creadores ", "Creadores League ") + int_to_str(info.season));
  UiStyle::Text(windowManager, this, "legendtable_help", 8, 11.5, 2.2, Tr("Esc: volver", "Esc: back"), UiStyle::MUTED);
  CareerTableGrid(windowManager, this, "legendtable_grid", 8, 15, 84, Legend::Table(), info.club);
  this->SetFocus();
  this->Show();
}

void LegendPage::ProcessWindowingEvent(WindowingEvent *event) {
  if (event->IsEscape()) { GoMainMenu(); return; }
  Gui2Page::ProcessWindowingEvent(event);
}
