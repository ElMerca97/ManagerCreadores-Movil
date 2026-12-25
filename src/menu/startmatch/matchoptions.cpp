// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "matchoptions.hpp"
#include "loadingmatch.hpp"
#include "../../lang.hpp"

#include "main.hpp"

#include "../pagefactory.hpp"
#include "../uistyle.hpp"
#include "utils/database.hpp"
#include "base/math/bluntmath.hpp"

#include <boost/filesystem.hpp>
#include "SDL2/SDL_image.h"

using namespace blunted;

// dificultad de cada nivel (0..1, la de siempre: 0,6 = clase mundial) y minutos de partido a elegir
static const float difficultyValues[5] = { 0.05f, 0.25f, 0.45f, 0.6f, 0.9f };
static const int durationMinutes[6] = { 5, 8, 10, 12, 15, 20 };
// estadios: carpeta en media/objects/stadiums (match.cpp la carga) y nombre en el menú. El Faro es de Maldonado
// Creadores; La Estación y La Torre no son de nadie (cada hinchada tiene su fondo: onthepitch/hinchada.cpp)
// "test": el estadio original del juego, hecho para F11 (en F8 se achica); los otros en F11 se agrandan (match.cpp)
static const char *stadiums[][2] = { { "bombonera", "El Faro" }, { "siglo", "La Estación" }, { "torre", "La Torre" }, { "centenario", "Estadio Centenario" },
  { "campeonsiglo", "Campeón del Siglo" }, { "parquecentral", "Gran Parque Central" }, { "maracana", "Maracaná" }, { "wembley", "Wembley" },
  { "sansiro", "San Siro" }, { "munich", "Arena de Múnich" }, { "azteca", "Estadio Azteca" }, { "test", "Estadio Mundial" } };
static const int stadiumCount = sizeof(stadiums) / sizeof(stadiums[0]);

// color medio del pecho de una camiseta (el frente del atlas, ver kitImage); (-1000, ...) si no se puede leer
static Vector3 ShirtColor(const std::string &file) {
  SDL_Surface *raw = IMG_Load(file.c_str());
  SDL_Surface *img = raw ? SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0) : 0;
  if (raw) SDL_FreeSurface(raw);
  if (!img) return Vector3(-1000, -1000, -1000);
  Vector3 sum(0, 0, 0);
  int n = 0;
  for (int y = img->h * 12 / 100; y < img->h * 47 / 100; y += 4)
    for (int x = img->w * 9 / 100; x < img->w * 41 / 100; x += 4, n++) {
      const Uint8 *p = (const Uint8*)img->pixels + y * img->pitch + x * 4;
      sum += Vector3(p[0], p[1], p[2]);
    }
  SDL_FreeSurface(img);
  return n ? sum / (float)n : Vector3(-1000, -1000, -1000);
}

void AvoidKitClash() {
  GetMenuTask()->SetTeamKitNum(0, 1);
  GetMenuTask()->SetTeamKitNum(1, 2);
  std::string kits[2];
  for (int side = 0; side < 2; side++) {
    DatabaseResult *team = GetDB()->Query("select kit_url from teams where id = " + int_to_str(GetMenuTask()->GetTeamID(side)));
    if (!team->data.empty()) kits[side] = team->data[0][0];
    delete team;
  }
  auto file = [&](int side, int num) { return "databases/default/" + kits[side] + "_kit_0" + int_to_str(num) + ".png"; };
  if (!boost::filesystem::exists(file(1, 2))) return; // tiene una sola
  Vector3 home = ShirtColor(file(0, 1));
  float now = home.GetDistance(ShirtColor(file(1, 2)));
  if (now < 70 && home.GetDistance(ShirtColor(file(1, 1))) > now) GetMenuTask()->SetTeamKitNum(1, 1);
}

// como la previa del FIFA: los dos escudos arriba y las opciones con su valor en palabras
MatchOptionsPage::MatchOptionsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  UiStyle::Title(windowManager, this, "matchoptions_title", 8, 5, Tr("Opciones del partido", "Match options"));
  UiStyle::Text(windowManager, this, "matchoptions_help", 8, 92, 2.6, Tr("Arriba / abajo: elegir  ·  Izquierda / derecha: ajustar  ·  Esc: volver", "Up / down: select  ·  Left / right: adjust  ·  Esc: back"), UiStyle::MUTED);

  UiStyle::Panel(windowManager, this, "matchoptions_matchup", 14, 15, 72, 24);
  float crestW = 13, crestH = crestW * windowManager->GetAspectRatio();
  for (int side = 0; side < 2; side++) {
    DatabaseResult *team = GetDB()->Query("select name, logo_url, kit_url from teams where id = " + int_to_str(GetMenuTask()->GetTeamID(side)));
    if (!team->data.empty()) {
      float x = side == 0 ? 18 : 82 - crestW;
      // camisetas: la mitad izquierda de arriba del atlas (frente y mangas, x 0-512, y 0-420 de 1024); se ve la elegida
      float kitH = 15, kitW = kitH * (512.0f / 420.0f) / windowManager->GetAspectRatio();
      float kx = side == 0 ? x + crestW + 0.5f : x - 0.5f - kitW; // que no toquen el VS del medio
      for (int k = 0; k < 2; k++) {
        std::string file = "databases/default/" + team->data[0][2] + "_kit_0" + int_to_str(k + 1) + ".png";
        if (team->data[0][2].empty() || !boost::filesystem::exists(file)) continue;
        kitImage[side][k] = new Gui2Image(windowManager, "matchoptions_kit" + int_to_str(side) + int_to_str(k), kx, 18.5f, kitW, kitH);
        kitImage[side][k]->LoadImageCropped(file, 0.5f, 420.0f / 1024.0f);
        this->AddView(kitImage[side][k]);
      }
      std::string logo = "databases/default/" + team->data[0][1];
      if (boost::filesystem::exists(logo)) UiStyle::Image(windowManager, this, "matchoptions_crest" + int_to_str(side), x, 17, crestW, std::min(crestH, 20.0f), logo);
      Gui2Caption *name = UiStyle::Text(windowManager, this, "matchoptions_team" + int_to_str(side), 0, 32, 3.4, team->data[0][0]);
      // centrado bajo el escudo, pero sin salirse del panel (14 a 86) con nombres largos
      float w = name->GetTextWidthPercent();
      name->SetPosition(clamp(x + crestW * 0.5f - w * 0.5f, 16.0f, std::max(16.0f, 84.0f - w)), 34);
    }
    delete team;
  }
  UiStyle::Text(windowManager, this, "matchoptions_vs", 46.6, 22, 8, "VS", UiStyle::GOLD);

  UiStyle::Panel(windowManager, this, "matchoptions_panel", 14, 42, 72, 46);
  Gui2Grid *grid = new Gui2Grid(windowManager, "matchoptions_grid", 22, 45, 56, 40);

  // nombre en el medio y flechas a los lados; se guarda el mismo valor 0..1 que usaba la barra
  // F8 (la de siempre, la de la carrera) o F11 en la cancha grande; LoadingMatchPage lo aplica con SetMatchFormat
  formatChoice = new Gui2Choice(windowManager, "matchoptions_choice_format", 0, 0, 56, 5, Tr("Modalidad", "Format"));
  formatChoice->AddOption(Tr("Fútbol 8", "8-a-side"));
  formatChoice->AddOption(Tr("Fútbol 11", "11-a-side"));
  formatChoice->SetIndex(GetConfiguration()->GetInt("match_format", 8) == 11 ? 1 : 0);

  difficultyChoice = new Gui2Choice(windowManager, "matchoptions_choice_difficulty", 0, 0, 56, 5, Tr("Dificultad", "Difficulty"));
  const char *levels[5][2] = { { "Principiante", "Beginner" }, { "Amateur", "Amateur" }, { "Profesional", "Professional" }, { "Clase mundial", "World class" }, { "Leyenda", "Legendary" } };
  for (int i = 0; i < 5; i++) difficultyChoice->AddOption(Tr(levels[i][0], levels[i][1]));
  float difficulty = GetConfiguration()->GetReal("match_difficulty", _default_Difficulty);
  int level = 0;
  for (int i = 1; i < 5; i++) if (fabs(difficultyValues[i] - difficulty) < fabs(difficultyValues[level] - difficulty)) level = i;
  difficultyChoice->SetIndex(level);

  durationChoice = new Gui2Choice(windowManager, "matchoptions_choice_duration", 0, 0, 56, 5, Tr("Duración", "Duration"));
  float minutes = 90 * (GetConfiguration()->GetReal("match_duration", _default_MatchDuration) * 0.2f + 0.05f); // match.cpp: matchDurationFactor de 90 minutos
  int nearest = 0;
  for (int i = 0; i < 6; i++) {
    durationChoice->AddOption(int_to_str(durationMinutes[i]) + " min");
    if (fabs(durationMinutes[i] - minutes) < fabs(durationMinutes[nearest] - minutes)) nearest = i;
  }
  durationChoice->SetIndex(nearest);

  stadiumChoice = new Gui2Choice(windowManager, "matchoptions_choice_stadium", 0, 0, 56, 5, Tr("Estadio", "Stadium"));
  std::string stadium = GetConfiguration()->Get("match_stadium", "bombonera");
  for (int i = 0; i < stadiumCount; i++) {
    stadiumChoice->AddOption(stadiums[i][1]);
    if (stadium == stadiums[i][0]) stadiumChoice->SetIndex(i);
  }

  buttonStart = new Gui2Button(windowManager, "matchoptions_button_start", 0, 0, 56, 5, Tr("Empezar partido", "Start match"));

  grid->AddView(formatChoice, 0, 0);
  grid->AddView(difficultyChoice, 1, 0);
  grid->AddView(durationChoice, 2, 0);
  grid->AddView(stadiumChoice, 3, 0);
  // equipamiento de cada lado: titular (camiseta 1) o alternativo (2), si el club lo tiene
  int row = 4;
  for (int side = 0; side < 2; side++) {
    kitChoice[side] = new Gui2Choice(windowManager, "matchoptions_choice_kit" + int_to_str(side), 0, 0, 56, 5, side == 0 ? Tr("Equip. local", "Home kit") : Tr("Equip. visita", "Away kit"));
    kitChoice[side]->AddOption(Tr("Titular", "Home"));
    if (kitImage[side][1]) kitChoice[side]->AddOption(Tr("Alternativo", "Away"));
    kitChoice[side]->SetIndex(std::min(GetMenuTask()->GetTeamKitNum(side), kitChoice[side]->GetCount()) - 1);
    kitChoice[side]->sig_OnChange.connect(boost::bind(&MatchOptionsPage::UpdateKits, this));
    grid->AddView(kitChoice[side], row++, 0);
  }
  grid->AddView(buttonStart, row, 0);
  grid->UpdateLayout(0.5);
  this->AddView(grid);
  grid->Show();

  buttonStart->sig_OnClick.connect(boost::bind(&MatchOptionsPage::GoLoadingMatchPage, this));
  buttonStart->SetFocus();
  this->Show();
  UpdateKits();
}

void MatchOptionsPage::UpdateKits() {
  for (int side = 0; side < 2; side++) {
    int k = kitChoice[side]->GetIndex();
    for (int i = 0; i < 2; i++) if (kitImage[side][i]) { if (i == k) kitImage[side][i]->Show(); else kitImage[side][i]->Hide(); }
  }
}

MatchOptionsPage::~MatchOptionsPage() {
}

void MatchOptionsPage::GoLoadingMatchPage() {

  GetConfiguration()->Set("match_difficulty", (real)difficultyValues[difficultyChoice->GetIndex()]);
  GetConfiguration()->Set("match_duration", (real)((durationMinutes[durationChoice->GetIndex()] / 90.0f - 0.05f) / 0.2f));
  GetConfiguration()->Set("match_stadium", std::string(stadiums[stadiumChoice->GetIndex()][0]));
  GetConfiguration()->Set("match_format", formatChoice->GetIndex() == 1 ? 11 : 8);
  nextMatchF11 = formatChoice->GetIndex() == 1;
  GetConfiguration()->SaveFile(GetConfigFilename());
  for (int side = 0; side < 2; side++) GetMenuTask()->SetTeamKitNum(side, kitChoice[side]->GetIndex() + 1);

  this->Exit();

  Properties properties;
  windowManager->GetPageFactory()->CreatePage((int)e_PageID_LoadingMatch, properties, 0);

  delete this;
}
