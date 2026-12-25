// written by bastiaan konings schuiling 2008 - 2014
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "iconselector.hpp"
#include "button.hpp"

#include <algorithm>

#include "../windowmanager.hpp"

#include "SDL2/SDL2_rotozoom.h"

namespace blunted {

  Gui2IconSelector::Gui2IconSelector(Gui2WindowManager *windowManager, const std::string &name, float x_percent, float y_percent, float width_percent, float height_percent, const std::string &caption) : Gui2View(windowManager, name, x_percent, y_percent, width_percent, height_percent), caption(caption) {

    isSelectable = true;

    int x, y, w, h;
    windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);
    image = windowManager->CreateImage2D(name + "bg", w, h, true);

    // letra y escudos según el alto del selector (con 30, como en PC: letra 2.5 y escudos de 10)
    const float t = height_percent / 12.0f;
    Gui2Caption *captionView = new Gui2Caption(windowManager, name + "caption", 1, 0.3, width_percent, t, caption);
    this->AddView(captionView);
    captionView->Show();
    selectedCaption = new Gui2Caption(windowManager, name + "selectedcaption", 1, height_percent * 0.83, width_percent, t, "empty");
    this->AddView(selectedCaption);
    selectedCaption->Show();

    selectedEntry = 0;
    visibleSelectedEntry = 0.0;

    fadeOutTime_ms = 200;
    fadeOut_ms = fadeOutTime_ms;

    Redraw();
  }

  Gui2IconSelector::~Gui2IconSelector() {
  }

  void Gui2IconSelector::GetImages(std::vector < boost::intrusive_ptr<Image2D> > &target) {
    target.push_back(image);
    Gui2View::GetImages(target);
  }

  void Gui2IconSelector::Process() {
    //printf("processing %s\n", GetName().c_str());

    float scrollSpeedFactor = 0.5f;

    bool redraw = false;

    if (fadeOut_ms <= fadeOutTime_ms) {
      fadeOut_ms += windowManager->GetTimeStep_ms();
      if (!IsFocussed()) {// && fadeOut_ms <= fadeOutTime_ms) { // cool fadeout effect!
        redraw = true;
      }
    }

    if (visibleSelectedEntry != (float)selectedEntry) redraw = true;
    if (fabs(visibleSelectedEntry - (float)selectedEntry) <= 0.08f * scrollSpeedFactor) {
      visibleSelectedEntry = (float)selectedEntry;
    } else {
      if (visibleSelectedEntry > (float)selectedEntry) visibleSelectedEntry -= 0.08f * scrollSpeedFactor;
      else if (visibleSelectedEntry < (float)selectedEntry) visibleSelectedEntry += 0.08f * scrollSpeedFactor;
    }

    if (redraw) Redraw();

    Gui2View::Process();
  }

  void Gui2IconSelector::Redraw() {

    //printf("redrawing %s\n", GetName().c_str());
    int alpha = 0;
    if (IsFocussed()) {
      alpha = 200;
    } else {
      alpha = int(floor(200 - (clamp(fadeOut_ms, 0, fadeOutTime_ms) / (float)fadeOutTime_ms * 150)));
    }

    int x, y, w, h;
    windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);
    DrawMenuTile(image, w, h, alpha / 200.0f, windowManager->GetStyle()->GetColor(e_DecorationType_Bright2)); // estilo del inicio
    image->OnChange();

    // calculate sizes and positions for each entry
    for (int i = 0; i < (signed int)entries.size(); i++) {
      float position = i - visibleSelectedEntry;
      float xpos = width_percent * 0.5;
      if (position > 0.5 * -pi && position < 0.5 * pi) {
        float size = fabs(cos(position));
        float width = 8.0 * size;
        float height = 10.0 * size;
        xpos += sin(position) * width_percent * 0.4;
        // only resize internals, for speed (no texture recreate)
        float iw, ih; // el escudo ya tiene su tamaño (LoadLogo): centrado
        entries.at(i).icon->GetSize(iw, ih);
        entries.at(i).icon->SetPosition(xpos - iw * 0.5, (height_percent / 12.0f + 0.3f + height_percent * 0.83f) * 0.5f - ih * 0.5);
        entries.at(i).icon->SetZoom(size, size);
      } else {
        entries.at(i).icon->SetPosition(100, 100);
      }
    }

    if (entries.size() != 0) {
      if (selectedCaption->GetCaption() != entries.at(selectedEntry).caption) {
        selectedCaption->SetCaption(entries.at(selectedEntry).caption);
      }
    } else selectedCaption->SetCaption("None selected");
  }

  void Gui2IconSelector::ClearEntries() {
    for (int i = 0; i < (signed int)entries.size(); i++) {
      entries.at(i).icon->Exit();
      delete entries.at(i).icon;
    }

    entries.clear();

    selectedEntry = 0;
    visibleSelectedEntry = 0.0;

    Redraw();
  }

  void Gui2IconSelector::AddEntry(const std::string &id, const std::string &caption, const std::string &imageFile) {
    Gui2IconSelectorEntry entry;
    entry.caption = caption;
    entry.id = id;
    const float base = height_percent / 3.0f;
    entry.icon = new Gui2Image(windowManager, name + "_entry_" + id, 0, 0, base * 0.8f, base);
    // un 25% más grande, salvo que no quepa entre el título (arriba) y el nombre (abajo)
    entry.icon->LoadLogo(imageFile, std::min(1.25f, (height_percent * 0.83f - height_percent / 12.0f - 0.3f) / base));
    AddView(entry.icon);
    entry.icon->Show();
    entries.push_back(entry);

    Redraw();
  }

  void Gui2IconSelector::ProcessWindowingEvent(WindowingEvent *event) {
    event->Ignore();

    if (visibleSelectedEntry == (float)selectedEntry) {
      Vector3 direction = event->GetDirection();
      int xoffset = 0;
      if (direction.coords[0] < -0.75) xoffset = -1;
      if (direction.coords[0] > 0.75) xoffset = 1;
      if (xoffset != 0) event->Accept();

      int prevSelectedEntry = selectedEntry;
      selectedEntry += xoffset;
      // da la vuelta (son muchos equipos): salta a la otra punta sin recorrer todos los escudos
      if (selectedEntry > (signed int)entries.size() - 1) SelectEntry(0);
      if (selectedEntry < 0) entries.empty() ? (void)(selectedEntry = 0) : SelectEntry((signed int)entries.size() - 1);
      if (selectedEntry != prevSelectedEntry) sig_OnChange();
    }

    if (event->IsActivate()) {
      sig_OnClick();
      event->Accept();
    }
  }

  void Gui2IconSelector::OnGainFocus() {
    Redraw();
  }

  void Gui2IconSelector::OnLoseFocus() {
    fadeOut_ms = 0;
  }

}
