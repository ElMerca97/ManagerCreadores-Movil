// Pantallas del modo carrera (ver career.hpp).
#ifndef _HPP_MENU_CAREERPAGES
#define _HPP_MENU_CAREERPAGES

#include "utils/gui2/windowmanager.hpp"
#include "utils/gui2/page.hpp"
#include "utils/gui2/widgets/button.hpp"
#include "utils/gui2/widgets/caption.hpp"
#include "utils/gui2/widgets/grid.hpp"
#include "utils/gui2/widgets/iconselector.hpp"
#include "utils/gui2/widgets/choice.hpp"
#include "career.hpp"
#include "widgets/playercard.hpp"

using namespace blunted;

class CareerStartPage : public Gui2Page {
  public:
    CareerStartPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void GoContinue();
    void GoNew();
};

class CareerNewPage : public Gui2Page {
  public:
    CareerNewPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void GoStart();
  protected:
    Gui2IconSelector *selector;
    Gui2Choice *format;
};

class CareerPage : public Gui2Page {
  public:
    CareerPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void Play(bool control);
    void Simulate();
    void NewSeason();
    void GoMainMenu();
    virtual void ProcessWindowingEvent(WindowingEvent *event);
};

// tabla de posiciones completa (también la usa Ser Leyenda); highlightTeam sale resaltado
void CareerTableGrid(Gui2WindowManager *wm, Gui2Page *page, const std::string &name, float x, float y, float w, const std::vector<Career::TableRow> &table, int highlightTeam);

// torneos: izquierda/derecha pasan de una tabla (o cuadro de la Copa, o goleadores) a otra
class CareerTablePage : public Gui2Page {
  public:
    CareerTablePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual void ProcessWindowingEvent(WindowingEvent *event);
    void Go(int newView); // celular: las pestañas de arriba
    static int view;
};

class CareerTrophiesPage : public Gui2Page {
  public:
    CareerTrophiesPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
};

class CareerStatsPage : public Gui2Page {
  public:
    CareerStatsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
};

// la cancha del club: la etapa actual, la siguiente y lo que falta para mejorarla
class CareerStadiumPage : public Gui2Page {
  public:
    CareerStadiumPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void Upgrade();
    void Tour();
};

class CareerSquadPage : public Gui2Page {
  public:
    CareerSquadPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void OnClick(Gui2Button *button);
    void OnFormation(int index);
    void OnStyle(int index);
    virtual void ProcessWindowingEvent(WindowingEvent *event); // flechas: al botón o carta más cercana en esa dirección
  protected:
    std::vector<Career::SquadPlayer> squad;
    std::vector<PlayerCard*> cards;
    std::vector<Gui2Button*> nav, styleButtons;
    int selected = -1;
};

class CareerTrainingPage : public Gui2Page {
  public:
    CareerTrainingPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void OnDrill(int kind);
};

// partido de la carrera (o entrenamiento): el teclado maneja al club del usuario si control
void StartCareerMatch(Gui2WindowManager *windowManager, Gui2Page *page, int home, int away, bool control);

#endif
