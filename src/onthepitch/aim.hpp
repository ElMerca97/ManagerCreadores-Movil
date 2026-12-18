// Puntería de penales y tiros libres cerca del arco, como en el FIFA: un aro amarillo en el arco que se mueve con las
// flechas (como se ven en pantalla: a lo ancho del arco y arriba/abajo) y una barra de potencia
// que se llena mientras se mantiene el botón de tiro. Al patear, la pelota sale hacia el aro (con error según la
// potencia y el remate del jugador). Solo para el jugador humano que patea.
// Córners y tiros libres lejanos: un círculo en el pasto donde va a caer la pelota; se lo mueve con las flechas y sale
// con cualquier pase o tiro (la carga elige la comba: poca = bombeado, mucha = tenso).
#ifndef _HPP_ONTHEPITCH_AIM
#define _HPP_ONTHEPITCH_AIM

#include "base/math/vector3.hpp"

class Match;
class Player;

namespace Aim {
  void Attach(Match *match); // al crear el partido: cuelga el aro de la escena
  void Detach(Match *match);
  void Shutdown();           // main.cpp, al cerrar el juego (antes de apagar la escena)

  // HumanController, cada 10 ms: el jugador que controla, dirección de las flechas y potencia (0-1, carga del botón)
  void Update(Match *match, Player *player, const blunted::Vector3 &input, float power);
  void Tick(Match *match);   // Match::Process: apaga el aro si ya no hay jugada a balón parado
  // se soltó (0 pase corto, 1 al hueco, 2 centro, 3 tiro): la próxima patada va al aro; placed = colocado (Regate + tiro):
  // en el tiro libre, si no se eligió efecto, rosca sola hacia adentro (sale por afuera y se cierra al aro)
  void Fire(Player *player, int kind = 3, bool placed = false);

  bool Active();
  bool For(Player *player);   // ¿este jugador está apuntando (o ya pateó y falta el toque)?
  float Power();
  float Curve();              // efecto del tiro libre, -1 (izquierda) a 1 (derecha)
  // modo efecto, como el FC (tecla R / Back del mando): las flechas mueven el punto donde se le pega a la pelota
  // (costados = efecto, arriba = cae, abajo = flota) y se ve la línea del recorrido; otra vez R vuelve a apuntar el aro
  void ToggleSpinView();
  bool SpinView();            // ¿modo efecto en un tiro libre con aro?
  float Topspin();            // -1 (golpe abajo: flota) a 1 (golpe arriba: cae)
  bool FreeKick();            // ¿se le puede dar efecto (tiro libre o córner) y no es un penal?
  bool Ground();              // ¿círculo en el pasto (córner / tiro libre lejano) y no aro en el arco?
  int TeamID();               // equipo del que patea (-1 si no hay)
  blunted::Vector3 Target();
  blunted::Vector3 RingPosition(); // donde se dibuja el aro (con el temblor de la compostura)

  const float CURVE_MAX = 70.0f; // zRot (rad/s) con el efecto al 100 %: ~3 m de curva a 18 m
  // signo del efecto (1 = curva a la derecha vista desde atrás) que cierra la pelota hacia el centro del arco
  float InwardCurve(const blunted::Vector3 &ballPos, const blunted::Vector3 &aim);
  // cuánto se corre la pelota hacia la izquierda de su dirección al recorrer dist (m) con ese giro (misma física que Ball)
  float Lateral(float startZ, float speed, float vz, float dist, float zRot);

  // velocidad de la pelota para el toque del tiro y su giro (zRot, rad/s) para el efecto; apaga la puntería
  // xRot / yRot: el giro de arriba o abajo del modo efecto (como Ball::SetRotation)
  blunted::Vector3 ShotVector(Player *player, const blunted::Vector3 &ballPos, float &zRot, float *xRot = 0, float *yRot = 0);
}

#endif
