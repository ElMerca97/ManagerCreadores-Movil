#include "playercard.hpp"

#include "main.hpp"
#include "../../lang.hpp"
#include "utils/database.hpp"
#include "../teamroles.hpp"

#include <boost/filesystem.hpp>
#include "SDL2/SDL_ttf.h"
#include "SDL2/SDL_image.h"

using namespace blunted;

const char *CARD_LABELS[6] = { "VEL", "TIR", "PAS", "REG", "DEF", "FIS" };

// claves del perfil de GF que guardan cada atributo de Final (las de un solo origen en tools/creadores/import_creadores.js
// y MatchBridge::ProfileXml): perfil = 0.5 + (atributo - media) / 80
const std::vector<std::vector<const char*>> CARD_SOURCES = {
  { "physical_acceleration", "physical_velocity" },
  { "technical_shot" },
  { "technical_shortpass" },
  { "technical_dribble" },
  { "technical_standingtackle", "technical_slidingtackle", "mental_defensivepositioning" },
  { "technical_header", "mental_resilience" },
};

namespace {

  // Rareza por media, como RaritySystem.gd de Final: id del fondo, nombre, color del texto y del acento
  struct Tier { int min; const char *id, *name; Vector3 text, accent; };
  const Tier TIERS[] = {
    { 90, "legend", "LEYENDA", Vector3(255, 247, 220), Vector3(255, 243, 196) },
    { 85, "elite", "ÉLITE", Vector3(255, 241, 201), Vector3(201, 155, 255) },
    { 80, "special", "ESPECIAL", Vector3(238, 247, 255), Vector3(159, 211, 255) },
    { 75, "gold", "ORO", Vector3(255, 233, 168), Vector3(240, 205, 114) },
    { 70, "silver", "PLATA", Vector3(244, 246, 250), Vector3(223, 229, 238) },
    { 0, "bronze", "BRONCE", Vector3(243, 210, 180), Vector3(217, 150, 95) },
  };
  const Tier &TierFor(int overall) {
    for (const Tier &t : TIERS) if (overall >= t.min) return t;
    return TIERS[5];
  }

  Vector3 PositionColor(const std::string &p) {
    if (p == "POR") return Vector3(242, 193, 78);
    if (p == "DEF") return Vector3(79, 163, 255);
    if (p == "MED") return Vector3(63, 191, 127);
    return Vector3(255, 107, 94);
  }


}

static float ProfileValue(const std::string &xml, const std::string &key) {
  std::string open = "<" + key + ">";
  size_t a = xml.find(open);
  return a == std::string::npos ? 0.5f : (float)atof(xml.c_str() + a + open.size());
}

CardStats ReadCardStats(int playerDatabaseID) {
  CardStats s;
  DatabaseResult *r = GetDB()->Query("select firstname, lastname, role, base_stat, profile_xml from players where id = " + int_to_str(playerDatabaseID));
  if (r->data.empty()) { delete r; return s; }
  std::vector<std::string> row = r->data[0];
  delete r;
  // GRL de Final: el importador guardó base_stat = 0.45 + (GRL - 50) / 100
  s.overall = std::min(99, std::max(1, int(round(atof(row[3].c_str()) * 100 + 5))));
  for (int a = 0; a < 6; a++) {
    float p = 0;
    for (const char *k : CARD_SOURCES[a]) p += ProfileValue(row[4], k);
    p /= CARD_SOURCES[a].size();
    s.attributes[a] = std::min(99, std::max(1, int(round(s.overall + (p - 0.5f) * 80))));
  }
  s.name = row[1].empty() ? row[0] : row[1];
  // foto: media/menu/faces/<nombre_apellido>.png (tools/creadores/fotos_cartas.js)
  // las letras con tilde (UTF-8, latín 1) cuentan sin la tilde: "Pelé" -> pele (tools/creadores/fotos_leyendas.js)
  const char *FOLD = "aaaaaaaceeeeiiiidnooooo_ouuuuy_saaaaaaaceeeeiiiidnooooo_ouuuuy_y";
  std::string slug, name = row[0] + "_" + row[1];
  for (size_t i = 0; i < name.size(); i++) {
    unsigned char u = (unsigned char)name[i];
    if (u == 0xC3 && i + 1 < name.size() && (unsigned char)name[i + 1] >= 0x80 && (unsigned char)name[i + 1] <= 0xBF) u = (unsigned char)FOLD[(unsigned char)name[++i] - 0x80];
    char l = (char)tolower(u);
    bool ok = (l >= 'a' && l <= 'z') || (l >= '0' && l <= '9');
    if (ok) slug += l; else if (!slug.empty() && slug.back() != '_') slug += '_';
  }
  while (!slug.empty() && slug.back() == '_') slug.pop_back();
  std::string photo = "media/menu/faces/" + slug + ".png";
  if (!slug.empty() && boost::filesystem::exists(photo)) s.photo = photo;
  e_PlayerRole role = GetRoleFromString(row[2].substr(0, row[2].find(',')));
  if (role == e_PlayerRole_GK) s.position = "POR";
  else if (role == e_PlayerRole_CB || role == e_PlayerRole_LB || role == e_PlayerRole_RB) s.position = "DEF";
  else if (role == e_PlayerRole_CF) s.position = "DEL";
  else s.position = "MED";
  return s;
}

namespace blunted {

  float PlayerCard::Width(Gui2WindowManager *windowManager, float height_percent) {
    return height_percent * (240.0f / 340.0f) / windowManager->GetAspectRatio();
  }

  PlayerCard::PlayerCard(Gui2WindowManager *windowManager, const std::string &name, float x_percent, float y_percent, float height_percent, int playerDatabaseID, int shirtNumber)
    : Gui2Button(windowManager, name, x_percent, y_percent, Width(windowManager, height_percent) * 1.06f, height_percent * 1.04f, ""),
      playerID(playerDatabaseID), shirtNumber(shirtNumber) {
    cardW = Width(windowManager, height_percent);
    cardH = height_percent;
    pad = cardW * 0.03f;
    Build();
  }

  Gui2Caption *PlayerCard::Text(const std::string &text, float x, float y, float w, float size, const Vector3 &color, int align) {
    float ux = cardW / 240.0f, uy = cardH / 340.0f;
    float h = size * 1.25f * uy;
    Gui2Caption *c = new Gui2Caption(windowManager, name + "_t" + int_to_str(generation) + "_" + int_to_str(parts.size()), 0, 0, w * ux, h, text);
    c->SetColor(color);
    float tw = c->GetTextWidthPercent(), dy = 0;
    if (tw > w * ux) { // nombres largos: la letra encoge hasta caber (como UI.fit_font_size de Final)
      float fitH = h * (w * ux) / tw;
      dy = (h - fitH) * 0.5f;
      c->SetSize(w * ux, fitH); c->Redraw(); tw = c->GetTextWidthPercent();
    }
    float px = x * ux + (align == 0 ? (w * ux - tw) * 0.5f : align > 0 ? w * ux - tw : 0);
    c->SetPosition(pad + px, cardH * 0.02f + y * uy + dy);
    this->AddView(c);
    c->Show();
    parts.push_back(c);
    return c;
  }

  void PlayerCard::Build() {
    CardStats s = ReadCardStats(playerID);
    const Tier &t = TierFor(s.overall);

    background = new Gui2Image(windowManager, name + "_bg" + int_to_str(generation), pad, cardH * 0.02f, cardW, cardH);
    background->LoadImage(std::string("media/menu/cards/card_") + t.id + (s.photo.empty() ? ".png" : "_foto.png")); // con foto, sin la silueta
    this->AddView(background);
    background->Show();

    if (!s.photo.empty()) { // cabeza y hombros sobre el hueco de la silueta, hasta la línea del nombre
      float ux = cardW / 240.0f, uy = cardH / 340.0f;
      photo = new Gui2Image(windowManager, name + "_ph" + int_to_str(generation), pad + 92 * ux, cardH * 0.02f + 14 * uy, 136 * ux, 160 * uy);
      photo->LoadImage(s.photo);
      this->AddView(photo);
      photo->Show();
    }

    // escudos del club y de la liga, en la columna izquierda bajo la posición
    DatabaseResult *r = GetDB()->Query("select teams.logo_url, leagues.logo_url from players, teams left join leagues on leagues.id = teams.league_id where players.id = " + int_to_str(playerID) + " and teams.id = players.team_id");
    if (!r->data.empty()) {
      float ux = cardW / 240.0f, uy = cardH / 340.0f;
      for (int k = 0; k < 2; k++) {
        std::string logo = "databases/default/" + r->data[0][k];
        if (r->data[0][k].empty() || !boost::filesystem::exists(logo)) continue;
        Gui2Image *crest = new Gui2Image(windowManager, name + "_crest" + int_to_str(k) + "_" + int_to_str(generation), pad + 30 * ux, cardH * 0.02f + (100 + k * 38) * uy, 34 * ux, 34 * uy);
        crest->LoadLogo(logo);
        this->AddView(crest);
        crest->Show();
        parts.push_back(crest);
      }
    }
    delete r;

    Text(int_to_str(s.overall), 14, 14, 76, 50, t.text, 0);
    // capitán: una C dorada sobre la foto, abajo a la derecha
    DatabaseResult *teamRow = GetDB()->Query("select team_id from players where id = " + int_to_str(playerID));
    int team = teamRow->data.empty() ? 0 : atoi(teamRow->data[0][0].c_str());
    delete teamRow;
    if (team && TeamRoles::Get(team, "captain") == playerID) Text("C", 196, 146, 28, 24, Vector3(240, 205, 114), 0);
    Text(s.position, 14, 70, 76, 20, PositionColor(s.position), 0);
    if (shirtNumber > 0) Text(int_to_str(shirtNumber), 150, 18, 72, 20, t.text, 1);
    Text(s.name, 12, 178, 216, 24, Vector3(255, 255, 255), 0);
    for (int i = 0; i < 6; i++) {
      float x = 22 + (i / 3) * 106, y = 222 + (i % 3) * 28;
      Text(int_to_str(s.attributes[i]), x, y, 38, 20, t.text, 1);
      Text(CARD_LABELS[i], x + 44, y + 2, 50, 15, t.accent, -1);
    }
    Text(t.name, 12, 312, 216, 12, t.accent, 0);
  }

  void PlayerCard::Refresh() {
    for (Gui2View *v : parts) { v->Hide(); windowManager->MarkForDeletion(v); }
    parts.clear();
    if (background) { background->Hide(); windowManager->MarkForDeletion(background); background = 0; }
    if (photo) { photo->Hide(); windowManager->MarkForDeletion(photo); photo = 0; }
    generation++;
    Build();
  }

  void PlayerCard::Redraw() {
    int x, y, w, h;
    windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);
    image->DrawRectangle(0, 0, w, h, Vector3(0, 0, 0), 0);
    bool lit = IsFocussed() || (toggleable && toggled);
    if (lit) {
      Vector3 gold = (toggleable && toggled) ? Vector3(240, 205, 114) : windowManager->GetStyle()->GetColor(e_DecorationType_Bright2);
      int b = std::max(2, w / 45);
      image->DrawRectangle(0, 0, w, h, gold, 255);
      image->DrawRectangle(b, b, w - b * 2, h - b * 2, Vector3(0, 0, 0), 0);
    }
    image->OnChange();
  }

}

// la misma carta pintada en una imagen de 480 x 680 (el doble de sus unidades), para la carta 3D del gol
// (onthepitch/goalcard.cpp): fondo, foto, escudos y textos en los mismos lugares que Build
SDL_Surface *RenderCardSurface(int playerDatabaseID) {
  const float k = 2.0f;
  static TTF_Font *font = 0; // grande: cada texto se escala a su alto, como Gui2Caption
  if (!font) font = TTF_OpenFont(GetConfiguration()->Get("ui_font_filename", "C:/Windows/Fonts/bahnschrift.ttf").c_str(), 96);
  if (!font) font = TTF_OpenFont("C:/Windows/Fonts/segoeuib.ttf", 96);
  CardStats s = ReadCardStats(playerDatabaseID);
  if (s.overall == 0) return 0;
  const Tier &t = TierFor(s.overall);
  SDL_Surface *out = SDL_CreateRGBSurfaceWithFormat(0, int(240 * k), int(340 * k), 32, SDL_PIXELFORMAT_RGBA32);
  if (!out) return 0;
  SDL_FillRect(out, 0, SDL_MapRGBA(out->format, 0, 0, 0, 0));

  auto paste = [&](SDL_Surface *src, SDL_Rect r, bool copy) {
    SDL_Surface *conv = SDL_ConvertSurfaceFormat(src, SDL_PIXELFORMAT_RGBA32, 0);
    if (!conv) return;
    SDL_SetSurfaceBlendMode(conv, copy ? SDL_BLENDMODE_NONE : SDL_BLENDMODE_BLEND);
    SDL_BlitScaled(conv, 0, out, &r);
    SDL_FreeSurface(conv);
  };
  auto image = [&](const std::string &file, float x, float y, float w, float h, float fit, bool copy = false) {
    SDL_Surface *img = IMG_Load(file.c_str());
    if (!img) return;
    SDL_Rect r = { int(x * k), int(y * k), int(w * k), int(h * k) };
    if (fit > 0) { // como Gui2Image::LoadLogo: entera, centrada en la caja
      float z = std::min(w * k / img->w, h * k / img->h) * fit;
      r = { int((x + w * 0.5f) * k - img->w * z * 0.5f), int((y + h * 0.5f) * k - img->h * z * 0.5f), int(img->w * z), int(img->h * z) };
    }
    paste(img, r, copy);
    SDL_FreeSurface(img);
  };
  auto text = [&](const std::string &str, float x, float y, float w, float size, const Vector3 &color, int align) {
    if (str.empty() || !font) return;
    SDL_Color c = { (Uint8)color.coords[0], (Uint8)color.coords[1], (Uint8)color.coords[2], 255 };
    SDL_Surface *ts = TTF_RenderUTF8_Blended(font, str.c_str(), c);
    if (!ts) return;
    float h = size * 1.25f * k, z = h / ts->h, tw = ts->w * z;
    if (tw > w * k) { z *= w * k / tw; tw = w * k; } // nombres largos: la letra encoge hasta caber
    float th = ts->h * z, px = x * k + (align == 0 ? (w * k - tw) * 0.5f : align > 0 ? w * k - tw : 0);
    paste(ts, { int(px), int(y * k + (h - th) * 0.5f), int(tw), int(th) }, false);
    SDL_FreeSurface(ts);
  };

  image(std::string("media/menu/cards/card_") + t.id + (s.photo.empty() ? ".png" : "_foto.png"), 0, 0, 240, 340, 0, true);
  if (!s.photo.empty()) image(s.photo, 92, 14, 136, 160, 0);
  DatabaseResult *r = GetDB()->Query("select teams.logo_url, leagues.logo_url, teams.id from players, teams left join leagues on leagues.id = teams.league_id where players.id = " + int_to_str(playerDatabaseID) + " and teams.id = players.team_id");
  int team = 0;
  if (!r->data.empty()) {
    team = atoi(r->data[0][2].c_str());
    for (int i = 0; i < 2; i++) {
      std::string logo = "databases/default/" + r->data[0][i];
      if (!r->data[0][i].empty() && boost::filesystem::exists(logo)) image(logo, 30, 100 + i * 38, 34, 34, 1.25f);
    }
  }
  delete r;
  text(int_to_str(s.overall), 14, 14, 76, 50, t.text, 0);
  if (team && TeamRoles::Get(team, "captain") == playerDatabaseID) text("C", 196, 146, 28, 24, Vector3(240, 205, 114), 0);
  text(s.position, 14, 70, 76, 20, PositionColor(s.position), 0);
  text(s.name, 12, 178, 216, 24, Vector3(255, 255, 255), 0);
  for (int i = 0; i < 6; i++) {
    float x = 22 + (i / 3) * 106, y = 222 + (i % 3) * 28;
    text(int_to_str(s.attributes[i]), x, y, 38, 20, t.text, 1);
    text(CARD_LABELS[i], x + 44, y + 2, 50, 15, t.accent, -1);
  }
  text(t.name, 12, 312, 216, 12, t.accent, 0);
  return out;
}
