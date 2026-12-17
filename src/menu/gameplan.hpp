// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#ifndef _HPP_MENU_GAMEPLAN
#define _HPP_MENU_GAMEPLAN

#include "utils/gui2/windowmanager.hpp"

#include "utils/gui2/page.hpp"
#include "utils/gui2/widgets/root.hpp"
#include "utils/gui2/widgets/grid.hpp"
#include "utils/gui2/widgets/button.hpp"
#include "utils/gui2/widgets/slider.hpp"
#include "utils/gui2/widgets/image.hpp"

#include "widgets/gameplansubmenu.hpp"

#include "widgets/planmap.hpp"

#include "../onthepitch/match.hpp"

#include "../data/teamdata.hpp"

#include "utils/database.hpp"

using namespace blunted;

struct TacticsSlider {
  int id;
  Gui2Slider* widget;
  std::string tacticName;
};

class GamePlanPage : public Gui2Page {

  public:
    GamePlanPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~GamePlanPage();

    void OnClose();

    virtual void Deactivate();
    virtual void Reactivate();

    Vector3 GetButtonColor(int id);

    void GoLineupMenu();
    void LineupMenuOnClick(Gui2Button *button);
    void SaveLineup();

    void GoTacticsMenu();
    void TacticsMenuOnChange(Gui2Slider *slider, int id);
    void SaveTactics();

  protected:
    int teamID;

    Gui2PlanMap *map;
    Gui2Grid *grid;
    Gui2Grid *gridNav;
    Gui2Button *buttonLineup;
    Gui2Button *buttonTactics;

    TeamData *teamData;

    GamePlanSubMenu *lineupMenu;
    GamePlanSubMenu *tacticsMenu;

    std::vector<TacticsSlider> tacticsSliders;

    Database *namedb;

};

// Tácticas como en ManagerCreadores_Final: cada instrucción con sus opciones en botones; se aplican al momento.
class MatchTacticsPage : public Gui2Page {

  public:
    MatchTacticsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void Pick(int row, int option);
    void PickFormation(int index);

  protected:
    int teamID;
    std::vector< std::vector<Gui2Button*> > buttons;
    std::vector<Gui2Button*> formationButtons;
};

// Cambios como en Final: se elige quién sale (en la cancha) y después quién entra (del banco).
bool MatchSubstitute(int teamID, Player *out, Player *in); // con los candados del partido; false si no quedan cambios

// nota de cada jugador en el partido (la del panel del banco): Tick en cada fotograma; Rating de 3 a 10, goals los goles que hizo
void MatchRatingsTick(Match *match);
float MatchRating(Player *player, int *goals = 0);

class MatchSubsPage : public Gui2Page {

  public:
    MatchSubsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void PickOut(int index);
    void PickIn(int index);

  protected:
    int teamID;
    int selectedOut;
    std::vector<Player*> onPitch, bench;
    std::vector<Gui2Button*> outButtons;
    Gui2Caption *hint;
};

// Dirigir desde el banco (GamePage): vista 2D (cancha de arriba, a pantalla completa) o 3D (botones en el borde izquierdo),
// con un panel a la derecha: tácticas, formación y cambios (energía y nota de cada jugador). Flechas o stick para moverse.
bool BenchPanelShows2D(); // Match: en la vista 2D del banco no van el radar ni los recuadros de abajo

class BenchPanel : public Gui2View {

  public:
    BenchPanel(Gui2WindowManager *windowManager, Match *match, int teamID);
    virtual ~BenchPanel();
    static int BenchTeam(); // el equipo que se dirige desde el banco; -1 si alguien maneja jugadores

    virtual void Process();
    virtual void ProcessWindowingEvent(WindowingEvent *event);

    void Toggle2D();
    void ToggleMenu(); // celular: el botón de arriba a la izquierda (Acciones) despliega pausa, vista y pestañas
    void Pause();
    void OpenTab(int tab);
    void PickTactic(int row, int option);
    void PickFormation(int index);
    void PickOut(int index);
    void PickIn(int index);

  protected:
    void Layout();
    void BuildTab();
    void UpdatePitch();
    void UpdateRatings();
    Gui2Button *NewButton(const std::string &name, float x, float y, float w, float h, const std::string &text, bool content);
    Gui2Caption *NewCaption(const std::string &name, float x, float y, float h, const std::string &text, const Vector3 &color, bool content);
    Gui2Image *NewImage(const std::string &name, float x, float y, float w, float h, const std::string &file, bool content);

    Match *match;
    int teamID;
    float side; // lo que la pantalla sobra a cada lado del área 5:4 (%)
    Gui2Image *backdrop, *pitch, *ball, *panelBg;
    std::vector<Gui2Image*> dots[2];
    std::vector<Gui2Caption*> numbers[2];
    std::vector<Player*> dotPlayers[2]; // de quién es el dorsal que muestra cada punto
    Gui2Button *viewButton, *tabButtons[3], *menuButton, *pauseButton;
    bool menuOpen;
    int buttonsShown; // qué se ve ahora (para no rehacerlo en cada cuadro): -1 recalcular
    std::vector<Gui2View*> content;    // lo de la pestaña abierta: se borra y se rehace
    std::vector<Gui2Button*> navigable; // todo lo que se puede elegir con flechas / stick
    std::vector< std::vector<Gui2Button*> > tacticButtons;
    std::vector<Gui2Button*> formationButtons, outButtons;
    std::vector<Gui2Image*> energyBars;
    std::vector<int> energyTier; // color que tiene cargado cada barra
    std::vector<Gui2Caption*> ratingCaptions;
    std::vector<Player*> onPitch, bench;
    Gui2Caption *hint;
    int selectedOut;
    bool rebuild;
    unsigned int lastMove_ms, lastRefresh_ms;
};

#endif
