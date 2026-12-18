#include "editor.hpp"

#include "pagefactory.hpp"
#include "playerpreview.hpp"
#include "teamroles.hpp"

#include <algorithm>
#include <boost/filesystem.hpp>
#include "../main.hpp"
#include "../lang.hpp"
#include "utils/gui2/widgets/image.hpp"
#include "utils/gui2/widgets/grid.hpp"
#include "uistyle.hpp"
#include "utils/database.hpp"
#include "../data/playerdata.hpp"
#include "../onthepitch/player/humanoid/cara.hpp"
#include "base/utils.hpp"
#include "career.hpp"

namespace {

  const Vector3 GOLD(212, 167, 58), MUTED(154, 161, 174);
  const int SCAN_LOCKED[] = { 0, 1, 2, 4, 6, 7, 8, 9 }; // filas de apariencia que fija una cara escaneada: todas menos altura y festejo
  const char *POSITIONS[4] = { "POR", "DEF", "MED", "DEL" };
  const char *POSITION_ROLES[4] = { "GK", "CB", "CM", "CF" }; // rol de GF que se guarda

  // apariencia: lo que el motor sabe dibujar (skin0N.png + face0N.png, hairstyles/*.ase, textures/hair/*.png). La barba va
  // en el nombre del peinado ("short01+barba"); los .ase los genera tools/creadores/cuerpo/pelo.js
  const char *SKINS[4] = { "Clara", "Trigueña", "Morena", "Oscura" };
  const char *HAIRSTYLES[15] = { "bald", "rapado", "short01", "short02", "degrade", "jopo", "cresta", "medium01", "medium02", "rulos", "afro", "long01", "colita", "rodete", "rastas" };
  const char *HAIRSTYLE_NAMES[15] = { "Pelado", "Rapado", "Corto", "Corto costado", "Degradé", "Jopo", "Cresta", "Medio", "Despeinado", "Rulos", "Afro", "Melena", "Colita", "Rodete", "Rastas" };
  const char *HAIRCOLORS[7] = { "black", "brown", "darkblonde", "blonde", "red", "gray", "white" };
  const char *HAIRCOLOR_NAMES[7] = { "Negro", "Castaño", "Rubio osc.", "Rubio", "Pelirrojo", "Canoso", "Platinado" };
  const char *BEARDS[6] = { "", "+barba", "+candado", "+bigote", "+chivita", "+barbon" };
  const char *BEARD_NAMES[6] = { "No", "Barba", "Candado", "Bigote", "Chivita", "Barba larga" };
  // festejo de gol del goleador (players.celebration): 0 = al azar; el resto en el orden de tools/creadores/cuerpo/festejos.js
  const char *CELEBRATION_NAMES[PlayerData::celebrationCount + 1] = { "Al azar", "Siuuu", "Brazos cruz.", "Al cielo", "La cuna", "Topo Gigio", "Avión", "De rodillas", "Robot", "El grito", "Banderín" };

  // cara (players.eyes/eyecolor/nose/lips): 0 = automático; el resto en el orden de tools/creadores/cuerpo/cara.js y cara.cpp
  const char *EYE_NAMES[21] = { "Auto", "Almendra", "Redondos", "Rasgados", "Caídos", "Achinados", "Grandes", "Chicos", "Hundidos", "Saltones", "Encapotados", "Felinos", "Tristes", "Juntos", "Separados", "Dormidos", "Despiertos", "Ojerosos", "Finos", "Profundos", "Rodrigo" };
  const char *EYECOLOR_NAMES[9] = { "Auto", "Marrón osc.", "Marrón", "Avellana", "Verde", "Azul", "Celeste", "Gris", "Negro" };
  const char *NOSE_NAMES[11] = { "Auto", "Normal", "Ancha", "Fina", "Respingada", "Chata", "Grande", "Chica", "Larga", "Aguileña", "Boxeador" };
  const char *LIP_NAMES[13] = { "Auto", "Normales", "Finos", "Gruesos", "Anchos", "Chicos", "Corazón", "Sup. fino", "Inf. grueso", "Rectos", "Sonrisa", "Serios", "Carnosos" };
  const char **FACE_NAMES[4] = { EYE_NAMES, EYECOLOR_NAMES, NOSE_NAMES, LIP_NAMES };
  const char *FACE_COLUMNS[4] = { "eyes", "eyecolor", "nose", "lips" };

  template <int N> int Count(const char *(&)[N]) { return N; }
  template <int N> int IndexOf(const char *(&list)[N], const std::string &value) {
    for (int i = 0; i < N; i++) if (value == list[i]) return i;
    return 0;
  }
  int Wrap(int i, int n) { return ((i % n) + n) % n; }

  Gui2Caption *Text(Gui2WindowManager *wm, Gui2Page *page, const std::string &name, float x, float y, float w, float h, const std::string &text, const Vector3 &color = Vector3(244, 245, 247)) {
    Gui2Caption *c = new Gui2Caption(wm, name, x, y, w, h, text);
    c->SetColor(color);
    page->AddView(c);
    c->Show();
    return c;
  }

  void Background(Gui2WindowManager *wm, Gui2Page *page, float x, float y, float w, float h, const std::string &suffix = "") {
    Gui2Image *bg = new Gui2Image(wm, page->GetName() + "_bg" + suffix, x, y, w, h);
    page->AddView(bg);
    bg->LoadImage("media/menu/backgrounds/black.png");
    bg->Show();
  }

  std::vector<std::vector<std::string>> Q(const std::string &sql) {
    DatabaseResult *r = GetDB()->Query(sql);
    std::vector<std::vector<std::string>> rows = r->data;
    delete r;
    return rows;
  }
  std::string Quote(const std::string &s) {
    std::string out = "'";
    for (char c : s) { if (c == '\'') out += "''"; else out += c; }
    return out + "'";
  }

  // perfil de GF: <clave>valor</clave> uno tras otro; suma delta a la clave (si falta, la agrega a 0.5)
  std::string AdjustProfile(std::string xml, const std::string &key, float delta) {
    std::string open = "<" + key + ">", close = "</" + key + ">";
    size_t a = xml.find(open), b = a == std::string::npos ? a : xml.find(close, a);
    float v = 0.5f;
    if (b != std::string::npos) v = (float)atof(xml.substr(a + open.size(), b - a - open.size()).c_str());
    v = std::min(0.95f, std::max(0.05f, v + delta));
    char buf[16]; snprintf(buf, sizeof(buf), "%.6f", v);
    if (b == std::string::npos) return xml + open + buf + close + "\n";
    return xml.substr(0, a + open.size()) + buf + xml.substr(b);
  }

}

// ---------- elegir club ----------

EditorPage::EditorPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  Background(windowManager, this, 25, 18, 50, 62);
  Text(windowManager, this, "editor_title", 28, 20, 44, 4, Tr("Editar equipos", "Edit teams"), GOLD);
  Text(windowManager, this, "editor_help", 28, 24.5, 44, 2.6, Tr("Izquierda / derecha: club  ·  Esc: volver", "Pick the club (left / right)  ·  Esc to go back"), MUTED);
  selector = new Gui2IconSelector(windowManager, "editor_selector", 0, 0, 44, 30, Tr("Club", "Club"));
  for (auto &row : Q("select id, name, logo_url from teams order by name")) selector->AddEntry(row[0], row[1], "databases/default/" + row[2]);
  Gui2Button *edit = new Gui2Button(windowManager, "editor_go", 0, 0, 44, 4, Tr("Ver plantilla", "Open squad"));
  edit->sig_OnClick.connect(boost::bind(&EditorPage::GoTeam, this));
  selector->sig_OnClick.connect(boost::bind(&EditorPage::GoTeam, this));
  Gui2Grid *grid = new Gui2Grid(windowManager, "editor_grid", 28, 29, 44, 48);
  grid->AddView(selector, 0, 0);
  grid->AddView(edit, 1, 0);
  grid->UpdateLayout(0.5);
  this->AddView(grid);
  grid->Show();
  selector->SetFocus();
  this->Show();
}

void EditorPage::GoTeam() {
  Properties properties;
  properties.Set("teamID", selector->GetSelectedEntryID());
  CreatePage(e_PageID_EditorTeam, properties);
}

// ---------- plantilla en cartas ----------

EditorTeamPage::EditorTeamPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  teamID = pageData.properties->GetInt("teamID");
  auto team = Q("select name from teams where id = " + int_to_str(teamID));
  Background(windowManager, this, 3, 4, 94, 92);
  Text(windowManager, this, "editor_team_title", 6, 6, 60, 4.5, team.empty() ? "" : team[0][0], GOLD);
  Text(windowManager, this, "editor_team_help", 6, 11, 80, 2.6, Tr("Elegí un jugador para editarlo, o «+ Nuevo» al final para agregar uno  ·  Esc para volver", "Pick a player to edit, or «+ New» at the end to add one  ·  Esc to go back"), MUTED);

  Gui2Grid *grid = new Gui2Grid(windowManager, "editor_team_grid", 5, 15, 90, 80);
  auto players = Q("select id from players where team_id = " + int_to_str(teamID) + " order by formationorder");
  PlayerCard *first = 0;
  // hasta 17 jugadores, 6 cartas por fila; más (Garra Fútbol tiene 23), 8 por fila y más chicas (hasta 31 + «Nuevo»)
  size_t perRow = players.size() < 18 ? 6 : 8;
  float cardH = perRow == 6 ? 23 : 17;
  for (size_t i = 0; i < players.size(); i++) {
    PlayerCard *card = new PlayerCard(windowManager, "editor_card" + int_to_str(i), 0, 0, cardH, atoi(players[i][0].c_str()));
    card->sig_OnClick.connect(boost::bind(&EditorTeamPage::GoPlayer, this, _1));
    grid->AddView(card, i / perRow, i % perRow);
    if (!first) first = card;
  }
  // lo que cabe en pantalla: 3 filas de 6 o 4 de 8
  if (players.size() < (perRow == 6 ? 18u : 32u)) {
    Gui2Button *add = new Gui2Button(windowManager, "editor_add", 0, 0, PlayerCard::Width(windowManager, cardH) * 1.06f, 3.4, Tr("+ Nuevo", "+ New"));
    add->sig_OnClick.connect(boost::bind(&EditorTeamPage::AddPlayer, this));
    grid->AddView(add, players.size() / perRow, players.size() % perRow);
  }
  grid->UpdateLayout(0.6, 0.6, 0.6, 0.6);
  this->AddView(grid);
  grid->Show();
  if (first) first->SetFocus();
  this->Show();
}

void EditorTeamPage::GoPlayer(Gui2Button *card) {
  Properties properties;
  properties.Set("playerID", static_cast<PlayerCard*>(card)->GetPlayerID());
  CreatePage(e_PageID_EditorPlayer, properties);
}

void EditorTeamPage::AddPlayer() {
  // perfil neutro (todas las claves que escribe MatchBridge::ProfileXml en 0.5); media 60; aspecto de un compañero
  const char *keys[] = { "physical_balance", "physical_reaction", "physical_acceleration", "physical_velocity", "physical_stamina", "physical_agility",
                         "physical_shotpower", "technical_standingtackle", "technical_slidingtackle", "technical_ballcontrol", "technical_dribble",
                         "technical_shortpass", "technical_highpass", "technical_header", "technical_shot", "technical_volley", "mental_calmness",
                         "mental_workrate", "mental_resilience", "mental_defensivepositioning", "mental_offensivepositioning", "mental_vision" };
  std::string profile;
  for (const char *k : keys) profile += std::string("<") + k + ">0.500000</" + k + ">\n";
  std::string team = int_to_str(teamID);
  Q("insert into players (team_id, nationalteam_id, firstname, lastname, role, age, base_stat, profile_xml, skincolor, hairstyle, haircolor, height, weight, formationorder, nationalteamformationorder) "
    "select " + team + ", -1, '', " + Quote(Tr("Nuevo", "New")) + ", 'CM', 20, 0.55, " + Quote(profile) + ", coalesce(max(skincolor), 1), 'short01', 'black', 1.76, 72.0, coalesce(max(formationorder), -1) + 1, -1 from players where team_id = " + team);
  auto row = Q("select max(id) from players where team_id = " + team);
  if (row.empty()) return;
  // directo a editarlo; al volver con Esc la plantilla se vuelve a armar con la carta nueva
  Properties properties;
  properties.Set("playerID", atoi(row[0][0].c_str()));
  CreatePage(e_PageID_EditorPlayer, properties);
}

// ---------- un jugador ----------

namespace {
  EditorPlayerPage *previewOwner = 0; // la página que muestra el jugador 3D: al pasar a otra ficha, la vieja se borra después de crear la nueva
  bool faceView = true;               // apariencia: primer plano de la cara (si no, el cuerpo entero)
  const float FACE_METERS = 0.5f;     // alto visible alrededor de la cabeza en el primer plano
}

EditorPlayerPage::EditorPlayerPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  playerID = pageData.properties->GetInt("playerID");
  appearance = pageData.properties->GetInt("appearance", 0) != 0;
  previewOwner = this;
  PlayerPreview::closeUpMeters = appearance && faceView ? FACE_METERS : 0;
  // carta a la izquierda, el jugador 3D al medio (sin panel delante: se dibuja en la escena 3D del menú) y la rejilla a la derecha;
  // en apariencia no va la carta: el jugador ocupa toda la izquierda
  const float cardH = 40, previewX0 = appearance ? 3 : 6 + PlayerCard::Width(windowManager, cardH) + 1, previewX1 = 47.5f;
  if (!appearance) Background(windowManager, this, 3, 4, previewX0 - 3, 92);
  Background(windowManager, this, previewX1, 4, 97 - previewX1, 92, "_r");
  int pw, ph;
  windowManager->GetCoordinates(previewX0, 10, previewX1 - previewX0, 83, previewRect[0], previewRect[1], pw, ph);
  previewRect[2] = previewRect[0] + pw;
  previewRect[3] = previewRect[1] + ph;
  // con carta, la ayuda va abajo del panel angosto de la izquierda (arriba no entraba)
  if (appearance) Text(windowManager, this, "editor_player_help", 6, 6, 80, 2.6, Tr("Los cambios se guardan al momento  ·  Esc para volver", "Changes are saved right away  ·  Esc to go back"), MUTED);
  else {
    Text(windowManager, this, "editor_player_help", 6, 87, previewX0 - 7, 2.4f, Tr("Los cambios se guardan al momento", "Changes are saved right away"), MUTED);
    Text(windowManager, this, "editor_player_help2", 6, 90.5f, previewX0 - 7, 2.4f, Tr("Esc para volver", "Esc to go back"), MUTED);
  }
  card = 0;
  if (!appearance) {
    card = new PlayerCard(windowManager, "editor_player_card", 6, 14, cardH, playerID);
    card->SetActive(false);
    this->AddView(card);
    card->Show();
  }
  auto teamRow = Q("select team_id from players where id = " + int_to_str(playerID));
  teamID = teamRow.empty() ? 0 : atoi(teamRow[0][0].c_str());

  // una fila de apariencia: nombre, <, valor, >
  auto lookRow = [&](Gui2Grid *grid, int i, int r, const std::string &label) {
    grid->AddView(new Gui2Caption(windowManager, "ep_ll" + int_to_str(i), 0, 0, 13, 2.7, label), r, 0);
    Gui2Button *minus = new Gui2Button(windowManager, "ep_lm" + int_to_str(i), 0, 0, 7, 2.9, "  <");
    minus->sig_OnClick.connect(boost::bind(&EditorPlayerPage::Look, this, i, -1));
    grid->AddView(minus, r, 1);
    values[8 + i] = new Gui2Caption(windowManager, "ep_lv" + int_to_str(i), 0, 0, 7, 2.7, "");
    values[8 + i]->SetColor(GOLD);
    grid->AddView(values[8 + i], r, 2);
    Gui2Button *plus = new Gui2Button(windowManager, "ep_lp" + int_to_str(i), 0, 0, 7, 2.9, "  >");
    plus->sig_OnClick.connect(boost::bind(&EditorPlayerPage::Look, this, i, 1));
    grid->AddView(plus, r, 3);
    return minus;
  };

  if (appearance) {
    auto row = Q("select lastname from players where id = " + int_to_str(playerID));
    Text(windowManager, this, "ep_app_title", 48.5, 11, 47, 3.2, Tr("Apariencia", "Appearance") + (row.empty() ? "" : "  ·  " + row[0][0]), GOLD);
    Gui2Grid *grid = new Gui2Grid(windowManager, "editor_look_grid", 48.5, 17, 48, 76);
    grid->SetWrapping(false, false);
    grid->AddView(new Gui2Caption(windowManager, "ep_view_l", 0, 0, 13, 2.7, Tr("Ver", "View")), 0, 0);
    const std::string views[2] = { Tr("Cara", "Face"), Tr("Cuerpo", "Body") };
    for (int v = 0; v < 2; v++) {
      Gui2Button *b = new Gui2Button(windowManager, "ep_view" + int_to_str(v), 0, 0, 7, 2.9, views[v]);
      b->SetToggleable(true);
      b->sig_OnClick.connect(boost::bind(&EditorPlayerPage::SetView, this, v == 0));
      grid->AddView(b, 0, v + 1);
      viewButtons.push_back(b);
    }
    const std::string looks[10] = { Tr("Piel", "Skin"), Tr("Peinado", "Hairstyle"), Tr("Color de pelo", "Hair color"), Tr("Altura", "Height"), Tr("Barba", "Beard"), "",
                                    Tr("Ojos", "Eyes"), Tr("Color de ojos", "Eye color"), Tr("Nariz", "Nose"), Tr("Labios", "Lips") };
    int r = 1;
    Gui2Button *first = 0;
    for (int i = 0; i < 10; i++) {
      if (i == 5) continue; // el festejo queda en la ficha
      Gui2Button *b = lookRow(grid, i, r++, looks[i]);
      if (!first) first = b;
    }
    grid->UpdateLayout(0.5, 0.5, 0.3, 0.3);
    this->AddView(grid);
    grid->Show();
    Refresh();
    first->SetFocus();
    this->Show();
    return;
  }

  // columnas fijas (13 + 4 x 7) para que todo quede alineado: el nombre va en la primera columna
  auto row = Q("select lastname, nickname from players where id = " + int_to_str(playerID));
  Text(windowManager, this, "ep_name_help", 48.5, 11, 47, 2.4, Tr("Nombre y apodo (el apodo sale en el cartel de gol): Enter u OK", "Name and nickname (shown when scoring): Enter or OK"), MUTED);
  Gui2Grid *grid = new Gui2Grid(windowManager, "editor_player_grid", 48.5, 14, 48, 80);
  grid->SetWrapping(false, false); // al salir por arriba de Posición, ProcessWindowingEvent lleva al OK
  nameLine = new Gui2EditLine(windowManager, "ep_name", 0, 0, 13, 2.9, row.empty() ? "" : row[0][0]);
  nameLine->SetMaxLength(16);
  nameLine->sig_OnEnter.connect(boost::bind(&EditorPlayerPage::SaveName, this)); // Enter en el campo también guarda
  grid->AddView(nameLine, 0, 0);
  { Gui2Caption *l = new Gui2Caption(windowManager, "ep_name_l", 0, 0, 7, 2.5, Tr("< nombre", "< name")); l->SetColor(MUTED); grid->AddView(l, 0, 1); }
  nicknameLine = new Gui2EditLine(windowManager, "ep_nick", 0, 0, 13, 2.9, row.empty() ? "" : row[0][1]);
  nicknameLine->SetMaxLength(16);
  nicknameLine->sig_OnEnter.connect(boost::bind(&EditorPlayerPage::SaveName, this));
  grid->AddView(nicknameLine, 1, 0);
  { Gui2Caption *l = new Gui2Caption(windowManager, "ep_nick_l", 0, 0, 7, 2.5, Tr("< apodo", "< nickname")); l->SetColor(MUTED); grid->AddView(l, 1, 1); }
  Gui2Button *save = saveButton = new Gui2Button(windowManager, "ep_name_save", 0, 0, 13, 2.9, "OK");
  save->sig_OnClick.connect(boost::bind(&EditorPlayerPage::SaveName, this));
  grid->AddView(save, 2, 0);

  grid->AddView(new Gui2Caption(windowManager, "ep_pos_l", 0, 0, 13, 2.7, Tr("Posición", "Position")), 3, 0);
  for (int p = 0; p < 4; p++) {
    Gui2Button *b = new Gui2Button(windowManager, "ep_pos" + int_to_str(p), 0, 0, 7, 2.9, POSITIONS[p]);
    b->SetToggleable(true);
    b->sig_OnClick.connect(boost::bind(&EditorPlayerPage::Position, this, p));
    grid->AddView(b, 3, p + 1);
    positionButtons.push_back(b);
  }

  const std::string labels[8] = { Tr("Velocidad", "Pace"), Tr("Tiro", "Shooting"), Tr("Pase", "Passing"), Tr("Regate", "Dribbling"),
                                  Tr("Defensa", "Defending"), Tr("Físico", "Physical"), Tr("Media", "Overall"), Tr("Edad", "Age") };
  for (int i = 0; i < 8; i++) {
    int r = i + 4;
    grid->AddView(new Gui2Caption(windowManager, "ep_l" + int_to_str(i), 0, 0, 13, 2.7, labels[i]), r, 0);
    Gui2Button *minus = new Gui2Button(windowManager, "ep_m" + int_to_str(i), 0, 0, 7, 2.9, "  -");
    minus->sig_OnClick.connect(boost::bind(&EditorPlayerPage::Attribute, this, i, -1));
    grid->AddView(minus, r, 1);
    values[i] = new Gui2Caption(windowManager, "ep_v" + int_to_str(i), 0, 0, 7, 2.7, "");
    values[i]->SetColor(GOLD);
    grid->AddView(values[i], r, 2);
    Gui2Button *plus = new Gui2Button(windowManager, "ep_p" + int_to_str(i), 0, 0, 7, 2.9, "  +");
    plus->sig_OnClick.connect(boost::bind(&EditorPlayerPage::Attribute, this, i, 1));
    grid->AddView(plus, r, 3);
  }

  lookRow(grid, 5, 12, Tr("Festejo", "Celebration"));

  // roles del club: capitán, penales y tiros libres en una fila, córners en la otra; uno por club, el botón queda marcado
  // cortos para que entren en las columnas de 7 (como POR/DEF/MED/DEL)
  const std::string roleNames[TeamRoles::COUNT] = { Tr("CAP", "CAP"), Tr("PEN", "PEN"), Tr("TL", "FK"), Tr("IZQ", "L"), Tr("DER", "R") };
  grid->AddView(new Gui2Caption(windowManager, "ep_roles_l", 0, 0, 13, 2.7, Tr("Capitán/Pen./TL", "Capt./Pen./FK")), 13, 0);
  grid->AddView(new Gui2Caption(windowManager, "ep_corners_l", 0, 0, 13, 2.7, Tr("Córners", "Corners")), 14, 0);
  for (int i = 0; i < TeamRoles::COUNT; i++) {
    Gui2Button *b = new Gui2Button(windowManager, "ep_role" + int_to_str(i), 0, 0, 7, 2.9, roleNames[i]);
    b->SetToggleable(true);
    b->sig_OnClick.connect(boost::bind(&EditorPlayerPage::Role, this, i));
    if (i < 3) grid->AddView(b, 13, i + 1); else grid->AddView(b, 14, i - 2);
    roleButtons.push_back(b);
  }
  grid->UpdateLayout(0.5, 0.5, 0.3, 0.3);
  this->AddView(grid);
  grid->Show();
  // la apariencia (piel, pelo, altura, barba y cara) va en su propia pantalla, con el jugador de cerca; abajo de Córners, alineado con la columna de nombres
  float nameX, nameY, cornerX, cornerY;
  nameLine->GetDerivedPosition(nameX, nameY);
  roleButtons[3]->GetDerivedPosition(cornerX, cornerY);
  appearanceButton = new Gui2Button(windowManager, "ep_appearance", nameX, cornerY + 5, 20, 3.2, Tr("Editar apariencia", "Edit appearance"));
  appearanceButton->sig_OnClick.connect(boost::bind(&EditorPlayerPage::GoAppearance, this));
  this->AddView(appearanceButton);
  appearanceButton->Show();
  Refresh();
  positionButtons[0]->SetFocus();
  this->Show();
}

EditorPlayerPage::~EditorPlayerPage() {
  if (previewOwner != this) return; // ya la muestra la ficha nueva
  previewOwner = 0;
  PlayerPreview::closeUpMeters = 0;
  PlayerPreview::Hide();
}

void EditorPlayerPage::GoAppearance() {
  Properties properties;
  properties.Set("playerID", playerID);
  properties.Set("appearance", 1);
  CreatePage(e_PageID_EditorPlayer, properties);
}

void EditorPlayerPage::SetView(bool face) {
  faceView = face;
  PlayerPreview::closeUpMeters = face ? FACE_METERS : 0;
  for (int v = 0; v < (int)viewButtons.size(); v++) viewButtons[v]->SetToggled((v == 0) == face);
}

void EditorPlayerPage::Refresh() {
  auto set = [&](int i, const std::string &text) { if (values[i]) values[i]->SetCaption(text); };
  CardStats s = ReadCardStats(playerID);
  for (int i = 0; i < 6; i++) set(i, int_to_str(s.attributes[i]));
  set(6, int_to_str(s.overall));
  auto row = Q("select age from players where id = " + int_to_str(playerID));
  set(7, row.empty() ? "" : row[0][0]);
  auto look = Q("select skincolor, hairstyle, haircolor, height, celebration, coalesce(eyes, 0), coalesce(eyecolor, 0), coalesce(nose, 0), coalesce(lips, 0), firstname, lastname from players where id = " + int_to_str(playerID));
  if (!look.empty()) {
    // cara escaneada: piel, pelo y cara salen del escaneo y no se editan (en gris); altura y festejo sí
    const Cara::Scan *scan = Cara::FindScan(look[0][9], look[0][10]);
    if (scan) { look[0][0] = int_to_str(scan->skin); look[0][1] = scan->hairstyle; look[0][2] = scan->haircolor; look[0][6] = int_to_str(scan->eyeColor + 1); }
    for (int i : SCAN_LOCKED) if (values[8 + i]) values[8 + i]->SetColor(scan ? MUTED : GOLD);
    std::string style = look[0][1], beard;
    size_t plus = style.find('+');
    if (plus != std::string::npos) { beard = style.substr(plus); style = style.substr(0, plus); }
    set(8, SKINS[Wrap(atoi(look[0][0].c_str()) - 1, 4)]);
    set(9, HAIRSTYLE_NAMES[IndexOf(HAIRSTYLES, style)]);
    set(10, HAIRCOLOR_NAMES[IndexOf(HAIRCOLORS, look[0][2])]);
    set(11, int_to_str(int(round(atof(look[0][3].c_str()) * 100))) + " cm");
    set(12, BEARD_NAMES[IndexOf(BEARDS, beard)]);
    set(13, CELEBRATION_NAMES[Wrap(atoi(look[0][4].c_str()), PlayerData::celebrationCount + 1)]);
    int face[4];
    for (int f = 0; f < 4; f++) {
      int stored = Wrap(atoi(look[0][5 + f].c_str()), PlayerData::faceCounts[f] + 1);
      face[f] = PlayerData::ResolveFace(f, stored, playerID, atoi(look[0][0].c_str()));
      set(14 + f, FACE_NAMES[f][stored]);
    }
    if (scan) for (int f = 0; f < 4; f++) set(14 + f, Tr("Escaneada", "Scanned"));

    PlayerPreview::Look preview;
    preview.skin = atoi(look[0][0].c_str());
    preview.hairstyle = look[0][1];
    preview.haircolor = look[0][2];
    preview.height = (float)atof(look[0][3].c_str());
    preview.eyes = face[PlayerData::faceEyes]; preview.eyeColor = face[PlayerData::faceEyeColor];
    preview.nose = face[PlayerData::faceNose]; preview.lips = face[PlayerData::faceLips];
    preview.scan = scan;
    auto team = Q("select t.kit_url, p.role from players p join teams t on t.id = p.team_id where p.id = " + int_to_str(playerID));
    if (!team.empty()) {
      std::string kit = team[0][1].compare(0, 2, "GK") == 0 ? "media/objects/players/textures/goalie_kit.png" : "databases/default/" + team[0][0] + "_kit_01.png";
      if (PlayerPreview::forcedKit) kit = "databases/default/" + team[0][0] + "_kit_0" + int_to_str(PlayerPreview::forcedKit) + ".png";
      if (boost::filesystem::exists(kit)) preview.kit = kit;
    }
    preview.x0 = previewRect[0]; preview.y0 = previewRect[1]; preview.x1 = previewRect[2]; preview.y1 = previewRect[3];
    PlayerPreview::Show(preview);
  }
  for (int p = 0; p < (int)positionButtons.size(); p++) positionButtons[p]->SetToggled(s.position == POSITIONS[p]);
  for (int i = 0; i < (int)roleButtons.size(); i++) roleButtons[i]->SetToggled(teamID && TeamRoles::Get(teamID, TeamRoles::KEYS[i]) == playerID);
  for (int v = 0; v < (int)viewButtons.size(); v++) viewButtons[v]->SetToggled((v == 0) == faceView);
  if (card) card->Refresh();
}

void EditorPlayerPage::Role(int index) {
  if (!teamID) return;
  bool mine = TeamRoles::Get(teamID, TeamRoles::KEYS[index]) == playerID;
  TeamRoles::Set(teamID, TeamRoles::KEYS[index], mine ? 0 : playerID);
  Refresh();
}

void EditorPlayerPage::Attribute(int index, int delta) {
  std::string id = int_to_str(playerID);
  if (index < 6) {
    auto row = Q("select profile_xml from players where id = " + id);
    if (row.empty()) return;
    std::string xml = row[0][0];
    for (const char *key : CARD_SOURCES[index]) xml = AdjustProfile(xml, key, delta * 0.0125f);
    Q("update players set profile_xml = " + Quote(xml) + " where id = " + id);
  } else if (index == 6) {
    Q("update players set base_stat = min(1.0, max(0.1, base_stat + " + std::string(delta > 0 ? "0.01" : "-0.01") + ")) where id = " + id);
  } else {
    Q("update players set age = min(45, max(15, age + " + int_to_str(delta) + ")) where id = " + id);
  }
  Refresh();
}

void EditorPlayerPage::Look(int index, int delta) {
  std::string id = int_to_str(playerID);
  auto row = Q("select skincolor, hairstyle, haircolor, firstname, lastname from players where id = " + id);
  if (row.empty()) return;
  if (std::find(std::begin(SCAN_LOCKED), std::end(SCAN_LOCKED), index) != std::end(SCAN_LOCKED) && Cara::FindScan(row[0][3], row[0][4])) return; // cara escaneada
  std::string style = row[0][1], beard;
  size_t plus = style.find('+');
  if (plus != std::string::npos) { beard = style.substr(plus); style = style.substr(0, plus); }
  int s = IndexOf(HAIRSTYLES, style), b = IndexOf(BEARDS, beard);
  if (index == 0) Q("update players set skincolor = " + int_to_str(Wrap(atoi(row[0][0].c_str()) - 1 + delta, 4) + 1) + " where id = " + id);
  if (index == 1) s = Wrap(s + delta, Count(HAIRSTYLES));
  if (index == 2) Q("update players set haircolor = " + Quote(HAIRCOLORS[Wrap(IndexOf(HAIRCOLORS, row[0][2]) + delta, Count(HAIRCOLORS))]) + " where id = " + id);
  if (index == 3) Q("update players set height = min(2.05, max(1.55, round(height * 100 + " + int_to_str(delta) + ") / 100.0)) where id = " + id);
  if (index == 4) b = Wrap(b + delta, Count(BEARDS));
  if (index == 5) Q("update players set celebration = (coalesce(celebration, 0) + " + int_to_str(delta + PlayerData::celebrationCount + 1) + ") % " + int_to_str(PlayerData::celebrationCount + 1) + " where id = " + id);
  if (index >= 6 && index < 10) {
    int f = index - 6, n = PlayerData::faceCounts[f] + 1;
    Q("update players set " + std::string(FACE_COLUMNS[f]) + " = (coalesce(" + FACE_COLUMNS[f] + ", 0) + " + int_to_str(delta + n) + ") % " + int_to_str(n) + " where id = " + id);
  }
  if (index == 1 || index == 4) Q("update players set hairstyle = " + Quote(std::string(HAIRSTYLES[s]) + BEARDS[b]) + " where id = " + id);
  Refresh();
}

void EditorPlayerPage::Position(int index) {
  Q("update players set role = " + Quote(POSITION_ROLES[index]) + " where id = " + int_to_str(playerID));
  Refresh();
}

void EditorPlayerPage::SaveName() {
  std::string name = nameLine->GetText();
  if (name.empty()) return;
  // el teclado llega en minúsculas (sin Mayús): cada palabra con inicial mayúscula, como los demás nombres
  for (size_t i = 0; i < name.size(); i++) {
    unsigned char c = name[i];
    if (c < 0x80) name[i] = (char)((i == 0 || name[i - 1] == ' ') ? toupper(c) : tolower(c));
  }
  Q("update players set lastname = " + Quote(name) + " where id = " + int_to_str(playerID));
  // apodo: puede quedar vacío; solo la inicial de cada palabra en mayúscula (los hay como "SanGaraza")
  std::string nick = nicknameLine->GetText();
  for (size_t i = 0; i < nick.size(); i++) if ((unsigned char)nick[i] < 0x80 && (i == 0 || nick[i - 1] == ' ')) nick[i] = (char)toupper((unsigned char)nick[i]);
  Q("update players set nickname = " + Quote(nick) + " where id = " + int_to_str(playerID));
  Refresh();
}

void EditorPlayerPage::ProcessWindowingEvent(WindowingEvent *event) {
  // la rejilla solo se mueve en línea recta: OK (columna 0) y Posición (columnas 1-4) no se alcanzan entre sí
  float dy = event->GetDirection().coords[1];
  if (appearance) { Gui2Page::ProcessWindowingEvent(event); return; }
  // Editar apariencia está fuera de la rejilla, debajo de Córners
  if (dy < 0 && appearanceButton->IsFocussed()) { roleButtons[3]->SetFocus(); return; }
  if (dy > 0 && (roleButtons[3]->IsFocussed() || roleButtons[4]->IsFocussed())) { appearanceButton->SetFocus(); return; }
  bool inPositions = false;
  for (Gui2Button *b : positionButtons) inPositions = inPositions || b->IsFocussed();
  if (dy < 0 && inPositions) { saveButton->SetFocus(); return; }
  if (dy > 0 && saveButton->IsFocussed()) { positionButtons[0]->SetFocus(); return; }
  Gui2Page::ProcessWindowingEvent(event);
}

// ---------- el manager de la carrera ----------

ManagerPage::ManagerPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  first = pageData.properties->GetInt("first", 0) != 0;
  look = Career::GetManager();
  PlayerPreview::closeUpMeters = faceView ? FACE_METERS : 0;
  const float previewX1 = 47.5f;
  Background(windowManager, this, previewX1, 4, 97 - previewX1, 92, "_r");
  int pw, ph;
  windowManager->GetCoordinates(3, 10, previewX1 - 3, 83, previewRect[0], previewRect[1], pw, ph);
  previewRect[2] = previewRect[0] + pw;
  previewRect[3] = previewRect[1] + ph;
  // celular: filas más altas y letra grande para tocar (entran justo las 13 filas)
  const bool m = UiStyle::MOBILE;
  const float lw = m ? 14 : 13, th = m ? 4.0f : 2.7f, bh = m ? 5.0f : 2.9f, aw = m ? 8 : 7, vw = m ? 12 : 7;
  Text(windowManager, this, "mgr_title", 48.5, m ? 5 : 6, 47, m ? 4.5f : 3.6f, Tr("Mi manager", "My manager"), GOLD);
  Text(windowManager, this, "mgr_help", 48.5, m ? 10 : 10.2f, 47, m ? 3.0f : 2.4f, first ? Tr("Así vas a salir del túnel con tu equipo  ·  Esc o Listo para empezar", "This is how you walk out with your team  ·  Esc or Done to start")
                                                              : Tr("Sale en el túnel y en el banco  ·  Esc o Listo para volver", "Shown in the tunnel and on the bench  ·  Esc or Done to go back"), MUTED);

  Gui2Grid *names = new Gui2Grid(windowManager, "mgr_names", 48.5, 14, 48, m ? 11.5f : 8);
  names->SetWrapping(false, false);
  names->AddView(new Gui2Caption(windowManager, "mgr_first_l", 0, 0, lw, th, Tr("Nombre", "First name")), 0, 0);
  firstLine = new Gui2EditLine(windowManager, "mgr_first", 0, 0, m ? 32 : 22, bh, look.firstName);
  firstLine->sig_OnEnter.connect(boost::bind(&ManagerPage::SaveNames, this));
  names->AddView(firstLine, 0, 1);
  names->AddView(new Gui2Caption(windowManager, "mgr_last_l", 0, 0, lw, th, Tr("Apellido", "Last name")), 1, 0);
  lastLine = new Gui2EditLine(windowManager, "mgr_last", 0, 0, m ? 32 : 22, bh, look.lastName);
  lastLine->sig_OnEnter.connect(boost::bind(&ManagerPage::SaveNames, this));
  names->AddView(lastLine, 1, 1);
  names->UpdateLayout(0.5, 0.5, 0.3, 0.3);
  this->AddView(names);
  names->Show();

  Gui2Grid *grid = new Gui2Grid(windowManager, "mgr_grid", 48.5, m ? 25.5f : 23, 48, 72);
  grid->SetWrapping(false, false);
  grid->AddView(new Gui2Caption(windowManager, "mgr_view_l", 0, 0, lw, th, Tr("Ver", "View")), 0, 0);
  const std::string views[2] = { Tr("Cara", "Face"), Tr("Cuerpo", "Body") };
  for (int v = 0; v < 2; v++) {
    Gui2Button *b = new Gui2Button(windowManager, "mgr_view" + int_to_str(v), 0, 0, m ? vw : 7, bh, views[v]);
    b->SetToggleable(true);
    b->sig_OnClick.connect(boost::bind(&ManagerPage::SetView, this, v == 0));
    grid->AddView(b, 0, v + 1);
    viewButtons.push_back(b);
  }
  const std::string labels[10] = { Tr("Ropa", "Outfit"), Tr("Piel", "Skin"), Tr("Peinado", "Hairstyle"), Tr("Color de pelo", "Hair color"), Tr("Vello facial", "Facial hair"),
                                   Tr("Altura", "Height"), Tr("Ojos", "Eyes"), Tr("Color de ojos", "Eye color"), Tr("Nariz", "Nose"), Tr("Boca", "Mouth") };
  for (int i = 0; i < 10; i++) {
    grid->AddView(new Gui2Caption(windowManager, "mgr_ll" + int_to_str(i), 0, 0, lw, th, labels[i]), i + 1, 0);
    Gui2Button *minus = new Gui2Button(windowManager, "mgr_lm" + int_to_str(i), 0, 0, aw, bh, "  <");
    minus->sig_OnClick.connect(boost::bind(&ManagerPage::Look, this, i, -1));
    grid->AddView(minus, i + 1, 1);
    if (i == 0) firstLook = minus;
    values[i] = new Gui2Caption(windowManager, "mgr_lv" + int_to_str(i), 0, 0, vw, th, "");
    values[i]->SetColor(GOLD);
    grid->AddView(values[i], i + 1, 2);
    Gui2Button *plus = new Gui2Button(windowManager, "mgr_lp" + int_to_str(i), 0, 0, aw, bh, "  >");
    plus->sig_OnClick.connect(boost::bind(&ManagerPage::Look, this, i, 1));
    grid->AddView(plus, i + 1, 3);
  }
  Gui2Button *done = new Gui2Button(windowManager, "mgr_done", 0, 0, lw, m ? 5.4f : 3.2f, Tr("Listo", "Done"));
  done->sig_OnClick.connect(boost::bind(&ManagerPage::Done, this));
  grid->AddView(done, 11, 0);
  grid->UpdateLayout(0.5, 0.5, 0.3, 0.3);
  this->AddView(grid);
  grid->Show();
  Refresh();
  firstLine->SetFocus();
  this->Show();
}

ManagerPage::~ManagerPage() {
  PlayerPreview::closeUpMeters = 0;
  PlayerPreview::Hide();
}

void ManagerPage::SetView(bool face) {
  faceView = face;
  PlayerPreview::closeUpMeters = face ? FACE_METERS : 0;
  Refresh();
}

void ManagerPage::Look(int index, int delta) {
  std::string style = look.hairstyle, beard;
  size_t plus = style.find('+');
  if (plus != std::string::npos) { beard = style.substr(plus); style = style.substr(0, plus); }
  int s = IndexOf(HAIRSTYLES, style), b = IndexOf(BEARDS, beard);
  if (index == 0) look.outfit = Wrap(look.outfit + delta, 5);
  if (index == 1) look.skin = Wrap(look.skin - 1 + delta, 4) + 1;
  if (index == 2) s = Wrap(s + delta, Count(HAIRSTYLES));
  if (index == 3) look.haircolor = HAIRCOLORS[Wrap(IndexOf(HAIRCOLORS, look.haircolor) + delta, Count(HAIRCOLORS))];
  if (index == 4) b = Wrap(b + delta, Count(BEARDS));
  if (index == 5) look.height = std::min(2.05f, std::max(1.55f, (float)round(look.height * 100 + delta) / 100.0f));
  if (index >= 6) look.face[index - 6] = Wrap(look.face[index - 6] + delta, PlayerData::faceCounts[index - 6] + 1);
  look.hairstyle = std::string(HAIRSTYLES[s]) + BEARDS[b];
  Career::SetManager(look);
  Refresh();
}

void ManagerPage::SaveNames() {
  // el teclado llega en minúsculas: cada palabra con inicial mayúscula, como en el editor de jugadores
  auto tidy = [](std::string n) {
    for (size_t i = 0; i < n.size(); i++) if ((unsigned char)n[i] < 0x80) n[i] = (char)((i == 0 || n[i - 1] == ' ') ? toupper((unsigned char)n[i]) : tolower((unsigned char)n[i]));
    return n;
  };
  if (!firstLine->GetText().empty()) look.firstName = tidy(firstLine->GetText());
  if (!lastLine->GetText().empty()) look.lastName = tidy(lastLine->GetText());
  Career::SetManager(look);
}

void ManagerPage::Done() {
  SaveNames();
  if (!first) { GoBack(); return; }
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_Career);
}

void ManagerPage::Refresh() {
  std::string style = look.hairstyle, beard;
  size_t plus = style.find('+');
  if (plus != std::string::npos) { beard = style.substr(plus); style = style.substr(0, plus); }
  values[0]->SetCaption(Career::OUTFIT_NAMES[Wrap(look.outfit, 5)]);
  values[1]->SetCaption(SKINS[Wrap(look.skin - 1, 4)]);
  values[2]->SetCaption(HAIRSTYLE_NAMES[IndexOf(HAIRSTYLES, style)]);
  values[3]->SetCaption(HAIRCOLOR_NAMES[IndexOf(HAIRCOLORS, look.haircolor)]);
  values[4]->SetCaption(BEARD_NAMES[IndexOf(BEARDS, beard)]);
  values[5]->SetCaption(int_to_str(int(round(look.height * 100))) + " cm");
  int face[4];
  for (int f = 0; f < 4; f++) {
    values[6 + f]->SetCaption(FACE_NAMES[f][Wrap(look.face[f], PlayerData::faceCounts[f] + 1)]);
    face[f] = PlayerData::ResolveFace(f, look.face[f], 0, look.skin);
  }
  for (int v = 0; v < (int)viewButtons.size(); v++) viewButtons[v]->SetToggled((v == 0) == faceView);
  PlayerPreview::Look preview;
  preview.skin = look.skin;
  preview.hairstyle = look.hairstyle;
  preview.haircolor = look.haircolor;
  preview.height = look.height;
  preview.kit = Career::OutfitFile(look.outfit);
  preview.eyes = face[PlayerData::faceEyes]; preview.eyeColor = face[PlayerData::faceEyeColor];
  preview.nose = face[PlayerData::faceNose]; preview.lips = face[PlayerData::faceLips];
  preview.x0 = previewRect[0]; preview.y0 = previewRect[1]; preview.x1 = previewRect[2]; preview.y1 = previewRect[3];
  PlayerPreview::Show(preview);
}

void ManagerPage::ProcessWindowingEvent(WindowingEvent *event) {
  // dos rejillas (nombres arriba, apariencia abajo): se pasa de una a la otra a mano
  float dy = event->GetDirection().coords[1];
  if (dy > 0 && lastLine->IsFocussed()) { viewButtons[0]->SetFocus(); return; }
  if (dy < 0 && (viewButtons[0]->IsFocussed() || viewButtons[1]->IsFocussed())) { lastLine->SetFocus(); return; }
  if (first && event->IsEscape()) { Done(); return; }
  if (event->IsEscape()) SaveNames();
  Gui2Page::ProcessWindowingEvent(event);
}
