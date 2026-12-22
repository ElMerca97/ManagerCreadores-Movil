// Copyright 2019 Google LLC & Bastiaan Konings
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

// written by bastiaan konings schuiling 2008 - 2014
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "guitask.hpp"

#include "managers/usereventmanager.hpp"
#include "managers/environmentmanager.hpp"
#include "widgets/button.hpp"
#include "widgets/editline.hpp"
#include "base/log.hpp"
#include "base/utils.hpp"

namespace blunted {

  Gui2Task::Gui2Task(boost::shared_ptr<Scene2D> scene2D, float aspectRatio, float margin) : scene2D(scene2D) {
    windowManager = new Gui2WindowManager(scene2D, aspectRatio, margin);
    for (int j = 0; j < _JOYSTICK_MAX; j++) {
      for (int i = 0; i < _JOYSTICK_MAXBUTTONS; i++) {
        prevButtonState[j][i] = false;
      }
    }
    for (int j = 0; j < _JOYSTICK_MAX; j++) {
      for (int i = 0; i < _JOYSTICK_MAXAXES; i++) {
        prevAxisState[j][i] = false;
      }
    }

    joyButtonActivate = 0; // A / cruz (mandos reconocidos: managers/usereventmanager.cpp)
    joyButtonEscape = 1;   // B / círculo
    activeJoystick = 0;

    keyboard = true;
  }

  Gui2Task::~Gui2Task() {
    windowManager->Exit();
    delete windowManager;
  }

  void Gui2Task::GetPhase() {
  }

  void Gui2Task::ProcessPhase() {
    windowManager->GetRoot()->SetRecursiveZPriority(0); // todo: this can probably be optimized (like, doing it every frame seems redundant?)
    //windowManager->GetRoot()->PrintTree(0);
    ProcessEvents();
    windowManager->Process();
  }

  void Gui2Task::PutPhase() {
  }

  // el widget elegible más al frente bajo el punto (porcentajes del área del menú)
  static Gui2View *HitView(Gui2View *view, float px, float py) {
    if (!view->IsVisible()) return 0;
    std::vector<Gui2View*> children = view->GetChildren();
    for (int i = (int)children.size() - 1; i >= 0; i--) if (Gui2View *hit = HitView(children[i], px, py)) return hit;
    if (!view->IsSelectable()) return 0;
    float x, y, w, h;
    view->GetDerivedPosition(x, y);
    view->GetSize(w, h);
    return (px >= x && px <= x + w && py >= y && py <= y + h) ? view : 0;
  }

  // pantalla táctil: tocar un botón lo elige y lo activa (Enter); en los selectores (equipo, opciones) tocar el borde
  // izquierdo o derecho cambia el valor como las flechas
  static void Tap(Gui2WindowManager *windowManager, int tx, int ty) {
    int x0, y0, w0, h0;
    windowManager->GetCoordinates(0, 0, 100, 100, x0, y0, w0, h0);
    if (w0 <= 0 || h0 <= 0) return;
    float px = (tx - x0) * 100.0f / w0, py = (ty - y0) * 100.0f / h0;
    Gui2View *hit = HitView(windowManager->GetRoot(), px, py);
    Log(e_Notice, "Gui2Task", "Tap", "toque " + real_to_str(px) + "% " + real_to_str(py) + "% -> " + (hit ? hit->GetName() : std::string("nada")));
    if (!hit) { UserEventManager::GetInstance().PressKey(SDLK_SPACE); return; } // en lo vacío: Espacio (pasa la portada y la presentación del partido; en el resto no hace nada)
    if (windowManager->GetFocus() != hit) hit->SetFocus();
    if (dynamic_cast<Gui2EditLine*>(hit)) { SDL_StartTextInput(); return; } // campo de texto: abre el teclado
    SDL_Keycode key = SDLK_RETURN;
    if (!dynamic_cast<Gui2Button*>(hit)) {
      float x, y, w, h;
      hit->GetDerivedPosition(x, y);
      hit->GetSize(w, h);
      if (px < x + w * 0.3f) key = SDLK_LEFT; else if (px > x + w * 0.7f) key = SDLK_RIGHT;
    }
    UserEventManager::GetInstance().PressKey(key);
  }

  void Gui2Task::ProcessEvents() {
    int tapX, tapY;
    if (UserEventManager::GetInstance().TakeTap(tapX, tapY)) Tap(windowManager, tapX, tapY);

    // todo: stop making objects every process(); this is terribly inefficient. find out if they are needed in the first place.

    // sin foco (cambio de página) igual se anotan las teclas: si no, la que cambió de página contaba como nueva en la siguiente
    if (!windowManager->GetFocus()) { prevKeyState = UserEventManager::GetInstance().GetKeyboardState(); return; }
#ifdef __ANDROID__
    std::string typed = UserEventManager::GetInstance().TakeTyped();
    if (Gui2EditLine *edit = dynamic_cast<Gui2EditLine*>(windowManager->GetFocus())) if (!typed.empty()) edit->TypeText(typed);
#endif
    Gui2View *currentFocus = windowManager->GetFocus();

    // some buttons need to be sent through a windowing event (escape, enter, directional controls)
    // if a view accepts a keyboard/joystick event, don't send windowing event => *disabled, now uses focus check
    bool needsWindowingEvent = false;
    WindowingEvent *wEvent = new WindowingEvent();


    // keyboard events

    KeyboardEvent *event = new KeyboardEvent();
    bool needsKeyboardEvent = false;

    auto currentKeyState = UserEventManager::GetInstance().GetKeyboardState();

    for (auto keyState : currentKeyState) {
      auto pressedKey = keyState.first;

      // continuous
      event->SetKeyContinuous(pressedKey);
      //printf("key %i pressed\n", pressedKey);

      needsKeyboardEvent = true;

      // only when pressed first time
      if (prevKeyState.count(pressedKey) == 0) {
        event->SetKeyOnce(pressedKey);

        if (keyboard) {
          if (pressedKey == SDLK_RETURN) {
            wEvent->SetActivate();
            needsWindowingEvent = true;
          }
          else if (pressedKey == SDLK_ESCAPE) {
            wEvent->SetEscape();
            needsWindowingEvent = true;
          }
        }
      }

      // when pressed first time, or when held for longer than some threshold
      if (prevKeyState.count(pressedKey) == 0 || UserEventManager::GetInstance().GetLastKeyPressDiff_ms(pressedKey) > 250) {
        event->SetKeyRepeated(pressedKey);

        if (keyboard) {
          if (pressedKey == SDLK_UP) {
            wEvent->SetDirection(Vector3(0, -1, 0));
            needsWindowingEvent = true;
          } else if (pressedKey == SDLK_RIGHT) {
            wEvent->SetDirection(Vector3(1, 0, 0));
            needsWindowingEvent = true;
          } else if (pressedKey == SDLK_DOWN) {
            wEvent->SetDirection(Vector3(0, 1, 0));
            needsWindowingEvent = true;
          } else if (pressedKey == SDLK_LEFT) {
            wEvent->SetDirection(Vector3(-1, 0, 0));
            needsWindowingEvent = true;
          }
        }
      }
    }

    prevKeyState = currentKeyState;

    if (needsKeyboardEvent) {
      if (windowManager->GetFocus() == currentFocus) windowManager->GetFocus()->ProcessEvent(event);
    }
    delete event;


    // joystick events

    for (int j = 0; j < UserEventManager::GetInstance().GetJoystickCount(); j++) {

      float axes[_JOYSTICK_MAXAXES];
      bool stick = false;
      for (int i = 0; i < _JOYSTICK_MAXAXES; i++) {
        axes[i] = UserEventManager::GetInstance().GetJoystickAxis(j, i);
        if (fabs(axes[i]) > 0.2) {
          stick = true;
          prevAxisState[j][i] = true;
        } else {
          axes[i] = 0.0;
          if (prevAxisState[j][i] == true) stick = true; // report axis back-to-middle
          prevAxisState[j][i] = false;
        }
      }

      bool buttonChanged = false;
      for (int i = 0; i < _JOYSTICK_MAXBUTTONS; i++) {
        if (UserEventManager::GetInstance().GetJoyButtonState(j, i) != prevButtonState[j][i]) {
          buttonChanged = true;
          break;
        }
      }

      if (stick || buttonChanged) {

        JoystickEvent *event = new JoystickEvent();

        for (int i = 0; i < _JOYSTICK_MAXAXES; i++) {
          event->SetAxis(j, i, axes[i]);
        }

        // needs windowing event?
        Vector3 stick1Direction = Vector3(axes[0], axes[1], 0);
        bool menuPad = j == GetActiveJoystickID() || GetActiveJoystickID() == -2; // -2: cualquier mando (en el partido, el del jugador 1 o el 2)
        // la palanca se maneja como una cruceta: un paso al inclinarla bien en su eje dominante y, si se mantiene, se
        // repite a los 400 ms y después cada 170 (antes saltaba varias opciones y las diagonales movían en dos ejes)
        int dx = 0, dy = 0;
        float ax = stick1Direction.coords[0], ay = stick1Direction.coords[1];
        float keep = (stickDir[j][0] || stickDir[j][1]) ? 0.4f : 0.6f; // histéresis: no titila cerca del umbral
        if (std::max(fabs(ax), fabs(ay)) > keep) { if (fabs(ax) >= fabs(ay)) dx = ax > 0 ? 1 : -1; else dy = ay > 0 ? 1 : -1; }
        unsigned long now = EnvironmentManager::GetInstance().GetTime_ms();
        bool fire = false;
        if (dx != stickDir[j][0] || dy != stickDir[j][1]) {
          stickDir[j][0] = dx; stickDir[j][1] = dy;
          if (dx || dy) { fire = true; stickRepeat[j] = now + 400; }
        } else if ((dx || dy) && now >= stickRepeat[j]) { fire = true; stickRepeat[j] = now + 170; }
        if (menuPad && fire) {
          wEvent->SetDirection(Vector3(dx, dy, 0));
          needsWindowingEvent = true;
        }

        for (int i = 0; i < _JOYSTICK_MAXBUTTONS; i++) {
          bool pressed = UserEventManager::GetInstance().GetJoyButtonState(j, i);
          if (pressed && !prevButtonState[j][i]) {
            event->SetButton(j, i);
            if (menuPad && i == joyButtonActivate) {
              wEvent->SetActivate();
              needsWindowingEvent = true;
            }
            if (menuPad && i == joyButtonEscape) {
              wEvent->SetEscape();
              needsWindowingEvent = true;
            }
          }
          prevButtonState[j][i] = pressed;
        }

        if (windowManager->GetFocus() == currentFocus) windowManager->GetFocus()->ProcessEvent(event);
        delete event;
      }
    }

    if (needsWindowingEvent)
      if (windowManager->GetFocus() == currentFocus) windowManager->GetFocus()->ProcessEvent(wEvent);

    delete wEvent;

  }

  void Gui2Task::SetEventJoyButtons(int activate, int escape) {
    this->joyButtonActivate = activate;
    this->joyButtonEscape = escape;
  }

}
