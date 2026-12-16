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

#ifndef _HPP_MANAGERS_USEREVENT
#define _HPP_MANAGERS_USEREVENT

#include "defines.hpp"

#include "types/singleton.hpp"

#include "base/math/vector3.hpp"

#include <SDL2/SDL.h>
#include <map>
#include <string>

namespace blunted {

  const int _JOYSTICK_MAX = 8;
  const int _JOYSTICK_MAXBUTTONS = 32;
  const int _JOYSTICK_MAXAXES = 8;

  struct TimedKeyPress {
    unsigned long pressTime_ms = 0;
    unsigned long releaseAt = 0; // toque corto: se suelta recién a esta hora (ver SDL_KEYUP)
  };

  class UserEventManager : public Singleton<UserEventManager> {

    friend class Singleton<UserEventManager>;

    public:
      UserEventManager();
      ~UserEventManager();

      virtual void Exit();

      virtual void InputSDLEvent(const SDL_Event &event);

      bool GetKeyboardState(SDL_Keycode code) const;
      std::map<SDL_Keycode, TimedKeyPress> GetKeyboardState() const;
      void SetKeyboardState(SDL_Keycode key, bool newState);
      void PressKey(SDL_Keycode key); // un toque: apretada ahora y suelta a los 100 ms
      bool TakeTap(int &x, int &y);  // último toque/clic en la pantalla (píxeles), una sola vez
      std::string TakeTyped();       // texto escrito desde la última vez, en orden; '\b' = borrar
      unsigned long GetLastKeyPressDiff_ms();
      unsigned long GetLastKeyPressDiff_ms(SDL_Keycode key);

      bool GetMouseButtonState(int sdlButtonID) const;
      Vector3 GetMouseRelativePos() const;

      int GetJoystickCount() const { return joystickCount; }
      std::string GetJoystickName(int joyID) const { return names[joyID]; }
      bool GetJoyButtonState(int joyID, int sdlJoyButtonID) const;
      void SetJoyButtonState(int joyID, int sdlJoyButtonID, bool newState);

      float GetJoystickAxis(int joyID, int axisID, bool deadzone = true) const;
      float GetJoystickAxisRaw(int joyID, int axisID) const;
      float GetJoystickAxisCalibrationMin(int joyID, int axisID);
      float GetJoystickAxisCalibrationMax(int joyID, int axisID);
      float GetJoystickAxisCalibrationRest(int joyID, int axisID);
      void SetJoystickAxisCalibration(int joyID, int axisID, float min, float max, float rest);

    protected:
      // may need to switch to the vectors below in the future. why? SDL_keysym also takes into account unicode and modifier stuff, and contains the SDL_Keycodes.
      // so basically, it's the parent structure, and we are going to need that info at some point, and we can't make an array with the max size (probably) since
      // i guess it has a dynamic size.
      mutable std::map<SDL_Keycode, TimedKeyPress> keyPressed;
      void PurgeReleased() const;
      int tapX = 0, tapY = 0;
      bool tapPending = false;
      std::string typed;
      unsigned long lastKeyTime_ms = 0;

      bool mousePressed[8];

      // SDL2: los eventos traen el id de instancia del mando, no su posición en la lista; Slot() lo traduce
      int Slot(SDL_JoystickID instance) const;
      void OpenDevice(int deviceIndex);
      void CloseDevice(SDL_JoystickID instance);
      void ClearSlot(int slot);
      void PutControllerAxis(int slot);
      int joystickCount = 0;
      SDL_Joystick *joystick[_JOYSTICK_MAX];
      SDL_GameController *controller[_JOYSTICK_MAX]; // mandos que SDL reconoce (Xbox, PlayStation, Switch...): botones normalizados
      SDL_JoystickID instanceID[_JOYSTICK_MAX];
      std::string names[_JOYSTICK_MAX];
      float stick[_JOYSTICK_MAX][2], trigger[_JOYSTICK_MAX][2];
      bool dpad[_JOYSTICK_MAX][4]; // arriba, abajo, izquierda, derecha
      bool joyButtonPressed[_JOYSTICK_MAX][_JOYSTICK_MAXBUTTONS];
      float joyAxis[_JOYSTICK_MAX][_JOYSTICK_MAXAXES];
      float joyAxisCalibration[_JOYSTICK_MAX][_JOYSTICK_MAXAXES][3]; // min, max, rest

      mutable boost::mutex keyPressedMutex;
      mutable boost::mutex mousePressedMutex;
      mutable boost::mutex joyButtonPressedMutex;

  };

}

#endif
