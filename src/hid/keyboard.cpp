// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "keyboard.hpp"

#include "managers/usereventmanager.hpp"

#include "../main.hpp"

#ifdef __ANDROID__
#include <jni.h>
#include <atomic>
// joystick y botones de la pantalla (MainActivity, como en FC Mobile): el stick es analógico (x derecha, y arriba, largo
// hasta 1) y cada botón prende una función; se suman a lo que llega del teclado
namespace {
  std::atomic<float> stickX(0), stickY(0);
  std::atomic<unsigned int> touchButtons(0), touchLatch(0); // latch: un toque más corto que un ciclo del juego igual se ve una vez
  std::atomic<int> touchPadMode(0);
}
void SetTouchPadMode(int mode) { touchPadMode = mode; }
extern "C" JNIEXPORT void JNICALL Java_com_managercreadores_movil_MainActivity_nativeStick(JNIEnv*, jclass, jfloat x, jfloat y) { stickX = x; stickY = y; }
extern "C" JNIEXPORT void JNICALL Java_com_managercreadores_movil_MainActivity_nativeButton(JNIEnv*, jclass, jint function, jboolean down) {
  if (function < 0 || function >= e_ButtonFunction_Size) return;
  if (down) { touchButtons |= 1u << function; touchLatch |= 1u << function; } else touchButtons &= ~(1u << function);
}
extern "C" JNIEXPORT jint JNICALL Java_com_managercreadores_movil_MainActivity_nativePadMode(JNIEnv*, jclass) { return touchPadMode; }
#endif

HIDKeyboard::HIDKeyboard() {

  deviceType = e_HIDeviceType_Keyboard;
  identifier = "keyboard";

  LoadConfig();
}

HIDKeyboard::~HIDKeyboard() {
}

void HIDKeyboard::LoadConfig() {
  boost::mutex::scoped_lock blah(mutex);
  for (int i = 0; i < e_ButtonFunction_Size; i++) {
    functionButtonState[i] = false;
    previousFunctionButtonState[i] = false;

    functionMapping[i] = (SDL_Keycode)GetConfiguration()->GetInt(("input_keyboard_" + int_to_str(i)).c_str(), (SDL_Keycode)defaultKeyIDs[i]);
  }
}

void HIDKeyboard::SaveConfig() {
  boost::mutex::scoped_lock blah(mutex);
  for (int i = 0; i < e_ButtonFunction_Size; i++) {
    GetConfiguration()->SetInt(("input_keyboard_" + int_to_str(i)).c_str(), functionMapping[i]);
  }
  GetConfiguration()->SaveFile(GetConfigFilename());
}

void HIDKeyboard::Process() {
  boost::mutex::scoped_lock blah(mutex);
#ifdef __ANDROID__
  unsigned int touched = touchButtons | touchLatch.exchange(0);
#endif
  for (int i = 0; i < e_ButtonFunction_Size; i++) {
    previousFunctionButtonState[i] = functionButtonState[i];
    functionButtonState[i] = UserEventManager::GetInstance().GetKeyboardState(functionMapping[i]);
#ifdef __ANDROID__
    if (touchPadMode && (touched >> i & 1)) functionButtonState[i] = true;
#endif
  }
}

bool HIDKeyboard::GetButton(e_ButtonFunction buttonFunction) {
  boost::mutex::scoped_lock blah(mutex);
  return functionButtonState[buttonFunction];
}

float HIDKeyboard::GetButtonValue(e_ButtonFunction buttonFunction) {
  boost::mutex::scoped_lock blah(mutex);
  if (functionButtonState[buttonFunction]) return 1.0; else return 0.0;
}

void HIDKeyboard::SetButton(e_ButtonFunction buttonFunction, bool state) {
  boost::mutex::scoped_lock blah(mutex);
  functionButtonState[buttonFunction] = state;
}

bool HIDKeyboard::GetPreviousButtonState(e_ButtonFunction buttonFunction) {
  boost::mutex::scoped_lock blah(mutex);
  return previousFunctionButtonState[buttonFunction];
}

Vector3 HIDKeyboard::GetDirection() {
#ifdef __ANDROID__
  if (touchPadMode) {
    float x = stickX, y = stickY;
    if (x * x + y * y > 0.0025f) { Vector3 stick(x, y, 0); if (stick.GetLength() > 1) stick.Normalize(0); return stick; }
  }
#endif
  Vector3 inputDirection;
  if (GetButton(e_ButtonFunction_Left))  inputDirection.coords[0] -= 1;
  if (GetButton(e_ButtonFunction_Right)) inputDirection.coords[0] += 1;
  if (GetButton(e_ButtonFunction_Up))    inputDirection.coords[1] += 1;
  if (GetButton(e_ButtonFunction_Down))  inputDirection.coords[1] -= 1;
  inputDirection.Normalize(0);
  return inputDirection;
}
