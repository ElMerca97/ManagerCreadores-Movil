// Cara del jugador. Las piezas las arma tools/creadores/cuerpo/cara.js: face0N.png (piel con las facciones de una foto),
// caras/ojos.png (tipos x colores), caras/labios.png (tipos x pieles) y caras/caras.txt (dónde va cada recorte).
// La textura se compone una vez por combinación y la comparten los jugadores que la usan; la nariz es una submalla
// aparte del cuerpo (textura "nose.png") que se deforma según el tipo.
#ifndef _HPP_CARA
#define _HPP_CARA

#include <string>
#include <vector>

#include "managers/resourcemanagerpool.hpp"
#include "scene/resources/surface.hpp"
#include "scene/resources/geometrydata.hpp"

namespace Cara {

  // skin 1..4; eyes, eyeColor, lips desde 0 (como PlayerData::GetFace)
  boost::intrusive_ptr< blunted::Resource<blunted::Surface> > Texture(int skin, int eyes, int eyeColor, int lips);

  // posiciones (los primeros count * 3 floats de la submalla) de la nariz, en el marco del modelo
  void ShapeNose(float *positions, int count, int nose);

  // cabeza de Quaternius (tools/creadores/cuerpo/cabeza_q.js): deforma ojos, nariz y labios según el tipo (desde 0, como
  // GetFace). eyeballs: la submalla de los ojos (textura "qeye.png"), que solo se mueve con el tipo de ojo
  void ShapeHead(float *positions, int count, int eyes, int nose, int lips, bool eyeballs);

  // cara escaneada de fotos (tools/creadores/cuerpo/escaneo.js): media/objects/players/caras3d/<nombre_apellido>.png/.txt.
  // Fija piel, peinado, color de pelo y de ojos (el editor no los deja cambiar) y la forma de la cabeza
  struct Scan {
    std::string texture, hairstyle, haircolor;
    int skin = 2, eyeColor = 0;  // skin 1..4, eyeColor desde 0
    std::vector<float> from, to; // vértices movidos, en el marco del peinado (x, y, z por vértice)
  };
  const Scan *FindScan(const std::string &first, const std::string &last); // 0 si el jugador no tiene
  void ShapeScan(float *positions, int count, const Scan &scan); // la submalla de la cabeza ("qhead.png")

  // peinado tal como lo guarda el editor: "<peinado>" o "<peinado>+<barba>". La combinación se arma una vez juntando
  // hairstyles/<peinado>.ase y hairstyles/barbas/<barba>.ase (tools/creadores/cuerpo/pelo.js) y queda registrada con el
  // nombre de siempre, hairstyles/<peinado>+<barba>.ase, así el resto del código la busca igual que antes
  boost::intrusive_ptr< blunted::Resource<blunted::GeometryData> > HairStyle(const std::string &style);

}

#endif
