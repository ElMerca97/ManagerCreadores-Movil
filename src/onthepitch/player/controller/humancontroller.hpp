// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#ifndef _HPP_FOOTBALL_ONTHEPITCH_HUMANCONTROLLER
#define _HPP_FOOTBALL_ONTHEPITCH_HUMANCONTROLLER

#include "playercontroller.hpp"

#include "../../../hid/ihidevice.hpp"

class Player;

class HumanController : public PlayerController {

  public:
    HumanController(Match *match, IHIDevice *hid);
    virtual ~HumanController();

    virtual void SetPlayer(PlayerBase *player);

    virtual void RequestCommand(PlayerCommandQueue &commandQueue);
    virtual void Process();
    virtual Vector3 GetDirection();
    virtual float GetFloatVelocity();

    virtual int GetReactionTime_ms();

    IHIDevice *GetHIDevice() { return hid; }

    int GetActionMode() { return actionMode; }
    float GetCharge() const { return actionMode == 2 ? clamp((gauge_ms - 60) / 940.0f, 0.0f, 1.0f) : 0.0f; } // barra de potencia del HUD

    virtual void Reset();

  protected:

    void _GetHidInput(Vector3 &rawInputDirection, float &rawInputVelocityFloat);

    IHIDevice *hid;

    // set when a contextual button (example: pass/defend button) is pressed
    // once this is set and the button stays pressed, it stays the same
    // 0: undefined, 1: off-the-ball button active, 2: on-the-ball button active/action queued
    int actionMode;

    e_ButtonFunction actionButton;
    int actionBufferTime_ms;
    int gauge_ms;

    // amague (D y después S mientras se carga el tiro, como el FC): unos cuadros pide la anim de amague (specialvar1 51)
    unsigned long fakeUntil_ms;
    int fakeSide;

    // ruleta (Habilidad + flechas en giro: abajo, derecha, arriba, izquierda): cuarto de vuelta actual, pasos seguidos en el
    // mismo sentido y hasta cuándo se pide la anim de ruleta (specialvar1 52)
    int spinSector, spinSteps, spinSign, spinSide;
    int spinVar; // qué skill se pide: 52 ruleta, 53 bicicleta, 54 elástica, 55 croqueta (Habilidad + Regate / Pase corto / Pase alto)
    unsigned long spinLast_ms, spinUntil_ms;
    bool spinViewKey; // R (teclado) / Back (mando) apretada: modo efecto del tiro libre (aim.cpp)
    bool heldSkill, heldSprint, heldSwitch, heldDribble; // modificadores apretados en algún momento de la carga (no hace falta soltarlos después del botón)

    // stuff to keep track of analog stick (or keys even) so that we can use a direction once it's been pointed in for a while, instead of directly
    Vector3 previousDirection;
    Vector3 steadyDirection;
    int lastSteadyDirectionSnapshotTime_ms;

};

#endif
