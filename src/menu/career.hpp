// Modo carrera de ManagerCreadores (F8): la temporada de la Liga Creadores con sus torneos, alineación, tácticas,
// entrenamiento, vitrina, premios y estadísticas.
// La partida es una copia de la base de datos del juego (saves/carrera2027.sqlite) con tablas propias:
// career (club del usuario, temporada, plan), schedule (el orden de las fechas de la temporada), fixtures
// (partidos y resultados), goals (goleadores), titles (campeones) y awards (premios de fin de temporada).
// Mientras la carrera está abierta, GetDB() apunta a esa copia: así el partido usa la alineación,
// la formación y la táctica guardadas, y el entrenamiento cambia el nivel (base_stat) de los jugadores.
//
// Dos campeonatos que no se mezclan: la Liga Creadores (league_id 1) y la de los clubes reales (3), cada una con sus
// 20 clubes y los mismos torneos; arranca con 3 amistosos al azar y termina con la Final de Campeones entre los dos.
// Temporada (20 clubes por liga): Supercopa (campeón vs. ganador de la Copa del año anterior), Apertura (todos contra
// todos, 19 fechas), Intermedio (2 grupos de 10 según el Apertura y final), Clausura (19 fechas, localías al
// revés), Copa Creadores (eliminación directa: previa de 8, octavos, cuartos, semis y final, entre las fechas)
// y la Definición: semifinal Apertura vs. Clausura y final contra el primero de la Tabla Anual (Apertura +
// Intermedio + Clausura); quien gana las dos cosas no la juega. La carrera nueva empieza en 2027 con el
// Apertura en la fecha 15 (lo anterior ya se jugó, simulado) y la Supercopa 2027 ya disputada.
#ifndef _HPP_MENU_CAREER
#define _HPP_MENU_CAREER

#include <string>
#include <vector>

namespace Career {

  // C_Amistoso: la pretemporada (sólo el club del usuario, rivales al azar de las dos ligas; no suman a tablas ni goleadores).
  // C_Final: al terminar la temporada, el campeón de la Liga Creadores contra el de los clubes reales
  enum Comp { C_Apertura = 1, C_Intermedio, C_Clausura, C_Copa, C_Supercopa, C_Definicion, C_Anual, C_Amistoso, C_Final, C_Count };
  enum AwardKind { A_Balon, A_Bota, A_Guante, A_Joven, A_Defensor, A_Tecnico, A_Bimestre, A_Count }; // A_Bimestre: cada 2 meses, el que más seguidores ganó

  struct Fixture {
    int id = -1, season = 0, slot = 0, comp = 0, stage = 0, group = 0, home = 0, away = 0;
    int homeGoals = -1, awayGoals = -1, homePens = -1, awayPens = -1;
    bool played = false;
    int Winner() const; // eliminación directa: goles y, si hubo empate, penales
  };

  struct TableRow {
    int team = 0;
    std::string name;
    int played = 0, won = 0, drawn = 0, lost = 0, goalsFor = 0, goalsAgainst = 0, points = 0;
  };

  struct SquadPlayer {
    int id = 0, order = 0, age = 0;
    std::string name, role;
    float level = 0; // base_stat
  };

  // la fecha en curso: puede no tocarle al usuario (quedó afuera de la Copa, o es la final de otros)
  struct Matchday {
    int slot = -1, comp = 0, stage = 0;
    Fixture user;          // id == -1 si el usuario no juega esta fecha
    bool seasonOver = false;
  };

  struct Title { int season = 0, comp = 0, team = 0; };
  struct Award { int season = 0, kind = 0, player = -1, team = 0; std::string value; };
  struct Scorer { int player = 0, team = 0, goals = 0; };
  struct Follower { int player = 0, team = 0, total = 0, last = 0, period = 0; float rating = 0; }; // last: lo del último partido; period: lo del bimestre
  struct Record { int played = 0, won = 0, drawn = 0, lost = 0, goalsFor = 0, goalsAgainst = 0; };

  extern const int FORMATION_COUNT; // las mismas 5 en F8 y en F11
  const char *FormationName(int index, bool f11);
  int Outfield(bool f11);   // jugadores de campo: 7 en F8, 10 en F11
  bool IsF11();             // la carrera abierta se juega en fútbol 11
  int Starters();           // titulares de la carrera abierta (arquero incluido)
  extern const char *STYLE_NAMES[];
  extern const int STYLE_COUNT;

  bool SaveExists();
  bool IsActive();
  void TrimLeagues(int club); // partida nueva (carrera y leyenda): sin selecciones y con 20 clubes del mundo al azar, incluido este
  void New(bool f11, int clubID);   // copia la base de datos, arma la temporada 2027 (ya empezada) y abre la carrera
  void Open();            // abre la partida guardada
  void Close();           // vuelve a la base de datos original

  int ClubID();
  int UserLeague();       // 1: Liga Creadores, 3: clubes del mundo

  // el técnico del usuario (tabla manager de la partida): se arma en la pantalla "Mi manager" y sale en el túnel y en el banco
  struct Manager {
    std::string firstName, lastName, hairstyle = "short01", haircolor = "black"; // hairstyle lleva la barba: "short01+barba"
    int skin = 1, outfit = 0, face[4] = { 0, 0, 0, 0 }; // skin 1-4; face como players.eyes/eyecolor/nose/lips (0 = auto)
    float height = 1.78f;
  };
  extern const char *OUTFIT_NAMES[5]; // ropa_N.png de tools/creadores/manager_ropa.js
  std::string OutfitFile(int outfit);
  bool HasManager(); // false en partidas viejas o recién creadas, hasta pasar por la pantalla
  Manager GetManager();
  void SetManager(const Manager &m);
  int Season();
  std::string TeamName(int teamID);
  std::string PlayerName(int playerID);
  std::string CompName(int comp);
  std::string StageName(int comp, int stage, int group = 0); // "Fecha 3", "Octavos de final", "Grupo A · Fecha 2"
  int CompStages(int comp);

  Matchday Current();
  bool SeasonOver();
  void NewSeason();       // la temporada siguiente
  std::vector<Fixture> LastUserResults(int count);
  std::vector<Fixture> CompFixtures(int comp, int season = 0); // 0: la actual
  std::vector<TableRow> Table(int comp, int group = 0);        // Apertura, Clausura, Anual o un grupo del Intermedio (1 o 2)
  int TablePosition(int comp, int team, int group = 0);       // 1.. (0 si no está)

  // partido del usuario: se marca al empezar y se registra al terminar
  void BeginUserMatch(int fixtureID);
  int PendingUserMatch();  // -1 si no hay
  bool PendingKnockout();  // el partido del usuario es de eliminación directa (prórroga y penales si empatan)
  void CancelUserMatch();
  void FinishUserMatch(int homeGoals, int awayGoals);
  void OnGoal(int side, int playerID, bool ownGoal); // desde el partido: 0 local, 1 visitante
  void SimulateMatchday(); // la fecha en curso entera, también el partido del usuario si le toca

  // vitrina, premios y estadísticas
  std::vector<Title> Titles(int team = 0);          // 0: todos
  std::vector<Award> Awards(int season = 0);        // 0: todas las temporadas
  std::vector<Follower> SquadFollowers();           // seguidores del plantel propio, de más a menos
  Follower PeriodLeader();                          // el que más seguidores ganó en el bimestre en curso
  std::string FollowersText(int n);                 // 12.345
  std::string AwardName(int kind);
  std::vector<Scorer> TopScorers(int season, int team = 0, int limit = 10); // season 0: todas
  Record ClubRecord(int team, int comp = 0, int venue = 0); // comp 0: todas; venue 1 local, 2 visitante
  Fixture BiggestWin(int team, bool win);
  std::string Streak(int team);                     // "3 victorias seguidas", ...
  std::vector<int> Seasons();

  std::vector<SquadPlayer> Squad();
  void SwapPlayers(int playerID1, int playerID2);
  int Formation();
  void FormationSlot(int formation, int slot, float &x, float &y, bool f11); // slot 0..Outfield-1 (sin arquero); x 0 arco propio .. 1 rival, y 0 izq .. 1 der
  const char *FormationRole(int formation, int slot, bool f11); // "CB", "CM", ...
  void SetFormation(int index);
  int Style();
  void SetStyle(int index);

  // entrenamiento: un minijuego en la cancha por fecha; mejora a un grupo según los aciertos
  bool DrillAvailable();
  int DrillOpponent();
  void BeginDrill(int kind);   // Drill::Kind
  void FinishDrill(int score);

  const std::string &News();

  // la cancha del club (tools/blender/barrio_gf.py): 10 etapas, del potrero al súper estadio. No se compra: se mejora
  // cuando se cumplen los objetivos de la etapa siguiente (partidos ganados, goles, fechas arriba en la tabla, títulos)
  const int STADIUM_STAGES = 10;
  struct StadiumGoal { std::string text; int have = 0, need = 0; bool Done() const { return have >= need; } };
  int StadiumStage();                              // 1..STADIUM_STAGES
  std::string StadiumStageName(int stage);
  std::string StadiumStageDesc(int stage);
  std::string StadiumImage(int stage);             // media/menu/career/estadio_NN.jpg
  std::vector<StadiumGoal> StadiumGoals();         // los de la etapa siguiente (vacío en la última)
  bool CanUpgradeStadium();
  void UpgradeStadium();
  std::string MatchStadium(); // carpeta del estadio del partido de la carrera en curso: de local la del club, de visitante una de las tres; "" sin carrera
}

#endif
