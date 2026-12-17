// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "cameramenu.hpp"
#include "../lang.hpp"

#include "../main.hpp"

#include "utils/gui2/widgets/caption.hpp"
#include "utils/gui2/widgets/choice.hpp"
#include "managers/usereventmanager.hpp"
#include "uistyle.hpp"

#include <cmath>

float CameraZoom(); // onthepitch/match.cpp
void SetCameraZoom(float zoom);
float CameraCustomHeight();
void SetCameraCustomHeight(float meters);

using namespace blunted;

namespace {
  // pulsa por el usuario la tecla F1..F10 de esa cámara: la lee Match::UpdateIngameCamera, que corre aun en pausa
  void PickCamera(int mode) {
    UserEventManager::GetInstance().SetKeyboardState(SDLK_F1 + mode, true);
  }

  const int CUSTOM = 10; // la Personalizada (F11), la última de Match::UpdateIngameCamera
  const int ZOOMS[] = { 75, 100, 125, 150, 200, 250, 300, 400, 500 }; // %; camZoom = 100 / %
  const int HEIGHTS[] = { 5, 10, 15, 20, 25, 30, 40, 50, 60 };        // metros

  void OnZoom(Gui2Choice *c) { SetCameraZoom(100.0f / ZOOMS[c->GetIndex()]); }
  // cambiar la altura elige la personalizada: es la única que la usa
  void OnHeight(Gui2Choice *c) { SetCameraCustomHeight((float)HEIGHTS[c->GetIndex()]); PickCamera(CUSTOM); }

  template <size_t N> int Nearest(const int (&values)[N], float v) {
    int best = 0;
    for (size_t i = 1; i < N; i++) if (std::fabs(values[i] - v) < std::fabs(values[best] - v)) best = i;
    return best;
  }
}

// Las cámaras FC y PES y la personalizada, una por botón (las mismas que F1..F11 durante el partido); abajo el zoom (todas)
// y la altura (la personalizada). Celular: dos columnas de botones grandes, sin las teclas.
CameraPage::CameraPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  sliderZoom = sliderHeight = sliderFOV = sliderAngleFactor = 0;

  const bool m = UiStyle::MOBILE;
  Gui2Caption *title = new Gui2Caption(windowManager, "caption_camera", m ? 19 : 30, m ? 4 : 12, 40, m ? 6 : 4, Tr("Cámara", "Camera"));
  this->AddView(title);
  title->Show();

  const char *names[11][2] = { { "FC Tele retransmisión", "FC Tele Broadcast" }, { "FC Cooperativa", "FC Co-op" }, { "FC Dinámica", "FC Dynamic" },
                               { "FC De fondo a fondo", "FC End to End" }, { "FC Pro (jugador)", "FC Pro" },
                               { "PES Ancha", "PES Wide" }, { "PES Larga", "PES Long" }, { "PES Dinámica ancha", "PES Dynamic Wide" },
                               { "PES Vista de aficionado", "PES Fan View" }, { "PES TV en directo", "PES Live Broadcast" },
                               { "Personalizada", "Custom" } };
  const float bw = m ? 30 : 40, bh = m ? 7 : 3.6f;
  Gui2Grid *grid = new Gui2Grid(windowManager, "camgrid", m ? 19 : 30, m ? 12 : 17, m ? 62 : 40, m ? 80 : 66);
  Gui2Button *first = 0;
  std::vector<Gui2Button*> buttons;
  for (int i = 0; i < 11; i++) {
    Gui2Button *button = new Gui2Button(windowManager, "button_cam" + int_to_str(i), 0, 0, bw, bh, (m ? "" : "F" + int_to_str(i + 1) + "   ") + Tr(names[i][0], names[i][1]));
    button->sig_OnClick.connect(boost::bind(&PickCamera, i));
    if (m) grid->AddView(button, i % 6, i / 6); else grid->AddView(button, i, 0);
    buttons.push_back(button);
    if (!first) first = button;
  }
  Gui2Choice *zoom = new Gui2Choice(windowManager, "camera_zoom", 0, 0, bw, m ? 7 : 3.6f, "Zoom");
  for (int z : ZOOMS) zoom->AddOption(int_to_str(z) + "%");
  zoom->SetIndex(Nearest(ZOOMS, 100.0f / CameraZoom()));
  zoom->sig_OnChange.connect(boost::bind(&OnZoom, _1));
  Gui2Choice *height = new Gui2Choice(windowManager, "camera_height", 0, 0, bw, m ? 7 : 3.6f, Tr("Altura", "Height"));
  for (int h : HEIGHTS) height->AddOption(int_to_str(h) + " m");
  height->SetIndex(Nearest(HEIGHTS, CameraCustomHeight()));
  height->sig_OnChange.connect(boost::bind(&OnHeight, _1));
  if (m) { grid->AddView(zoom, 6, 0); grid->AddView(height, 6, 1); } else { grid->AddView(zoom, 11, 0); grid->AddView(height, 12, 0); }
  grid->UpdateLayout(m ? 1.0f : 0.5f);
  this->AddView(grid);
  grid->Show();
  if (m) for (Gui2Button *b : buttons) b->SetTextSize(3.6f);

  Gui2Caption *hint = new Gui2Caption(windowManager, "caption_camera_hint", 0, 90, 80, 2.5, Tr("+ / -  o rueda: zoom   ·   Retroceso: restablecer   ·   C: siguiente (desde el banco)", "+ / -  or wheel: zoom   ·   Backspace: reset   ·   C: next (from the bench)"));
  hint->SetColor(Vector3(154, 161, 174));
  hint->SetPosition(50 - hint->GetTextWidthPercent() * 0.5f, 90);
  this->AddView(hint);
  if (!m) hint->Show(); // celular: no hay teclas

  first->SetFocus();

  this->Show();
}

CameraPage::~CameraPage() {
}

void CameraPage::OnClose() {
}

void CameraPage::UpdateCamera() {
}
