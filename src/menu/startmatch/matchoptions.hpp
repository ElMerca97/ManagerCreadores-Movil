// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#ifndef _HPP_MENU_MATCHOPTIONS
#define _HPP_MENU_MATCHOPTIONS

#include "utils/gui2/windowmanager.hpp"

#include "utils/gui2/widgets/menu.hpp"
#include "utils/gui2/widgets/root.hpp"
#include "utils/gui2/widgets/grid.hpp"
#include "utils/gui2/widgets/button.hpp"
#include "utils/gui2/widgets/image.hpp"
#include "utils/gui2/widgets/choice.hpp"
#include "utils/gui2/widgets/iconselector.hpp"

using namespace blunted;

void AvoidKitClash(); // con los equipos ya elegidos: si la visita se confunde con el local, sale con la que más se distinga

class MatchOptionsPage : public Gui2Page {

  public:
    MatchOptionsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~MatchOptionsPage();

    void GoLoadingMatchPage();

    Gui2Button *buttonStart;

    void UpdateKits();

  protected:
    Gui2Choice *formatChoice, *difficultyChoice, *durationChoice, *stadiumChoice;
    Gui2Choice *kitChoice[2] = { 0, 0 };
    Gui2Image *kitImage[2][2] = { { 0, 0 }, { 0, 0 } }; // [lado][camiseta 1 o 2]

};

#endif
