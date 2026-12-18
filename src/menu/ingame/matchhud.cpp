#include "matchhud.hpp"

#include "utils/gui2/windowmanager.hpp"

#include "../../onthepitch/match.hpp"
#include "../../onthepitch/aim.hpp"
#include "../../onthepitch/humangamer.hpp"
#include "../../onthepitch/player/controller/humancontroller.hpp"
#include "../../lang.hpp"
#include "../../main.hpp"
#include "../../gamedefines.hpp"

#include <algorithm>
#include <cmath>

namespace {
  // la tecla que el jugador tiene puesta (Ajustes > Controles > Teclado): la ayuda decía "D" aunque el tiro es la A
  std::string KeyName(e_ButtonFunction f) {
    std::string n = SDL_GetKeyName((SDL_Keycode)GetConfiguration()->GetInt(("input_keyboard_" + int_to_str(f)).c_str(), (SDL_Keycode)defaultKeyIDs[f]));
    std::transform(n.begin(), n.end(), n.begin(), ::toupper);
    return n;
  }
  std::string ShotKey() { return KeyName(e_ButtonFunction_Shot); }
  std::string DribbleKey() { return KeyName(e_ButtonFunction_Dribble); }

  const float boxW = 32, boxH = 7, boxY = 91;
  float boxX[2] = { 2, 100 - 2 - boxW }; // el constructor los lleva a las esquinas reales de la pantalla
  const float barH = 1.6f, barY = boxY - barH - 0.6f;

  // el que controla una persona; si no, el que la IA tiene designado para ir a la pelota
  Player *Controlled(Team *team) {
    for (HumanGamer *gamer : team->GetHumanGamers()) if (gamer->GetSelectedPlayer()) return gamer->GetSelectedPlayer();
    return team->GetDesignatedTeamPossessionPlayer();
  }
}

Gui2MatchHud::Gui2MatchHud(Gui2WindowManager *windowManager, Match *match) : Gui2View(windowManager, "game_matchhud", 0, 0, 100, 100), match(match) {
  const Vector3 text(244, 245, 247), gold(240, 205, 114), outline(10, 11, 15);
  // la interfaz es un área 5:4 centrada (0-100 %); en pantallas más anchas lo que sobra a cada lado queda fuera de ese 0-100
  int px, py, pw, ph;
  windowManager->GetCoordinates(0, 0, 100, 100, px, py, pw, ph);
  float side = pw > 0 ? px * 100.0f / pw : 0;
  boxX[0] = 1.5f - side;
  boxX[1] = 100 + side - 1.5f - boxW;
  float logoH = boxH - 1.6f, logoW = logoH / windowManager->GetAspectRatio();

  for (int t = 0; t < 2; t++) {
    shown[t] = 0;
    std::string id = "game_hud" + int_to_str(t);
    Gui2Image *bg = new Gui2Image(windowManager, id + "_bg", boxX[t], boxY, boxW, boxH);
    bg->LoadImage("media/menu/scoreboard_bg.png");
    AddView(bg);
    bg->Show();

    Gui2Image *logo = new Gui2Image(windowManager, id + "_logo", boxX[t] + 0.9f, boxY + 0.8f, logoW, logoH);
    logo->LoadLogo(match->GetTeam(t)->GetTeamData()->GetLogoUrl(), 1.0f); // la barra no da para más alto
    AddView(logo);
    logo->Show();

    number[t] = new Gui2Caption(windowManager, id + "_num", boxX[t] + logoW + 1.6f, boxY + 1.2f, 6, 4.6f, "");
    number[t]->SetColor(gold);
    number[t]->SetOutlineColor(outline);
    AddView(number[t]);
    number[t]->Show();

    name[t] = new Gui2Caption(windowManager, id + "_name", boxX[t] + logoW + 8.0f, boxY + 2.1f, boxW - logoW - 9, 2.8f, "");
    name[t]->SetColor(text);
    name[t]->SetOutlineColor(outline);
    AddView(name[t]);
    name[t]->Show();

    // energía, debajo del nombre (como el FIFA bajo el indicador del jugador)
    float sx = boxX[t] + logoW + 8.0f, sy = boxY + boxH - 1.7f, sw = boxW - logoW - 10.0f;
    Gui2Image *back = new Gui2Image(windowManager, id + "_stamina_back", sx, sy, sw, 0.7f);
    back->LoadImage("media/menu/ui/grey.png");
    AddView(back);
    back->Show();
    const char *colors[3] = { "red", "gold", "green" };
    for (int c = 0; c < 3; c++) {
      stamina[t][c] = new Gui2Image(windowManager, id + "_stamina" + int_to_str(c), sx, sy, sw, 0.7f);
      stamina[t][c]->LoadImage(std::string("media/menu/ui/") + colors[c] + ".png");
      AddView(stamina[t][c]);
    }
    staminaShown[t] = -1;
  }

  barBack = new Gui2Image(windowManager, "game_hud_barback", boxX[0], barY, boxW, barH);
  barBack->LoadImage("media/menu/scoreboard_bg.png");
  AddView(barBack);
  barFill = new Gui2Image(windowManager, "game_hud_barfill", boxX[0] + 0.4f, barY + 0.35f, boxW - 0.8f, barH - 0.7f);
  barFill->LoadImage("media/objects/helpers/yellow.png");
  AddView(barFill);
  // zonas de la barra: verde = buena potencia; roja = de más, la pelota se va arriba (Aim::ShotVector, desde 0.85)
  zoneGood = new Gui2Image(windowManager, "game_hud_zonegood", 0, 0, (boxW - 0.8f) * 0.35f, 0.5f);
  zoneGood->LoadImage("media/menu/ui/green.png");
  AddView(zoneGood);
  zoneOver = new Gui2Image(windowManager, "game_hud_zoneover", 0, 0, (boxW - 0.8f) * 0.15f, 0.5f);
  zoneOver->LoadImage("media/menu/ui/red.png");
  AddView(zoneOver);
  curveText = new Gui2Caption(windowManager, "game_hud_curve", 0, 0, 30, 2.6f, "");
  curveText->SetColor(gold);
  curveText->SetOutlineColor(outline);
  AddView(curveText);
  curveShown = -9;
  freeKickShown = false;
  const float ballH = 7.0f, ballW = ballH / windowManager->GetAspectRatio();
  spinBall = new Gui2Image(windowManager, "game_hud_spinball", 0, 0, ballW, ballH);
  spinBall->LoadImage("media/menu/ui/aim_ball.png");
  AddView(spinBall);
  spinDot = new Gui2Image(windowManager, "game_hud_spindot", 0, 0, ballW * 0.25f, ballH * 0.25f);
  spinDot->LoadImage("media/menu/ui/aim_dot.png");
  AddView(spinDot);
  spinShown = -1;
  aimHelp = new Gui2Caption(windowManager, "game_hud_aimhelp", boxX[0], barY - 3.0f, 60, 2.6f, Tr("Flechas: apuntar  ·  Mantené " + ShotKey() + ": potencia", "Arrows: aim  ·  Hold " + ShotKey() + ": power"));
  aimHelp->SetColor(text);
  aimHelp->SetOutlineColor(outline);
  AddView(aimHelp);
  barPercent = -1;
  barTeam = -1;

  Show();
  barBack->Hide();
  barFill->Hide();
  aimHelp->Hide();
  zoneGood->Hide();
  zoneOver->Hide();
  curveText->Hide();
  spinBall->Hide();
  spinDot->Hide();
  for (int t = 0; t < 2; t++) for (int c = 0; c < 3; c++) stamina[t][c]->Hide();
}

// modo efecto (Aim::SpinView): la pelota con el punto de golpe al costado de la barra; arriba de todo, qué hacen las flechas
void Gui2MatchHud::PutSpin(int team) {
  bool on = Aim::SpinView();
  float dx = -Aim::Curve(), dy = Aim::Topspin(); // pegarle a la derecha curva a la izquierda
  int state = on ? 1 + int(std::round((dx + 1) * 20)) * 100 + int(std::round((dy + 1) * 20)) : 0;
  if (state == spinShown) return;
  bool modeChanged = spinShown < 0 || (spinShown > 0) != on;
  spinShown = state;
  if (modeChanged) {
#ifdef __ANDROID__
    aimHelp->SetCaption(on ? Tr("MODO EFECTO  ·  Stick: dónde le pegás (costados: efecto, arriba: cae, abajo: flota)  ·  Mantené TIRO: potencia",
                                "SPIN MODE  ·  Stick: contact point (sides: curve, top: dip, bottom: float)  ·  Hold SHOT: power")
                           : Tr("Stick: apuntar  ·  Mantené TIRO: potencia  ·  TIRO ↓: rosca  ·  EFECTO: punto de golpe", "Stick: aim  ·  Hold SHOT: power  ·  SHOT ↓: finesse  ·  SPIN: contact point"));
#else
    aimHelp->SetCaption(on ? Tr("MODO EFECTO  ·  Flechas: dónde le pegás (costados: efecto, arriba: cae, abajo: flota)  ·  Mantené " + ShotKey() + ": potencia  ·  R: apuntar",
                                "SPIN MODE  ·  Arrows: contact point (sides: curve, top: dip, bottom: float)  ·  Hold " + ShotKey() + ": power  ·  R: aim")
                           : Tr("Flechas: apuntar  ·  Mantené " + ShotKey() + ": potencia (y flechas: efecto)  ·  " + DribbleKey() + " + " + ShotKey() + ": rosca  ·  R: modo efecto", "Arrows: aim  ·  Hold " + ShotKey() + ": power (arrows: curve)  ·  " + DribbleKey() + " + " + ShotKey() + ": finesse  ·  R: spin mode"));
#endif
    aimHelp->SetPosition(team == 0 ? boxX[0] : boxX[1] + boxW - aimHelp->GetTextWidthPercent(), barY - 3.0f);
  }
  if (!on) { spinBall->Hide(); spinDot->Hide(); return; }
  float bh = 7.0f, bw = bh / windowManager->GetAspectRatio(); // la pelota, arriba de la barra del lado del que patea
  float bx = team == 0 ? boxX[0] + boxW - bw : boxX[1], by = barY - 3.6f - bh;
  spinBall->SetPosition(bx, by);
  spinBall->Show();
  float dw = bw * 0.25f, dh = bh * 0.25f, r = 0.36f;
  spinDot->SetPosition(bx + bw * (0.5f + dx * r) - dw * 0.5f, by + bh * (0.5f - dy * r) - dh * 0.5f);
  spinDot->Show();
}

void Gui2MatchHud::Put() {
  for (int t = 0; t < 2; t++) {
    Player *p = Controlled(match->GetTeam(t));
    if (p == shown[t]) continue;
    shown[t] = p;
    if (!p) { number[t]->SetCaption(""); name[t]->SetCaption(""); continue; }
    PlayerData *data = p->GetPlayerData();
    std::string full = data->GetFirstName();
    full += (full.empty() ? "" : " ") + data->GetLastName();
    number[t]->SetCaption(match->GetTeam(t)->GetShirtNumberText(p));
    name[t]->SetCaption(full);
  }
  for (int t = 0; t < 2; t++) {
    Player *p = shown[t];
    int percent = p ? int(clamp(p->GetFatigueFactorInv(), 0.0f, 1.0f) * 50) * 2 : -1;
    if (percent == staminaShown[t]) continue;
    staminaShown[t] = percent;
    int tier = percent >= 60 ? 2 : percent >= 35 ? 1 : 0;
    for (int c = 0; c < 3; c++) {
      if (percent < 0 || c != tier) { stamina[t][c]->Hide(); continue; }
      stamina[t][c]->SetSize(std::max(0.2f, (boxW - (boxH - 1.6f) / windowManager->GetAspectRatio() - 10.0f) * percent / 100.0f), 0.7f);
      stamina[t][c]->Show();
    }
  }

  // barra de potencia sobre el recuadro del equipo que patea: puntería de pelota parada o, si no, cualquier pase o tiro que
  // una persona esté cargando (la fuerza elige a quién va el pase y cuán alto sale el tiro)
  int team = Aim::TeamID();
  float charge = Aim::Power();
  bool aiming = team >= 0;
  for (int t = 0; t < 2 && !aiming; t++) {
    for (HumanGamer *gamer : match->GetTeam(t)->GetHumanGamers()) {
      Player *p = gamer->GetSelectedPlayer();
      HumanController *hc = p ? dynamic_cast<HumanController*>(p->GetExternalController()) : 0;
      if (hc && hc->GetCharge() > 0) { team = t; charge = hc->GetCharge(); }
    }
  }
  if (team != barTeam || (team >= 0 && aiming != (aimHelp->IsVisible()))) {
    barTeam = team;
    if (team < 0) { barBack->Hide(); barFill->Hide(); aimHelp->Hide(); zoneGood->Hide(); zoneOver->Hide(); curveText->Hide(); spinBall->Hide(); spinDot->Hide(); spinShown = -1; return; }
    barBack->SetPosition(boxX[team], barY);
    barFill->SetPosition(boxX[team] + 0.4f, barY + 0.35f);
    zoneGood->SetPosition(boxX[team] + 0.4f + (boxW - 0.8f) * 0.5f, barY + barH);
    zoneOver->SetPosition(boxX[team] + 0.4f + (boxW - 0.8f) * 0.85f, barY + barH);
    zoneGood->Show();
    zoneOver->Show();
    freeKickShown = Aim::FreeKick();
    // la ayuda nombra los controles de quien patea: teclado o mando (con dos jugadores pueden ser distintos)
    bool pad = false;
    for (HumanGamer *gamer : match->GetTeam(team)->GetHumanGamers()) pad |= gamer->GetHIDevice()->GetDeviceType() == e_HIDeviceType_Gamepad;
    if (pad) aimHelp->SetCaption(Aim::Ground() ? Tr("Stick: mover el círculo  ·  Mantené un pase o tiro: comba (y stick: efecto)", "Stick: move the circle  ·  Hold pass/shot: loft (stick: curve)")
                        : freeKickShown ? Tr("Stick: apuntar  ·  Mantené B: potencia (y stick: efecto)  ·  RT + B: rosca  ·  Back: modo efecto", "Stick: aim  ·  Hold B: power (stick: curve)  ·  RT + B: finesse  ·  Back: spin mode") : Tr("Stick: apuntar  ·  Mantené B: potencia", "Stick: aim  ·  Hold B: power"));
#ifdef __ANDROID__
    else aimHelp->SetCaption(Aim::Ground() ? Tr("Stick: mover el círculo  ·  Mantené PASE o TIRO: comba (y stick: efecto)", "Stick: move the circle  ·  Hold PASS/SHOT: loft (stick: curve)")
                        : freeKickShown ? Tr("Stick: apuntar  ·  Mantené TIRO: potencia  ·  TIRO ↓: rosca  ·  EFECTO: punto de golpe", "Stick: aim  ·  Hold SHOT: power  ·  SHOT ↓: finesse  ·  SPIN: contact point") : Tr("Stick: apuntar  ·  Mantené TIRO: potencia", "Stick: aim  ·  Hold SHOT: power"));
#else
    else aimHelp->SetCaption(Aim::Ground() ? Tr("Flechas: mover el círculo  ·  Mantené un pase o tiro: comba (y flechas: efecto)", "Arrows: move the circle  ·  Hold pass/shot: loft (arrows: curve)")
                        : freeKickShown ? Tr("Flechas: apuntar  ·  Mantené " + ShotKey() + ": potencia (y flechas: efecto)  ·  " + DribbleKey() + " + " + ShotKey() + ": rosca  ·  R: modo efecto", "Arrows: aim  ·  Hold " + ShotKey() + ": power (arrows: curve)  ·  " + DribbleKey() + " + " + ShotKey() + ": finesse  ·  R: spin mode") : Tr("Flechas: apuntar  ·  Mantené " + ShotKey() + ": potencia", "Arrows: aim  ·  Hold " + ShotKey() + ": power"));
#endif
    curveShown = -9;
    aimHelp->SetPosition(team == 0 ? boxX[0] : boxX[1] + boxW - aimHelp->GetTextWidthPercent(), barY - 3.0f);
    barBack->Show();
    if (aiming) aimHelp->Show(); else { aimHelp->Hide(); zoneGood->Hide(); zoneOver->Hide(); curveText->Hide(); freeKickShown = false; }
    barPercent = -1;
  }
  if (team < 0) return;
  PutSpin(team);
  float curve = std::round(Aim::Curve() * 10) / 10, top = Aim::SpinView() ? std::round(Aim::Topspin() * 10) / 10 : 0;
  if (freeKickShown && curve * 100 + top != curveShown) {
    curveShown = curve * 100 + top;
    int amount = int(std::fabs(curve) * 100), topAmount = int(std::fabs(top) * 100);
    std::string caption = amount == 0 ? Tr("Sin efecto", "No curve") : (curve < 0 ? Tr("Efecto a la izquierda ", "Curve left ") : Tr("Efecto a la derecha ", "Curve right ")) + int_to_str(amount) + "%";
    if (topAmount > 0) caption += (top > 0 ? Tr("  ·  cae ", "  ·  dip ") : Tr("  ·  flota ", "  ·  float ")) + int_to_str(topAmount) + "%";
    curveText->SetCaption(caption);
    curveText->SetPosition(team == 0 ? boxX[0] + boxW + 1.5f : boxX[1] - 1.5f - curveText->GetTextWidthPercent(), barY - 0.6f);
    curveText->Show();
  }
  int percent = int(charge * 50) * 2;
  if (percent == barPercent) return;
  barPercent = percent;
  if (percent <= 0) { barFill->Hide(); return; }
  barFill->SetSize((boxW - 0.8f) * percent / 100.0f, barH - 0.7f);
  barFill->Show();
}
