// Estilo común de los menús, tomando como referencia el FIFA: paneles oscuros, títulos dorados con una barrita debajo,
// textos de ayuda atenuados y barras de valoración (verde / dorado / rojo según el valor).
#ifndef _HPP_MENU_UISTYLE
#define _HPP_MENU_UISTYLE

#include "utils/gui2/windowmanager.hpp"
#include "utils/gui2/widgets/caption.hpp"
#include "utils/gui2/widgets/image.hpp"

namespace UiStyle {

  const blunted::Vector3 GOLD(212, 167, 58), MUTED(154, 161, 174), WHITE(244, 245, 247);

  // celular: la pantalla entera (apaisada y ancha) con letra y botones grandes para tocar
#ifdef __ANDROID__
  const bool MOBILE = true;
#else
  const bool MOBILE = false;
#endif

  blunted::Gui2Image *Image(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, float x, float y, float w, float h, const std::string &file);
  blunted::Gui2Image *Panel(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, float x, float y, float w, float h);
  blunted::Gui2Caption *Text(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, float x, float y, float h, const std::string &text, const blunted::Vector3 &color = WHITE);
  blunted::Gui2Caption *Title(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, float x, float y, const std::string &text);

  // etiqueta, barra y número (0-99); Set la actualiza
  struct Rating {
    blunted::Gui2Image *fill[3];
    blunted::Gui2Caption *value;
    float w, h;
    void Set(int v);
  };
  Rating RatingBar(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, float x, float y, float w, float h, const std::string &label);

}

#endif
