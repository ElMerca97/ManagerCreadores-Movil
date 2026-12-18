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

#include "usereventmanager.hpp"

#include "environmentmanager.hpp"
#include "base/log.hpp"
#include "base/utils.hpp"

#include <algorithm>

int creadoresMouseWheel = 0; // la lee (y pone a cero) la cámara del partido, onthepitch/match.cpp
// mando, lo mismo que el teclado tiene en el partido: R3 = otra cámara (F1-F10), L3 = restablecerla (Retroceso),
// stick derecho arriba/abajo = zoom (+ -; suma a la rueda) y a los costados = velocidad (1-5). Los leen match.cpp y gametask.cpp
int creadoresPadCamera = 0, creadoresPadCameraReset = 0, creadoresPadSpeed = 0;
namespace { int rightStickState[16][2]; } // -1, 0, 1 por eje: un paso por cada vez que se empuja

namespace blunted {

  template<> UserEventManager* Singleton<UserEventManager>::singleton = 0;

  UserEventManager::UserEventManager() {
    lastKeyTime_ms = 0;

    //SDL_EnableKeyRepeat(0, SDL_DEFAULT_REPEAT_INTERVAL);

    // yes, SDL starts mousebuttons at 1...
    for (int i = 1; i < 8; i++) {
      mousePressed[i] = false;
    }

    for (int j = 0; j < _JOYSTICK_MAX; j++) {
      for (int i = 0; i < _JOYSTICK_MAXBUTTONS; i++) {
        joyButtonPressed[j][i] = false;
      }
    }

    for (int j = 0; j < _JOYSTICK_MAX; j++) {
      for (int i = 0; i < _JOYSTICK_MAXAXES; i++) {
        joyAxis[j][i] = 0.0;
        joyAxisCalibration[j][i][0] = -32768.0;
        joyAxisCalibration[j][i][1] = 32767.0;
        joyAxisCalibration[j][i][2] = 0.0;
      }
    }


    // init the joy!

    // con la API de mandos de SDL2, los de Xbox, PlayStation, Switch y los genéricos conocidos dan los mismos botones;
    // se pasan a la distribución de Xbox (A0 B1 X2 Y3 LB4 RB5 Back6 Start7) que esperan los valores por defecto (hid/gamepad.cpp)
    // RawInput solo entrega los botones con la ventana al frente y en algunos mandos de Xbox no llegaban: se usa XInput.
    // Y el mando se lee aunque la ventana no tenga el foco
    SDL_SetHint(SDL_HINT_JOYSTICK_RAWINPUT, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_Init(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER);
    joystickCount = 0;
    for (int d = 0; d < SDL_NumJoysticks(); d++) OpenDevice(d);
    //SDL_JoystickEventState(SDL_IGNORE); // doesn't seem to work? bug?
    SDL_JoystickEventState(SDL_ENABLE);
    //printf("JOYSTICK EVENT STATE: %i (%i = ignore, %i = enable)\n", SDL_JoystickEventState(SDL_QUERY), SDL_IGNORE, SDL_ENABLE);
  }

  UserEventManager::~UserEventManager() {
    for (int i = 0; i < joystickCount; i++) {
      if (controller[i]) SDL_GameControllerClose(controller[i]); else if (joystick[i]) SDL_JoystickClose(joystick[i]);
      controller[i] = 0; joystick[i] = 0;
    }
  }

  void UserEventManager::Exit() {
  }

  // Abre el mando con ese índice de SDL en un casillero: al arrancar y cuando se enchufa uno con el juego abierto.
  // Uno que se desenchufa y se vuelve a enchufar recupera su casillero (y con él su configuración y su lado en el partido)
  void UserEventManager::OpenDevice(int d) {
    SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(d);
    if (id >= 0 && Slot(id) >= 0) return; // ya abierto (SDL avisa al arrancar también de los que ya estaban)
    std::string name = SDL_JoystickNameForIndex(d) ? SDL_JoystickNameForIndex(d) : "?";
    // Windows muestra cada mando de Xbox por XInput y además por DirectInput ("Controller (XBOX 360 For Windows)"):
    // esas copias no responden, se descartan
    // shortcut: se reconocen por el nombre; un mando DirectInput de verdad con ese nombre quedaría fuera
    if (name.find("For Windows)") != std::string::npos) { Log(e_Notice, "UserEventManager", "mando", "copia DirectInput descartada: " + name); return; }
    int i = -1;
    for (int s = 0; s < joystickCount && i < 0; s++) if (!joystick[s] && names[s] == name) i = s;
    if (i < 0 && joystickCount < _JOYSTICK_MAX) i = joystickCount;
    for (int s = 0; s < joystickCount && i < 0; s++) if (!joystick[s]) i = s;
    if (i < 0) { Log(e_Warning, "UserEventManager", "mando", "demasiados mandos, no entra: " + name); return; }
    SDL_GameController *c = SDL_IsGameController(d) ? SDL_GameControllerOpen(d) : 0;
    SDL_Joystick *j = c ? SDL_GameControllerGetJoystick(c) : SDL_JoystickOpen(d);
    if (!j) { Log(e_Warning, "UserEventManager", "mando", "no se pudo abrir " + name + ": " + SDL_GetError()); return; }
    joyButtonPressedMutex.lock();
    names[i] = name;
    controller[i] = c;
    joystick[i] = j;
    instanceID[i] = SDL_JoystickInstanceID(j);
    ClearSlot(i);
    if (i == joystickCount) joystickCount++; // al final: GetJoystickCount() solo cuenta casilleros ya listos
    joyButtonPressedMutex.unlock();
    Log(e_Notice, "UserEventManager", "mando", int_to_str(i) + ": " + name + (c ? " (reconocido)" : " (genérico: configurar botones en Opciones)"));
  }

  void UserEventManager::CloseDevice(SDL_JoystickID id) {
    int i = Slot(id);
    if (i < 0) return;
    if (controller[i]) SDL_GameControllerClose(controller[i]); else SDL_JoystickClose(joystick[i]);
    joyButtonPressedMutex.lock();
    controller[i] = 0;
    joystick[i] = 0;
    instanceID[i] = -1;
    ClearSlot(i); // que no quede un botón apretado
    joyButtonPressedMutex.unlock();
    Log(e_Notice, "UserEventManager", "mando", int_to_str(i) + " desconectado: " + names[i]);
  }

  void UserEventManager::ClearSlot(int i) {
    stick[i][0] = stick[i][1] = trigger[i][0] = trigger[i][1] = 0;
    for (int k = 0; k < 4; k++) dpad[i][k] = false;
    for (int k = 0; k < _JOYSTICK_MAXBUTTONS; k++) joyButtonPressed[i][k] = false;
    for (int k = 0; k < _JOYSTICK_MAXAXES; k++) joyAxis[i][k] = controller[i] ? 0 : joyAxisCalibration[i][k][2];
  }

  int UserEventManager::Slot(SDL_JoystickID instance) const {
    for (int i = 0; i < joystickCount; i++) if (joystick[i] && instanceID[i] == instance) return i;
    return -1;
  }

  // ejes 0/1: stick izquierdo (o la cruceta, si está apretada); 2: gatillos combinados (LT positivo, RT negativo, como el
  // eje Z de los mandos viejos que esperan L2/R2 por defecto); 3/4: stick derecho; 5/6: cada gatillo
  void UserEventManager::PutControllerAxis(int j) {
    joyAxis[j][0] = dpad[j][2] ? -32767 : dpad[j][3] ? 32767 : stick[j][0];
    joyAxis[j][1] = dpad[j][0] ? -32767 : dpad[j][1] ? 32767 : stick[j][1];
    joyAxis[j][2] = trigger[j][0] - trigger[j][1];
    joyAxis[j][5] = trigger[j][0];
    joyAxis[j][6] = trigger[j][1];
  }

  void UserEventManager::InputSDLEvent(const SDL_Event &event) {
    int joyID = 0;
    // diagnóstico: los primeros eventos de mando quedan en log.txt (para saber si llegan aunque el menú no reaccione)
    static int logged = 0;
    static bool axisLogged[2][_JOYSTICK_MAXAXES + 8] = {}; // cada eje una sola vez: uno con ruido llenaba el registro
    if (logged < 80) {
      std::string what;
      if (event.type == SDL_CONTROLLERBUTTONDOWN) what = "boton " + int_to_str(event.cbutton.button) + " (mando reconocido)";
      else if (event.type == SDL_JOYBUTTONDOWN) what = "boton crudo " + int_to_str(event.jbutton.button);
      else if (event.type == SDL_JOYHATMOTION && event.jhat.value) what = "cruceta cruda " + int_to_str(event.jhat.value);
      else if (event.type == SDL_CONTROLLERAXISMOTION && abs(event.caxis.value) > 20000 && !axisLogged[0][event.caxis.axis]) axisLogged[0][event.caxis.axis] = true, what = "eje " + int_to_str(event.caxis.axis) + " = " + int_to_str(event.caxis.value) + " (mando reconocido)";
      else if (event.type == SDL_JOYAXISMOTION && abs(event.jaxis.value) > 20000 && event.jaxis.axis < _JOYSTICK_MAXAXES + 8 && !axisLogged[1][event.jaxis.axis]) axisLogged[1][event.jaxis.axis] = true, what = "eje crudo " + int_to_str(event.jaxis.axis) + " = " + int_to_str(event.jaxis.value);
      else if (event.type == SDL_JOYDEVICEADDED) what = "conectado (indice " + int_to_str(event.jdevice.which) + ")";
      if (!what.empty()) {
        SDL_JoystickID id = event.type == SDL_JOYDEVICEADDED ? -1 : event.type == SDL_CONTROLLERBUTTONDOWN ? event.cbutton.which : event.type == SDL_CONTROLLERAXISMOTION ? event.caxis.which : event.jbutton.which;
        Log(e_Notice, "UserEventManager", "mando", "evento: " + what + "  id " + int_to_str(id) + " -> casillero " + int_to_str(Slot(id)));
        logged++;
      }
    }
    switch (event.type) {
      case SDL_JOYDEVICEADDED: OpenDevice(event.jdevice.which); break;
      case SDL_JOYDEVICEREMOVED: CloseDevice(event.jdevice.which); break;
      case SDL_CONTROLLERAXISMOTION:
        joyID = Slot(event.caxis.which);
        if (joyID < 0 || !controller[joyID]) break;
        joyButtonPressedMutex.lock();
        switch (event.caxis.axis) {
          case SDL_CONTROLLER_AXIS_LEFTX: stick[joyID][0] = event.caxis.value; break;
          case SDL_CONTROLLER_AXIS_LEFTY: stick[joyID][1] = event.caxis.value; break;
          case SDL_CONTROLLER_AXIS_RIGHTX:
          case SDL_CONTROLLER_AXIS_RIGHTY: {
            bool horizontal = event.caxis.axis == SDL_CONTROLLER_AXIS_RIGHTX;
            joyAxis[joyID][horizontal ? 3 : 4] = event.caxis.value;
            int &state = rightStickState[joyID & 15][horizontal ? 0 : 1], v = event.caxis.value;
            int now = v > 22000 ? 1 : v < -22000 ? -1 : abs(v) < 9000 ? 0 : state;
            if (now != state && now != 0) { if (horizontal) creadoresPadSpeed += now; else creadoresMouseWheel -= now; } // arriba (negativo) acerca
            state = now;
            break;
          }
          case SDL_CONTROLLER_AXIS_TRIGGERLEFT: trigger[joyID][0] = event.caxis.value; break;
          case SDL_CONTROLLER_AXIS_TRIGGERRIGHT: trigger[joyID][1] = event.caxis.value; break;
        }
        PutControllerAxis(joyID);
        joyButtonPressedMutex.unlock();
        break;
      case SDL_CONTROLLERBUTTONDOWN:
      case SDL_CONTROLLERBUTTONUP: {
        joyID = Slot(event.cbutton.which);
        if (joyID < 0 || !controller[joyID]) break;
        bool down = event.type == SDL_CONTROLLERBUTTONDOWN;
        int b = event.cbutton.button, slot = -1;
        switch (b) {
          case SDL_CONTROLLER_BUTTON_A: slot = 0; break;
          case SDL_CONTROLLER_BUTTON_B: slot = 1; break;
          case SDL_CONTROLLER_BUTTON_X: slot = 2; break;
          case SDL_CONTROLLER_BUTTON_Y: slot = 3; break;
          case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: slot = 4; break;
          case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: slot = 5; break;
          case SDL_CONTROLLER_BUTTON_BACK: slot = 6; break;
          case SDL_CONTROLLER_BUTTON_START: slot = 7; break;
          case SDL_CONTROLLER_BUTTON_LEFTSTICK: slot = 8; break;
          case SDL_CONTROLLER_BUTTON_RIGHTSTICK: slot = 9; break;
          case SDL_CONTROLLER_BUTTON_GUIDE: slot = 10; break;
        }
        joyButtonPressedMutex.lock();
        if (slot >= 0) joyButtonPressed[joyID][slot] = down;
        if (down && b == SDL_CONTROLLER_BUTTON_RIGHTSTICK) creadoresPadCamera++;
        if (down && b == SDL_CONTROLLER_BUTTON_LEFTSTICK) creadoresPadCameraReset++;
        int d = b == SDL_CONTROLLER_BUTTON_DPAD_UP ? 0 : b == SDL_CONTROLLER_BUTTON_DPAD_DOWN ? 1 : b == SDL_CONTROLLER_BUTTON_DPAD_LEFT ? 2 : b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT ? 3 : -1;
        if (d >= 0) { dpad[joyID][d] = down; PutControllerAxis(joyID); }
        joyButtonPressedMutex.unlock();
        break;
      }
      case SDL_KEYDOWN:
        keyPressedMutex.lock();
        keyPressed[event.key.keysym.sym].pressTime_ms = EnvironmentManager::GetInstance().GetTime_ms();
        keyPressed[event.key.keysym.sym].releaseAt = 0;
        lastKeyTime_ms = keyPressed[event.key.keysym.sym].pressTime_ms;
        if (event.key.keysym.sym == SDLK_BACKSPACE) typed += '\b';
        keyPressedMutex.unlock();
        break;
      case SDL_TEXTINPUT: // teclado en pantalla de Android: llega texto, no teclas sueltas
        keyPressedMutex.lock();
        typed += event.text.text;
        keyPressedMutex.unlock();
        break;
      case SDL_KEYUP: {
        keyPressedMutex.lock();
        // un toque muy corto (pantalla táctil, adb) queda apretado 100 ms: los menús leen el estado de las teclas
        // una vez por cuadro y si se soltaba antes no lo veían
        auto k = keyPressed.find(event.key.keysym.sym);
        unsigned long now = EnvironmentManager::GetInstance().GetTime_ms();
        if (k != keyPressed.end() && now - k->second.pressTime_ms < 100) k->second.releaseAt = k->second.pressTime_ms + 100;
        else keyPressed.erase(event.key.keysym.sym);
        keyPressedMutex.unlock();
        break;
      }
      case SDL_MOUSEBUTTONDOWN:
        mousePressedMutex.lock();
        mousePressed[event.button.button] = true;
        if (event.button.button == SDL_BUTTON_LEFT) { tapX = event.button.x; tapY = event.button.y; tapPending = true; } // también el dedo (SDL lo convierte en clic)
        mousePressedMutex.unlock();
        break;
      case SDL_MOUSEWHEEL:
        creadoresMouseWheel += event.wheel.y;
        break;
      case SDL_MOUSEBUTTONUP:
        mousePressedMutex.lock();
        mousePressed[event.button.button] = false;
        mousePressedMutex.unlock();
        break;
      case SDL_JOYAXISMOTION:
        joyID = Slot(event.jaxis.which);
        if (joyID < 0 || controller[joyID] || event.jaxis.axis >= _JOYSTICK_MAXAXES) break;
        joyButtonPressedMutex.lock();
        joyAxis[joyID][event.jaxis.axis] = event.jaxis.value;
        joyButtonPressedMutex.unlock();
        break;
      case SDL_JOYBUTTONDOWN:
      case SDL_JOYBUTTONUP:
        joyID = Slot(event.jbutton.which);
        if (joyID < 0 || controller[joyID] || event.jbutton.button >= _JOYSTICK_MAXBUTTONS) break;
        joyButtonPressedMutex.lock();
        joyButtonPressed[joyID][event.jbutton.button] = event.type == SDL_JOYBUTTONDOWN;
        joyButtonPressedMutex.unlock();
        break;
    }
  }

  void UserEventManager::PurgeReleased() const {
    unsigned long now = EnvironmentManager::GetInstance().GetTime_ms();
    for (auto it = keyPressed.begin(); it != keyPressed.end();) {
      if (it->second.releaseAt && now >= it->second.releaseAt) it = keyPressed.erase(it); else ++it;
    }
  }

  bool UserEventManager::GetKeyboardState(SDL_Keycode code) const {
    boost::mutex::scoped_lock lock(keyPressedMutex);
    PurgeReleased();
    return keyPressed.count(code) > 0;
  }

  std::map<SDL_Keycode, TimedKeyPress> UserEventManager::GetKeyboardState() const {
    boost::mutex::scoped_lock lock(keyPressedMutex);
    PurgeReleased();
    return keyPressed;
  }

  void UserEventManager::PressKey(SDL_Keycode key) {
    boost::mutex::scoped_lock lock(keyPressedMutex);
    unsigned long now = EnvironmentManager::GetInstance().GetTime_ms();
    keyPressed[key].pressTime_ms = now;
    keyPressed[key].releaseAt = now + 100;
    lastKeyTime_ms = now;
  }

  std::string UserEventManager::TakeTyped() {
    boost::mutex::scoped_lock lock(keyPressedMutex);
    std::string t;
    t.swap(typed);
    return t;
  }

  bool UserEventManager::TakeTap(int &x, int &y) {
    boost::mutex::scoped_lock lock(mousePressedMutex);
    if (!tapPending) return false;
    tapPending = false; x = tapX; y = tapY;
    return true;
  }

  void UserEventManager::SetKeyboardState(SDL_Keycode key, bool newState) {
      boost::mutex::scoped_lock lock(keyPressedMutex);
      if (!newState) {
          keyPressed.erase(key);
      } else {
          keyPressed[key].pressTime_ms = EnvironmentManager::GetInstance().GetTime_ms();
      }
  }

  unsigned long UserEventManager::GetLastKeyPressDiff_ms() {
    boost::mutex::scoped_lock lock(keyPressedMutex);
    return EnvironmentManager::GetInstance().GetTime_ms() - lastKeyTime_ms;
  }

  unsigned long UserEventManager::GetLastKeyPressDiff_ms(SDL_Keycode key) {
    boost::mutex::scoped_lock lock(keyPressedMutex);
    return EnvironmentManager::GetInstance().GetTime_ms() - keyPressed[key].pressTime_ms;
  }

  bool UserEventManager::GetMouseButtonState(int sdlButtonID) const {
    boost::mutex::scoped_lock lock(mousePressedMutex);
    return mousePressed[sdlButtonID];
  }

  Vector3 UserEventManager::GetMouseRelativePos() const {
    Vector3 mousePos;
    mousePos.coords[2] = 0;
    int x, y;
    SDL_GetRelativeMouseState(&x, &y);
    mousePos.coords[0] = x;
    mousePos.coords[1] = y;
    return mousePos;
  }


  bool UserEventManager::GetJoyButtonState(int joyID, int sdlJoyButtonID) const {
    boost::mutex::scoped_lock lock(joyButtonPressedMutex);
    return joyButtonPressed[joyID][sdlJoyButtonID];
  }

  void UserEventManager::SetJoyButtonState(int joyID, int sdlJoyButtonID, bool newState) {
    boost::mutex::scoped_lock lock(joyButtonPressedMutex);
    joyButtonPressed[joyID][sdlJoyButtonID] = newState;
  }

  float UserEventManager::GetJoystickAxis(int joyID, int axisID, bool deadzone) const {
    boost::mutex::scoped_lock lock(joyButtonPressedMutex);

    float min = joyAxisCalibration[joyID][axisID][0];
    float max = joyAxisCalibration[joyID][axisID][1];
    float rest = joyAxisCalibration[joyID][axisID][2];

    float value = joyAxis[joyID][axisID];

    if (value < min) value = min;
    if (value > max) value = max;
    float scale = max - min;
    if (scale == 0.0) scale = 0.01; // avoid division by zero, axis would be defunct though if scale evaluates to 0

    // bring value in range 0 .. 1
    value -= min;
    value /= scale;

    // bring rest in range 0 .. 1
    rest -= min;
    rest /= scale;

    // deadzone
    if (deadzone)
      if (fabs(rest - value) < 0.1) value = rest;

    if (value < rest) {
      // bring value in range 0 .. -1
      value /= rest;
      value -= 1.0;
    } else if (value > rest) {
      // bring value in range 0 .. 1
      scale = 1.0 - rest;
      value -= rest;
      value /= scale;
    } else { // value == rest
      value = 0.0;
    }

    return value;
  }

  float UserEventManager::GetJoystickAxisRaw(int joyID, int axisID) const {
    boost::mutex::scoped_lock lock(joyButtonPressedMutex);
    return joyAxis[joyID][axisID];
  }

  float UserEventManager::GetJoystickAxisCalibrationMin(int joyID, int axisID) {
    boost::mutex::scoped_lock lock(joyButtonPressedMutex);
    return joyAxisCalibration[joyID][axisID][0];
  }

  float UserEventManager::GetJoystickAxisCalibrationMax(int joyID, int axisID) {
    boost::mutex::scoped_lock lock(joyButtonPressedMutex);
    return joyAxisCalibration[joyID][axisID][1];
  }

  float UserEventManager::GetJoystickAxisCalibrationRest(int joyID, int axisID) {
    boost::mutex::scoped_lock lock(joyButtonPressedMutex);
    return joyAxisCalibration[joyID][axisID][2];
  }

  void UserEventManager::SetJoystickAxisCalibration(int joyID, int axisID, float min, float max, float rest) {
    boost::mutex::scoped_lock lock(joyButtonPressedMutex);
    joyAxisCalibration[joyID][axisID][0] = min;
    joyAxisCalibration[joyID][axisID][1] = max;
    joyAxisCalibration[joyID][axisID][2] = rest;

    // rest has to be within min/max range
    if (joyAxisCalibration[joyID][axisID][2] < joyAxisCalibration[joyID][axisID][0]) joyAxisCalibration[joyID][axisID][2] = joyAxisCalibration[joyID][axisID][0];
    if (joyAxisCalibration[joyID][axisID][2] > joyAxisCalibration[joyID][axisID][1]) joyAxisCalibration[joyID][axisID][2] = joyAxisCalibration[joyID][axisID][1];
    joyAxis[joyID][axisID] = rest;
  }

}
