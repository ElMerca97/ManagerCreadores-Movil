// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "mainmenu.hpp"

#include <algorithm>
#include "managers/environmentmanager.hpp"
#include "../lang.hpp"

#include "../main.hpp"
#include "controllerselect.hpp"
#include "settings.hpp"
#include "credits.hpp"
#include "widgets/playercard.hpp"
#include "uistyle.hpp"
#include "music.hpp"
#include "career.hpp"
#include "utils/gui2/widgets/caption.hpp"
#include <boost/filesystem.hpp>

#include "pagefactory.hpp"
#include "introvideo.hpp"
#include "managers/usereventmanager.hpp"

#include "blunted.hpp"

#include <set>
#include <boost/algorithm/string.hpp>

using namespace blunted;

IntroPage::IntroPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  windowManager->BlackoutBackground(true);

  Gui2Root *root = windowManager->GetRoot();

  // el video sale una vez por sesión; al volver de un partido queda la imagen fija de siempre
  static bool played = false;
  const char *intro = "media/intro/intro.mp4";
  if (!played && boost::filesystem::exists(intro)) {
    played = true;
    video = new IntroVideo(intro);
    if (!video->Ok()) { delete video; video = 0; }
  }

  if (video) {
    // el estadio 3D del menú queda tapado: se apaga mientras dura el video para que vaya más fluido
    GetGameTask()->Action(e_GameTaskMessage_StopMenuScene);
    // toda la ventana: el área del menú (0-100 %) está centrada y con márgenes, así que se extiende hasta los bordes
    int x, y, w, h;
    windowManager->GetCoordinates(0, 0, 100, 100, x, y, w, h);
    bg = new Gui2Image(windowManager, "image_intro", -100.0f * x / w, -100.0f * y / h, 100.0f * (w + 2 * x) / w, 100.0f * (h + 2 * y) / h);
  } else {
    bg = new Gui2Image(windowManager, "image_intro", 0, 0, 100, 100);
    bg->LoadImage("media/menu/backgrounds/intro01.png");
  }

  this->AddView(bg);
  bg->Show();

  this->SetFocus();

  this->Show();
}

IntroPage::~IntroPage() {
  // el estadio se vuelve a encender en Leave(), no acá: al cerrar el juego este destructor también corre
  delete video;
  windowManager->BlackoutBackground(false);
}

void IntroPage::Process() {
  Gui2Page::Process();
  if (!video) return;

  boost::intrusive_ptr<Image2D> &image = bg->GetImage2D();
  boost::intrusive_ptr < Resource<Surface> > surfaceRes = image->GetImage();
  surfaceRes->resourceMutex.lock();
  bool changed = video->CopyTo(surfaceRes->GetResource()->GetData());
  surfaceRes->resourceMutex.unlock();
  if (changed) image->OnChange();

  if (video->Done()) Leave(); // borra esta página: no tocar nada después
}

void IntroPage::ProcessWindowingEvent(WindowingEvent *event) {
  if (event->IsEscape() || event->IsActivate()) {

    Leave();
    return;
  }
}

void IntroPage::ProcessKeyboardEvent(KeyboardEvent *event) {
  // con video solo saltan Enter, Espacio y Escape; la imagen fija sigue con cualquier tecla
  if (!video || event->GetKeyOnce(SDLK_RETURN) || event->GetKeyOnce(SDLK_KP_ENTER) || event->GetKeyOnce(SDLK_SPACE) || event->GetKeyOnce(SDLK_ESCAPE))
    Leave();
}

void IntroPage::ProcessJoystickEvent(JoystickEvent *event) {
  // cualquier botón de cualquier mando
  for (int j = 0; j < UserEventManager::GetInstance().GetJoystickCount() && j < _JOYSTICK_MAX; j++)
    for (int i = 0; i < _JOYSTICK_MAXBUTTONS; i++)
      if (event->GetButton(j, i)) { Leave(); return; }
}

void IntroPage::Leave() {
  if (video) GetGameTask()->Action(e_GameTaskMessage_StartMenuScene);
  CreatePage((int)e_PageID_MainMenu, 0); // borra esta página
}


OutroPage::OutroPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  windowManager->BlackoutBackground(true);

  Gui2Root *root = windowManager->GetRoot();

  bg = new Gui2Image(windowManager, "image_outro", 0, 0, 100, 100);
  bg->LoadImage("media/menu/backgrounds/outro01.png");

  this->AddView(bg);
  bg->Show();

  this->SetFocus();

  this->Show();
}

OutroPage::~OutroPage() {
  windowManager->BlackoutBackground(false);
}

void OutroPage::ProcessWindowingEvent(WindowingEvent *event) {
  if (event->IsEscape() || event->IsActivate()) {

    GetMenuTask()->QuitGame();
  }
}

void OutroPage::ProcessKeyboardEvent(KeyboardEvent *event) {
  GetMenuTask()->QuitGame();
}


namespace {

  // inicio a lo FC: abajo una barra con todas las opciones; sobre la elegida sube su tarjeta con lo característico
  // en el celular, pestañas grandes para tocar (y la tarjeta más baja para dejarles lugar)
  const float CARD_W = UiStyle::MOBILE ? 30 : 36, CARD_H = UiStyle::MOBILE ? 50 : 56, CARD_Y = 18.5f, TAB_Y = UiStyle::MOBILE ? 72.5f : 77, TAB_H = UiStyle::MOBILE ? 12 : 5.5f, TAB_TEXT = UiStyle::MOBILE ? 5 : 2.4f, TAB_GAP = 0.8f, RISE = 5, RISE_MS = 180;

  Gui2Caption *Fit(Gui2Caption *c, float maxW) { // texto largo: la letra encoge hasta caber
    float tw = c->GetTextWidthPercent(), w, h;
    if (tw <= maxW) return c;
    c->GetSize(w, h);
    c->SetSize(w, h * maxW / tw);
    c->Redraw();
    return c;
  }

  Gui2Caption *Centered(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float cx, float y, float h, const std::string &text, float maxW, const Vector3 &color = UiStyle::WHITE) {
    Gui2Caption *c = UiStyle::Text(wm, parent, name, 0, y, h, text, color);
    Fit(c, maxW);
    c->SetPosition(cx - c->GetTextWidthPercent() * 0.5f, y);
    return c;
  }

  // pestaña de la barra de abajo: oscura; la elegida, iluminada con borde y letra dorados
  class MainTab : public Gui2Button {
    public:
      MainTab(Gui2WindowManager *wm, const std::string &name, float w, float h, const std::string &label) : Gui2Button(wm, name, 0, 0, w, h, "") {
        captionView->Hide();
        float bx = 0.18f, by = bx * wm->GetAspectRatio();
        off = UiStyle::Image(wm, this, name + "_bg", bx, by, w - 2 * bx, h - 2 * by, "media/menu/ui/tile.png");
        on.push_back(UiStyle::Image(wm, this, name + "_bgon", bx, by, w - 2 * bx, h - 2 * by, "media/menu/ui/tile_on.png"));
        on.push_back(UiStyle::Image(wm, this, name + "_ft", 0, 0, w, by * 2, "media/menu/ui/gold.png"));
        on.push_back(UiStyle::Image(wm, this, name + "_fb", 0, h - by, w, by, "media/menu/ui/gold.png"));
        on.push_back(UiStyle::Image(wm, this, name + "_fl", 0, 0, bx, h, "media/menu/ui/gold.png"));
        on.push_back(UiStyle::Image(wm, this, name + "_fr", w - bx, 0, bx, h, "media/menu/ui/gold.png"));
        text = Centered(wm, this, name + "_t", w * 0.5f, (h - TAB_TEXT) * 0.5f, TAB_TEXT, label, w - 1.6f);
        Redraw();
        SetLit(false);
      }

      void SetLit(bool lit) {
        for (Gui2View *v : on) if (lit) v->Show(); else v->Hide();
        if (lit) off->Hide(); else off->Show();
        text->SetColor(lit ? UiStyle::GOLD : UiStyle::WHITE);
        text->Redraw();
      }

      virtual void Redraw() { // el botón en sí no se ve: fondos y borde son imágenes hijas
        int x, y, w, h;
        windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);
        image->DrawRectangle(0, 0, w, h, Vector3(0, 0, 0), 0);
        image->OnChange();
      }

    protected:
      Gui2Image *off;
      std::vector<Gui2View*> on;
      Gui2Caption *text;
  };

  Gui2Image *Logo(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float cx, float y, float h, const std::string &file) {
    float w = h / wm->GetAspectRatio();
    Gui2Image *img = new Gui2Image(wm, name, cx - w * 0.5f, y, w, h);
    parent->AddView(img);
    if (!file.empty() && boost::filesystem::exists(file)) img->LoadLogo(file, 1.0f);
    img->Show();
    return img;
  }

  std::string TeamLogo(const std::string &url) { return url.empty() ? "" : "databases/default/" + url; }

  // Partido amistoso: dos clubes al azar, cara a cara
  void BuildFriendly(Gui2WindowManager *wm, Gui2View *t, float w, float h) {
    DatabaseResult *r = GetDB()->Query("select name, logo_url from teams where logo_url != '' order by random() limit 2");
    if (r->data.size() == 2) {
      float crestH = std::min(h * 0.26f, w * 0.36f * wm->GetAspectRatio());
      for (int k = 0; k < 2; k++) {
        float cx = w * (k == 0 ? 0.27f : 0.73f);
        Logo(wm, t, "main_friendly_crest" + int_to_str(k), cx, h * 0.16f, crestH, TeamLogo(r->data[k][1]));
        Centered(wm, t, "main_friendly_team" + int_to_str(k), cx, h * 0.16f + crestH + 1.2f, 2.0f, r->data[k][0], w * 0.44f);
      }
      Centered(wm, t, "main_friendly_vs", w * 0.5f, h * 0.16f + crestH * 0.5f - 2.4f, 4.8f, "VS", w * 0.2f, UiStyle::GOLD);
    }
    delete r;
    Centered(wm, t, "main_friendly_hint", w * 0.5f, h * 0.64f, 2.0f, Tr("Dos equipos", "Two teams"), w - 3, UiStyle::MUTED);
    Centered(wm, t, "main_friendly_hint2", w * 0.5f, h * 0.64f + 2.8f, 2.0f, Tr("y a la cancha", "and kick off"), w - 3, UiStyle::MUTED);
  }

  // Modo carrera: la ventana de estadísticas del manager, como la del modo carrera del FC
  void BuildCareer(Gui2WindowManager *wm, Gui2View *t, float w, float h) {
    float x = 1.3f, y = 5.0f, iw = w - 2.6f, ih = h * 0.66f;
    UiStyle::Image(wm, t, "main_career_win", x, y, iw, ih, "media/menu/ui/inset.png");
    UiStyle::Image(wm, t, "main_career_winedge", x, y, iw, 0.35f, "media/menu/ui/gold.png");
    Fit(UiStyle::Text(wm, t, "main_career_wintitle", x + 1, y + 1.0f, 1.9f, Tr("ESTADÍSTICAS DEL MANAGER", "MANAGER STATS"), UiStyle::GOLD), iw - 2);
    if (!Career::SaveExists()) {
      Centered(wm, t, "main_career_none", w * 0.5f, y + ih * 0.36f, 2.6f, Tr("Sin carrera guardada", "No saved career"), iw - 2);
      Centered(wm, t, "main_career_none2", w * 0.5f, y + ih * 0.36f + 4.4f, 2.0f, Tr("Elegí un club", "Pick a club"), iw - 2, UiStyle::MUTED);
      Centered(wm, t, "main_career_none3", w * 0.5f, y + ih * 0.36f + 7.2f, 2.0f, Tr("y llevalo a la gloria", "and lead it to glory"), iw - 2, UiStyle::MUTED);
      return;
    }
    bool wasOpen = Career::IsActive();
    if (!wasOpen) Career::Open();
    int club = Career::ClubID();
    Career::Record rec = Career::ClubRecord(club);
    int titles = Career::Titles(club).size(), season = Career::Season();
    int pos = Career::TablePosition(Career::C_Anual, club);
    if (pos > 0 && Career::Table(Career::C_Anual)[pos - 1].played == 0) pos = 0; // sin partidos: orden alfabético, no se muestra
    std::string streak = Career::Streak(club), name = Career::TeamName(club);
    std::vector<Career::Fixture> last = Career::LastUserResults(5);
    std::string logo;
    DatabaseResult *r = GetDB()->Query("select logo_url from teams where id = " + int_to_str(club));
    if (!r->data.empty()) logo = TeamLogo(r->data[0][0]);
    delete r;
    if (!wasOpen) Career::Close();

    // escudo a la izquierda, temporada y puesto al lado; el nombre del club abajo, a todo el ancho
    float crestH = 7.0f, crestW = crestH / wm->GetAspectRatio();
    Logo(wm, t, "main_career_crest", x + 1 + crestW * 0.5f, y + 3.8f, crestH, logo);
    Fit(UiStyle::Text(wm, t, "main_career_season", x + 2 + crestW, y + 4.6f, 2.0f, Tr("Temporada ", "Season ") + int_to_str(season), UiStyle::MUTED), iw - crestW - 3);
    if (pos > 0) Fit(UiStyle::Text(wm, t, "main_career_pos", x + 2 + crestW, y + 7.4f, 2.0f, int_to_str(pos) + Tr("º en la Anual", " in the table"), UiStyle::MUTED), iw - crestW - 3);
    Fit(UiStyle::Text(wm, t, "main_career_club", x + 1, y + 11.2f, 2.6f, name), iw - 2);

    const std::string labels[6] = { Tr("PJ", "P"), Tr("G", "W"), Tr("E", "D"), Tr("P", "L"), Tr("GOLES", "GOALS"), Tr("TÍTULOS", "TITLES") };
    const std::string values[6] = { int_to_str(rec.played), int_to_str(rec.won), int_to_str(rec.drawn), int_to_str(rec.lost), int_to_str(rec.goalsFor) + ":" + int_to_str(rec.goalsAgainst), int_to_str(titles) };
    for (int i = 0; i < 6; i++) {
      float cx = x + iw * (i % 3 * 2 + 1) / 6.0f, cy = y + 15.0f + (i / 3) * 6.2f;
      Centered(wm, t, "main_career_v" + int_to_str(i), cx, cy, 3.2f, values[i], iw / 3 - 0.6f);
      Centered(wm, t, "main_career_l" + int_to_str(i), cx, cy + 3.4f, 1.6f, labels[i], iw / 3 - 0.6f, UiStyle::MUTED);
    }
    UiStyle::Rating eff = UiStyle::RatingBar(wm, t, "main_career_eff", x + 1, y + 28.0f, iw - 2, 2.0f, "%");
    eff.Set(rec.played ? (rec.won * 3 + rec.drawn) * 100 / (rec.played * 3) : 0);

    // forma: los últimos cinco resultados del usuario
    float chipW = 2.1f, chipH = chipW * wm->GetAspectRatio(), fy = y + 31.6f;
    UiStyle::Text(wm, t, "main_career_form", x + 1, fy + 0.2f, 1.8f, Tr("Forma", "Form"), UiStyle::MUTED);
    for (unsigned int i = 0; i < last.size(); i++) {
      const Career::Fixture &f = last[i];
      int d = (f.home == club ? 1 : -1) * (f.homeGoals - f.awayGoals);
      float cx = x + iw * 0.36f + i * (chipW + 0.5f);
      UiStyle::Image(wm, t, "main_career_chip" + int_to_str(i), cx, fy, chipW, chipH * 0.62f, d > 0 ? "media/menu/ui/green.png" : d < 0 ? "media/menu/ui/red.png" : "media/menu/ui/grey.png");
      Centered(wm, t, "main_career_chipt" + int_to_str(i), cx + chipW * 0.5f, fy + 0.05f, 2.0f, d > 0 ? Tr("G", "W") : d < 0 ? Tr("P", "L") : Tr("E", "D"), chipW);
    }
    if (last.empty()) UiStyle::Text(wm, t, "main_career_noform", x + iw * 0.36f, fy + 0.2f, 1.8f, "-", UiStyle::MUTED);
    Fit(UiStyle::Text(wm, t, "main_career_streak", x + 1, fy + 3.2f, 1.8f, Tr("Racha: ", "Streak: ") + streak, UiStyle::MUTED), iw - 2);
  }

  // Editar equipos: la mejor carta de la base de datos
  void BuildEditor(Gui2WindowManager *wm, Gui2View *t, float w, float h) {
    DatabaseResult *all = GetDB()->Query("select id from players");
    int bestID = -1, best = -1;
    for (auto &row : all->data) { int id = atoi(row[0].c_str()), o = ReadCardStats(id).overall; if (o > best) { best = o; bestID = id; } }
    delete all;
    if (bestID < 0) return;
    float ch = std::min(h * 0.6f, (w - 2.0f) * wm->GetAspectRatio() * 340.0f / 240.0f / 1.06f), cw = PlayerCard::Width(wm, ch) * 1.06f;
    PlayerCard *card = new PlayerCard(wm, "main_editor_card", (w - cw) * 0.5f, 5.0f, ch, bestID);
    card->SetActive(false); // de muestra: no se enfoca ni se pulsa
    t->AddView(card);
    card->Show();
  }

  // Opciones: un resumen de lo que está puesto
  void BuildSettings(Gui2WindowManager *wm, Gui2View *t, float w, float h) {
    static const char *qes[] = { "Muy baja", "Baja", "Media", "Alta", "Ultra", "Personalizada" };
    static const char *qen[] = { "Very low", "Low", "Medium", "High", "Ultra", "Custom" };
    int q = std::min(std::max((int)GetConfiguration()->GetInt("graphics_quality", 2), 0), 5);
    std::string music = Music::Selection(Music::C_Menu);
    if (music == "off") music = Tr("Apagada", "Off");
    else if (music == "random") music = Tr("Aleatoria", "Shuffle");
    else music = boost::filesystem::path(music).stem().string();
    int volume = int(round(GetConfiguration()->GetReal("audio_volume", 0.5f) * 100));
    const std::string labels[5] = { Tr("Gráficos", "Graphics"), Tr("Pantalla", "Display"), Tr("Idioma", "Language"), Tr("Música", "Music"), Tr("Volumen", "Volume") };
    const std::string values[5] = { Tr(qes[q], qen[q]), GetConfiguration()->GetBool("context_fullscreen", false) ? Tr("Completa", "Fullscreen") : Tr("Ventana", "Window"), LangEN() ? "English" : "Español", music, int_to_str(volume) + "%" };
    for (int i = 0; i < 5; i++) {
      float y = 6.0f + i * 6.4f;
      UiStyle::Text(wm, t, "main_settings_l" + int_to_str(i), 1.3f, y, 1.8f, labels[i], UiStyle::MUTED);
      Fit(UiStyle::Text(wm, t, "main_settings_v" + int_to_str(i), 1.3f, y + 2.2f, 2.4f, values[i]), w - 2.6f);
      UiStyle::Image(wm, t, "main_settings_sep" + int_to_str(i), 1.3f, y + 5.4f, w - 2.6f, 0.15f, "media/menu/ui/grey.png");
    }
  }

  void BuildCredits(Gui2WindowManager *wm, Gui2View *t, float w, float h) {
    float lw = std::min(w - 2.6f, 22.0f), lh = lw * wm->GetAspectRatio() * 180.0f / 512.0f;
    UiStyle::Image(wm, t, "main_credits_logo", (w - lw) * 0.5f, 8.0f, lw, lh, "media/menu/main/title01.png");
    Centered(wm, t, "main_credits_t1", w * 0.5f, 10.0f + lh, 1.8f, Tr("Hecho por la", "Made by the"), w - 2.6f, UiStyle::MUTED);
    Centered(wm, t, "main_credits_t2", w * 0.5f, 12.6f + lh, 2.2f, Tr("comunidad", "Creadores"), w - 2.6f);
    Centered(wm, t, "main_credits_t3", w * 0.5f, 15.4f + lh, 2.2f, Tr("Creadores", "community"), w - 2.6f);
  }

  // Ser Leyenda (como "Ser una leyenda" del PES / "Carrera de jugador" del FIFA): todavía no está; la tarjeta lo dice
  void BuildLegend(Gui2WindowManager *wm, Gui2View *tile, float w, float h) {
    float x = 1.3f, y = 5.0f, iw = w - 2.6f, ih = h * 0.66f;
    UiStyle::Image(wm, tile, "main_legend_win", x, y, iw, ih, "media/menu/ui/inset.png");
    UiStyle::Image(wm, tile, "main_legend_winedge", x, y, iw, 0.35f, "media/menu/ui/gold.png");
    Gui2View *t = tile;
    Centered(wm, t, "main_legend_t1", w * 0.5f, y + ih * 0.30f, 3.4f, Tr("DEL BARRIO", "FROM THE STREETS"), iw - 2, UiStyle::GOLD);
    Centered(wm, t, "main_legend_t1b", w * 0.5f, y + ih * 0.30f + 4.0f, 3.4f, Tr("A LA GLORIA", "TO GLORY"), iw - 2, UiStyle::GOLD);
    Centered(wm, t, "main_legend_t2", w * 0.5f, y + ih * 0.30f + 9.4f, 2.0f, Tr("Creá tu jugador", "Create your player"), iw - 2, UiStyle::MUTED);
    Centered(wm, t, "main_legend_t3", w * 0.5f, y + ih * 0.30f + 12.2f, 2.0f, Tr("y hacé tu carrera", "and build your career"), iw - 2, UiStyle::MUTED);
  }

  void BuildQuit(Gui2WindowManager *wm, Gui2View *t, float w, float h) {
    UiStyle::Image(wm, t, "main_quit_mark", 1.3f, 4.2f, w - 2.6f, 0.5f, "media/menu/ui/red.png"); // la única roja: la que cierra
    Centered(wm, t, "main_quit_t1", w * 0.5f, h * 0.36f, 2.6f, Tr("¿Ya te vas?", "Leaving already?"), w - 2.6f);
    Centered(wm, t, "main_quit_t2", w * 0.5f, h * 0.36f + 4.0f, 2.0f, Tr("La carrera queda guardada.", "Your career is saved."), w - 2.6f, UiStyle::MUTED);
  }

}

MainMenuPage::MainMenuPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  // inicio a lo FC26: las opciones en fila, de izquierda a derecha, cada una con su tarjeta
  // la interfaz ocupa el centro (5:4); el fondo y los degradados van a lo ancho de toda la ventana. Un fondo por
  // opción, sacado del propio juego: estadio, túnel, jugadores, cancha, tribuna
  int cw, ch, cbpp;
  GetScene2D()->GetContextSize(cw, ch, cbpp);
  float screenW = 100.0f * cw / (ch * windowManager->GetAspectRatio()), screenX = 50 - screenW * 0.5f;
  const int bgFile[7] = { 0, 1, 2, 2, 3, 4, 5 }; // Ser Leyenda usa el de los jugadores, como Editar equipos
  for (int i = 0; i < 7; i++) {
    backgrounds.push_back(UiStyle::Image(windowManager, this, "main_bg" + int_to_str(i), screenX, 0, screenW, 100, "media/menu/backgrounds/main_" + int_to_str(bgFile[i]) + ".jpg"));
    backgrounds.back()->Hide();
  }
  UiStyle::Image(windowManager, this, "main_shade_top", screenX, 0, screenW, 26, "media/menu/ui/shade_top.png");
  UiStyle::Image(windowManager, this, "main_shade_bottom", screenX, 56, screenW, 44, "media/menu/ui/shade_bottom.png");

  float titleW = UiStyle::MOBILE ? 15 : 24, titleH = titleW * windowManager->GetAspectRatio() * 220.0f / 900.0f;
  UiStyle::Image(windowManager, this, "image_main_title", 3, 3.5f, titleW, titleH, "media/menu/main/title02.png");
  UiStyle::Text(windowManager, this, "main_section", 4, 11.8f, 2.6f, Tr("INICIO", "HOME"));
  UiStyle::Image(windowManager, this, "main_section_bar", 4.1f, 15.2f, 5, 0.5f, "media/menu/ui/gold.png");

  struct Def { const char *tagEs, *tagEn, *titleEs, *titleEn, *subEs, *subEn, *descEs, *descEn; void (*build)(Gui2WindowManager*, Gui2View*, float, float); void (MainMenuPage::*go)(); bool mobile; };
  const Def defs[] = {
    { "JUGAR", "PLAY", "Partido amistoso", "Friendly match", "Saque inicial", "Kick off", "Elegí dos equipos, el estadio y jugá un partido.", "Pick two teams and a stadium and play a match.", BuildFriendly, &MainMenuPage::GoControllerSelect, false },
    { "CARRERA", "CAREER", "Modo carrera", "Career mode", Career::SaveExists() ? "Continuar" : "Nueva carrera", Career::SaveExists() ? "Continue" : "New career", "Dirigí un club de la Liga Creadores: torneos, plantel, tácticas y entrenamiento.", "Manage a Liga Creadores club: tournaments, squad, tactics and training.", BuildCareer, &MainMenuPage::GoLeague, true },
    { "LEYENDA", "LEGEND", "Ser Leyenda", "Become a Legend", "Tu carrera como jugador", "Your career as a player", "Creá tu propio jugador y hacé tu carrera.", "Create your own player and build his career.", BuildLegend, &MainMenuPage::GoLegend, false },
    { "EQUIPOS", "TEAMS", "Editar equipos", "Edit teams", "Plantillas y jugadores", "Squads and players", "Cambiá jugadores, escudos, camisetas y formaciones.", "Change players, crests, kits and formations.", BuildEditor, &MainMenuPage::GoEditor, false },
    { "AJUSTES", "SETTINGS", "Opciones", "Settings", "Juego, video y música", "Game, video and music", "Controles, gráficos, sonido y música del menú y del partido, idioma.", "Controls, graphics, sound and music for menus and matches, language.", BuildSettings, &MainMenuPage::GoSettings, true },
    { "EXTRAS", "EXTRAS", "Créditos", "Credits", "El equipo", "The team", "Quiénes hicieron el juego.", "Who made the game.", BuildCredits, &MainMenuPage::GoCredits, false },
    { "", "", "Salir", "Quit", "Cerrar", "Close", "Cerrar el juego.", "Close the game.", BuildQuit, 0, true },
  };
  // en el celular (versión lite) solo la parte de manager: carrera, ajustes y salir
  for (int i = 0; i < (int)(sizeof(defs) / sizeof(defs[0])); i++) {
#ifdef __ANDROID__
    if (!defs[i].mobile) continue;
#endif
    shown.push_back(i);
  }
  const int count = shown.size();
  const float tabW = (92 - count * TAB_GAP) / count;
  Gui2Grid *row = new Gui2Grid(windowManager, "grid_main", 4 - TAB_GAP * 0.5f, TAB_Y - 1, 94, TAB_H + 2);
  for (int i = 0; i < count; i++) {
    const Def &d = defs[shown[i]];
    std::string tag = Tr(d.tagEs, d.tagEn);
    MainTab *tab = new MainTab(windowManager, "button_main" + int_to_str(shown[i]), tabW, TAB_H, tag.empty() ? Tr("SALIR", "QUIT") : tag);
    tabs.push_back(tab);
    descriptions.push_back(Tr(d.descEs, d.descEn));
    tab->sig_OnGainFocus.connect(boost::bind(&MainMenuPage::OnTileFocus, this, i));
    buttons.push_back(tab);
    row->AddView(tab, 0, i);

    // su tarjeta: escondida hasta que se elige la pestaña
    Gui2View *card = new Gui2View(windowManager, "main_card" + int_to_str(i), 0, CARD_Y, CARD_W, CARD_H);
    this->AddView(card);
    card->Show();
    float bx = 0.22f, by = bx * windowManager->GetAspectRatio();
    std::string n = "main_card" + int_to_str(i);
    UiStyle::Image(windowManager, card, n + "_bg", bx, by, CARD_W - 2 * bx, CARD_H - 2 * by, "media/menu/ui/tile_on.png");
    UiStyle::Image(windowManager, card, n + "_ft", 0, 0, CARD_W, by, "media/menu/ui/gold.png");
    UiStyle::Image(windowManager, card, n + "_fb", 0, CARD_H - by, CARD_W, by, "media/menu/ui/gold.png");
    UiStyle::Image(windowManager, card, n + "_fl", 0, 0, bx, CARD_H, "media/menu/ui/gold.png");
    UiStyle::Image(windowManager, card, n + "_fr", CARD_W - bx, 0, bx, CARD_H, "media/menu/ui/gold.png");
    Fit(UiStyle::Text(windowManager, card, n + "_tag", 1.3f, 1.4f, 1.9f, tag, UiStyle::GOLD), CARD_W - 2.6f);
    d.build(windowManager, card, CARD_W, CARD_H);
    Fit(UiStyle::Text(windowManager, card, n + "_title", 1.3f, CARD_H - 8.4f, 3.6f, Tr(d.titleEs, d.titleEn)), CARD_W - 2.6f);
    Fit(UiStyle::Text(windowManager, card, n + "_sub", 1.3f, CARD_H - 4.4f, 2.1f, Tr(d.subEs, d.subEn), UiStyle::MUTED), CARD_W - 2.6f);
    card->Hide();
    cards.push_back(card);
    if (d.go) tab->sig_OnClick.connect(boost::bind(d.go, this));
    else if (!IsReleaseVersion()) tab->sig_OnClick.connect(boost::bind(&MenuTask::QuitGame, GetMenuTask()));
    else tab->sig_OnClick.connect(boost::bind(&MainMenuPage::GoOutro, this));
  }
  if (!IsReleaseVersion()) {
    Gui2Button *import = new Gui2Button(windowManager, "button_main_import", 0, 0, 10, 3, "Import FM");
    import->sig_OnClick.connect(boost::bind(&MainMenuPage::GoImportDB, this));
    row->AddView(import, 0, buttons.size());
    buttons.push_back(import);
    descriptions.push_back("");
  }


  // aviso de Ser Leyenda: al elegirla aparece "Próximamente" en el centro unos segundos

  this->row = row;
  row->UpdateLayout(TAB_GAP * 0.5f, TAB_GAP * 0.5f, 1, 0);
  this->AddView(row);
  row->Show();

  // abajo: qué hace la opción elegida, los controles y el tema que suena
  description = UiStyle::Text(windowManager, this, "main_description", 4, UiStyle::MOBILE ? 87.5f : 86.5f, UiStyle::MOBILE ? 3.6f : 2.4f, "", UiStyle::WHITE);
  if (!UiStyle::MOBILE) UiStyle::Text(windowManager, this, "main_help", 4, 93.0f, 2.0f, Tr("Izquierda / derecha: elegir    Enter: entrar", "Left / right: choose    Enter: select"), UiStyle::MUTED);
  nowPlaying = UiStyle::Text(windowManager, this, "main_nowplaying", 60, 93.0f, 2.0f, "", UiStyle::GOLD);

  // selectedButtonID es el número de opción (0 jugar, 1 carrera...): se busca en qué pestaña quedó
  int selected = std::find(shown.begin(), shown.end(), pageData.properties->GetInt("selectedButtonID")) - shown.begin();
  buttons.at(selected < (int)shown.size() ? selected : 0)->SetFocus();

  this->Show();
}

void MainMenuPage::OnTileFocus(int index) {
  // la pestaña elegida se ilumina y sube un poco; su tarjeta aparece encima y sube desde la barra (Process)
  for (unsigned int i = 0; i < tabs.size(); i++) static_cast<MainTab*>(tabs[i])->SetLit((int)i == index);
  row->UpdateLayout(TAB_GAP * 0.5f, TAB_GAP * 0.5f, 1, 0);
  for (unsigned int i = 0; i < cards.size(); i++) cards[i]->Hide();
  if (index < (int)tabs.size()) {
    float x, y, gx, gy, w, h;
    tabs[index]->GetPosition(x, y);
    tabs[index]->SetPosition(x, y - 0.8f);
    row->GetPosition(gx, gy);
    tabs[index]->GetSize(w, h);
    cardX = std::min(99 - CARD_W, std::max(1.0f, gx + x + w * 0.5f - CARD_W * 0.5f));
    cards[index]->SetPosition(cardX, CARD_Y + RISE);
    cards[index]->Show();
    shownCard = index;
    riseStart = EnvironmentManager::GetInstance().GetTime_ms();
  }
  int option = index < (int)shown.size() ? shown[index] : -1;
  for (unsigned int i = 0; i < backgrounds.size(); i++) if ((int)i == option) backgrounds[i]->Show(); else backgrounds[i]->Hide();
  description->SetCaption(descriptions.at(index));
}

void MainMenuPage::Process() {
  if (shownCard >= 0 && shownCard < (int)cards.size()) { // la tarjeta sube desde la barra
    float u = std::min(1.0f, (EnvironmentManager::GetInstance().GetTime_ms() - riseStart) / RISE_MS);
    cards[shownCard]->SetPosition(cardX, CARD_Y + RISE * (1 - u) * (1 - u));
    if (u >= 1) shownCard = -1;
  }
  std::string track = Music::NowPlaying();
  if (track != shownTrack) {
    shownTrack = track;
    nowPlaying->SetCaption(track.empty() ? "" : Tr("Sonando: ", "Now playing: ") + track);
    nowPlaying->SetPosition(96 - nowPlaying->GetTextWidthPercent(), 93.0f);
  }
  Gui2Page::Process();
}

MainMenuPage::~MainMenuPage() {
}

void MainMenuPage::GoControllerSelect() {

  this->Exit();

  pageData.properties->Set("selectedButtonID", 0);
  Properties properties;
  properties.SetBool("isInGame", false);
  windowManager->GetPageFactory()->CreatePage((int)e_PageID_ControllerSelect, properties, 0);

  delete this;
}

void MainMenuPage::GoLeague() {

  this->Exit();

  pageData.properties->Set("selectedButtonID", 1);
  Properties properties;
  windowManager->GetPageFactory()->CreatePage((int)e_PageID_Career_Start, properties, 0);

  delete this;
}

void MainMenuPage::GoLegend() {
  this->Exit();
  pageData.properties->Set("selectedButtonID", 2);
  Properties properties;
  windowManager->GetPageFactory()->CreatePage((int)e_PageID_Legend_Start, properties, 0);
  delete this;
}

void MainMenuPage::GoEditor() {
  this->Exit();
  pageData.properties->Set("selectedButtonID", 3);
  Properties properties;
  windowManager->GetPageFactory()->CreatePage((int)e_PageID_Editor, properties, 0);
  delete this;
}

void MainMenuPage::GoSettings() {

  this->Exit();

  pageData.properties->Set("selectedButtonID", 4);
  Properties properties;
  windowManager->GetPageFactory()->CreatePage((int)e_PageID_Settings, properties, 0);

  delete this;
}

void MainMenuPage::GoCredits() {
  this->Exit();

  pageData.properties->Set("selectedButtonID", 5);
  Properties properties;
  windowManager->GetPageFactory()->CreatePage((int)e_PageID_Credits, properties, 0);

  delete this;
}

void MainMenuPage::GoOutro() {
  this->Exit();

  Properties properties;
  windowManager->GetPageFactory()->CreatePage((int)e_PageID_Outro, properties, 0);

  delete this;
}

bool SortClubPlayersByAverageStat(const PlayerImport &a, const PlayerImport &b) {
  if (a.averageStat < b.averageStat) return true; else return false;
  return false;
}

bool SortClubPlayersByRole(const PlayerImport &a, const PlayerImport &b) {
  float aDef = 0;
  float aAtt = 0;
  float bDef = 0;
  float bAtt = 0;
  int defPos = -1;
  int attPos = -1;
  for (unsigned int statPos = 0; statPos < a.profileStats.size(); statPos++) {
    if (a.profileStats.at(statPos).name.compare("mental_defensivepositioning") == 0) { aDef = a.profileStats.at(statPos).value; defPos = statPos; }
    if (a.profileStats.at(statPos).name.compare("mental_offensivepositioning") == 0) { aAtt = a.profileStats.at(statPos).value; attPos = statPos; }
    if (defPos != -1 && attPos != -1) break;
  }

  // statPositions are the same for each player, so use cached pos
  bDef = b.profileStats.at(defPos).value;
  bAtt = b.profileStats.at(attPos).value;

  float aRole = aAtt - aDef;
  float bRole = bAtt - bDef;

  if (aRole < bRole) return true; else return false;
  return false;
}

std::string RenameLeague(Database *namedb, const std::string &name, const std::string &srcfield) {
  std::string query = "select " + srcfield + " from leaguenames where name = \"" + name + "\" limit 1;";
  DatabaseResult *result = namedb->Query(query);
  std::string targetName;
  if (result->data.size() > 0) {
    targetName = result->data.at(0).at(0);
  } else targetName = name;
  delete result;
  return targetName;
}

std::string RenameClub(Database *namedb, const std::string &name, const std::string &srcfield) {
  std::string query = "select " + srcfield + " from clubnames where name = \"" + name + "\" limit 1;";
  DatabaseResult *result = namedb->Query(query);
  std::string targetName;
  if (result->data.size() > 0) {
    targetName = result->data.at(0).at(0);
  } else targetName = name;
  delete result;
  return targetName;
}

ClubData GetClubData(Database *namedb, const std::string &name) {
  std::string query = "select formation_xml, tactics_xml, shortname, color1, color2 from clubnames where name = \"" + name + "\" limit 1;";
  DatabaseResult *result = namedb->Query(query);
  ClubData data;
  if (result->data.size() > 0) {
    data.formation_xml = result->data.at(0).at(0);
    data.tactics_xml = result->data.at(0).at(1);
    data.shortName = result->data.at(0).at(2);
    data.color1 = result->data.at(0).at(3);
    data.color2 = result->data.at(0).at(4);
  } else {
    data.formation_xml = "";
    data.tactics_xml = "";
    data.shortName = name;
    data.shortName.erase(remove_if(data.shortName.begin(), data.shortName.end(), isspace), data.shortName.end());
    data.shortName = boost::to_upper_copy(data.shortName.substr(0, 3));
    data.color1 = "40, 40, 40";
    data.color2 = "200, 200, 200";
  }
  delete result;
  return data;
}

void GetPlayerData(Database *namedb, const std::string &firstname, const std::string &lastname, std::string &fakefirstname_ret, std::string &fakelastname_ret, int &skincolor_ret, std::string &hairstyle_ret, std::string &haircolor_ret, float &height_ret, float &weight_ret, signed int &formationorder_ret, float &baseStatOffset_ret, std::string &customProfile_ret) {

  skincolor_ret = 0;
  hairstyle_ret = "";
  haircolor_ret = "";
  height_ret = 0.0f;
  weight_ret = 0.0f;

  std::string query = "select fakefirstname, fakelastname, skincolor, hairstyle, haircolor, height, weight, formationorder, base_stat_offset, profile_xml from playernames where firstname = \"" + firstname + "\" and lastname = \"" + lastname + "\" limit 1;";
  DatabaseResult *result = namedb->Query(query);
  if (result->data.size() > 0 && atoi(result->data.at(0).at(2).c_str()) != 0) {
    fakefirstname_ret =       result->data.at(0).at(0);
    fakelastname_ret =        result->data.at(0).at(1);
    skincolor_ret =      atoi(result->data.at(0).at(2).c_str());
    hairstyle_ret =           result->data.at(0).at(3);
    haircolor_ret =           result->data.at(0).at(4);
    height_ret =         atof(result->data.at(0).at(5).c_str());
    weight_ret =         atof(result->data.at(0).at(6).c_str());
    formationorder_ret = atoi(result->data.at(0).at(7).c_str());
    baseStatOffset_ret = atof(result->data.at(0).at(8).c_str());
    customProfile_ret =       result->data.at(0).at(9);
  } else {
    fakefirstname_ret =  firstname;
    fakelastname_ret =   lastname;
    formationorder_ret = -1;
    baseStatOffset_ret = 0.0f;
    customProfile_ret =  "";
  }

  if (skincolor_ret == 0)  skincolor_ret = int(round(random(1, 4)));
  if (hairstyle_ret == "") hairstyle_ret = "short01";
  if (haircolor_ret == "") haircolor_ret = "black";
  if (height_ret == 0.0f)  height_ret    = 1.8f;
  if (weight_ret == 0.0f)  weight_ret    = 80.0f;

  delete result;
}


/* THIS CODE IMPORTS FM DATABASES, exported with some FM management tool, of which I forgot the name. maybe it's useful for somebody. */

bool MainMenuPage::GoImportDB() {

  Database *namedb = new Database();
  bool dbSuccess = namedb->Load("databases/names.sqlite");
  if (!dbSuccess) Log(e_FatalError, "MainMenuPage", "GoImportDB", "Could not open database");


  // create database

  std::string query = "begin transaction;";
  query += "drop table regions;";
  query += "drop table countries;";
  query += "drop table leagues;";
  query += "drop table teams;";
  query += "drop table players;";
  query += "drop table tournaments;";
  query += "drop table tournamentdata;";
  query += "commit;";
  DatabaseResult *result = GetDB()->Query(query);
  delete result;

  query = "vacuum;"; // *woooooshhh* http://www.sqlite.org/lang_vacuum.html
  result = GetDB()->Query(query);
  delete result;

  result = GetDB()->Query("CREATE TABLE regions(id INTEGER PRIMARY KEY AUTOINCREMENT, "
                                               "name VARCHAR(64));");
  delete result;

  result = GetDB()->Query("CREATE TABLE countries(id INTEGER PRIMARY KEY AUTOINCREMENT, "
                                                 "region_id INTEGER, "
                                                 "name VARCHAR(64));");
  delete result;

  result = GetDB()->Query("CREATE TABLE leagues(id INTEGER PRIMARY KEY AUTOINCREMENT, "
                                               "country_id INTEGER, "
                                               "name VARCHAR(64), "
                                               "logo_url VARCHAR(512));");
  delete result;

  result = GetDB()->Query("CREATE TABLE teams(id INTEGER PRIMARY KEY AUTOINCREMENT, "
                                             "league_id INTEGER, "
                                             "name VARCHAR(64), "
                                             "logo_url VARCHAR(512), "
                                             "kit_url VARCHAR(512), "
                                             "formation_xml TEXT, "
                                             "formation_factory_xml TEXT, "
                                             "tactics_xml TEXT, "
                                             "tactics_factory_xml TEXT, "
                                             "shortname VARCHAR(3), "
                                             "color1 VARCHAR(16), "
                                             "color2 VARCHAR(16));");
  delete result;

  result = GetDB()->Query("CREATE TABLE players(id INTEGER PRIMARY KEY AUTOINCREMENT, "
                                               "team_id INTEGER, "
                                               "nationalteam_id INTEGER, "
                                               "firstname VARCHAR(64), "
                                               "lastname VARCHAR(64), "
                                               "role VARCHAR(32), "
                                               "age INTEGER, "
                                               "base_stat FLOAT, "
                                               "profile_xml TEXT, "
                                               "skincolor INTEGER, "
                                               "hairstyle VARCHAR(64), "
                                               "haircolor VARCHAR(64), "
                                               "height FLOAT, "
                                               "weight FLOAT, "
                                               "formationorder INTEGER, "
                                               "nationalteamformationorder INTEGER);");
  delete result;

  result = GetDB()->Query("CREATE TABLE tournaments(id INTEGER PRIMARY KEY AUTOINCREMENT, "
                                                   "name VARCHAR(64), "
                                                   "location_type INTEGER, " // 1 = regional, 2 = national, 3 = league
                                                   "location_id INTEGER, "
                                                   "has_knockoutphase INTEGER, "
                                                   "has_groupphase INTEGER, "
                                                   "prizemoney INTEGER);");
  delete result;

  result = GetDB()->Query("CREATE TABLE tournamentdata(id INTEGER PRIMARY KEY AUTOINCREMENT, "
                                                      "tournament_id INTEGER, "
                                                      "year INTEGER, "
                                                      "xmldata TEXT);");
  delete result;

  //std::string defaultStats = "<defense>0.8</defense><bodybalance>0.8</bodybalance><acceleration>0.6</acceleration><velocity>0.6</velocity><agility>0.8</agility><reaction>1.0</reaction><ballcontrol>0.8</ballcontrol><dribblevelocity>0.6</dribblevelocity><shotpower>0.8</shotpower><passtechnique>1.0</passtechnique><tactics>1.0</tactics><condition>1.0</condition>";
  //std::string defaultFormation = "<p1><position>-1, 0</position><role>GK</role></p1><p2><position>-0.6, 0.6</position><role>LB</role></p2><p3><position>-0.7, 0.2</position><role>CB</role></p3><p4><position>-0.7, -0.2</position><role>CB</role></p4><p5><position>-0.6, -0.6</position><role>RB</role></p5><p6><position>0.0, 0.8</position><role>LM</role></p6><p7><position>0.1, 0.0</position><role>AM</role></p7><p8><position>0.0, -0.8</position><role>RM</role></p8><p9><position>0.7, 0.5</position><role>CF</role></p9><p10><position>0.8, 0.0</position><role>CF</role></p10><p11><position>0.7, -0.5</position><role>CF</role></p11>";

/* possession game, high pressure
<dribble_centermagnet>0.5</dribble_centermagnet>
<dribble_offensiveness>0.5</dribble_offensiveness>

<position_defense_depth_factor>0.3</position_defense_depth_factor>
<position_defense_microfocus_strength>0.8</position_defense_microfocus_strength>
<position_defense_midfieldfocus>0.8</position_defense_midfieldfocus>
<position_defense_sidefocus_strength>0.7</position_defense_sidefocus_strength>
<position_defense_width_factor>0.3</position_defense_width_factor>

<position_offense_depth_factor>0.6</position_offense_depth_factor>
<position_offense_microfocus_strength>0.8</position_offense_microfocus_strength>
<position_offense_midfieldfocus>0.8</position_offense_midfieldfocus>
<position_offense_sidefocus_strength>0.4</position_offense_sidefocus_strength>
<position_offense_width_factor>0.6</position_offense_width_factor>
*/

/* counter
<dribble_centermagnet>0.7</dribble_centermagnet>
<dribble_offensiveness>0.9</dribble_offensiveness>

<position_defense_depth_factor>0.3</position_defense_depth_factor>
<position_defense_microfocus_strength>0.3</position_defense_microfocus_strength>
<position_defense_midfieldfocus>0.2</position_defense_midfieldfocus>
<position_defense_sidefocus_strength>0.3</position_defense_sidefocus_strength>
<position_defense_width_factor>0.6</position_defense_width_factor>

<position_offense_depth_factor>0.9</position_offense_depth_factor>
<position_offense_microfocus_strength>0.4</position_offense_microfocus_strength>
<position_offense_midfieldfocus>0.7</position_offense_midfieldfocus>
<position_offense_sidefocus_strength>0.3</position_offense_sidefocus_strength>
<position_offense_width_factor>0.3</position_offense_width_factor>
*/

/* balanced offensive
<dribble_centermagnet>0.6</dribble_centermagnet>
<dribble_offensiveness>0.8</dribble_offensiveness>

<position_defense_depth_factor>0.6</position_defense_depth_factor>
<position_defense_microfocus_strength>0.5</position_defense_microfocus_strength>
<position_defense_midfieldfocus>0.7</position_defense_midfieldfocus>
<position_defense_sidefocus_strength>0.5</position_defense_sidefocus_strength>
<position_defense_width_factor>0.5</position_defense_width_factor>

<position_offense_depth_factor>0.6</position_offense_depth_factor>
<position_offense_microfocus_strength>0.5</position_offense_microfocus_strength>
<position_offense_midfieldfocus>0.8</position_offense_midfieldfocus>
<position_offense_sidefocus_strength>0.5</position_offense_sidefocus_strength>
<position_offense_width_factor>0.7</position_offense_width_factor>
*/

/* balanced defensive
<dribble_centermagnet>0.3</dribble_centermagnet>
<dribble_offensiveness>0.2</dribble_offensiveness>

<position_defense_depth_factor>0.4</position_defense_depth_factor>
<position_defense_microfocus_strength>0.6</position_defense_microfocus_strength>
<position_defense_midfieldfocus>0.3</position_defense_midfieldfocus>
<position_defense_sidefocus_strength>0.4</position_defense_sidefocus_strength>
<position_defense_width_factor>0.4</position_defense_width_factor>

<position_offense_depth_factor>0.6</position_offense_depth_factor>
<position_offense_microfocus_strength>0.5</position_offense_microfocus_strength>
<position_offense_midfieldfocus>0.5</position_offense_midfieldfocus>
<position_offense_sidefocus_strength>0.5</position_offense_sidefocus_strength>
<position_offense_width_factor>0.5</position_offense_width_factor>
*/


/*
<p1><position>-1.0,  0.0</position><role>GK</role></p1>
<p2><position>-0.6,  0.7</position><role>LB</role></p2>
<p3><position>-0.7,  0.2</position><role>CB</role></p3>
<p4><position>-0.7, -0.2</position><role>CB</role></p4>
<p5><position>-0.6, -0.7</position><role>RB</role></p5>
<p6><position> 0.1,  0.8</position><role>LM</role></p6>
<p7><position>-0.1,  0.0</position><role>DM</role></p7>
<p8><position> 0.1, -0.8</position><role>RM</role></p8>
<p9><position> 0.5,  0.0</position><role>AM</role></p9>
<p10><position>0.8,  0.3</position><role>CF</role></p10>
<p11><position>0.8, -0.3</position><role>CF</role></p11>
*/

  // 4-2-3-1
  std::string defaultFormation = "<p1><position>-1.0,  0.0</position><role>GK</role></p1>"

                                 "<p2><position>-0.7,  0.75</position><role>LB</role></p2>"
                                 "<p3><position>-1.0,  0.25</position><role>CB</role></p3>"
                                 "<p4><position>-1.0, -0.25</position><role>CB</role></p4>"
                                 "<p5><position>-0.7, -0.75</position><role>RB</role></p5>"

                                 "<p6><position>-0.2,  0.3</position><role>CM</role></p6>"
                                 "<p7><position>-0.2, -0.3</position><role>CM</role></p7>"

                                 "<p8><position> 0.7,  0.9</position><role>LM</role></p8>"
                                 "<p9><position> 0.2,  0.0</position><role>AM</role></p9>"
                                 "<p10><position>0.7, -0.9</position><role>RM</role></p10>"

                                 "<p11><position>1.0,  0.0</position><role>CF</role></p11>";

  //<p1><position>-1.0,  0.0</position><role>GK</role></p1><p2><position>-0.7,  0.75</position><role>LB</role></p2><p3><position>-1.0,  0.25</position><role>CB</role></p3><p4><position>-1.0, -0.25</position><role>CB</role></p4><p5><position>-0.7, -0.75</position><role>RB</role></p5><p6><position>-0.2,  0.3</position><role>CM</role></p6><p7><position>-0.2, -0.3</position><role>CM</role></p7><p8><position> 0.7,  0.9</position><role>LM</role></p8><p9><position> 0.2,  0.0</position><role>AM</role></p9><p10><position>0.7, -0.9</position><role>RM</role></p10><p11><position>1.0,  0.0</position><role>CF</role></p11>

  /*
  // 4-4-2
  std::string defaultFormation = "<p1><position>-1.0,  0.0</position><role>GK</role></p1>"

                                 "<p2><position>-0.7,  0.6</position><role>LB</role></p2>"
                                 "<p3><position>-0.8,  0.2</position><role>CB</role></p3>"
                                 "<p4><position>-0.8, -0.2</position><role>CB</role></p4>"
                                 "<p5><position>-0.7, -0.6</position><role>RB</role></p5>"

                                 "<p6><position> 0.0,  0.9</position><role>LM</role></p6>"
                                 "<p7><position>-0.3,  0.0</position><role>DM</role></p7>"
                                 "<p8><position> 0.0, -0.9</position><role>RM</role></p8>"
                                 "<p9><position> 0.3,  0.0</position><role>AM</role></p9>"

                                 "<p10><position>0.8,  0.3</position><role>CF</role></p10>"
                                 "<p11><position>0.8, -0.3</position><role>CF</role></p11>";

  //<p1><position>-1.0,  0.0</position><role>GK</role></p1><p2><position>-0.7,  0.6</position><role>LB</role></p2><p3><position>-0.8,  0.2</position><role>CB</role></p3><p4><position>-0.8, -0.2</position><role>CB</role></p4><p5><position>-0.7, -0.6</position><role>RB</role></p5><p6><position> 0.0,  0.9</position><role>LM</role></p6><p7><position>-0.3,  0.0</position><role>DM</role></p7><p8><position> 0.0, -0.9</position><role>RM</role></p8><p9><position> 0.3,  0.0</position><role>AM</role></p9><p10><position>0.8,  0.3</position><role>CF</role></p10><p11><position>0.8, -0.3</position><role>CF</role></p11>
  */

  /*
  // 4-3-3
  std::string defaultFormation = "<p1><position> -1.0,  0.0 </position><role>GK</role></p1>"

                                 "<p2><position> -0.7,  0.75</position><role>LB</role></p2>"
                                 "<p3><position> -1.0,  0.25</position><role>CB</role></p3>"
                                 "<p4><position> -1.0, -0.25</position><role>CB</role></p4>"
                                 "<p5><position> -0.7, -0.75</position><role>RB</role></p5>"

                                 "<p6><position>  0.0,  0.5 </position><role>CM</role></p6>"
                                 "<p7><position> -0.2,  0.0 </position><role>CM</role></p7>"
                                 "<p8><position>  0.0, -0.5 </position><role>CM</role></p8>"

                                 "<p9><position>  0.6,  0.75 </position><role>LM</role></p9>"
                                 "<p10><position> 1.0,  0.0 </position><role>CF</role></p10>"
                                 "<p11><position> 0.6, -0.75 </position><role>RM</role></p11>";

  //<p1><position> -1.0,  0.0 </position><role>GK</role></p1><p2><position> -0.7,  0.75</position><role>LB</role></p2><p3><position> -1.0,  0.25</position><role>CB</role></p3><p4><position> -1.0, -0.25</position><role>CB</role></p4><p5><position> -0.7, -0.75</position><role>RB</role></p5><p6><position>  0.0,  0.5 </position><role>CM</role></p6><p7><position> -0.2,  0.0 </position><role>CM</role></p7><p8><position>  0.0, -0.5 </position><role>CM</role></p8><p9><position>  0.6,  0.75 </position><role>LM</role></p9><p10><position> 1.0,  0.0 </position><role>CF</role></p10><p11><position> 0.6, -0.75 </position><role>RM</role></p11>
  */

  std::string defaultTactics = "<position_offense_depth_factor>0.5</position_offense_depth_factor>"
                               "<position_defense_depth_factor>0.5</position_defense_depth_factor>"
                               "<position_offense_width_factor>0.5</position_offense_width_factor>"
                               "<position_defense_width_factor>0.5</position_defense_width_factor>"

                               "<position_offense_midfieldfocus>0.5</position_offense_midfieldfocus>"
                               "<position_defense_midfieldfocus>0.5</position_defense_midfieldfocus>"

                               "<position_offense_sidefocus_strength>0.5</position_offense_sidefocus_strength>"
                               "<position_defense_sidefocus_strength>0.5</position_defense_sidefocus_strength>"

                               "<position_offense_microfocus_strength>0.5</position_offense_microfocus_strength>"
                               "<position_defense_microfocus_strength>0.5</position_defense_microfocus_strength>"

                               "<dribble_offensiveness>0.5</dribble_offensiveness>"
                               "<dribble_centermagnet>0.5</dribble_centermagnet>";

  InitDefaultProfiles();


  // LOAD CLUBS

  std::vector<std::string> data;
  file_to_vector("databases/fm15_clubs.csv", data);

  std::set<std::string> countries;

  std::vector<Club> clubs;

  // put these in a map with country + competition (as string) as key to get only unique elements
  std::map<std::string, CountryCompetition> uniqueCompetitions;

  int id = 1;
  for (unsigned int i = 1; i < data.size(); i++) { // (skip header)
    std::vector<std::string> tokens;
    tokenize(data.at(i), tokens, ";");

    for (unsigned int t = 0; t < tokens.size(); t++) {
      tokens.at(t).erase( std::remove(tokens.at(t).begin(), tokens.at(t).end(), '\"'), tokens.at(t).end() );
      //printf("[%s]", tokens.at(t).c_str());
    }

    Club club;
    club.id = id;
    club.name = tokens.at(0);
    club.country = tokens.at(1);
    club.competition = tokens.at(2);
    club.reputation = atoi(tokens.at(3).c_str());
    club.balance = atoi(tokens.at(5).c_str());
    club.status = tokens.at(9);

    bool addClub = false;

    /* public beta 1
    if ((club.country.compare("England") == 0 && club.competition.compare("Premier Division") == 0) ||
        (club.country.compare("Germany") == 0 && club.competition.compare("First Division") == 0) ||
        (club.country.compare("Holland") == 0 && club.competition.compare("Eredivisie") == 0) ||
        (club.country.compare("Spain")   == 0 && club.competition.compare("LIGA BBVA") == 0)) {
      addClub = true;
    }
    */

    // public beta 2
    if (club.name.compare("PSV") == 0) addClub = true;
    if (club.name.compare("Ajax") == 0) addClub = true;
    if (club.name.compare("Dortmund") == 0) addClub = true;
    if (club.name.compare("Bayern") == 0) addClub = true;
    if (club.name.compare("R. Madrid") == 0) addClub = true;
    if (club.name.compare("Barcelona") == 0) addClub = true;
    if (club.name.compare("Arsenal") == 0) addClub = true;
    if (club.name.compare("Man Utd") == 0) addClub = true;

    //printf("club: %s, rep: %i\n", club.name.c_str(), club.reputation);

    if (addClub && club.status.compare("Professional") == 0) {
      countries.insert(tokens.at(1)); // sets only support unique elements so there'll be no dupes

      CountryCompetition cc;
      cc.country = tokens.at(1);
      cc.competition = tokens.at(2);
      uniqueCompetitions.insert(std::pair<std::string, CountryCompetition>(tokens.at(1) + tokens.at(2), cc)); // dito with map indices

      clubs.push_back(club);
      id++;
    }

    //printf("\n");
  }


  // insert region(s)

  query = "begin transaction; delete from regions; delete from sqlite_sequence where name=\"regions\";";
  query += "insert into regions (name) values (\"Europe\");";
  query += "commit;";
  result = GetDB()->Query(query);
  delete result;


  // insert countries

  // map for looking up countries' db indices later
  std::map<std::string, int> countryIDs;

  query = "begin transaction; delete from countries; delete from sqlite_sequence where name=\"countries\";";
  std::set<std::string>::iterator iter = countries.begin();
  for (unsigned int i = 0; i < countries.size(); i++) {
    query += "insert into countries (id, region_id, name) values (" + int_to_str(i + 1) + ", 1, \"" + *iter + "\");";
    countryIDs.insert(std::pair<std::string, int>(*iter, i + 1));
    iter++;
  }
  query += "commit;";
  result = GetDB()->Query(query);
  delete result;


  // insert leagues

  // map for looking up competitions' db indices later
  std::map<std::string, int> competitionIDs;

  query = "begin transaction; delete from leagues; delete from sqlite_sequence where name=\"leagues\";";
  std::map<std::string, CountryCompetition>::iterator compIter = uniqueCompetitions.begin();
  id = 1;
  while (compIter != uniqueCompetitions.end()) {
    std::map<std::string, int>::iterator countryIter = countryIDs.find(compIter->second.country);
    if (countryIter != countryIDs.end()) {
      int countryID = countryIter->second;
      std::string competitionName = RenameLeague(namedb, compIter->second.competition, "faketargetname");
      std::string strippedCompetitionName = StripString(competitionName);
      std::string competitionFilename = RenameLeague(namedb, compIter->second.competition, "targetname");
      std::string strippedCompetitionFilename = StripString(competitionFilename);
      std::transform(strippedCompetitionFilename.begin(), strippedCompetitionFilename.end(), strippedCompetitionFilename.begin(), ::tolower);

      printf("adding league: orig %s - renamed %s - stripped %s\n", compIter->second.competition.c_str(), competitionName.c_str(), strippedCompetitionName.c_str());

      query += "insert into leagues (id, name, logo_url, country_id) values (" + int_to_str(id) + ", \"" + competitionName + "\", \"images_competitions/" + strippedCompetitionFilename + ".png\", " + int_to_str(countryID) + ");";
      competitionIDs.insert(std::pair<std::string, int>(compIter->second.country + compIter->second.competition, id));
      id++;
    }
    compIter++;
  }
  query += "commit;";
  result = GetDB()->Query(query);
  delete result;


  // insert clubs

  // map for looking up clubs' db indices later
  std::map<std::string, int> clubIDs;

  query = "begin transaction; delete from teams; delete from sqlite_sequence where name=\"teams\";";
  for (unsigned int i = 0; i < clubs.size(); i++) {
    int competitionID = competitionIDs.find(clubs.at(i).country + clubs.at(i).competition)->second;
    std::string competitionFilename = RenameLeague(namedb, clubs.at(i).competition, "targetname");
    std::string strippedCompetitionFilename = StripString(competitionFilename);
    std::transform(strippedCompetitionFilename.begin(), strippedCompetitionFilename.end(), strippedCompetitionFilename.begin(), ::tolower);
    std::string clubName = RenameClub(namedb, clubs.at(i).name, "faketargetname");
    std::string strippedClubName = StripString(clubName);
    std::string clubFilename = RenameClub(namedb, clubs.at(i).name, "targetname");
    std::string strippedClubFilename = StripString(clubFilename);
    std::transform(strippedClubFilename.begin(), strippedClubFilename.end(), strippedClubFilename.begin(), ::tolower);

    printf("adding team: orig %s - renamed %s - stripped %s\n", clubs.at(i).name.c_str(), clubName.c_str(), strippedClubName.c_str());

    ClubData clubData = GetClubData(namedb, clubs.at(i).name);
    if (clubData.formation_xml.compare("") == 0) clubData.formation_xml = defaultFormation;
    if (clubData.tactics_xml.compare("") == 0) clubData.tactics_xml = defaultTactics;

    //query += "insert into teams (id, league_id, name, logo_url, kit_url, formation) values (" + int_to_str(clubs.at(i).id) + ", " + int_to_str(competitionID) + ", \"" + clubs.at(i).name + "\", \"images_teams/" + strippedCompetition + "/" + strippedTeam + "_logo.png\", \"images_teams/" + strippedCompetition + "/" + strippedTeam + "_kit.png\", \"" + defaultFormation + "\");";
    query += "insert into teams (id, league_id, name, logo_url, kit_url, formation_xml, formation_factory_xml, tactics_xml, tactics_factory_xml, shortname, color1, color2) values (" + int_to_str(clubs.at(i).id) + ", " + int_to_str(competitionID) + ", \"" + clubName + "\", \"images_teams/" + strippedCompetitionFilename + "/" + strippedClubFilename + "_logo.png\", \"images_teams/" + strippedCompetitionFilename + "/" + strippedClubFilename + "\", \"" + clubData.formation_xml + "\", \"" + clubData.formation_xml + "\", \"" + clubData.tactics_xml + "\", \"" + clubData.tactics_xml + "\", \"" + clubData.shortName + "\", \"" + clubData.color1 + "\", \"" + clubData.color2 + "\");";
    clubIDs.insert(std::pair<std::string, int>(clubs.at(i).name, clubs.at(i).id));
  }
  query += "commit;";
  result = GetDB()->Query(query);
  delete result;


  // insert players

  std::vector<std::string> players;
  file_to_vector("databases/fm15_players.csv", players);

  std::vector<PlayerImport> importedPlayers;

  int playerID = 1;

  for (unsigned int i = 1; i < players.size(); i++) { // (skip header)
    std::vector<std::string> tokens;
    tokenize(players.at(i), tokens, ";");

    for (unsigned int t = 0; t < tokens.size(); t++) {
      // remove quotes
      tokens.at(t).erase( std::remove(tokens.at(t).begin(), tokens.at(t).end(), '\"'), tokens.at(t).end() );
      //printf("[%s]", tokens.at(t).c_str());
    }

    // remove commas (from value)
    tokens.at(11).erase( std::remove(tokens.at(11).begin(), tokens.at(11).end(), ','), tokens.at(11).end() );

    PlayerImport player;
    player.age = atoi(tokens.at(7).c_str());
    player.value = atoi(tokens.at(11).c_str());

    std::map<std::string, int>::iterator club = clubIDs.find(tokens.at(3));
    if (club != clubIDs.end() && player.value > 0 && player.age >= 15 && player.age <= 40) { // only add player if he's with a club that's in the database

      player.id = playerID;
      playerID++;

      std::string name = tokens.at(0);
      player.nationality = tokens.at(1);
      player.position = tokens.at(2);
      //printf("%i\n", player.value);

      // name into first/last name
      std::size_t comma = name.find_first_of(",");
      if (comma == std::string::npos) {
        player.firstName = "";
        player.lastName = name;
      } else {
        player.lastName = name.substr(0, comma);
        player.firstName = name.substr(comma + 2, name.size() - (comma + 2));
      }
      //printf("[%s][%s]\n", player.firstName.c_str(), player.lastName.c_str());

      player.clubID = club->second;


      // save age/value for making statistics
      //XX Import_AgeValueStatsAdd(player.age, player.value);

      std::vector<WeightedPosition> weightedPositions;
      GetWeightedPositions(player.position, weightedPositions);
      assert(weightedPositions.size() > 0);

      std::vector<Stat> profileStats;
      GetDefaultProfile(weightedPositions, profileStats);

      //XX float averageStat = GetAverageStatFromValue(player.age, player.value);
      player.averageStat = NormalizedClamp(atof(tokens.at(13).substr(0, 5).c_str()) * 1.0f - 10, 0, 100); // don't go full range - the hypothetical best player ever doesn't exist in real life (yet? ;))
      player.averageStartStat = NormalizedClamp(atof(tokens.at(14).substr(0, 5).c_str()) * 1.0f - 10, 0, 100);
      // youngsters are underrated in FM db
      player.averageStat *= 1.0f - curve(NormalizedClamp(abs(player.age - 18), 0, 10), 1.0f) * 0.1f;
      player.averageStartStat *= 1.0f - curve(NormalizedClamp(abs(player.age - 18), 0, 10), 1.0f) * 0.1f;

      player.profileStats = profileStats;

      clubs.at(player.clubID - 1).players.push_back(player);
      importedPlayers.push_back(player);
    }
  }

  //Import_ProcessAgeValueStats();
  //XX float averageStatAt15 = averageStatPerAge.find(15)->second;

  std::map<float, int> bestYoungPlayersMap;

  query = "begin transaction; delete from players; delete from sqlite_sequence where name=\"players\";";
  for (unsigned int i = 0; i < importedPlayers.size(); i++) {

    PlayerImport &player = importedPlayers.at(i);

    //XX float averageStatAtCurrentAge = averageStatPerAge.find(player.age)->second;
    //XX player.averageStartStat = (player.averageStat / averageStatAtCurrentAge) * averageStatAt15;
    //float averageStartStat = ((player.averageStat / averageStatAtCurrentAge * 0.7) + player.averageStat * 0.3) * averageStatAt15;
    //float averageStartStat = player.averageStat * averageStatAt15;
    //printf("stat: %f (%f), age: %i (%s)\n", player.averageStartStat, player.averageStat, player.age, player.lastName.c_str());

    /*
    // TMP HAX, this should be done 'realtime' ingame
    for (unsigned int j = 0; j < player.profileStats.size(); j++) {
      //player.profileStats.at(j).value *= player.averageStartStat;
      //player.profileStats.at(j).value = GetIndividualStat(player.profileStats.at(j).value)

      player.profileStats.at(j).value = GetIndividualStat(player.averageStat, player.profileStats.at(j).value, player.age);
    }
    */

    std::string statsString = GetProfileString(player.profileStats);

    std::string firstName;
    std::string lastName;
    // deprecated RenamePlayer(namedb, player.firstName, player.lastName, firstName, lastName);
    int skinColor;
    std::string hairStyle;
    std::string hairColor;
    float height;
    float weight;
    signed int formationOrder = -1;
    float baseStatOffset;
    std::string customProfileXML;
    GetPlayerData(namedb, player.firstName, player.lastName, firstName, lastName, skinColor, hairStyle, hairColor, height, weight, formationOrder, baseStatOffset, customProfileXML);
    if (customProfileXML.size() > 0) statsString = customProfileXML;
    player.averageStartStat = clamp(player.averageStartStat + baseStatOffset, 0.01f, 1.0f);
    player.averageStat = clamp(player.averageStat + baseStatOffset, 0.01f, 1.0f);

    bestYoungPlayersMap.insert(std::pair<float, int>(player.averageStartStat, i));

    printf("converted: %s to %s\n", player.lastName.c_str(), lastName.c_str());

    //printf("profilestring: %s\n", statsString.c_str());

    query += (std::string)("insert into players (id, firstname, lastname, team_id, role, formationorder, age, base_stat, profile_xml, skincolor, hairstyle, haircolor, height, weight, nationalteam_id, nationalteamformationorder) values ") +
             (std::string)("(" + int_to_str(player.id) + ", \"" + firstName + "\", \"" + lastName + "\", " + int_to_str(player.clubID) + ", \"" + player.position + "\", " + int_to_str(formationOrder) + ", " + int_to_str(player.age) + ", " + real_to_str(player.averageStartStat) + ", \"" + statsString + "\", " + int_to_str(skinColor) + ", \"" + hairStyle + "\", \"" + hairColor + "\", " + real_to_str(height) + ", " + real_to_str(weight) + ", -1, -1);");
  }
  query += "commit;";
  result = GetDB()->Query(query);
  delete result;

  printf("WORST YOUNGSTERS HALL OF SHAME\n");
  std::map<float, int>::iterator bestYoungPlayersIter = bestYoungPlayersMap.begin();
  for (int i = 0; i < 30; i++) {
    printf("%f (current: %f, age %i): %s\n", bestYoungPlayersIter->first, importedPlayers.at(bestYoungPlayersIter->second).averageStat, importedPlayers.at(bestYoungPlayersIter->second).age, importedPlayers.at(bestYoungPlayersIter->second).lastName.c_str());
    bestYoungPlayersIter++;
  }

  printf("BEST YOUNGSTERS HALL OF FAME\n");
  bestYoungPlayersIter = bestYoungPlayersMap.end();
  bestYoungPlayersIter--;
  for (int i = 0; i < 70; i++) {
    printf("%f (current: %f, age %i): %s\n", bestYoungPlayersIter->first, importedPlayers.at(bestYoungPlayersIter->second).averageStat, importedPlayers.at(bestYoungPlayersIter->second).age, importedPlayers.at(bestYoungPlayersIter->second).lastName.c_str());
    bestYoungPlayersIter--;
  }


  // calculate order of players per club - to get players on their right positions, and the best players in the base eleven

  query = "begin transaction;";
  for (unsigned int c = 0; c < clubs.size(); c++) {

    // first, put the best keeper on top, and other keepers away
    std::vector<PlayerImport> keepers;
    for (unsigned int p = 0; p < clubs.at(c).players.size(); p++) {
      if (clubs.at(c).players.at(p).position.compare("GK") == 0) keepers.push_back(clubs.at(c).players.at(p));
    }
    //assert(keepers.size() > 0);
    if (keepers.size() > 0) {
      //printf("Team %s DOES have keeper.\n", clubs.at(c).name.c_str());
      std::sort(keepers.rbegin(), keepers.rend(), SortClubPlayersByAverageStat);
      clubs.at(c).players.insert(clubs.at(c).players.begin(), keepers.at(0));

      // delete other keepers for now
      std::vector<PlayerImport>::iterator iter = clubs.at(c).players.begin();
      iter++; // skip keeper we just added
      while (iter != clubs.at(c).players.end()) {
        if ((*iter).position.compare("GK") == 0) {
          if ((*iter).id != keepers.at(0).id) query += (std::string)("delete from players where players.id = " + int_to_str((*iter).id) + ";");
          iter = clubs.at(c).players.erase(iter);
        } else {
          iter++;
        }
      }

    } else {

      //Log(e_Warning, "MainMenuPage", "GoImportDB", "Team " + clubs.at(c).name + " has no keeper!");
    }

    // bestestest players on top
    std::vector<PlayerImport>::reverse_iterator rend = clubs.at(c).players.rend();
    std::vector<PlayerImport>::reverse_iterator rbegin = clubs.at(c).players.rbegin();
    if (keepers.size() > 0) rend--; // keep keeper intact
    //rbegin++;
    std::sort(rbegin, rend, SortClubPlayersByAverageStat);

    // now sort first 11 by role (defenders in da back)
    std::vector<PlayerImport>::iterator iter = clubs.at(c).players.begin();
    std::vector<PlayerImport>::iterator iterEnd = clubs.at(c).players.begin();
    if (keepers.size() > 0) std::advance(iter, 1); // keep keeper intact
    std::advance(iterEnd, std::min(11, int(clubs.at(c).players.size())));
    std::sort(iter, iterEnd, SortClubPlayersByRole);

    //printf("KEEPER?: %s\n", clubs.at(c).players.begin()->lastName.c_str());

/*
    // add second keeper
    if (keepers.size() > 1) {
      iter = clubs.at(c).players.begin();
      advance(iter, 11);
      clubs.at(c).players.insert(iter, keepers.at(1));
    } // (fuck the possible 3rd keeper and on hee hee)
*/

    // only keep the best
    unsigned int keepPlayers = 18;
    if (clubs.at(c).players.size() < keepPlayers) keepPlayers = clubs.at(c).players.size();

    // sort the remaining
    if (clubs.at(c).players.size() > 11) {
      iter = clubs.at(c).players.begin();
      iterEnd = clubs.at(c).players.begin();
      std::advance(iter, 11);
      std::advance(iterEnd, keepPlayers);
      std::sort(iter, iterEnd, SortClubPlayersByRole);
    }

    for (unsigned int p = 0; p < keepPlayers; p++) {
      //printf("%i: %s\n", p, clubs.at(c).players.at(p).lastName.c_str());
      query += (std::string)("update players set formationorder = " + int_to_str(p) + " where players.id = " + int_to_str(clubs.at(c).players.at(p).id) + " and players.formationorder = -1;");

      // if not exist, add to namesdb code
      std::string firstname = clubs.at(c).players.at(p).firstName;
      std::string lastname = clubs.at(c).players.at(p).lastName;
      //std::string namequery = "insert into playernames (firstname, lastname, fakefirstname, fakelastname, formationorder) values (\"" + firstname + "\", \"" + lastname + "\", \"" + firstname + "\", \"" + lastname + "\", " + int_to_str(p) + ");";
      std::string namequery = "insert into playernames (firstname, lastname, fakefirstname, fakelastname, formationorder) select \"" + firstname + "\", \"" + lastname + "\", \"" + firstname + "\", \"" + lastname + "\", " + int_to_str(p) + " WHERE NOT EXISTS(SELECT 1 FROM playernames WHERE (firstname = \"" + firstname + "\" AND lastname = \"" + lastname + "\") OR (fakefirstname = \"" + firstname + "\" AND fakelastname = \"" + lastname + "\"));";
      printf("%s\n", namequery.c_str());
      DatabaseResult *nameresult = namedb->Query(namequery);
      delete nameresult;
    }

    // delete the rest
    for (unsigned int p = keepPlayers; p < clubs.at(c).players.size(); p++) {
      query += (std::string)("delete from players where players.id = " + int_to_str(clubs.at(c).players.at(p).id) + ";");
    }

  }
  query += "commit;";
  result = GetDB()->Query(query);
  delete result;

  delete namedb;

  return true;
}

/*XX deprecated
void MainMenuPage::Import_AgeValueStatsAdd(int age, int value) {
  std::map < int, std::vector<int> >::iterator iter = ageValues.find(age);
  if (iter == ageValues.end()) {
    std::vector<int> valueVec;
    valueVec.push_back(value);
    ageValues.insert(std::pair<int, std::vector<int> >(age, valueVec));
  } else {
    iter->second.push_back(value);
  }
}

void MainMenuPage::Import_ProcessAgeValueStats() {

  bool cachedVersion = false;

  if (cachedVersion) {

    averageStatPerAge.insert(std::pair<int, float>(15, 0.452861));
    averageStatPerAge.insert(std::pair<int, float>(16, 0.456137));
    averageStatPerAge.insert(std::pair<int, float>(17, 0.463531));
    averageStatPerAge.insert(std::pair<int, float>(18, 0.476644));
    averageStatPerAge.insert(std::pair<int, float>(19, 0.495670));
    averageStatPerAge.insert(std::pair<int, float>(20, 0.521165));
    averageStatPerAge.insert(std::pair<int, float>(21, 0.549251));
    averageStatPerAge.insert(std::pair<int, float>(22, 0.581290));
    averageStatPerAge.insert(std::pair<int, float>(23, 0.609627));
    averageStatPerAge.insert(std::pair<int, float>(24, 0.640026));
    averageStatPerAge.insert(std::pair<int, float>(25, 0.661062));
    averageStatPerAge.insert(std::pair<int, float>(26, 0.681876));
    averageStatPerAge.insert(std::pair<int, float>(27, 0.695848));
    averageStatPerAge.insert(std::pair<int, float>(28, 0.707468));
    averageStatPerAge.insert(std::pair<int, float>(29, 0.716388));
    averageStatPerAge.insert(std::pair<int, float>(30, 0.722636));
    averageStatPerAge.insert(std::pair<int, float>(31, 0.725265));
    averageStatPerAge.insert(std::pair<int, float>(32, 0.718620));
    averageStatPerAge.insert(std::pair<int, float>(33, 0.706918));
    averageStatPerAge.insert(std::pair<int, float>(34, 0.701204));
    averageStatPerAge.insert(std::pair<int, float>(35, 0.698097));
    averageStatPerAge.insert(std::pair<int, float>(36, 0.695981));
    averageStatPerAge.insert(std::pair<int, float>(37, 0.694231));
    averageStatPerAge.insert(std::pair<int, float>(38, 0.693000));
    averageStatPerAge.insert(std::pair<int, float>(39, 0.690599));
    averageStatPerAge.insert(std::pair<int, float>(40, 0.683223));

  } else {

    std::map<int, float> tempAverageStatPerAge; // needs to be smoothed later on into the non-temp version
    int lowestOverallValue = 10000000;
    int highestOverallValue = 0;
    for (int age = 15; age <= 40; age++) {
      std::map < int, std::vector<int> >::iterator iter = ageValues.find(age);
      if (iter != ageValues.end()) {
        int totalValues = 0;
        int cumulativeValue = 0;
        int lowestValue = 10000000;
        int highestValue = 0;
        std::vector<int> &values = iter->second;
        for (unsigned int i = 0; i < values.size(); i++) {
          cumulativeValue += values.at(i);
          totalValues++;
          if (values.at(i) < lowestValue) lowestValue = values.at(i);
          if (values.at(i) > highestValue) highestValue = values.at(i);
          if (values.at(i) < lowestOverallValue) lowestOverallValue = values.at(i);
          if (values.at(i) > highestOverallValue) highestOverallValue = values.at(i);
        }
        int average = int(round((float)cumulativeValue / (float)totalValues));
        std::sort(values.begin(), values.end());
        int median = values.at(clamp(values.size() / 2, 0, values.size() - 1));
        printf("age: %i, players: %i, average value: %i, median value: %i, lowest/highest: %i/%i\n", age, totalValues, average, median, lowestValue, highestValue);

        // save
        //float averageStat = GetAverageStatFromValue(age, average);
        float averageStat = GetAverageStatFromValue(age, median * 0.9 + average * 0.1);
        tempAverageStatPerAge.insert(std::pair<int, float>(age, averageStat));
      }
    }

    // average stats per age over multiple ages to smooth out the graph and to fix ages where few players are available (>~40 year old)
    averageStatPerAge = tempAverageStatPerAge;
    std::map<int, float>::iterator tmpIter = tempAverageStatPerAge.begin();
    std::map<int, float>::iterator iter = averageStatPerAge.begin();
    while (tmpIter != tempAverageStatPerAge.end()) {
      int amount = 1; // divide by how many? (for average)
      float average = tmpIter->second;
      if (tmpIter != tempAverageStatPerAge.begin()) { // add previous
        tmpIter--;
        average += tmpIter->second;
        amount++;
        tmpIter++;
      }
      if (boost::next(tmpIter) != tempAverageStatPerAge.end()) { // add next
        tmpIter++;
        average += tmpIter->second;
        amount++;
        tmpIter--;
      }

      iter->second = average / (float)amount;
      //printf("new: %f\n", iter->second);

      tmpIter++;
      iter++;
    }

    printf("overall lowest/highest value: %i/%i\n", lowestOverallValue, highestOverallValue);
    // right now: overall lowest/highest value: 10/45643480


    iter = averageStatPerAge.begin();
    while (iter != averageStatPerAge.end()) {
      //printf("average stat at age %i: %f\n", iter->first, iter->second);
      printf("averageStatPerAge.insert(std::pair<int, float>(%i, %f));\n", iter->first, iter->second);
      iter++;
    }

  } // uncached version

}
*/

// inhibit 'back' button from closing the game
void MainMenuPage::ProcessWindowingEvent(WindowingEvent *event) {
  event->Ignore();
}
