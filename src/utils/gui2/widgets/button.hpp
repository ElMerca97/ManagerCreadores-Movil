// written by bastiaan konings schuiling 2008 - 2014
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#ifndef _HPP_GUI2_VIEW_BUTTON
#define _HPP_GUI2_VIEW_BUTTON

#include "SDL2/SDL_ttf.h"

#include "../view.hpp"

#include "scene/objects/image2d.hpp"

#include "caption.hpp"

#include "../windowmanager.hpp"

namespace blunted {

  // fondo de los controles con el estilo del inicio (pestañas de menu/mainmenu.cpp, media/menu/ui/tile*.png): azul
  // oscuro en degradé; elegido (lit 1) más claro y con borde dorado; toggled, con tinte dorado
  void DrawMenuTile(boost::intrusive_ptr<Image2D> image, int w, int h, float lit, const Vector3 &gold, bool toggled = false);

  class Gui2Button : public Gui2View {

    public:
      Gui2Button(Gui2WindowManager *windowManager, const std::string &name, float x_percent, float y_percent, float width_percent, float height_percent, const std::string &caption);
      virtual ~Gui2Button();

      virtual void GetImages(std::vector < boost::intrusive_ptr<Image2D> > &target);
      virtual Gui2Caption *GetCaptionWidget() { return captionView; }
      virtual std::string GetCaption() { return captionView->GetCaption(); }
      virtual void SetCaption(const std::string &caption) { captionView->SetCaption(caption); }
      virtual void SetSize(float w, float h) { Gui2View::SetSize(w, h); captionView->SetMaxWidth(w - 2.4f); }
      // texto de alto h centrado en el botón (los botones grandes del celular): si no, la letra ocupa todo el alto
      void SetTextSize(float h) {
        float room = width_percent - 1.6f;
        captionView->SetSize(width_percent, h);
        captionView->Redraw();
        float tw = captionView->GetTextWidthPercent();
        if (tw > room) { h *= room / tw; captionView->SetSize(width_percent, h); captionView->Redraw(); tw = captionView->GetTextWidthPercent(); } // si no entra, más chica
        captionView->SetPosition(std::max(0.6f, (width_percent - tw) * 0.5f), (height_percent - h) * 0.5f);
      }

      virtual void Process();

      void SetColor(const Vector3 &color);
      virtual void Redraw();

      virtual void SetToggleable(bool toggleable) { this->toggleable = toggleable; }
      virtual bool IsToggled() { return this->toggled; }
      virtual void SetToggled(bool onOff) { this->toggled = onOff; Redraw(); }
      virtual void SetActive(bool onOff) { this->active = onOff; if (onOff) SetColor(windowManager->GetStyle()->GetColor(e_DecorationType_Bright1)); else SetColor(windowManager->GetStyle()->GetColor(e_DecorationType_Dark2)); Redraw(); }

      virtual void ProcessWindowingEvent(WindowingEvent *event);

      virtual void OnGainFocus();
      virtual void OnLoseFocus();

      boost::signals2::signal<void(Gui2Button*)> sig_OnClick;
      boost::signals2::signal<void(Gui2Button*)> sig_OnGainFocus;
      boost::signals2::signal<void(Gui2Button*)> sig_OnLoseFocus;

    protected:
      Gui2Caption *captionView;

      boost::intrusive_ptr<Image2D> image;

      int fadeOut_ms;
      int fadeOutTime_ms;

      bool toggleable;
      bool toggled;
      bool active;

      Vector3 color;

  };

}

#endif
