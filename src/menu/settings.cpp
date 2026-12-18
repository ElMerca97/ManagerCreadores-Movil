// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "settings.hpp"
#include "../lang.hpp"

#include "../main.hpp"
#include "pagefactory.hpp"
#include "uistyle.hpp"
#include "music.hpp"
#include <algorithm>

#include <iterator>

SettingsPage::SettingsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  Gui2Caption *title = new Gui2Caption(windowManager, "caption_settings", 20, 20, 60, 3, Tr("Opciones", "Settings"));
  this->AddView(title);
  title->Show();

  Gui2Button *buttonGameplay = new Gui2Button(windowManager, "button_gameplay", 0, 0, 30, 3, Tr("jugabilidad", "gameplay"));
  Gui2Button *buttonController = new Gui2Button(windowManager, "button_controller", 0, 0, 30, 3, Tr("controles", "controller"));
  Gui2Button *buttonGraphics = new Gui2Button(windowManager, "button_graphics", 0, 0, 30, 3, Tr("gráficos", "graphics"));
  Gui2Button *buttonAudio = new Gui2Button(windowManager, "button_audio", 0, 0, 30, 3, Tr("sonido y música", "sound and music"));
  Gui2Button *buttonLanguage = new Gui2Button(windowManager, "button_language", 0, 0, 30, 3, "idioma / language");

  buttonGameplay->sig_OnClick.connect(boost::bind(&SettingsPage::GoGameplay, this));
  buttonController->sig_OnClick.connect(boost::bind(&SettingsPage::GoController, this));
  buttonGraphics->sig_OnClick.connect(boost::bind(&SettingsPage::GoGraphics, this));
  buttonAudio->sig_OnClick.connect(boost::bind(&SettingsPage::GoAudio, this));
  buttonLanguage->sig_OnClick.connect(boost::bind(&SettingsPage::GoLanguage, this));

  Gui2Grid *grid = new Gui2Grid(windowManager, "settingsgrid", 20, 25, 60, 55);

  grid->AddView(buttonGameplay, 0, 0);
  grid->AddView(buttonController, 1, 0);
  grid->AddView(buttonGraphics, 2, 0);
  grid->AddView(buttonAudio, 3, 0);
  grid->AddView(buttonLanguage, 4, 0);

  grid->UpdateLayout(0.5);

  this->AddView(grid);
  grid->Show();

  buttonGameplay->SetFocus();

  this->Show();
}

SettingsPage::~SettingsPage() {
}

void SettingsPage::GoGameplay() {
  CreatePage(e_PageID_Gameplay);
}

void SettingsPage::GoController() {
  CreatePage(e_PageID_Controller);
}

void SettingsPage::GoGraphics() {
  CreatePage(e_PageID_Graphics);
}

void SettingsPage::GoAudio() {
  CreatePage(e_PageID_Audio);
}

void SettingsPage::GoLanguage() {
  CreatePage(e_PageID_Language);
}


// GAMEPLAY MENU

GameplayPage::GameplayPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  Gui2Caption *title = new Gui2Caption(windowManager, "caption_settings_gameplay", 20, 5, 60, 3, Tr("Ajustes de jugabilidad", "Gameplay tweakage"));
  this->AddView(title);
  title->Show();

  Gui2Frame *frame = new Gui2Frame(windowManager, "frame_settings_gameplay", 20, 10, 60, 80);

  slider_ShortPass_AutoDirection = new Gui2Slider(windowManager, "slider_shortpass_autodirection", 0, 0, 34, 5.5f, Tr("pase corto - ayuda de dirección", "short pass - direction assist"));
  slider_ShortPass_AutoDirection->AddHelperValue(Vector3(80, 80, 250), "factory setting", _default_ShortPass_AutoDirection);
  slider_ShortPass_AutoDirection->SetValue(GetConfiguration()->GetReal("gameplay_shortpass_autodirection", _default_ShortPass_AutoDirection));
  slider_ShortPass_AutoPower = new Gui2Slider(windowManager, "slider_shortpass_autopower", 0, 0, 34, 5.5f, Tr("pase corto - ayuda de potencia", "short pass - power assist"));
  slider_ShortPass_AutoPower->AddHelperValue(Vector3(80, 80, 250), "factory setting", _default_ShortPass_AutoPower);
  slider_ShortPass_AutoPower->SetValue(GetConfiguration()->GetReal("gameplay_shortpass_autopower", _default_ShortPass_AutoPower));

  slider_ThroughPass_AutoDirection = new Gui2Slider(windowManager, "slider_throughpass_autodirection", 0, 0, 34, 5.5f, Tr("pase al hueco - ayuda de dirección", "through pass - direction assist"));
  slider_ThroughPass_AutoDirection->AddHelperValue(Vector3(80, 80, 250), "factory setting", _default_ThroughPass_AutoDirection);
  slider_ThroughPass_AutoDirection->SetValue(GetConfiguration()->GetReal("gameplay_throughpass_autodirection", _default_ThroughPass_AutoDirection));
  slider_ThroughPass_AutoPower = new Gui2Slider(windowManager, "slider_throughpass_autopower", 0, 0, 34, 5.5f, Tr("pase al hueco - ayuda de potencia", "through pass - power assist"));
  slider_ThroughPass_AutoPower->AddHelperValue(Vector3(80, 80, 250), "factory setting", _default_ThroughPass_AutoPower);
  slider_ThroughPass_AutoPower->SetValue(GetConfiguration()->GetReal("gameplay_throughpass_autopower", _default_ThroughPass_AutoPower));

  slider_HighPass_AutoDirection = new Gui2Slider(windowManager, "slider_highpass_autodirection", 0, 0, 34, 5.5f, Tr("pase alto - ayuda de dirección", "high pass - direction assist"));
  slider_HighPass_AutoDirection->AddHelperValue(Vector3(80, 80, 250), "factory setting", _default_HighPass_AutoDirection);
  slider_HighPass_AutoDirection->SetValue(GetConfiguration()->GetReal("gameplay_highpass_autodirection", _default_HighPass_AutoDirection));
  slider_HighPass_AutoPower = new Gui2Slider(windowManager, "slider_highpass_autopower", 0, 0, 34, 5.5f, Tr("pase alto - ayuda de potencia", "high pass - power assist"));
  slider_HighPass_AutoPower->AddHelperValue(Vector3(80, 80, 250), "factory setting", _default_HighPass_AutoPower);
  slider_HighPass_AutoPower->SetValue(GetConfiguration()->GetReal("gameplay_highpass_autopower", _default_HighPass_AutoPower));

  slider_Shot_AutoDirection = new Gui2Slider(windowManager, "slider_shot_autodirection", 0, 0, 34, 5.5f, Tr("tiro - ayuda de dirección", "shot - direction assist"));
  slider_Shot_AutoDirection->AddHelperValue(Vector3(80, 80, 250), "factory setting", _default_Shot_AutoDirection);
  slider_Shot_AutoDirection->SetValue(GetConfiguration()->GetReal("gameplay_shot_autodirection", _default_Shot_AutoDirection));

  slider_Agility = new Gui2Slider(windowManager, "slider_agility", 0, 0, 34, 5.5f, Tr("agilidad del jugador humano", "human agility factor"));
  slider_Agility->AddHelperValue(Vector3(80, 80, 250), "factory setting", _default_AgilityFactor);
  slider_Agility->SetValue(GetConfiguration()->GetReal("gameplay_agilityfactor", _default_AgilityFactor));
  slider_Acceleration = new Gui2Slider(windowManager, "slider_acceleration", 0, 0, 34, 5.5f, Tr("aceleración del jugador humano", "human acceleration factor"));
  slider_Acceleration->AddHelperValue(Vector3(80, 80, 250), "factory setting", _default_AccelerationFactor);
  slider_Acceleration->SetValue(GetConfiguration()->GetReal("gameplay_accelerationfactor", _default_AccelerationFactor));
  slider_Quantization = new Gui2Slider(windowManager, "slider_quantization", 0, 0, 34, 5.5f, Tr("dirección en 8 ejes (estilo cruceta)", "8-way-quantization (more D-pad'y)"));
  slider_Quantization->AddHelperValue(Vector3(80, 80, 250), "factory setting", _default_QuantizedDirectionBias);
  slider_Quantization->SetValue(GetConfiguration()->GetReal("gameplay_quantizeddirectionbias", _default_QuantizedDirectionBias));

  Gui2Grid *grid = new Gui2Grid(windowManager, "grid_settings_gameplay", 0, 0, 60, 80);

  grid->AddView(slider_ShortPass_AutoDirection);
  grid->AddView(slider_ShortPass_AutoPower);

  grid->AddView(slider_ThroughPass_AutoDirection);
  grid->AddView(slider_ThroughPass_AutoPower);

  grid->AddView(slider_HighPass_AutoDirection);
  grid->AddView(slider_HighPass_AutoPower);

  grid->AddView(slider_Shot_AutoDirection);

  grid->AddView(slider_Agility);
  grid->AddView(slider_Acceleration);
  grid->AddView(slider_Quantization);

  grid->UpdateLayout(0.5);
  grid->Show();

  frame->AddView(grid);
  frame->Show();

  this->AddView(frame);

  grid->SetFocus();

  this->Show();
}

GameplayPage::~GameplayPage() {
}

void GameplayPage::Exit() {
  GetConfiguration()->Set("gameplay_shortpass_autodirection", slider_ShortPass_AutoDirection->GetValue());
  GetConfiguration()->Set("gameplay_shortpass_autopower", slider_ShortPass_AutoPower->GetValue());

  GetConfiguration()->Set("gameplay_throughpass_autodirection", slider_ThroughPass_AutoDirection->GetValue());
  GetConfiguration()->Set("gameplay_throughpass_autopower", slider_ThroughPass_AutoPower->GetValue());

  GetConfiguration()->Set("gameplay_highpass_autodirection", slider_HighPass_AutoDirection->GetValue());
  GetConfiguration()->Set("gameplay_highpass_autopower", slider_HighPass_AutoPower->GetValue());

  GetConfiguration()->Set("gameplay_shot_autodirection", slider_Shot_AutoDirection->GetValue());

  GetConfiguration()->Set("gameplay_agilityfactor", slider_Agility->GetValue());
  GetConfiguration()->Set("gameplay_accelerationfactor", slider_Acceleration->GetValue());
  GetConfiguration()->Set("gameplay_quantizeddirectionbias", slider_Quantization->GetValue());

  //printf("%f - %f - %f - %f - %f - %f\n", slider_ShortPass_AutoDirection->GetValue(), slider_ShortPass_AutoPower->GetValue(), slider_ThroughPass_AutoDirection->GetValue(), slider_ThroughPass_AutoPower->GetValue(), slider_HighPass_AutoDirection->GetValue(), slider_HighPass_AutoPower->GetValue());
  GetConfiguration()->SaveFile(GetConfigFilename());

  Gui2Page::Exit();
}


// CONTROLLER MENU

ControllerPage::ControllerPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  Gui2Caption *title = new Gui2Caption(windowManager, "caption_settings_controller", 20, 20, 60, 3, Tr("Configurar controles", "Controller setup"));
  this->AddView(title);
  title->Show();

  Gui2Button *buttonKeyboard = new Gui2Button(windowManager, "button_keyboard", 0, 0, 30, 3, Tr("teclado", "keyboard"));
  Gui2Button *buttonGamepads = new Gui2Button(windowManager, "button_gamepads", 0, 0, 30, 3, Tr("mando(s)", "gamepad(s)"));
  Gui2Button *buttonList = new Gui2Button(windowManager, "button_controlslist", 0, 0, 30, 3, Tr("lista de controles y comandos", "controls and moves list"));

  buttonKeyboard->sig_OnClick.connect(boost::bind(&ControllerPage::GoKeyboard, this));
  buttonGamepads->sig_OnClick.connect(boost::bind(&ControllerPage::GoGamepads, this));
  buttonList->sig_OnClick.connect(boost::bind(&ControllerPage::GoList, this));

  Gui2Grid *grid = new Gui2Grid(windowManager, "controllersettingsgrid", 20, 25, 60, 55);

  grid->AddView(buttonKeyboard, 0, 0);
  grid->AddView(buttonGamepads, 1, 0);
  grid->AddView(buttonList, 2, 0);

  grid->UpdateLayout(0.5);

  this->AddView(grid);
  grid->Show();

  buttonKeyboard->SetFocus();

  this->Show();
}

ControllerPage::~ControllerPage() {
}

void ControllerPage::GoKeyboard() {
  CreatePage(e_PageID_Keyboard);
}

void ControllerPage::GoGamepads() {
  CreatePage(e_PageID_Gamepads);
}

void ControllerPage::GoList() {
  CreatePage(e_PageID_ControlsList);
}


// LISTA DE CONTROLES Y COMANDOS

ControlsListPage::ControlsListPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  // teclado: la tecla que tenga cada función en la configuración (por defecto: flechas, W A S D, Q E Z C)
  auto key = [](e_ButtonFunction f) {
    std::string name = SDL_GetKeyName((SDL_Keycode)GetConfiguration()->GetInt(("input_keyboard_" + int_to_str(f)).c_str(), (SDL_Keycode)defaultKeyIDs[f]));
    std::transform(name.begin(), name.end(), name.begin(), ::toupper);
    return name;
  };
  bool arrows = true;
  for (int i = 0; i < 4; i++) arrows = arrows && GetConfiguration()->GetInt(("input_keyboard_" + int_to_str(i)).c_str(), (SDL_Keycode)defaultKeyIDs[i]) == defaultKeyIDs[i];
  std::string move = arrows ? Tr("flechas", "arrows") : key(e_ButtonFunction_Up) + " " + key(e_ButtonFunction_Left) + " " + key(e_ButtonFunction_Down) + " " + key(e_ButtonFunction_Right);
  const std::string sprint = key(e_ButtonFunction_Sprint), dribble = key(e_ButtonFunction_Dribble), skill = key(e_ButtonFunction_Special), sw = key(e_ButtonFunction_Switch);
  const std::string shortPass = key(e_ButtonFunction_ShortPass), longPass = key(e_ButtonFunction_LongPass), highPass = key(e_ButtonFunction_HighPass), shot = key(e_ButtonFunction_Shot);

  // dos columnas; cada fila tiene su tecla y su botón del mando (las mismas acciones en los dos)
  struct Row { std::string action, keyboard, gamepad; bool header; };
  const std::string padMove = Tr("stick izq.", "left stick");
  std::vector<Row> cols[2] = { {
    { Tr("CON LA PELOTA", "ON THE BALL"), Tr("TECLADO", "KEYBOARD"), Tr("MANDO", "GAMEPAD"), true },
    { Tr("Moverse", "Move"), move, Tr("stick / cruz", "stick / D-pad"), false },
    { Tr("Correr", "Sprint"), sprint, "RB", false },
    { Tr("Regate lento / encarar", "Slow dribble / face goal"), dribble, "RT", false },
    { Tr("Pase corto", "Short pass"), shortPass, "A", false },
    { Tr("Pase al hueco", "Through pass"), longPass, "Y", false },
    { Tr("Pase alto / centro", "High pass / cross"), highPass, "B", false },
    { Tr("Tiro (carga = fuerza)", "Shot (charge = power)"), shot, "X", false },
    { Tr("Pedir desmarque", "Call a run"), sw, "LB", false },
    { Tr("HABILIDADES (sin correr)", "SKILLS (not sprinting)"), "", "", true },
    { Tr("Bicicleta", "Step-over"), skill + " + " + dribble, "LT + RT", false },
    { Tr("Elástica", "Elastico"), skill + " + " + shortPass, "LT + A", false },
    { Tr("Croqueta", "La croqueta"), skill + " + " + highPass, "LT + B", false },
    { Tr("Ruleta", "Roulette"), skill + Tr(" + girar", " + rotate"), Tr("LT + girar", "LT + rotate"), false },
    { Tr("Pase picado", "Lobbed through pass"), skill + " + " + longPass, "LT + Y", false },
    { Tr("Pelota larga y arrancar", "Knock-on sprint"), dribble + " + " + sprint, "RT + RB", false },
    { Tr("SIN LA PELOTA", "OFF THE BALL"), "", "", true },
    { Tr("Presionar al rival", "Pressure"), key(e_ButtonFunction_Pressure), "A", false },
    { Tr("Presión de todo el equipo", "Team pressure"), key(e_ButtonFunction_TeamPressure), "X", false },
    { Tr("Barrida", "Sliding tackle"), key(e_ButtonFunction_Sliding), "B", false },
    { Tr("Salida del arquero", "Keeper rush"), key(e_ButtonFunction_KeeperRush), "Y", false },
    { Tr("Cambiar de jugador", "Switch player"), sw, "LB", false },
  }, {
    { Tr("TIROS ESPECIALES", "SPECIAL SHOTS"), Tr("TECLADO", "KEYBOARD"), Tr("MANDO", "GAMEPAD"), true },
    { Tr("Picada / vaselina", "Chip shot"), skill + " + " + shot, "LT + X", false },
    { Tr("Rabona", "Rabona"), skill + " + " + sprint + " + " + shot, "LT + RB + X", false },
    { Tr("Tiro potente (media carga)", "Power shot (half charge)"), sw + " + " + sprint + " + " + shot, "LB + RB + X", false },
    { Tr("Tiro colocado con rosca", "Finesse shot (curl)"), dribble + " + " + shot, "RT + X", false },
    { Tr("Amague de tiro", "Fake shot"), shot + Tr(", luego ", ", then ") + shortPass, Tr("X, luego A", "X, then A"), false },
    { Tr("Chilena (de espaldas)", "Bicycle kick (back to goal)"), shot, "X", false },
    { Tr("Cabezazo", "Header"), shot + " / " + shortPass, "X / A", false },
    { Tr("Palomita (corriendo)", "Diving header (sprinting)"), sprint + " + " + shot, "RB + X", false },
    { Tr("TIROS LIBRES Y PENALES", "FREE KICKS AND PENALTIES"), "", "", true },
    { Tr("Apuntar el aro", "Aim the ring"), move, padMove, false },
    { Tr("Potencia (mantener)", "Power (hold)"), shot, "X", false },
    { Tr("Efecto (al cargar)", "Curve (while charging)"), move, padMove, false },
    { Tr("Modo efecto", "Spin mode"), "R", "BACK", false },
    { Tr("PARTIDO", "MATCH"), "", "", true },
    { Tr("Pausa", "Pause"), key(e_ButtonFunction_Start), "START", false },
    { Tr("Cambiar cámara", "Change camera"), "F1 - F10", "R3", false },
    { Tr("Zoom (stick arriba/abajo)", "Zoom (stick up/down)"), "+ / -", Tr("stick der.", "right stick"), false },
    { Tr("Restablecer cámara", "Reset camera"), Tr("RETROCESO", "BACKSPACE"), "L3", false },
    { Tr("Velocidad (stick costados)", "Speed (stick left/right)"), "1 - 5", Tr("stick der.", "right stick"), false },
  } };

  UiStyle::Panel(windowManager, this, "controlslist_panel", 4, 4, 92, 92);
  UiStyle::Title(windowManager, this, "controlslist_title", 6, 5.5f, Tr("Controles y comandos   (Esc para volver)", "Controls and moves   (Esc to go back)"));

  // columnas: acción, teclado, mando. Lo que no entra en su lugar se achica (SetMaxWidth), no pisa la columna de al lado
  const float colX[2] = { 6.5f, 51.5f }, actionW = 22.5f, keyW = 9.5f, padW = 10.0f;
  float bottom = 14.0f;
  for (int c = 0; c < 2; c++) {
    int headers = 0;
    for (const Row &r : cols[c]) headers += r.header ? 1 : 0;
    const float step = std::min(2.9f, (81.0f - 14.0f - headers * 0.7f) / cols[c].size());
    float y = 14.0f, h = step * 0.8f;
    for (size_t i = 0; i < cols[c].size(); i++) {
      const Row &r = cols[c][i];
      Vector3 color = r.header ? UiStyle::GOLD : UiStyle::WHITE;
      if (r.header && i > 0) y += 0.7f;
      std::string id = int_to_str(c) + "_" + int_to_str(i);
      float x = colX[c];
      UiStyle::Text(windowManager, this, "controlslist_a" + id, x, y, h, r.action, color)->SetMaxWidth(r.keyboard.empty() ? actionW + keyW + padW : actionW);
      if (!r.keyboard.empty()) UiStyle::Text(windowManager, this, "controlslist_k" + id, x + actionW + 0.5f, y, h, r.keyboard, color)->SetMaxWidth(keyW);
      if (!r.gamepad.empty()) UiStyle::Text(windowManager, this, "controlslist_g" + id, x + actionW + keyW + 1.0f, y, h, r.gamepad, color)->SetMaxWidth(padW);
      y += step;
    }
    bottom = std::max(bottom, y);
  }

  // ayudas (no hay que hacer nada: funcionan solas)
  float y = bottom + 0.8f;
  const std::string help[] = {
    Tr("Pases: van al compañero al que apuntás; la carga decide si llega, y la calidad del jugador si sale preciso.", "Passes go to the teammate you aim at; the charge decides if it gets there, the player's quality how accurate it is."),
    Tr("Tiros a menos de 32 m: van al arco y la dirección elige la parte. El potente muy al costado puede irse afuera.", "Shots within 32 m go on goal; the direction picks the spot. An aimed-wide power shot can miss."),
    Tr("Mando con disposición Xbox. En PlayStation: A = Cruz, B = Círculo, X = Cuadrado, Y = Triángulo, LB/RB = L1/R1, LT/RT = L2/R2. L3/R3: apretar los sticks.", "Xbox layout. On PlayStation: A = Cross, B = Circle, X = Square, Y = Triangle, LB/RB = L1/R1, LT/RT = L2/R2. L3/R3: click the sticks."),
  };
  for (int i = 0; i < 3; i++) {
    UiStyle::Text(windowManager, this, "controlslist_help" + int_to_str(i), 6.5f, y, 2.0f, help[i], UiStyle::MUTED)->SetMaxWidth(87.0f);
    y += 2.35f;
  }

  this->SetFocus();
  this->Show();
}


// CONTROLLERS: KEYBOARD MENU

KeyboardPage::KeyboardPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  Gui2Caption *title = new Gui2Caption(windowManager, "caption_settings_controller_keyboard", 20, 10, 60, 3, Tr("Configurar teclado", "Keyboard setup"));
  this->AddView(title);
  title->Show();

  for (int i = 0; i < 18; i++) {
    keyButtons[i] = 0;
    keyIDs[i] = (SDL_Keycode)GetConfiguration()->GetInt(("input_keyboard_" + int_to_str(i)).c_str(), (SDL_Keycode)defaultKeyIDs[i]);//48);
  }

  Gui2Button *buttonDefaults = new Gui2Button(windowManager, "button_keyboard_defaults", 0, 0, 30, 3, Tr("restablecer valores", "reset to defaults"));
  buttonDefaults->sig_OnClick.connect(boost::bind(&KeyboardPage::SetDefaults, this));


  Gui2Caption *captionNorth = new Gui2Caption(windowManager, "caption_keyboard_north", 0, 0, 20, 3, Tr("mover arriba", "walk north"));
  keyButtons[0] = new Gui2Button(windowManager, "button_keyboard_up", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[0]));
  keyButtons[0]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 0, Tr("mover arriba", "walk north")));

  Gui2Caption *captionEast = new Gui2Caption(windowManager, "caption_keyboard_east", 0, 0, 20, 3, Tr("mover derecha", "walk east"));
  keyButtons[1] = new Gui2Button(windowManager, "button_keyboard_east", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[1]));
  keyButtons[1]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 1, Tr("mover derecha", "walk east")));

  Gui2Caption *captionSouth = new Gui2Caption(windowManager, "caption_keyboard_south", 0, 0, 20, 3, Tr("mover abajo", "walk south"));
  keyButtons[2] = new Gui2Button(windowManager, "button_keyboard_south", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[2]));
  keyButtons[2]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 2, Tr("mover abajo", "walk south")));

  Gui2Caption *captionWest = new Gui2Caption(windowManager, "caption_keyboard_west", 0, 0, 20, 3, Tr("mover izquierda", "walk west"));
  keyButtons[3] = new Gui2Button(windowManager, "button_keyboard_west", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[3]));
  keyButtons[3]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 3, Tr("mover izquierda", "walk west")));


  Gui2Caption *captionThrough = new Gui2Caption(windowManager, "caption_keyboard_through", 0, 0, 20, 3, Tr("(con balón) pase al hueco", "(on ball) through pass"));
  keyButtons[4] = new Gui2Button(windowManager, "button_keyboard_through", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[4]));
  keyButtons[4]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 4, Tr("pase al hueco", "through pass")));

  Gui2Caption *captionHigh = new Gui2Caption(windowManager, "caption_keyboard_high", 0, 0, 20, 3, Tr("(con balón) pase alto", "(on ball) high pass"));
  keyButtons[5] = new Gui2Button(windowManager, "button_keyboard_high", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[5]));
  keyButtons[5]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 5, Tr("pase alto", "high pass")));

  Gui2Caption *captionPass = new Gui2Caption(windowManager, "caption_keyboard_pass", 0, 0, 20, 3, Tr("(con balón) pase normal", "(on ball) normal pass"));
  keyButtons[6] = new Gui2Button(windowManager, "button_keyboard_pass", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[6]));
  keyButtons[6]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 6, Tr("pase normal", "normal pass")));

  Gui2Caption *captionShoot = new Gui2Caption(windowManager, "caption_keyboard_shoot", 0, 0, 20, 3, Tr("(con balón) tiro", "(on ball) shoot"));
  keyButtons[7] = new Gui2Button(windowManager, "button_keyboard_shoot", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[7]));
  keyButtons[7]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 7, Tr("tiro", "shoot")));


  Gui2Caption *captionKeeper = new Gui2Caption(windowManager, "caption_keyboard_keeper", 0, 0, 20, 3, Tr("(sin balón) arquero al balón", "(off ball) keeper to ball"));
  keyButtons[8] = new Gui2Button(windowManager, "button_keyboard_keeper", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[8]));
  keyButtons[8]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 8, Tr("arquero al balón", "keeper to ball")));

  Gui2Caption *captionSliding = new Gui2Caption(windowManager, "caption_keyboard_sliding", 0, 0, 20, 3, Tr("(sin balón) barrida", "(off ball) sliding"));
  keyButtons[9] = new Gui2Button(windowManager, "button_keyboard_sliding", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[9]));
  keyButtons[9]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 9, Tr("barrida", "sliding")));

  Gui2Caption *captionPressure = new Gui2Caption(windowManager, "caption_keyboard_pressure", 0, 0, 20, 3, Tr("(sin balón) presión", "(off ball) pressure"));
  keyButtons[10] = new Gui2Button(windowManager, "button_keyboard_pressure", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[10]));
  keyButtons[10]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 10, Tr("presión", "pressure")));

  Gui2Caption *captionTeamPressure = new Gui2Caption(windowManager, "caption_keyboard_teampressure", 0, 0, 20, 3, Tr("(sin balón) presión del equipo", "(off ball) team pressure"));
  keyButtons[11] = new Gui2Button(windowManager, "button_keyboard_teampressure", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[11]));
  keyButtons[11]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 11, Tr("presión del equipo", "team pressure")));


  Gui2Caption *captionSwitch = new Gui2Caption(windowManager, "caption_keyboard_switch", 0, 0, 20, 3, Tr("cambiar jugador", "switch player"));
  keyButtons[12] = new Gui2Button(windowManager, "button_keyboard_switch", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[12]));
  keyButtons[12]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 12, Tr("cambiar jugador", "switch player")));

  Gui2Caption *captionSpecial = new Gui2Caption(windowManager, "caption_keyboard_special", 0, 0, 20, 3, Tr("habilidad", "skill"));
  keyButtons[13] = new Gui2Button(windowManager, "button_keyboard_special", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[13]));
  keyButtons[13]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 13, Tr("especial", "special")));

  Gui2Caption *captionSprint = new Gui2Caption(windowManager, "caption_keyboard_sprint", 0, 0, 20, 3, Tr("correr", "sprint"));
  keyButtons[14] = new Gui2Button(windowManager, "button_keyboard_sprint", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[14]));
  keyButtons[14]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 14, Tr("correr", "sprint")));

  Gui2Caption *captionSlow = new Gui2Caption(windowManager, "caption_keyboard_dribble", 0, 0, 20, 3, Tr("regate lento", "slow dribble"));
  keyButtons[15] = new Gui2Button(windowManager, "button_keyboard_dribble", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[15]));
  keyButtons[15]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 15, Tr("regate lento", "slow dribble")));


  Gui2Caption *captionSelect = new Gui2Caption(windowManager, "caption_keyboard_select", 0, 0, 20, 3, Tr("seleccionar", "select"));
  keyButtons[16] = new Gui2Button(windowManager, "button_keyboard_select", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[16]));
  keyButtons[16]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 16, Tr("seleccionar", "select")));

  Gui2Caption *captionStart = new Gui2Caption(windowManager, "caption_keyboard_start", 0, 0, 20, 3, Tr("inicio", "start"));
  keyButtons[17] = new Gui2Button(windowManager, "button_keyboard_start", 0, 0, 16, 3, SDL_GetKeyName(keyIDs[17]));
  keyButtons[17]->sig_OnClick.connect(boost::bind(&KeyboardPage::SetKey, this, 17, Tr("inicio", "start")));

  Gui2Grid *grid = new Gui2Grid(windowManager, "grid_keyboard_settings_keys", 0, 0, 60, 50);
  grid->SetWrapping(false);

  grid->AddView(captionNorth, 0, 0);
  grid->AddView(keyButtons[0], 0, 1);
  grid->AddView(captionEast, 1, 0);
  grid->AddView(keyButtons[1], 1, 1);
  grid->AddView(captionSouth, 2, 0);
  grid->AddView(keyButtons[2], 2, 1);
  grid->AddView(captionWest, 3, 0);
  grid->AddView(keyButtons[3], 3, 1);

  grid->AddView(captionThrough, 4, 0);
  grid->AddView(keyButtons[4], 4, 1);
  grid->AddView(captionHigh, 5, 0);
  grid->AddView(keyButtons[5], 5, 1);
  grid->AddView(captionPass, 6, 0);
  grid->AddView(keyButtons[6], 6, 1);
  grid->AddView(captionShoot, 7, 0);
  grid->AddView(keyButtons[7], 7, 1);

  grid->AddView(captionKeeper, 8, 0);
  grid->AddView(keyButtons[8], 8, 1);
  grid->AddView(captionSliding, 9, 0);
  grid->AddView(keyButtons[9], 9, 1);
  grid->AddView(captionPressure, 10, 0);
  grid->AddView(keyButtons[10], 10, 1);
  grid->AddView(captionTeamPressure, 11, 0);
  grid->AddView(keyButtons[11], 11, 1);

  grid->AddView(captionSwitch, 12, 0);
  grid->AddView(keyButtons[12], 12, 1);
  grid->AddView(captionSpecial, 13, 0);
  grid->AddView(keyButtons[13], 13, 1);
  grid->AddView(captionSprint, 14, 0);
  grid->AddView(keyButtons[14], 14, 1);
  grid->AddView(captionSlow, 15, 0);
  grid->AddView(keyButtons[15], 15, 1);

  grid->AddView(captionSelect, 16, 0);
  grid->AddView(keyButtons[16], 16, 1);
  grid->AddView(captionStart, 17, 0);
  grid->AddView(keyButtons[17], 17, 1);


  Gui2Grid *wrapperGrid = new Gui2Grid(windowManager, "grid_keyboard_settings_wrapper", 20, 15, 60, 55);
  wrapperGrid->SetWrapping(false);

  wrapperGrid->AddView(buttonDefaults, 0, 0);
  wrapperGrid->AddView(grid, 1, 0);

  grid->UpdateLayout(0.5);
  wrapperGrid->UpdateLayout(0.0);

  this->AddView(wrapperGrid);
  wrapperGrid->Show();

  keyButtons[0]->SetFocus();

  this->Show();

  sig_OnClose.connect(boost::bind(&KeyboardPage::OnClose, this));
}

KeyboardPage::~KeyboardPage() {
}

void KeyboardPage::OnClose() {
  const std::vector<IHIDevice*> &controllers = GetControllers();
  IHIDevice *controller = controllers.at(0);
  for (int i = 0; i < e_ButtonFunction_Size; i++) {
    static_cast<HIDKeyboard*>(controller)->SetFunctionMapping(i, keyIDs[i]);
  }

  controller->SaveConfig();

}

void KeyboardPage::SetDefaults() {
  for (int i = 0; i < 18; i++) {
    keyButtons[i]->GetCaptionWidget()->SetCaption(SDL_GetKeyName((SDL_Keycode)defaultKeyIDs[i]));
    keyIDs[i] = (SDL_Keycode)defaultKeyIDs[i];
  }
}

void KeyboardPage::SetKey(int buttonID, const std::string &name) {
  bg = new Gui2Image(windowManager, "image_capturekey_bg", 0, 47, 100, 5);
  bg->LoadImage("media/menu/backgrounds/black.png");

  pressKeyCaption = new Gui2Caption(windowManager, "caption_settings_keyboard_presskey", 0, 48, 100, 3, Tr("tocá una tecla para '", "press key for '") + name + "'");
  pressKeyCaption->SetPosition(50 - pressKeyCaption->GetTextWidthPercent() * 0.5, 48);

  bg->SetPosition(50 - pressKeyCaption->GetTextWidthPercent() * 0.5 - 1, 47);
  bg->SetSize(pressKeyCaption->GetTextWidthPercent() + 2, 5);

  captureKey = new Gui2CaptureKey(windowManager, "capturekey_settings_keyboard");
  captureKey->sig_OnKey.connect(boost::bind(&KeyboardPage::SetKeyDone, this, buttonID));

  this->AddView(bg);
  this->AddView(pressKeyCaption);
  this->AddView(captureKey);
  bg->Show();
  pressKeyCaption->Show();
  captureKey->Show();
  captureKey->SetFocus();
}

void KeyboardPage::SetKeyDone(int buttonID) {
  SDL_Keycode value = (SDL_Keycode)captureKey->GetKeyID();
  //printf("clickah! %i\n", value);
  keyButtons[buttonID]->GetCaptionWidget()->SetCaption(SDL_GetKeyName(value));
  keyIDs[buttonID] = value;
  keyButtons[buttonID]->SetFocus();

  bg->Exit();
  delete bg;
  pressKeyCaption->Exit();
  delete pressKeyCaption;
  captureKey->Exit();
  delete captureKey;
}


// CONTROLLERS: GAMEPADS MENU

GamepadsPage::GamepadsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  GetMenuTask()->SetActiveJoystickID(0);

  Gui2Caption *title = new Gui2Caption(windowManager, "caption_settings_controller_gamepads", 20, 20, 60, 3, Tr("Configurar mandos", "Gamepads setup"));
  this->AddView(title);
  title->Show();
  title->SetFocus();

  const std::vector<IHIDevice*> &controllers = GetControllers();

  Gui2Grid *grid = new Gui2Grid(windowManager, "grid_settings_controller_gamepads", 20, 25, 60, 55);

  int x = 0;
  for (unsigned int i = 0; i < controllers.size(); i++) {
    if (controllers.at(i)->GetDeviceType() == e_HIDeviceType_Gamepad) {
      Gui2Button *buttonGamepad = new Gui2Button(windowManager, "button_gamepadsmenu_gamepad" + int_to_str(i), 0, 0, 60, 3, controllers.at(i)->GetIdentifier());
      buttonGamepad->sig_OnClick.connect(boost::bind(&GamepadsPage::GoGamepadSetup, this, i));
      grid->AddView(buttonGamepad, x, 0);
      if (x == 0) buttonGamepad->SetFocus();
      x++;
    }
  }
  if (x == 0) { // sin mandos la página quedaba vacía
    Gui2Caption *none = new Gui2Caption(windowManager, "caption_settings_gamepads_none", 0, 0, 60, 3, Tr("No hay mandos conectados: enchufá uno y volvé a entrar.", "No gamepads connected: plug one in and come back."));
    grid->AddView(none, 0, 0);
    none->Show();
  }

  grid->UpdateLayout(0.5);
  this->AddView(grid);
  grid->Show();

  this->Show();
}

GamepadsPage::~GamepadsPage() {
}

void GamepadsPage::GoGamepadSetup(int controllerID) {

  const std::vector<IHIDevice*> &controllers = GetControllers();
  HIDGamepad *controller = static_cast<HIDGamepad*>(controllers.at(controllerID));
  GetMenuTask()->SetActiveJoystickID(controller->GetGamepadID());

  Properties properties;
  properties.Set("controllerID", controllerID);
  CreatePage(e_PageID_GamepadSetup, properties);
}


// (SPECIFIC) GAMEPAD SETUP

GamepadSetupPage::GamepadSetupPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  int controllerID = pageData.properties->GetInt("controllerID");

  const std::vector<IHIDevice*> &controllers = GetControllers();
  IHIDevice *controller = controllers.at(controllerID);

  Gui2Caption *title = new Gui2Caption(windowManager, "caption_settings_controller_gamepadsetup", 20, 20, 60, 3, "'" + controllers.at(controllerID)->GetIdentifier() + Tr("' configuración", "' setup"));
  this->AddView(title);
  title->Show();

  Gui2Button *buttonCalibration = new Gui2Button(windowManager, "button_gamepadsetupmenu_calibration", 0, 0, 30, 3, Tr("calibrar ejes", "axes calibration"));
  buttonCalibration->sig_OnClick.connect(boost::bind(&GamepadSetupPage::GoGamepadCalibrationPage, this, controllerID));
  Gui2Button *buttonMapping = new Gui2Button(windowManager, "button_gamepadsetupmenu_mapping", 0, 0, 30, 3, Tr("asignar botones", "button mapping"));
  buttonMapping->sig_OnClick.connect(boost::bind(&GamepadSetupPage::GoGamepadMappingPage, this, controllerID));
  Gui2Button *buttonFunction = new Gui2Button(windowManager, "button_gamepadsetupmenu_function", 0, 0, 30, 3, Tr("asignar funciones", "function setup"));
  buttonFunction->sig_OnClick.connect(boost::bind(&GamepadSetupPage::GoGamepadFunctionPage, this, controllerID));

  Gui2Grid *grid = new Gui2Grid(windowManager, "grid_settings_controller_gamepadsetup", 20, 25, 60, 55);

  grid->AddView(buttonCalibration, 0, 0);
  grid->AddView(buttonMapping, 1, 0);
  grid->AddView(buttonFunction, 2, 0);

  grid->UpdateLayout(0.5);
  this->AddView(grid);
  grid->Show();

  buttonCalibration->SetFocus();

  this->Show();
}

GamepadSetupPage::~GamepadSetupPage() {
}

void GamepadSetupPage::GoGamepadCalibrationPage(int controllerID) {
  Properties properties;
  properties.Set("controllerID", controllerID);
  CreatePage(e_PageID_GamepadCalibration, properties);
}

void GamepadSetupPage::GoGamepadMappingPage(int controllerID) {
  Properties properties;
  properties.Set("controllerID", controllerID);
  CreatePage(e_PageID_GamepadMapping, properties);
}

void GamepadSetupPage::GoGamepadFunctionPage(int controllerID) {
  Properties properties;
  properties.Set("controllerID", controllerID);
  CreatePage(e_PageID_GamepadFunction, properties);
}


// GAMEPAD CALIBRATION

GamepadCalibrationPage::GamepadCalibrationPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  controllerID = pageData.properties->GetInt("controllerID");

  // inverted default values
  for (int i = 0; i < _JOYSTICK_MAXAXES; i++) {
    min[i] = 32768;
    max[i] = -32767;
  }

  bg = new Gui2Image(windowManager, "image_settings_calibration_bg", 0, 0, 100, 13);
  bg->LoadImage("media/menu/backgrounds/black.png");

  captionExplanation[0] = new Gui2Caption(windowManager, "caption_settings_calibration_info1", 0, 0, 100, 3, Tr("1) mueve todos los ejes y gatillos analógicos hasta sus extremos", "1) rotate all axes and analog buttons into their extreme positions"));
  captionExplanation[1] = new Gui2Caption(windowManager, "caption_settings_calibration_info2", 0, 0, 100, 3, Tr("2) suelta todos los ejes y gatillos en su posición de reposo", "2) release all axes and analog buttons in their untouched positions"));
  captionExplanation[2] = new Gui2Caption(windowManager, "caption_settings_calibration_info3", 0, 0, 100, 3, Tr("3) tocá Enter al terminar o Escape para cancelar", "3) press return when done or escape to cancel"));
  captionExplanation[0]->SetPosition(50 - captionExplanation[0]->GetTextWidthPercent() * 0.5, 44);
  captionExplanation[1]->SetPosition(50 - captionExplanation[1]->GetTextWidthPercent() * 0.5, 48);
  captionExplanation[2]->SetPosition(50 - captionExplanation[2]->GetTextWidthPercent() * 0.5, 52);

  bg->SetPosition(50 - captionExplanation[0]->GetTextWidthPercent() * 0.5 - 1, 43);
  bg->SetSize(captionExplanation[0]->GetTextWidthPercent() + 2, 13);

  this->AddView(bg);
  this->AddView(captionExplanation[0]);
  this->AddView(captionExplanation[1]);
  this->AddView(captionExplanation[2]);
  bg->Show();
  captionExplanation[0]->Show();
  captionExplanation[1]->Show();
  captionExplanation[2]->Show();

  this->SetFocus();
  this->Show();
}

GamepadCalibrationPage::~GamepadCalibrationPage() {
}

void GamepadCalibrationPage::Process() {
  const std::vector<IHIDevice*> &controllers = GetControllers();
  HIDGamepad *controller = static_cast<HIDGamepad*>(controllers.at(controllerID));

  for (int i = 0; i < _JOYSTICK_MAXAXES; i++) {
    float value = UserEventManager::GetInstance().GetJoystickAxisRaw(controller->GetGamepadID(), i);
    if (value < min[i]) min[i] = value;
    if (value > max[i]) max[i] = value;
  }
}

void GamepadCalibrationPage::ProcessKeyboardEvent(KeyboardEvent *event) {
  if (event->GetKeyOnce(SDLK_RETURN)) {
    SaveCalibration();
    GoBack();
    return;
  }
  if (event->GetKeyOnce(SDLK_ESCAPE)) {
    GoBack();
    return;
  }
}

void GamepadCalibrationPage::SaveCalibration() {
  const std::vector<IHIDevice*> &controllers = GetControllers();
  HIDGamepad *controller = static_cast<HIDGamepad*>(controllers.at(controllerID));

  for (int i = 0; i < _JOYSTICK_MAXAXES; i++) {
    if (min[i] > max[i]) min[i] = max[i]; // happens if people forget to excite some joystick.. oh my
    float rest = UserEventManager::GetInstance().GetJoystickAxisRaw(controller->GetGamepadID(), i);
    UserEventManager::GetInstance().SetJoystickAxisCalibration(controller->GetGamepadID(), i, min[i], max[i], rest);
    GetConfiguration()->Set(("input_gamepad_" + controller->GetIdentifier() + "_calibration_" + int_to_str(i) + "_min").c_str(), min[i]);
    GetConfiguration()->Set(("input_gamepad_" + controller->GetIdentifier() + "_calibration_" + int_to_str(i) + "_max").c_str(), max[i]);
    GetConfiguration()->Set(("input_gamepad_" + controller->GetIdentifier() + "_calibration_" + int_to_str(i) + "_rest").c_str(), rest);
  }

  GetConfiguration()->SaveFile(GetConfigFilename());
}


// GAMEPAD BUTTON MAPPING

GamepadMappingPage::GamepadMappingPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  controllerID = pageData.properties->GetInt("controllerID");

  const std::vector<IHIDevice*> &controllers = GetControllers();
  IHIDevice *controller = controllers.at(controllerID);

  Gui2Caption *title = new Gui2Caption(windowManager, "caption_settings_controller_gamepadmapping", 10, 20, 80, 3, "'" + controllers.at(controllerID)->GetIdentifier() + Tr("' botones", "' mapping"));
  this->AddView(title);
  title->Show();

  Gui2Image *controller_left = new Gui2Image(windowManager, "image_controller_left", 0, 0, 20, 30);
  controller_left->LoadImage("media/menu/controller/controller_left.png");

  Gui2Image *controller_right = new Gui2Image(windowManager, "image_controller_right", 0, 0, 20, 30);
  controller_right->LoadImage("media/menu/controller/controller_right.png");

  std::string gpbuttonIDs_string[e_ControllerButton_Size];
  for (int i = 0; i < e_ControllerButton_Size; i++) {
    gpbuttonButtons[i] = 0;
    gpbuttonIDs[i] = static_cast<HIDGamepad*>(controller)->GetControllerMapping((e_ControllerButton)i);
    if (gpbuttonIDs[i] >= 0) { // button
      gpbuttonIDs_string[i] = int_to_str(gpbuttonIDs[i]);
    } else { // axis
      // decode axis info
      signed int value = -gpbuttonIDs[i] - 1;
      signed int sign = ((value % 2) * 2) - 1;
      value /= 2;
      std::string signStr;
      (sign == -1) ? signStr = "-" : signStr = "+";
      gpbuttonIDs_string[i] = "A" + int_to_str(value) + signStr;
    }
  }

  Gui2Caption *captionUp = new Gui2Caption(windowManager, "caption_gamepad_up", 0, 0, 10, 3, Tr("arriba", "up"));
  gpbuttonButtons[0] = new Gui2Button(windowManager, "button_gamepad_up", 0, 0, 8, 3, gpbuttonIDs_string[0]);
  gpbuttonButtons[0]->sig_OnClick.connect(boost::bind(&GamepadMappingPage::SetGpbutton, this, 0, Tr("arriba", "up")));
  gpbuttonButtons[0]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_left, "media/menu/controller/controller_left_up.png"));
  gpbuttonButtons[0]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_left, "media/menu/controller/controller_left.png"));

  Gui2Caption *captionRight = new Gui2Caption(windowManager, "caption_gamepad_right", 0, 0, 10, 3, Tr("derecha", "right"));
  gpbuttonButtons[1] = new Gui2Button(windowManager, "button_gamepad_right", 0, 0, 8, 3, gpbuttonIDs_string[1]);
  gpbuttonButtons[1]->sig_OnClick.connect(boost::bind(&GamepadMappingPage::SetGpbutton, this, 1, Tr("derecha", "right")));
  gpbuttonButtons[1]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_left, "media/menu/controller/controller_left_right.png"));
  gpbuttonButtons[1]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_left, "media/menu/controller/controller_left.png"));

  Gui2Caption *captionDown = new Gui2Caption(windowManager, "caption_gamepad_down", 0, 0, 10, 3, Tr("abajo", "down"));
  gpbuttonButtons[2] = new Gui2Button(windowManager, "button_gamepad_down", 0, 0, 8, 3, gpbuttonIDs_string[2]);
  gpbuttonButtons[2]->sig_OnClick.connect(boost::bind(&GamepadMappingPage::SetGpbutton, this, 2, Tr("abajo", "down")));
  gpbuttonButtons[2]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_left, "media/menu/controller/controller_left_down.png"));
  gpbuttonButtons[2]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_left, "media/menu/controller/controller_left.png"));

  Gui2Caption *captionLeft = new Gui2Caption(windowManager, "caption_gamepad_left", 0, 0, 10, 3, Tr("izquierda", "left"));
  gpbuttonButtons[3] = new Gui2Button(windowManager, "button_gamepad_left", 0, 0, 8, 3, gpbuttonIDs_string[3]);
  gpbuttonButtons[3]->sig_OnClick.connect(boost::bind(&GamepadMappingPage::SetGpbutton, this, 3, Tr("izquierda", "left")));
  gpbuttonButtons[3]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_left, "media/menu/controller/controller_left_left.png"));
  gpbuttonButtons[3]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_left, "media/menu/controller/controller_left.png"));


  Gui2Caption *captionY = new Gui2Caption(windowManager, "caption_gamepad_Y", 0, 0, 10, 3, "Y");
  gpbuttonButtons[4] = new Gui2Button(windowManager, "button_gamepad_Y", 0, 0, 8, 3, gpbuttonIDs_string[4]);
  gpbuttonButtons[4]->sig_OnClick.connect(boost::bind(&GamepadMappingPage::SetGpbutton, this, 4, "Y"));
  gpbuttonButtons[4]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right_Y.png"));
  gpbuttonButtons[4]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right.png"));

  Gui2Caption *captionB = new Gui2Caption(windowManager, "caption_gamepad_B", 0, 0, 10, 3, "B");
  gpbuttonButtons[5] = new Gui2Button(windowManager, "button_gamepad_B", 0, 0, 8, 3, gpbuttonIDs_string[5]);
  gpbuttonButtons[5]->sig_OnClick.connect(boost::bind(&GamepadMappingPage::SetGpbutton, this, 5, "B"));
  gpbuttonButtons[5]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right_B.png"));
  gpbuttonButtons[5]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right.png"));

  Gui2Caption *captionA = new Gui2Caption(windowManager, "caption_gamepad_A", 0, 0, 10, 3, "A");
  gpbuttonButtons[6] = new Gui2Button(windowManager, "button_gamepad_A", 0, 0, 8, 3, gpbuttonIDs_string[6]);
  gpbuttonButtons[6]->sig_OnClick.connect(boost::bind(&GamepadMappingPage::SetGpbutton, this, 6, "A"));
  gpbuttonButtons[6]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right_A.png"));
  gpbuttonButtons[6]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right.png"));

  Gui2Caption *captionX = new Gui2Caption(windowManager, "caption_gamepad_X", 0, 0, 10, 3, "X");
  gpbuttonButtons[7] = new Gui2Button(windowManager, "button_gamepad_X", 0, 0, 8, 3, gpbuttonIDs_string[7]);
  gpbuttonButtons[7]->sig_OnClick.connect(boost::bind(&GamepadMappingPage::SetGpbutton, this, 7, "X"));
  gpbuttonButtons[7]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right_X.png"));
  gpbuttonButtons[7]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right.png"));


  Gui2Caption *captionL1 = new Gui2Caption(windowManager, "caption_gamepad_L1", 0, 0, 10, 3, "L1");
  gpbuttonButtons[8] = new Gui2Button(windowManager, "button_gamepad_L1", 0, 0, 8, 3, gpbuttonIDs_string[8]);
  gpbuttonButtons[8]->sig_OnClick.connect(boost::bind(&GamepadMappingPage::SetGpbutton, this, 8, "L1"));
  gpbuttonButtons[8]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_left, "media/menu/controller/controller_left_L1.png"));
  gpbuttonButtons[8]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_left, "media/menu/controller/controller_left.png"));

  Gui2Caption *captionL2 = new Gui2Caption(windowManager, "caption_gamepad_L2", 0, 0, 10, 3, "L2");
  gpbuttonButtons[9] = new Gui2Button(windowManager, "button_gamepad_L2", 0, 0, 8, 3, gpbuttonIDs_string[9]);
  gpbuttonButtons[9]->sig_OnClick.connect(boost::bind(&GamepadMappingPage::SetGpbutton, this, 9, "L2"));
  gpbuttonButtons[9]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_left, "media/menu/controller/controller_left_L2.png"));
  gpbuttonButtons[9]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_left, "media/menu/controller/controller_left.png"));

  Gui2Caption *captionR1 = new Gui2Caption(windowManager, "caption_gamepad_R1", 0, 0, 10, 3, "R1");
  gpbuttonButtons[10] = new Gui2Button(windowManager, "button_gamepad_R1", 0, 0, 8, 3, gpbuttonIDs_string[10]);
  gpbuttonButtons[10]->sig_OnClick.connect(boost::bind(&GamepadMappingPage::SetGpbutton, this, 10, "R1"));
  gpbuttonButtons[10]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right_R1.png"));
  gpbuttonButtons[10]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right.png"));

  Gui2Caption *captionR2 = new Gui2Caption(windowManager, "caption_gamepad_R2", 0, 0, 10, 3, "R2");
  gpbuttonButtons[11] = new Gui2Button(windowManager, "button_gamepad_R2", 0, 0, 8, 3, gpbuttonIDs_string[11]);
  gpbuttonButtons[11]->sig_OnClick.connect(boost::bind(&GamepadMappingPage::SetGpbutton, this, 11, "R2"));
  gpbuttonButtons[11]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right_R2.png"));
  gpbuttonButtons[11]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right.png"));


  Gui2Caption *captionSelect = new Gui2Caption(windowManager, "caption_gamepad_select", 0, 0, 10, 3, Tr("seleccionar", "select"));
  gpbuttonButtons[12] = new Gui2Button(windowManager, "button_gamepad_select", 0, 0, 8, 3, gpbuttonIDs_string[12]);
  gpbuttonButtons[12]->sig_OnClick.connect(boost::bind(&GamepadMappingPage::SetGpbutton, this, 12, Tr("seleccionar", "select")));
  gpbuttonButtons[12]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_left, "media/menu/controller/controller_left_select.png"));
  gpbuttonButtons[12]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_left, "media/menu/controller/controller_left.png"));

  Gui2Caption *captionStart = new Gui2Caption(windowManager, "caption_gamepad_start", 0, 0, 10, 3, Tr("inicio", "start"));
  gpbuttonButtons[13] = new Gui2Button(windowManager, "button_gamepad_start", 0, 0, 8, 3, gpbuttonIDs_string[13]);
  gpbuttonButtons[13]->sig_OnClick.connect(boost::bind(&GamepadMappingPage::SetGpbutton, this, 13, Tr("inicio", "start")));
  gpbuttonButtons[13]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right_start.png"));
  gpbuttonButtons[13]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right.png"));


  Gui2Grid *gridLeft = new Gui2Grid(windowManager, "grid_gamepad_mapping_left", 0, 0, 20, 50);
  gridLeft->SetWrapping(true, false);
  Gui2Grid *gridRight = new Gui2Grid(windowManager, "grid_gamepad_mapping_right", 0, 0, 20, 50);
  gridRight->SetWrapping(true, false);

  gridLeft->AddView(captionL1, 0, 0);
  gridLeft->AddView(gpbuttonButtons[8], 0, 1);
  gridLeft->AddView(captionL2, 1, 0);
  gridLeft->AddView(gpbuttonButtons[9], 1, 1);
  gridLeft->AddView(captionUp, 2, 0);
  gridLeft->AddView(gpbuttonButtons[0], 2, 1);
  gridLeft->AddView(captionRight, 3, 0);
  gridLeft->AddView(gpbuttonButtons[1], 3, 1);
  gridLeft->AddView(captionDown, 4, 0);
  gridLeft->AddView(gpbuttonButtons[2], 4, 1);
  gridLeft->AddView(captionLeft, 5, 0);
  gridLeft->AddView(gpbuttonButtons[3], 5, 1);
  gridLeft->AddView(captionSelect, 6, 0);
  gridLeft->AddView(gpbuttonButtons[12], 6, 1);

  gridRight->AddView(captionR1, 0, 0);
  gridRight->AddView(gpbuttonButtons[10], 0, 1);
  gridRight->AddView(captionR2, 1, 0);
  gridRight->AddView(gpbuttonButtons[11], 1, 1);
  gridRight->AddView(captionY, 2, 0);
  gridRight->AddView(gpbuttonButtons[4], 2, 1);
  gridRight->AddView(captionB, 3, 0);
  gridRight->AddView(gpbuttonButtons[5], 3, 1);
  gridRight->AddView(captionA, 4, 0);
  gridRight->AddView(gpbuttonButtons[6], 4, 1);
  gridRight->AddView(captionX, 5, 0);
  gridRight->AddView(gpbuttonButtons[7], 5, 1);
  gridRight->AddView(captionStart, 6, 0);
  gridRight->AddView(gpbuttonButtons[13], 6, 1);

  Gui2Grid *wrapperGrid = new Gui2Grid(windowManager, "grid_gamepad_mappings_wrapper", 10, 25, 80, 50);
  wrapperGrid->SetWrapping(false, true);

  wrapperGrid->AddView(gridLeft, 0, 0);
  wrapperGrid->AddView(controller_left, 0, 1);
  wrapperGrid->AddView(controller_right, 0, 2);
  wrapperGrid->AddView(gridRight, 0, 3);

  gridLeft->UpdateLayout(0.5);
  gridRight->UpdateLayout(0.5);

  wrapperGrid->UpdateLayout(0.0);

  this->AddView(wrapperGrid);
  wrapperGrid->Show();

  gpbuttonButtons[8]->SetFocus();

  this->Show();

  sig_OnClose.connect(boost::bind(&GamepadMappingPage::OnClose, this));
}

GamepadMappingPage::~GamepadMappingPage() {
}

void GamepadMappingPage::OnClose() {

  const std::vector<IHIDevice*> &controllers = GetControllers();
  IHIDevice *controller = controllers.at(controllerID);

  for (int i = 0; i < e_ControllerButton_Size; i++) {
    static_cast<HIDGamepad*>(controller)->SetControllerMapping((e_ControllerButton)i, gpbuttonIDs[i]);
  }

  if (controllerID == 1) GetMenuTask()->SetEventJoyButtons(static_cast<HIDGamepad*>(controller)->GetControllerMapping(e_ControllerButton_A), static_cast<HIDGamepad*>(controller)->GetControllerMapping(e_ControllerButton_B));

  controller->SaveConfig();
}

void GamepadMappingPage::SetGpbutton(int buttonID, const std::string &name) {
  controllerID = pageData.properties->GetInt("controllerID");

  bg = new Gui2Image(windowManager, "image_capturebutton_bg", 0, 47, 100, 5);
  bg->LoadImage("media/menu/backgrounds/black.png");

  pressGpbuttonCaption = new Gui2Caption(windowManager, "caption_settings_gamepad_pressbutton", 0, 48, 100, 3, Tr("tocá un botón o stick para '", "press button/stick for '") + name + "'");
  pressGpbuttonCaption->SetPosition(50 - pressGpbuttonCaption->GetTextWidthPercent() * 0.5, 48);

  bg->SetPosition(50 - pressGpbuttonCaption->GetTextWidthPercent() * 0.5 - 1, 47);
  bg->SetSize(pressGpbuttonCaption->GetTextWidthPercent() + 2, 5);

  const std::vector<IHIDevice*> &controllers = GetControllers();
  int gamepadID = static_cast<HIDGamepad*>(controllers.at(controllerID))->GetGamepadID();

  captureGpbutton = new Gui2CaptureJoy(windowManager, "capturekey_settings_gamepad", gamepadID);
  captureGpbutton->sig_OnJoy.connect(boost::bind(&GamepadMappingPage::SetGpbuttonDone, this, buttonID));

  this->AddView(bg);
  this->AddView(pressGpbuttonCaption);
  this->AddView(captureGpbutton);
  bg->Show();
  pressGpbuttonCaption->Show();
  captureGpbutton->Show();
  captureGpbutton->SetFocus();
}

void GamepadMappingPage::SetGpbuttonDone(int buttonID) {
  //printf("clickah! %i\n", value);
  if (captureGpbutton->GetInputType() == e_JoystickInputType_Button) {
    int value = captureGpbutton->GetButtonID();
    if (value == -1) value = 0;
    gpbuttonButtons[buttonID]->GetCaptionWidget()->SetCaption(int_to_str(value));
    gpbuttonIDs[buttonID] = value;
  } else if (captureGpbutton->GetInputType() == e_JoystickInputType_Axis) {
    std::string signStr;
    (captureGpbutton->GetAxisSign() == -1) ? signStr = "-" : signStr = "+";
    gpbuttonButtons[buttonID]->GetCaptionWidget()->SetCaption("A" + int_to_str(captureGpbutton->GetAxisID()) + signStr);
    // encode axis in negative values
    signed int value = captureGpbutton->GetAxisID() * -2 - 1;
    if (captureGpbutton->GetAxisSign() == 1) value -= 1;
    gpbuttonIDs[buttonID] = value;
  }

  gpbuttonButtons[buttonID]->SetFocus();

  bg->Exit();
  delete bg;
  pressGpbuttonCaption->Exit();
  delete pressGpbuttonCaption;
  captureGpbutton->Exit();
  delete captureGpbutton;
}


// GAMEPAD BUTTON FUNCTION

GamepadFunctionPage::GamepadFunctionPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  controllerID = pageData.properties->GetInt("controllerID");

  const std::vector<IHIDevice*> &controllers = GetControllers();
  IHIDevice *controller = controllers.at(controllerID);

  Gui2Caption *title = new Gui2Caption(windowManager, "caption_settings_controller_gamepadfunction", 10, 10, 80, 3, "'" + controllers.at(controllerID)->GetIdentifier() + Tr("' funciones", "' function"));
  this->AddView(title);
  title->Show();

  Gui2Image *controller_left = new Gui2Image(windowManager, "image_controller_left", 50, 15, 20, 30);
  this->AddView(controller_left);
  controller_left->LoadImage("media/menu/controller/controller_left.png");
  controller_left->Show();

  Gui2Image *controller_right = new Gui2Image(windowManager, "image_controller_right", 70, 15, 20, 30);
  this->AddView(controller_right);
  controller_right->LoadImage("media/menu/controller/controller_right.png");
  controller_right->Show();


  // modifiers

  std::string modifierStr[4];
  Gui2Image *modifierTargetImage[4];
  std::string modifierTargetImageLRstr[4];
  modifierIDs[0] = static_cast<HIDGamepad*>(controller)->GetFunctionMapping(e_ButtonFunction_Switch);
  modifierIDs[1] = static_cast<HIDGamepad*>(controller)->GetFunctionMapping(e_ButtonFunction_Special);
  modifierIDs[2] = static_cast<HIDGamepad*>(controller)->GetFunctionMapping(e_ButtonFunction_Sprint);
  modifierIDs[3] = static_cast<HIDGamepad*>(controller)->GetFunctionMapping(e_ButtonFunction_Dribble);
  for (int i = 0; i < 4; i++) {
    if      (modifierIDs[i] == e_ControllerButton_L1) { modifierStr[i] = "L1"; modifierTargetImage[i] = controller_left; modifierTargetImageLRstr[i] = "left"; }
    else if (modifierIDs[i] == e_ControllerButton_L2) { modifierStr[i] = "L2"; modifierTargetImage[i] = controller_left; modifierTargetImageLRstr[i] = "left"; }
    else if (modifierIDs[i] == e_ControllerButton_R1) { modifierStr[i] = "R1"; modifierTargetImage[i] = controller_right; modifierTargetImageLRstr[i] = "right"; }
    else if (modifierIDs[i] == e_ControllerButton_R2) { modifierStr[i] = "R2"; modifierTargetImage[i] = controller_right; modifierTargetImageLRstr[i] = "right"; }
  }


  Gui2Grid *gridModifier = new Gui2Grid(windowManager, "grid_gamepad_function_modifier", 0, 0, 20, 20);
  gridModifier->SetWrapping(false, false);

  Gui2Caption *captionModifier = new Gui2Caption(windowManager, "caption_gamepadfunction_modifiers", 0, 0, 30, 3, Tr("modificadores", "modifiers"));

  Gui2Caption *captionSwitch = new Gui2Caption(windowManager, "caption_gamepadfunction_switch", 0, 0, 10, 3, Tr("cambiar", "switch"));
  modifierButtons[0] = new Gui2Button(windowManager, "button_gamepadfunction_modifier0", 0, 0, 8, 3, modifierStr[0]);
  modifierButtons[0]->sig_OnClick.connect(boost::bind(&GamepadFunctionPage::SelectGpbutton, this, modifierButtons[0], gridModifier, modifierIDs));
  modifierButtons[0]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, modifierTargetImage[0], "media/menu/controller/controller_" + modifierTargetImageLRstr[0] + "_" + modifierStr[0] + ".png"));
  modifierButtons[0]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, modifierTargetImage[0], "media/menu/controller/controller_" + modifierTargetImageLRstr[0] + ".png"));
  modifierButtons[0]->SetToggleable(true);

  Gui2Caption *captionSpecial = new Gui2Caption(windowManager, "caption_gamepadfunction_special", 0, 0, 10, 3, Tr("especial", "special"));
  modifierButtons[1] = new Gui2Button(windowManager, "button_gamepadfunction_modifier1", 0, 0, 8, 3, modifierStr[1]);
  modifierButtons[1]->sig_OnClick.connect(boost::bind(&GamepadFunctionPage::SelectGpbutton, this, modifierButtons[1], gridModifier, modifierIDs));
  modifierButtons[1]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, modifierTargetImage[1], "media/menu/controller/controller_" + modifierTargetImageLRstr[1] + "_" + modifierStr[1] + ".png"));
  modifierButtons[1]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, modifierTargetImage[1], "media/menu/controller/controller_" + modifierTargetImageLRstr[1] + ".png"));
  modifierButtons[1]->SetToggleable(true);

  Gui2Caption *captionSprint = new Gui2Caption(windowManager, "caption_gamepadfunction_sprint", 0, 0, 10, 3, Tr("correr", "sprint"));
  modifierButtons[2] = new Gui2Button(windowManager, "button_gamepadfunction_modifier2", 0, 0, 8, 3, modifierStr[2]);
  modifierButtons[2]->sig_OnClick.connect(boost::bind(&GamepadFunctionPage::SelectGpbutton, this, modifierButtons[2], gridModifier, modifierIDs));
  modifierButtons[2]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, modifierTargetImage[2], "media/menu/controller/controller_" + modifierTargetImageLRstr[2] + "_" + modifierStr[2] + ".png"));
  modifierButtons[2]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, modifierTargetImage[2], "media/menu/controller/controller_" + modifierTargetImageLRstr[2] + ".png"));
  modifierButtons[2]->SetToggleable(true);

  Gui2Caption *captionDribble = new Gui2Caption(windowManager, "caption_gamepadfunction_dribble", 0, 0, 10, 3, Tr("regate lento", "slow dribble"));
  modifierButtons[3] = new Gui2Button(windowManager, "button_gamepadfunction_modifier3", 0, 0, 8, 3, modifierStr[3]);
  modifierButtons[3]->sig_OnClick.connect(boost::bind(&GamepadFunctionPage::SelectGpbutton, this, modifierButtons[3], gridModifier, modifierIDs));
  modifierButtons[3]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, modifierTargetImage[3], "media/menu/controller/controller_" + modifierTargetImageLRstr[3] + "_" + modifierStr[3] + ".png"));
  modifierButtons[3]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, modifierTargetImage[3], "media/menu/controller/controller_" + modifierTargetImageLRstr[3] + ".png"));
  modifierButtons[3]->SetToggleable(true);


  // on the ball

  std::string onTheBallStr[4];
  onTheBallIDs[0] = static_cast<HIDGamepad*>(controller)->GetFunctionMapping(e_ButtonFunction_LongPass);
  onTheBallIDs[1] = static_cast<HIDGamepad*>(controller)->GetFunctionMapping(e_ButtonFunction_HighPass);
  onTheBallIDs[2] = static_cast<HIDGamepad*>(controller)->GetFunctionMapping(e_ButtonFunction_ShortPass);
  onTheBallIDs[3] = static_cast<HIDGamepad*>(controller)->GetFunctionMapping(e_ButtonFunction_Shot);
  for (int i = 0; i < 4; i++) {
    if      (onTheBallIDs[i] == e_ControllerButton_Y) onTheBallStr[i] = "Y";
    else if (onTheBallIDs[i] == e_ControllerButton_B) onTheBallStr[i] = "B";
    else if (onTheBallIDs[i] == e_ControllerButton_A) onTheBallStr[i] = "A";
    else if (onTheBallIDs[i] == e_ControllerButton_X) onTheBallStr[i] = "X";
  }


  Gui2Grid *gridOnTheBall = new Gui2Grid(windowManager, "grid_gamepad_function_ontheball", 0, 0, 20, 20);
  gridOnTheBall->SetWrapping(false, false);

  Gui2Caption *captionOnTheBall = new Gui2Caption(windowManager, "caption_gamepadfunction_ontheball", 0, 0, 30, 3, Tr("controles con balón", "on the ball controls"));

  Gui2Caption *captionLongPass = new Gui2Caption(windowManager, "caption_gamepadfunction_longpass", 0, 0, 10, 3, Tr("pase largo", "long pass"));
  onTheBallButtons[0] = new Gui2Button(windowManager, "button_gamepadfunction_ontheball0", 0, 0, 8, 3, onTheBallStr[0]);
  onTheBallButtons[0]->sig_OnClick.connect(boost::bind(&GamepadFunctionPage::SelectGpbutton, this, onTheBallButtons[0], gridOnTheBall, onTheBallIDs));
  onTheBallButtons[0]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right_" + onTheBallStr[0] + ".png"));
  onTheBallButtons[0]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right.png"));
  onTheBallButtons[0]->SetToggleable(true);

  Gui2Caption *captionHighPass = new Gui2Caption(windowManager, "caption_gamepadfunction_highpass", 0, 0, 10, 3, Tr("pase alto", "high pass"));
  onTheBallButtons[1] = new Gui2Button(windowManager, "button_gamepadfunction_ontheball1", 0, 0, 8, 3, onTheBallStr[1]);
  onTheBallButtons[1]->sig_OnClick.connect(boost::bind(&GamepadFunctionPage::SelectGpbutton, this, onTheBallButtons[1], gridOnTheBall, onTheBallIDs));
  onTheBallButtons[1]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right_" + onTheBallStr[1] + ".png"));
  onTheBallButtons[1]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right.png"));
  onTheBallButtons[1]->SetToggleable(true);

  Gui2Caption *captionPass = new Gui2Caption(windowManager, "caption_gamepadfunction_pass", 0, 0, 10, 3, Tr("pase normal", "normal pass"));
  onTheBallButtons[2] = new Gui2Button(windowManager, "button_gamepadfunction_ontheball2", 0, 0, 8, 3, onTheBallStr[2]);
  onTheBallButtons[2]->sig_OnClick.connect(boost::bind(&GamepadFunctionPage::SelectGpbutton, this, onTheBallButtons[2], gridOnTheBall, onTheBallIDs));
  onTheBallButtons[2]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right_" + onTheBallStr[2] + ".png"));
  onTheBallButtons[2]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right.png"));
  onTheBallButtons[2]->SetToggleable(true);

  Gui2Caption *captionShot = new Gui2Caption(windowManager, "caption_gamepadfunction_shot", 0, 0, 10, 3, Tr("tiro", "shoot"));
  onTheBallButtons[3] = new Gui2Button(windowManager, "button_gamepadfunction_ontheball3", 0, 0, 8, 3, onTheBallStr[3]);
  onTheBallButtons[3]->sig_OnClick.connect(boost::bind(&GamepadFunctionPage::SelectGpbutton, this, onTheBallButtons[3], gridOnTheBall, onTheBallIDs));
  onTheBallButtons[3]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right_" + onTheBallStr[3] + ".png"));
  onTheBallButtons[3]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right.png"));
  onTheBallButtons[3]->SetToggleable(true);


  // off the ball

  std::string offTheBallStr[4];
  offTheBallIDs[0] = static_cast<HIDGamepad*>(controller)->GetFunctionMapping(e_ButtonFunction_KeeperRush);
  offTheBallIDs[1] = static_cast<HIDGamepad*>(controller)->GetFunctionMapping(e_ButtonFunction_Sliding);
  offTheBallIDs[2] = static_cast<HIDGamepad*>(controller)->GetFunctionMapping(e_ButtonFunction_Pressure);
  offTheBallIDs[3] = static_cast<HIDGamepad*>(controller)->GetFunctionMapping(e_ButtonFunction_TeamPressure);
  for (int i = 0; i < 4; i++) {
    if      (offTheBallIDs[i] == e_ControllerButton_Y) offTheBallStr[i] = "Y";
    else if (offTheBallIDs[i] == e_ControllerButton_B) offTheBallStr[i] = "B";
    else if (offTheBallIDs[i] == e_ControllerButton_A) offTheBallStr[i] = "A";
    else if (offTheBallIDs[i] == e_ControllerButton_X) offTheBallStr[i] = "X";
  }


  Gui2Grid *gridOffTheBall = new Gui2Grid(windowManager, "grid_gamepad_function_offtheball", 0, 0, 20, 20);
  gridOffTheBall->SetWrapping(false, false);

  Gui2Caption *captionOffTheBall = new Gui2Caption(windowManager, "caption_gamepadfunction_offtheball", 0, 0, 30, 3, Tr("controles sin balón", "off the ball controls"));

  Gui2Caption *captionKeeper = new Gui2Caption(windowManager, "caption_gamepadfunction_keeper", 0, 0, 10, 3, Tr("arquero al balón", "keeper to ball"));
  offTheBallButtons[0] = new Gui2Button(windowManager, "button_gamepadfunction_offtheball0", 0, 0, 8, 3, offTheBallStr[0]);
  offTheBallButtons[0]->sig_OnClick.connect(boost::bind(&GamepadFunctionPage::SelectGpbutton, this, offTheBallButtons[0], gridOffTheBall, offTheBallIDs));
  offTheBallButtons[0]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right_" + offTheBallStr[0] + ".png"));
  offTheBallButtons[0]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right.png"));
  offTheBallButtons[0]->SetToggleable(true);

  Gui2Caption *captionSliding = new Gui2Caption(windowManager, "caption_gamepadfunction_sliding", 0, 0, 10, 3, Tr("barrida", "sliding"));
  offTheBallButtons[1] = new Gui2Button(windowManager, "button_gamepadfunction_offtheball1", 0, 0, 8, 3, offTheBallStr[1]);
  offTheBallButtons[1]->sig_OnClick.connect(boost::bind(&GamepadFunctionPage::SelectGpbutton, this, offTheBallButtons[1], gridOffTheBall, offTheBallIDs));
  offTheBallButtons[1]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right_" + offTheBallStr[1] + ".png"));
  offTheBallButtons[1]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right.png"));
  offTheBallButtons[1]->SetToggleable(true);

  Gui2Caption *captionPressure = new Gui2Caption(windowManager, "caption_gamepadfunction_pressure", 0, 0, 10, 3, Tr("presión", "pressure"));
  offTheBallButtons[2] = new Gui2Button(windowManager, "button_gamepadfunction_offtheball2", 0, 0, 8, 3, offTheBallStr[2]);
  offTheBallButtons[2]->sig_OnClick.connect(boost::bind(&GamepadFunctionPage::SelectGpbutton, this, offTheBallButtons[2], gridOffTheBall, offTheBallIDs));
  offTheBallButtons[2]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right_" + offTheBallStr[2] + ".png"));
  offTheBallButtons[2]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right.png"));
  offTheBallButtons[2]->SetToggleable(true);

  Gui2Caption *captionTeamPressure = new Gui2Caption(windowManager, "caption_gamepadfunction_teampressure", 0, 0, 10, 3, Tr("presión del equipo", "team pressure"));
  offTheBallButtons[3] = new Gui2Button(windowManager, "button_gamepadfunction_offtheball3", 0, 0, 8, 3, offTheBallStr[3]);
  offTheBallButtons[3]->sig_OnClick.connect(boost::bind(&GamepadFunctionPage::SelectGpbutton, this, offTheBallButtons[3], gridOffTheBall, offTheBallIDs));
  offTheBallButtons[3]->sig_OnGainFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right_" + offTheBallStr[3] + ".png"));
  offTheBallButtons[3]->sig_OnLoseFocus.connect(boost::bind(&Gui2Image::LoadImage, controller_right, "media/menu/controller/controller_right.png"));
  offTheBallButtons[3]->SetToggleable(true);


  gridModifier->AddView(captionSwitch, 0, 0);
  gridModifier->AddView(modifierButtons[0], 0, 1);
  gridModifier->AddView(captionSpecial, 1, 0);
  gridModifier->AddView(modifierButtons[1], 1, 1);
  gridModifier->AddView(captionSprint, 2, 0);
  gridModifier->AddView(modifierButtons[2], 2, 1);
  gridModifier->AddView(captionDribble, 3, 0);
  gridModifier->AddView(modifierButtons[3], 3, 1);

  gridOnTheBall->AddView(captionLongPass, 0, 0);
  gridOnTheBall->AddView(onTheBallButtons[0], 0, 1);
  gridOnTheBall->AddView(captionHighPass, 1, 0);
  gridOnTheBall->AddView(onTheBallButtons[1], 1, 1);
  gridOnTheBall->AddView(captionPass, 2, 0);
  gridOnTheBall->AddView(onTheBallButtons[2], 2, 1);
  gridOnTheBall->AddView(captionShot, 3, 0);
  gridOnTheBall->AddView(onTheBallButtons[3], 3, 1);

  gridOffTheBall->AddView(captionKeeper, 0, 0);
  gridOffTheBall->AddView(offTheBallButtons[0], 0, 1);
  gridOffTheBall->AddView(captionSliding, 1, 0);
  gridOffTheBall->AddView(offTheBallButtons[1], 1, 1);
  gridOffTheBall->AddView(captionPressure, 2, 0);
  gridOffTheBall->AddView(offTheBallButtons[2], 2, 1);
  gridOffTheBall->AddView(captionTeamPressure, 3, 0);
  gridOffTheBall->AddView(offTheBallButtons[3], 3, 1);


  Gui2Button *buttonDefaults = new Gui2Button(windowManager, "button_gamepadfunction_defaults", 0, 0, 30, 3, Tr("restablecer valores", "reset to defaults"));
  buttonDefaults->sig_OnClick.connect(boost::bind(&GamepadFunctionPage::SetDefaults, this));
  buttonDefaults->sig_OnClick.connect(boost::bind(&GamepadFunctionPage::GoBack, this));

  Gui2Image *spacer = new Gui2Image(windowManager, "tmpspacer", 0, 0, 1, 5); // todo: spacer widget

  Gui2Grid *wrapperGrid = new Gui2Grid(windowManager, "grid_gamepad_function_wrapper", 10, 15, 40, 75);
  wrapperGrid->SetWrapping(true, false);

  wrapperGrid->AddView(buttonDefaults, 0, 0);
  wrapperGrid->AddView(spacer, 1, 0);
  wrapperGrid->AddView(captionModifier, 2, 0);
  wrapperGrid->AddView(gridModifier, 3, 0);
  wrapperGrid->AddView(captionOnTheBall, 4, 0);
  wrapperGrid->AddView(gridOnTheBall, 5, 0);
  wrapperGrid->AddView(captionOffTheBall, 6, 0);
  wrapperGrid->AddView(gridOffTheBall, 7, 0);

  gridModifier->UpdateLayout(0.5);
  gridOnTheBall->UpdateLayout(0.5);
  gridOffTheBall->UpdateLayout(0.5);

  wrapperGrid->UpdateLayout(0.0);

  this->AddView(wrapperGrid);
  wrapperGrid->Show();

  modifierButtons[0]->SetFocus();

  this->Show();

  sig_OnClose.connect(boost::bind(&GamepadFunctionPage::OnClose, this));
}

GamepadFunctionPage::~GamepadFunctionPage() {
}

void GamepadFunctionPage::OnClose() {
  const std::vector<IHIDevice*> &controllers = GetControllers();
  IHIDevice *controller = controllers.at(controllerID);

  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_Switch,  modifierIDs[0]);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_Special, modifierIDs[1]);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_Sprint,  modifierIDs[2]);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_Dribble, modifierIDs[3]);

  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_LongPass,  onTheBallIDs[0]);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_HighPass,  onTheBallIDs[1]);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_ShortPass, onTheBallIDs[2]);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_Shot,      onTheBallIDs[3]);

  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_KeeperRush,   offTheBallIDs[0]);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_Sliding,      offTheBallIDs[1]);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_Pressure,     offTheBallIDs[2]);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_TeamPressure, offTheBallIDs[3]);

  controller->SaveConfig();
}

Gui2Button *GetToggledButton(Gui2Grid *grid, Gui2Button *except) {
  std::vector<Gui2View*> allButtons = grid->GetChildren();
  for (int i = 0; i < (signed int)allButtons.size(); i++) {
    if (allButtons.at(i)->GetName().substr(0, 6).compare("button") == 0)
      if (static_cast<Gui2Button*>(allButtons.at(i)) != except) if (static_cast<Gui2Button*>(allButtons.at(i))->IsToggled()) return static_cast<Gui2Button*>(allButtons.at(i));
  }
  return 0;
}

void GamepadFunctionPage::SelectGpbutton(Gui2Button *button, Gui2Grid *grid, e_ControllerButton controllerButtonIDs[]) {
  Gui2Button *selected = GetToggledButton(grid, button);
  if (selected) {
    // switch buttons
    selected->SetToggled(false);
    button->SetToggled(false);

    int rowSelected = grid->GetRow(selected);
    int rowButton = grid->GetRow(button);
    assert(rowSelected != -1 && rowButton != -1);
    grid->RemoveView(rowSelected, 1);
    grid->RemoveView(rowButton, 1);
    grid->AddView(button, rowSelected, 1);
    button->Show();
    grid->AddView(selected, rowButton, 1);
    selected->Show();
    grid->UpdateLayout(0.5);
    selected->SetFocus();

    int id1 = atoi(selected->GetName().substr(selected->GetName().length() - 1, std::string::npos).c_str());
    int id2 = atoi(  button->GetName().substr(  button->GetName().length() - 1, std::string::npos).c_str());

    // swap
    e_ControllerButton tmp = controllerButtonIDs[id1];
    controllerButtonIDs[id1] = controllerButtonIDs[id2];
    controllerButtonIDs[id2] = tmp;
  }
}

void GamepadFunctionPage::SetDefaults() {
  const std::vector<IHIDevice*> &controllers = GetControllers();
  IHIDevice *controller = controllers.at(controllerID);

  modifierIDs[0] = e_ControllerButton_L1;
  modifierIDs[1] = e_ControllerButton_L2;
  modifierIDs[2] = e_ControllerButton_R1;
  modifierIDs[3] = e_ControllerButton_R2;

  onTheBallIDs[0] = e_ControllerButton_Y;
  onTheBallIDs[1] = e_ControllerButton_B;
  onTheBallIDs[2] = e_ControllerButton_A;
  onTheBallIDs[3] = e_ControllerButton_X;

  offTheBallIDs[0] = e_ControllerButton_Y;
  offTheBallIDs[1] = e_ControllerButton_B;
  offTheBallIDs[2] = e_ControllerButton_A;
  offTheBallIDs[3] = e_ControllerButton_X;

  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_Switch, e_ControllerButton_L1);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_Special, e_ControllerButton_L2);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_Sprint, e_ControllerButton_R1);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_Dribble, e_ControllerButton_R2);

  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_LongPass, e_ControllerButton_Y);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_HighPass, e_ControllerButton_B);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_ShortPass, e_ControllerButton_A);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_Shot, e_ControllerButton_X);

  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_KeeperRush, e_ControllerButton_Y);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_Sliding, e_ControllerButton_B);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_Pressure, e_ControllerButton_A);
  static_cast<HIDGamepad*>(controller)->SetFunctionMapping(e_ButtonFunction_TeamPressure, e_ControllerButton_X);
}


// GRAPHICS MENU

bool CheckDuplicate(const std::vector<Resolution> &res, int x, int y) {
  for (unsigned int i = 0; i < res.size(); i++) {
    if (res.at(i).x == x && res.at(i).y == y) return true;
  }
  return false;
}

namespace {

  // detalles de la calidad personalizada: clave del config, nombre y opciones (valor y texto)
  struct GfxDetail {
    const char *key, *es, *en;
    int count;
    float values[5];
    const char *optEs[5], *optEn[5];
  };
  const GfxDetail gfxDetails[] = {
    { "gfx_render_scale", "Resolución 3D", "3D resolution", 5, { 0.5f, 0.75f, 1.0f, 1.5f, 2.0f },
      { "50 %", "75 %", "100 %", "150 %", "200 % (4K)" }, { "50 %", "75 %", "100 %", "150 %", "200 % (4K)" } },
    { "gfx_shadow_size", "Sombras", "Shadows", 4, { 0, 1024, 2048, 4096 },
      { "No", "Bajas", "Medias", "Altas" }, { "Off", "Low", "Medium", "High" } },
    { "gfx_shadow_samples", "Borde de sombras", "Shadow edges", 3, { 1, 4, 9 },
      { "Duro", "Suave", "Muy suave" }, { "Hard", "Soft", "Very soft" } },
    { "gfx_ssao", "Oclusión ambiental", "Ambient occlusion", 2, { 0, 1 },
      { "No", "Sí" }, { "Off", "On" } },
    { "gfx_pitch_size", "Césped", "Pitch texture", 3, { 1024, 2048, 4096 },
      { "Normal", "Alto", "Ultra" }, { "Normal", "High", "Ultra" } },
    { "gfx_anisotropy", "Filtrado de texturas", "Texture filtering", 5, { 1, 2, 4, 8, 16 },
      { "1x", "2x", "4x", "8x", "16x" }, { "1x", "2x", "4x", "8x", "16x" } },
  };
  const int gfxDetailCount = sizeof(gfxDetails) / sizeof(gfxDetails[0]);

  float PresetValue(const GraphicsPreset &p, int detail) {
    switch (detail) {
      case 0: return p.renderScale;
      case 1: return p.shadowMapSize;
      case 2: return p.shadowSamples;
      case 3: return p.ssao ? 1.0f : 0.0f;
      case 4: return p.pitchSize;
      default: return p.anisotropy;
    }
  }

  void WriteDetail(int detail, float value) {
    const char *key = gfxDetails[detail].key;
    if (detail == 0 || detail == 5) GetConfiguration()->Set(key, (real)value);
    else if (detail == 3) GetConfiguration()->SetBool(key, value > 0.5f);
    else GetConfiguration()->SetInt(key, int(value));
  }

  int NearestOption(const GfxDetail &d, float value) {
    int best = 0;
    for (int i = 1; i < d.count; i++) if (fabs(d.values[i] - value) < fabs(d.values[best] - value)) best = i;
    return best;
  }

}

GraphicsPage::GraphicsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData), rebuildFocus(-1) {

  UiStyle::Title(windowManager, this, "graphics_title", 8, 5, Tr("Gráficos", "Graphics"));
  UiStyle::Text(windowManager, this, "graphics_help", 8, 92, 2.6, Tr("Arriba / abajo: elegir  ·  Enter: abrir lista  ·  Izquierda / derecha: cambiar  ·  Esc: volver", "Up / down: select  ·  Enter: open list  ·  Left / right: change  ·  Esc: back"), UiStyle::MUTED);

#ifdef WIN32
  DEVMODE dm;
  ZeroMemory(&dm, sizeof(dm));
  dm.dmSize = sizeof(dm);
  for (int iModeNum = 0; EnumDisplaySettings(NULL, iModeNum, &dm) != 0; iModeNum++) {
    Resolution res = { (int)dm.dmPelsWidth, (int)dm.dmPelsHeight, (int)dm.dmBitsPerPel, false };
    if (res.bpp == 32 && res.x >= 800 && res.y >= 600 && !CheckDuplicate(resolutions, res.x, res.y)) resolutions.push_back(res);
  }
#else
  int modes = SDL_GetNumDisplayModes(0);
  for (int i = 0; i < modes; ++i) {
    SDL_DisplayMode mode = { SDL_PIXELFORMAT_UNKNOWN, 0, 0, 0, 0 };
    SDL_GetDisplayMode(0, i, &mode);
    Resolution res = { mode.w, mode.h, (int)SDL_BITSPERPIXEL(mode.format), false };
    if (res.x >= 800 && res.y >= 600 && !CheckDuplicate(resolutions, res.x, res.y)) resolutions.push_back(res);
  }
#endif
  int contextW, contextH, contextBpp;
  GetScene2D()->GetContextSize(contextW, contextH, contextBpp);
  if (!CheckDuplicate(resolutions, contextW, contextH)) {
    Resolution res = { contextW, contextH, 32, false };
    resolutions.push_back(res);
  }
  std::sort(resolutions.begin(), resolutions.end(), [](const Resolution &a, const Resolution &b) { return a.x != b.x ? a.x < b.x : a.y < b.y; });

  bool custom = graphicsQuality == e_Quality_Custom;
  float rowsH = custom ? 50 : 17;
  UiStyle::Panel(windowManager, this, "graphics_panel", 8, 14, 84, rowsH + 16);
  Gui2Grid *grid = new Gui2Grid(windowManager, "grid_settings_graphics", 11, 17, 78, rowsH + 2);

  std::vector<Gui2View*> rows;
  auto addRow = [&](const std::string &label, Gui2View *control) {
    Gui2Caption *caption = new Gui2Caption(windowManager, "caption_graphics_row" + int_to_str(rows.size()), 0, 0, 1, 3, label);
    grid->AddView(caption, rows.size(), 0);
    grid->AddView(control, rows.size(), 1);
    rows.push_back(control);
  };

  // resolución (select)
  Gui2Pulldown *resolution = new Gui2Pulldown(windowManager, "pulldown_graphics_res", 0, 0, 40, 3);
  int selectedRes = 0;
  for (unsigned int i = 0; i < resolutions.size(); i++) {
    resolution->AddEntry(int_to_str(resolutions[i].x) + " x " + int_to_str(resolutions[i].y), "graphics_res" + int_to_str(i)); // el nombre también nombra sus imágenes: único por lista
    if (resolutions[i].x == contextW && resolutions[i].y == contextH) selectedRes = i;
  }
  resolution->SetSelected(selectedRes);
  resolution->sig_OnChange.connect(boost::bind(&GraphicsPage::OnResolution, this, _1));
  addRow(Tr("Resolución", "Resolution"), resolution);

  // ventana o pantalla completa
  Gui2Choice *mode = new Gui2Choice(windowManager, "choice_graphics_mode", 0, 0, 40, 3, "");
  mode->AddOption(Tr("Ventana", "Windowed"));
  mode->AddOption(Tr("Pantalla completa", "Fullscreen"));
  mode->SetIndex(GetConfiguration()->GetBool("context_fullscreen", false) ? 1 : 0);
  mode->sig_OnChange.connect(boost::bind(&GraphicsPage::OnMode, this, _1));
  addRow(Tr("Pantalla", "Display"), mode);

  // calidad (select), con la personalizada al final
  Gui2Pulldown *quality = new Gui2Pulldown(windowManager, "pulldown_graphics_quality", 0, 0, 40, 3);
  for (int q = 0; q <= e_Quality_Custom; q++) quality->AddEntry(QualityName(q), "graphics_quality" + int_to_str(q));
  quality->SetSelected(graphicsQuality);
  quality->sig_OnChange.connect(boost::bind(&GraphicsPage::OnQuality, this, _1));
  addRow(Tr("Calidad gráfica", "Graphics quality"), quality);

  if (custom) {
    for (int d = 0; d < gfxDetailCount; d++) {
      const GfxDetail &detail = gfxDetails[d];
      Gui2Choice *choice = new Gui2Choice(windowManager, "choice_graphics_detail" + int_to_str(d), 0, 0, 40, 3, "");
      for (int i = 0; i < detail.count; i++) choice->AddOption(Tr(detail.optEs[i], detail.optEn[i]));
      choice->SetIndex(NearestOption(detail, PresetValue(GetGraphicsPreset(), d)));
      choice->sig_OnChange.connect(boost::bind(&GraphicsPage::OnDetail, this, _1, d));
      addRow(Tr(detail.es, detail.en), choice);
    }
  }

  grid->UpdateLayout(0.5);
  this->AddView(grid);
  grid->Show();

  static const char *es[e_Quality_Count + 1] = {
    "3D a media resolución, sin sombras ni oclusión (PCs de oficina).",
    "3D a 3/4 de resolución, sombras simples (gráficos integrados).",
    "Resolución completa, sombras y oclusión ambiental.",
    "Sombras suaves y texturas más nítidas (tarjeta gráfica).",
    "Imagen 4K reducida a tu pantalla: bordes limpios, sombras y césped al máximo (tarjeta gráfica buena).",
    "Cada detalle a tu gusto: cambialo con izquierda / derecha." };
  static const char *en[e_Quality_Count + 1] = {
    "3D at half resolution, no shadows or occlusion (office PCs).",
    "3D at 3/4 resolution, simple shadows (integrated graphics).",
    "Full resolution, shadows and ambient occlusion.",
    "Soft shadows and sharper textures (graphics card).",
    "4K image scaled to your screen: clean edges, max shadows and pitch (good GPU).",
    "Every detail your way: change it with left / right." };
  float textY = 14 + rowsH + 6;
  UiStyle::Text(windowManager, this, "graphics_desc", 11, textY, 2.8, Tr(es[graphicsQuality], en[graphicsQuality]), UiStyle::GOLD);
  UiStyle::Text(windowManager, this, "graphics_note", 11, textY + 4, 2.4, Tr("Se aplica al momento. Sombras, césped y filtrado se notan desde el próximo partido.", "Applied right away. Shadows, pitch and filtering show from the next match."), UiStyle::MUTED);

  rows.at(clamp(pageData.properties->GetInt("focus", 0), 0, (int)rows.size() - 1))->SetFocus();
  this->Show();
}

GraphicsPage::~GraphicsPage() {
}

void GraphicsPage::Process() {
  if (rebuildFocus >= 0) { // rehacer la página fuera del callback del widget (que se borra con ella)
    Properties properties;
    properties.SetInt("focus", rebuildFocus);
    windowManager->GetPagePath()->Pop(); // CreatePage la vuelve a apilar
    CreatePage(e_PageID_Graphics, properties);
    return;
  }
  Gui2Page::Process();
}

void GraphicsPage::ApplyVideo() {
  GetConfiguration()->SaveFile(GetConfigFilename());
  int w = GetConfiguration()->GetInt("context_x", 1280), h = GetConfiguration()->GetInt("context_y", 720);
  int oldW, oldH, bpp;
  GetScene2D()->GetContextSize(oldW, oldH, bpp);
  GetGraphicsSystem()->SetVideoMode(w, h, GetConfiguration()->GetBool("context_fullscreen", false));
  if (w != oldW || h != oldH) {
    GetScene2D()->SetContextSize(w, h);
    windowManager->OnContextResize();
  }
}

void GraphicsPage::OnResolution(Gui2Pulldown *pulldown) {
  const Resolution &res = resolutions.at(atoi(pulldown->GetSelected().c_str() + strlen("graphics_res")));
  GetConfiguration()->SetInt("context_x", res.x);
  GetConfiguration()->SetInt("context_y", res.y);
  ApplyVideo();
  Rebuild(0); // la lista desplegable se armó con el tamaño viejo
}

void GraphicsPage::OnMode(Gui2Choice *choice) {
  GetConfiguration()->SetBool("context_fullscreen", choice->GetIndex() == 1);
  ApplyVideo();
}

void GraphicsPage::OnQuality(Gui2Pulldown *pulldown) {
  int quality = atoi(pulldown->GetSelected().c_str() + strlen("graphics_quality"));
  if (quality == e_Quality_Custom && graphicsQuality != e_Quality_Custom) {
    // la personalizada arranca desde lo que había
    for (int d = 0; d < gfxDetailCount; d++) WriteDetail(d, PresetValue(GetGraphicsPreset(), d));
  }
  GetConfiguration()->SetInt("graphics_quality", quality);
  LoadGraphicsQuality(*GetConfiguration());
  ApplyVideo();
  Rebuild(2); // aparecen o se van los detalles
}

void GraphicsPage::OnDetail(Gui2Choice *choice, int detail) {
  WriteDetail(detail, gfxDetails[detail].values[choice->GetIndex()]);
  LoadGraphicsQuality(*GetConfiguration());
  ApplyVideo();
}

std::string GraphicsPage::QualityName(int quality) {
  static const char *es[e_Quality_Count + 1] = { "Muy baja", "Baja", "Media", "Alta", "Ultra 4K", "Personalizada" };
  static const char *en[e_Quality_Count + 1] = { "Very low", "Low", "Medium", "High", "Ultra 4K", "Custom" };
  quality = std::min(std::max(quality, 0), (int)e_Quality_Custom);
  return Tr(es[quality], en[quality]);
}


// AUDIO MENU: volumen general y la música del menú y del partido (media/music), que cambian al momento

AudioPage::AudioPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  UiStyle::Title(windowManager, this, "caption_settings_audio", 8, 5, Tr("Sonido y música", "Sound and music"));
  UiStyle::Panel(windowManager, this, "audio_panel", 8, 14, 84, 36);
  Gui2Grid *grid = new Gui2Grid(windowManager, "volumegrid", 11, 17, 78, 30);

  tracks = Music::Tracks(true); // vuelve a mirar la carpeta: los temas nuevos aparecen sin reiniciar
  std::vector<Gui2View*> rows;
  auto addRow = [&](const std::string &label, Gui2View *control) {
    Gui2Caption *caption = new Gui2Caption(windowManager, "caption_audio_row" + int_to_str(rows.size()), 0, 0, 1, 3, label);
    grid->AddView(caption, rows.size(), 0);
    grid->AddView(control, rows.size(), 1);
    rows.push_back(control);
  };
  auto addSlider = [&](const std::string &label, const std::string &key, float fallback) {
    Gui2Slider *slider = new Gui2Slider(windowManager, "slider_audio_" + key, 0, 0, 40, 5, "");
    slider->SetValue(GetConfiguration()->GetReal(key.c_str(), fallback));
    slider->sig_OnChange.connect(boost::bind(&AudioPage::OnVolume, this, _1, key));
    addRow(label, slider);
    return slider;
  };
  auto addMusic = [&](const std::string &label, Music::Context context, const std::string &key) {
    Gui2Choice *choice = new Gui2Choice(windowManager, "choice_audio_" + key, 0, 0, 40, 3, "");
    choice->AddOption(Tr("Apagada", "Off"));
    choice->AddOption(Tr("Aleatoria", "Shuffle"));
    std::string sel = Music::Selection(context);
    int index = sel == "off" ? 0 : 1;
    for (unsigned int i = 0; i < tracks.size(); i++) {
      choice->AddOption(tracks[i].title);
      if (tracks[i].file == sel) index = i + 2;
    }
    choice->SetIndex(index);
    choice->sig_OnChange.connect(boost::bind(&AudioPage::OnMusic, this, _1, key));
    addRow(label, choice);
  };

  sliderVolume = addSlider(Tr("Volumen general", "Master volume"), "audio_volume", 0.5f);
  addSlider(Tr("Volumen del relator (al mínimo, apagado)", "Commentator volume (lowest: off)"), "audio_relator", 1.0f);
  addMusic(Tr("Música del menú", "Menu music"), Music::C_Menu, "music_menu");
  addSlider(Tr("Volumen música del menú", "Menu music volume"), "music_volume_menu", 0.7f);

  grid->UpdateLayout(0.5);
  this->AddView(grid);
  grid->Show();

  UiStyle::Text(windowManager, this, "audio_note", 11, 53, 2.4f, Tr("Izquierda / derecha cambia el tema y suena al momento. En el partido no hay música: suenan la hinchada y el relator.", "Left / right changes the track and plays it right away. Matches have no music: just the crowd and the commentator."), UiStyle::MUTED);
  UiStyle::Text(windowManager, this, "audio_note2", 11, 57, 2.4f, Tr("Tus temas: copiá mp3, wav, wma o m4a a la carpeta media/music del juego.", "Your tracks: copy mp3, wav, wma or m4a files to the game's media/music folder."), UiStyle::GOLD);

  sliderVolume->SetFocus();
  this->Show();
}

AudioPage::~AudioPage() {
}

void AudioPage::OnVolume(Gui2Slider *slider, const std::string &key) {
  GetConfiguration()->Set(key.c_str(), slider->GetValue()); // la música toma el volumen nuevo sola
}

void AudioPage::OnMusic(Gui2Choice *choice, const std::string &key) {
  int i = choice->GetIndex();
  GetConfiguration()->Set(key.c_str(), i == 0 ? std::string("off") : i == 1 ? std::string("random") : tracks.at(i - 2).file);
  Music::Restart();
}

void AudioPage::Exit() {
  GetConfiguration()->SaveFile(GetConfigFilename());

  Gui2Page::Exit();
}


// ---------- idioma ----------

LanguagePage::LanguagePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  firstRun = pageData.properties->GetBool("firstrun", false);

  Gui2Image *bg = new Gui2Image(windowManager, "image_language_bg", 35, 30, 30, 34);
  bg->LoadImage("media/menu/backgrounds/black.png");
  this->AddView(bg);
  bg->Show();

  Gui2Caption *title = new Gui2Caption(windowManager, "caption_language", 37, 33, 26, 3, "Idioma / Language");
  this->AddView(title);
  title->Show();

  Gui2Button *es = new Gui2Button(windowManager, "button_language_es", 0, 0, 26, 4, "Español");
  Gui2Button *en = new Gui2Button(windowManager, "button_language_en", 0, 0, 26, 4, "English");
  es->sig_OnClick.connect(boost::bind(&LanguagePage::Choose, this, std::string("es")));
  en->sig_OnClick.connect(boost::bind(&LanguagePage::Choose, this, std::string("en")));

  Gui2Grid *grid = new Gui2Grid(windowManager, "grid_language", 37, 40, 26, 20);
  grid->AddView(es, 0, 0);
  grid->AddView(en, 1, 0);
  grid->UpdateLayout(0.5);
  this->AddView(grid);
  grid->Show();

  if (LangEN()) en->SetFocus(); else es->SetFocus();
  this->Show();
}

void LanguagePage::Choose(const std::string &code) {
  SetLanguage(code);
  if (!firstRun) {
    GoBack(); // vuelve a Opciones, que se vuelve a crear en el idioma nuevo
    return;
  }
  windowManager->GetPagePath()->Clear();
  CreatePage(IsReleaseVersion() ? e_PageID_Intro : e_PageID_MainMenu);
}
