#include "career.hpp"
#include "../lang.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <random>
#include <boost/filesystem.hpp>

#include "../main.hpp"
#include "utils/database.hpp"
#include "base/utils.hpp"
#include "base/log.hpp"
#include "../onthepitch/drill.hpp"

using namespace blunted;

namespace Career {

  const char *SAVE_FILE = "saves/carrera2027.sqlite"; // otra partida que la de la liga simple: aquella queda en saves/carrera.sqlite
  const char *BASE_FILE = "databases/default/database.sqlite";

  // Formaciones F8 (arquero + 7, gamedefines playerNum), las de Final y del importador. x: 0 arco propio .. 1 arco rival; y: 0 izq .. 1 der.
  struct Slot { const char *role; float x, y; };
  const char *FORMATION_NAMES[] = { "3-2-2", "3-3-1", "2-3-2", "3-1-3", "2-4-1" };
  const char *FORMATION_NAMES11[] = { "4-4-2", "4-3-3", "4-2-3-1", "3-5-2", "5-3-2" };
  const int FORMATION_COUNT = 5;
  const Slot FORMATIONS[5][7] = {
    { {"CB", .22f, .2f}, {"CB", .20f, .5f}, {"CB", .22f, .8f}, {"CM", .45f, .35f}, {"CM", .45f, .65f}, {"CF", .72f, .33f}, {"CF", .72f, .67f} },
    { {"CB", .22f, .2f}, {"CB", .20f, .5f}, {"CB", .22f, .8f}, {"LM", .47f, .18f}, {"CM", .44f, .5f}, {"RM", .47f, .82f}, {"CF", .74f, .5f} },
    { {"CB", .22f, .32f}, {"CB", .22f, .68f}, {"LM", .46f, .15f}, {"CM", .42f, .5f}, {"RM", .46f, .85f}, {"CF", .72f, .35f}, {"CF", .72f, .65f} },
    { {"CB", .22f, .2f}, {"CB", .20f, .5f}, {"CB", .22f, .8f}, {"DM", .42f, .5f}, {"LM", .68f, .15f}, {"CF", .72f, .5f}, {"RM", .68f, .85f} },
    { {"CB", .22f, .32f}, {"CB", .22f, .68f}, {"LM", .46f, .12f}, {"CM", .42f, .38f}, {"CM", .42f, .62f}, {"RM", .46f, .88f}, {"CF", .74f, .5f} },
  };
  // F11 (arquero + 10), en la cancha grande; separadas para que las cartas de la alineación no se pisen
  const Slot FORMATIONS11[5][10] = {
    { {"LB", .24f, .12f}, {"CB", .20f, .37f}, {"CB", .20f, .63f}, {"RB", .24f, .88f}, {"LM", .47f, .12f}, {"CM", .44f, .37f}, {"CM", .44f, .63f}, {"RM", .47f, .88f}, {"CF", .73f, .35f}, {"CF", .73f, .65f} },
    { {"LB", .24f, .12f}, {"CB", .20f, .37f}, {"CB", .20f, .63f}, {"RB", .24f, .88f}, {"CM", .46f, .25f}, {"DM", .40f, .5f}, {"CM", .46f, .75f}, {"LM", .70f, .14f}, {"CF", .75f, .5f}, {"RM", .70f, .86f} },
    { {"LB", .24f, .12f}, {"CB", .20f, .37f}, {"CB", .20f, .63f}, {"RB", .24f, .88f}, {"DM", .39f, .35f}, {"DM", .39f, .65f}, {"LM", .58f, .14f}, {"AM", .58f, .5f}, {"RM", .58f, .86f}, {"CF", .76f, .5f} },
    { {"CB", .22f, .2f}, {"CB", .20f, .5f}, {"CB", .22f, .8f}, {"LM", .52f, .08f}, {"CM", .43f, .3f}, {"DM", .37f, .5f}, {"CM", .43f, .7f}, {"RM", .52f, .92f}, {"CF", .73f, .35f}, {"CF", .73f, .65f} },
    { {"LB", .28f, .08f}, {"CB", .21f, .29f}, {"CB", .20f, .5f}, {"CB", .21f, .71f}, {"RB", .28f, .92f}, {"CM", .46f, .25f}, {"CM", .43f, .5f}, {"CM", .46f, .75f}, {"CF", .73f, .35f}, {"CF", .73f, .65f} },
  };

  const char *STYLE_NAMES[] = { "Defensivo", "Equilibrado", "Ofensivo", "Presión alta" };
  const int STYLE_COUNT = 4;
  // dribble_offensiveness, defense_depth, defense_microfocus (presión), offense_depth, offense_width
  const float STYLES[4][5] = {
    { .55f, .45f, .45f, .50f, .60f },
    { .65f, .55f, .55f, .60f, .70f },
    { .80f, .65f, .60f, .70f, .80f },
    { .70f, .70f, .85f, .65f, .75f },
  };


  bool active = false;
  bool f11 = false; // modalidad de la carrera abierta (tabla formato; las partidas de antes no la tienen: F8)
  int pendingFixture = -1;
  std::vector<std::pair<int, int>> pendingGoals; // del partido del usuario: (lado, jugador; -1 en contra o sin dato)
  std::string news;
  std::string pendingFollowersNews; // lo arma FollowersAfterMatch; va después del resultado
  std::mt19937 rng(std::random_device{}());

  const int FIRST_SEASON = 2027;
  const int START_STAGE = 1; // la carrera nueva arranca en esta fecha del Apertura: la primera, temporada recién empezada

  // ---------- base de datos ----------

  std::vector<std::vector<std::string>> Q(const std::string &sql) {
    DatabaseResult *r = GetDB()->Query(sql);
    std::vector<std::vector<std::string>> rows = r->data;
    delete r;
    return rows;
  }

  int QInt(const std::string &sql, int fallback = 0) {
    auto rows = Q(sql);
    return rows.empty() || rows[0].empty() || rows[0][0].empty() ? fallback : atoi(rows[0][0].c_str());
  }

  std::string S(int i) { return int_to_str(i); }

  std::string F(float f) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%.6f", f);
    return buf;
  }

  std::string Esc(std::string s) {
    for (size_t p = s.find('\x27'); p != std::string::npos; p = s.find('\x27', p + 2)) s.insert(p, "'");
    return s;
  }

  void StadiumTable();
  void FollowersTable();
  void FollowersCheckPeriod(int season, int slot);
  void FollowersAfterMatch(std::string &sql, const Fixture &f, int hg, int ag, const std::map<int, int> &scorers, bool userFixture);
  void FollowersSeasonEnd(int season, int slot);

  bool SaveExists() { return boost::filesystem::exists(SAVE_FILE); }
  bool IsActive() { return active; }


  void CreateSeason(int season, bool first);
  void SaveNews();
  int Season();

  // partidas de antes de las dos ligas: la temporada en curso mezclaba los 40 clubes en un solo torneo.
  // Se vuelve a armar desde cero con cada liga por separado (se pierde lo jugado de esa temporada, no el plantel ni los seguidores)
  void SplitLeagues() {
    if (QInt("select count(*) from sqlite_master where name = 'fixtures'") == 0) return; // carrera nueva: todavía no hay tablas
    int season = Season();
    std::string s = std::to_string(season);
    if (QInt("select count(*) from fixtures f join teams h on h.id = f.home join teams a on a.id = f.away where f.season = " + s + " and f.comp in (1, 3) and h.league_id <> a.league_id") == 0) return;
    Q("begin transaction; delete from goals where season = " + s + "; delete from fixtures where season = " + s + "; delete from schedule where season = " + s + "; delete from titles where season = " + s + "; commit;");
    CreateSeason(season, true);
    news = Tr("Nuevo formato: cada liga juega su propio campeonato y los dos campeones se enfrentan en la Final de Campeones. La temporada ", "New format: each league plays its own championship and both champions meet in the Champions Final. Season ") + s + Tr(" vuelve a empezar, con tres amistosos de pretemporada.", " restarts, with three pre-season friendlies.");
    SaveNews();
  }

  void Open() {
    if (!GetDB()->Load(SAVE_FILE)) Log(e_FatalError, "Career", "Open", "No se pudo abrir la partida");
    news.clear();
    active = true;
    pendingFixture = -1;
    StadiumTable(); // partidas de antes de la cancha: arrancan en el potrero
    Q("create table if not exists formato (f11 INTEGER);");
    f11 = QInt("select f11 from formato") == 1;
    FollowersTable(); // y las de antes de los seguidores: se reparten al azar
    SplitLeagues();   // y las de antes de las dos ligas
  }

  void Close() {
    GetDB()->Load(BASE_FILE);
    active = false;
    pendingFixture = -1;
  }

  int ClubID() { return QInt("select club_id from career"); }

  const char *OUTFIT_NAMES[5] = { "Traje", "Buzo", "Camisa", "Campera", "Chomba" };
  std::string OutfitFile(int outfit) { return "media/objects/players/textures/manager/ropa_" + S(std::max(0, std::min(4, outfit))) + ".png"; }

  void ManagerTable() {
    Q("create table if not exists manager (firstname TEXT, lastname TEXT, skin INTEGER, hairstyle TEXT, haircolor TEXT, height REAL,"
      " eyes INTEGER, eyecolor INTEGER, nose INTEGER, lips INTEGER, outfit INTEGER);");
  }

  bool HasManager() { ManagerTable(); return QInt("select count(*) from manager") > 0; }

  Manager GetManager() {
    ManagerTable();
    Manager m;
    m.firstName = Tr("Director", "Head");
    m.lastName = Tr("Técnico", "Coach");
    auto rows = Q("select firstname, lastname, skin, hairstyle, haircolor, height, eyes, eyecolor, nose, lips, outfit from manager");
    if (rows.empty() || rows[0].size() < 11) return m;
    const std::vector<std::string> &r = rows[0];
    m.firstName = r[0]; m.lastName = r[1]; m.skin = std::max(1, std::min(4, atoi(r[2].c_str())));
    m.hairstyle = r[3]; m.haircolor = r[4]; m.height = (float)atof(r[5].c_str());
    for (int i = 0; i < 4; i++) m.face[i] = atoi(r[6 + i].c_str());
    m.outfit = atoi(r[10].c_str());
    return m;
  }

  void SetManager(const Manager &m) {
    ManagerTable();
    Q("delete from manager; insert into manager values ('" + Esc(m.firstName) + "', '" + Esc(m.lastName) + "', " + S(m.skin) + ", '" + Esc(m.hairstyle) + "', '" +
      Esc(m.haircolor) + "', " + F(m.height) + ", " + S(m.face[0]) + ", " + S(m.face[1]) + ", " + S(m.face[2]) + ", " + S(m.face[3]) + ", " + S(m.outfit) + ");");
  }
  int Season() { return QInt("select season from career", FIRST_SEASON); }

  std::string TeamName(int teamID) {
    auto rows = Q("select name from teams where id = " + S(teamID));
    return rows.empty() ? "?" : rows[0][0];
  }

  std::string PlayerName(int playerID) {
    auto rows = Q("select firstname, lastname, nickname from players where id = " + S(playerID));
    if (rows.empty()) return "?";
    if (!rows[0][2].empty()) return rows[0][2];
    return (rows[0][0].empty() ? "" : rows[0][0].substr(0, 1) + ". ") + rows[0][1];
  }

  // ---------- ligas ----------

  // las ligas con clubes para un campeonato (Liga Creadores y los reales)
  std::vector<int> Leagues() {
    std::vector<int> out;
    for (auto &row : Q("select league_id from teams group by league_id having count(*) >= 4 order by league_id")) out.push_back(atoi(row[0].c_str()));
    return out;
  }

  int LeagueOf(int team) { return QInt("select league_id from teams where id = " + S(team), 1); }
  int UserLeague() { return LeagueOf(ClubID()); }

  // fixtures de una liga (el local alcanza: los torneos no mezclan ligas); 0 = todas
  std::string InLeague(int league) { return league ? " and home in (select id from teams where league_id = " + S(league) + ")" : ""; }

  std::vector<int> TeamIDs(int league) {
    std::vector<int> out;
    for (auto &row : Q("select id from teams where league_id = " + S(league) + " order by id")) out.push_back(atoi(row[0].c_str()));
    return out;
  }

  std::vector<int> TeamIDs() { return TeamIDs(UserLeague()); } // la liga del usuario

  // ---------- nombres ----------

  std::string CompName(int comp) {
    switch (comp) {
      case C_Apertura: return Tr("Torneo Apertura", "Apertura");
      case C_Intermedio: return Tr("Torneo Intermedio", "Intermediate Cup");
      case C_Clausura: return Tr("Torneo Clausura", "Clausura");
      case C_Copa: return UserLeague() == 1 ? Tr("Copa Creadores", "Creadores Cup") : Tr("Copa Internacional", "International Cup");
      case C_Supercopa: return Tr("Supercopa", "Super Cup");
      case C_Definicion: return UserLeague() == 1 ? Tr("Campeonato Creadores", "Creadores Championship") : Tr("Campeonato Internacional", "International Championship");
      case C_Anual: return Tr("Tabla Anual", "Annual table");
      case C_Amistoso: return Tr("Amistoso", "Friendly");
      case C_Final: return Tr("Final de Campeones", "Champions Final");
    }
    return "?";
  }

  int CompStages(int comp) {
    switch (comp) {
      case C_Apertura: case C_Clausura: return 19;
      case C_Intermedio: return 10;
      case C_Copa: return 5;
      case C_Supercopa: return 1;
      case C_Definicion: return 2;
      case C_Amistoso: return 3;
      case C_Final: return 1;
    }
    return 0;
  }

  bool Knockout(int comp, int stage) { return comp == C_Copa || comp == C_Supercopa || comp == C_Definicion || comp == C_Final || (comp == C_Intermedio && stage == 10); }

  std::string StageName(int comp, int stage, int group) {
    if (comp == C_Apertura || comp == C_Clausura) return Tr("Fecha ", "Round ") + S(stage) + Tr(" de 19", " of 19");
    if (comp == C_Amistoso) return Tr("Pretemporada · ", "Pre-season · ") + S(stage) + Tr(" de 3", " of 3");
    if (comp == C_Final) return Tr("Creadores vs. clubes reales", "Creadores vs. real clubs");
    if (comp == C_Intermedio) {
      if (stage == 10) return Tr("Final", "Final");
      return (group ? Tr("Grupo ", "Group ") + std::string(group == 1 ? "A" : "B") + " · " : "") + Tr("Fecha ", "Round ") + S(stage) + Tr(" de 9", " of 9");
    }
    if (comp == C_Copa) {
      const char *es[] = { "Ronda previa", "Octavos de final", "Cuartos de final", "Semifinales", "Final" };
      const char *en[] = { "Preliminary round", "Round of 16", "Quarter-finals", "Semi-finals", "Final" };
      return stage >= 1 && stage <= 5 ? Tr(es[stage - 1], en[stage - 1]) : "?";
    }
    if (comp == C_Definicion) return stage == 1 ? Tr("Semifinal (Apertura vs. Clausura)", "Semi-final (Apertura vs. Clausura)") : Tr("Final", "Final");
    return Tr("Final", "Final");
  }

  std::string AwardName(int kind) {
    const char *es[] = { "Balón de Oro", "Bota de Oro", "Guante de Oro", "Mejor Joven", "Mejor Defensor", "Técnico del Año", "Creador del Bimestre" };
    const char *en[] = { "Golden Ball", "Golden Boot", "Golden Glove", "Best Young Player", "Best Defender", "Manager of the Year", "Creator of the Bimester" };
    return kind >= 0 && kind < A_Count ? Tr(es[kind], en[kind]) : "?";
  }

  // ---------- partidos y tablas ----------

  int Fixture::Winner() const {
    if (!played) return 0;
    if (homeGoals != awayGoals) return homeGoals > awayGoals ? home : away;
    return homePens > awayPens ? home : away;
  }

  const std::string FIX_COLS = "select id, season, slot, comp, stage, grp, home, away, home_goals, away_goals, home_pens, away_pens, played from fixtures ";

  Fixture ToFixture(const std::vector<std::string> &r) {
    Fixture f;
    int *dst[] = { &f.id, &f.season, &f.slot, &f.comp, &f.stage, &f.group, &f.home, &f.away };
    for (int i = 0; i < 8; i++) *dst[i] = atoi(r[i].c_str());
    f.played = atoi(r[12].c_str()) != 0;
    if (f.played) {
      f.homeGoals = atoi(r[8].c_str()); f.awayGoals = atoi(r[9].c_str());
      f.homePens = atoi(r[10].c_str()); f.awayPens = atoi(r[11].c_str());
    }
    return f;
  }

  std::vector<Fixture> Fixtures(const std::string &where) {
    std::vector<Fixture> out;
    for (auto &r : Q(FIX_COLS + "where " + where)) out.push_back(ToFixture(r));
    return out;
  }

  std::vector<TableRow> TableFor(int season, int comp, int group, int league = 0) { // league 0: la del usuario
    if (!league) league = UserLeague();
    std::string filter = "season = " + S(season) + " and played = 1" + InLeague(league) + " and ";
    if (comp == C_Anual) filter += "(comp in (" + S(C_Apertura) + "," + S(C_Clausura) + ") or (comp = " + S(C_Intermedio) + " and stage <= 9))";
    else if (comp == C_Intermedio) filter += "comp = " + S(C_Intermedio) + " and stage <= 9 and grp = " + S(group);
    else filter += "comp = " + S(comp);
    std::vector<int> ids;
    if (comp == C_Intermedio) { std::string w = " from fixtures where season = " + S(season) + " and comp = " + S(comp) + " and grp = " + S(group) + InLeague(league);
      for (auto &r : Q("select home" + w + " union select away" + w)) ids.push_back(atoi(r[0].c_str())); }
    else ids = TeamIDs(league);
    std::vector<TableRow> rows;
    for (int id : ids) { TableRow row; row.team = id; row.name = TeamName(id); rows.push_back(row); }
    auto find = [&](int id) -> TableRow * { for (auto &r : rows) if (r.team == id) return &r; return 0; };
    for (const Fixture &f : Fixtures(filter)) {
      TableRow *h = find(f.home), *a = find(f.away);
      if (!h || !a) continue;
      h->played++; a->played++;
      h->goalsFor += f.homeGoals; h->goalsAgainst += f.awayGoals;
      a->goalsFor += f.awayGoals; a->goalsAgainst += f.homeGoals;
      if (f.homeGoals > f.awayGoals) { h->won++; a->lost++; h->points += 3; }
      else if (f.homeGoals < f.awayGoals) { a->won++; h->lost++; a->points += 3; }
      else { h->drawn++; a->drawn++; h->points++; a->points++; }
    }
    std::stable_sort(rows.begin(), rows.end(), [](const TableRow &a, const TableRow &b) {
      if (a.points != b.points) return a.points > b.points;
      int da = a.goalsFor - a.goalsAgainst, db = b.goalsFor - b.goalsAgainst;
      if (da != db) return da > db;
      if (a.goalsFor != b.goalsFor) return a.goalsFor > b.goalsFor;
      return a.name < b.name;
    });
    return rows;
  }

  std::vector<TableRow> Table(int comp, int group) { return TableFor(Season(), comp, group); }

  int TablePosition(int comp, int team, int group) {
    std::vector<TableRow> t = Table(comp, group);
    for (size_t i = 0; i < t.size(); i++) if (t[i].team == team) return i + 1;
    return 0;
  }

  // los torneos de la liga del usuario (los amistosos y la Final de Campeones no son de una liga)
  std::vector<Fixture> CompFixtures(int comp, int season) {
    bool mixed = comp == C_Amistoso || comp == C_Final;
    return Fixtures("season = " + S(season ? season : Season()) + " and comp = " + S(comp) + (mixed ? "" : InLeague(UserLeague())) + " order by slot, id");
  }

  std::vector<Fixture> LastUserResults(int count) {
    int club = ClubID();
    return Fixtures("played = 1 and (home = " + S(club) + " or away = " + S(club) + ") order by season desc, slot desc limit " + S(count));
  }

  // el campeón de un torneo en una liga (0: la del usuario); la Final de Campeones es de las dos
  int TitleHolder(int season, int comp, int league = 0) {
    std::string sql = "select team_id from titles where season = " + S(season) + " and comp = " + S(comp);
    if (comp != C_Final) sql += " and team_id in (select id from teams where league_id = " + S(league ? league : UserLeague()) + ")";
    return QInt(sql);
  }

  // ---------- simulación ----------

  float Strength(int teamID) {
    auto rows = Q("select avg(base_stat) from (select base_stat from players where team_id = " + S(teamID) + " order by formationorder limit " + S(Starters()) + ")");
    return rows.empty() ? 0.6f : (float)atof(rows[0][0].c_str());
  }

  // shortcut: resultado por Poisson según el nivel medio de los 8 titulares (como el "simular" de la versión anterior);
  // si hace falta más realismo, jugar el partido con el motor sin gráficos.
  void QuickResult(int home, int away, int &hg, int &ag) {
    float d = Strength(home) - Strength(away);
    // ~3 goles por partido, como los que se juegan en la cancha
    float lh = std::min(5.0f, std::max(0.3f, 1.55f * std::exp(3.5f * d) + 0.15f));
    float la = std::min(5.0f, std::max(0.3f, 1.35f * std::exp(-3.5f * d) + 0.1f));
    hg = std::poisson_distribution<int>(lh)(rng);
    ag = std::poisson_distribution<int>(la)(rng);
  }

  void Penalties(int home, int away, int &hp, int &ap) {
    std::bernoulli_distribution goalH(0.72f + (Strength(home) - Strength(away))), goalA(0.72f + (Strength(away) - Strength(home)));
    hp = ap = 0;
    for (int k = 0; k < 5; k++) { hp += goalH(rng); ap += goalA(rng); }
    while (hp == ap) { hp += goalH(rng); ap += goalA(rng); }
  }

  // quién hizo un gol que no se vio (partidos simulados): pesa el puesto y el nivel; los suplentes, poco
  int RandomScorer(int team) {
    auto rows = Q("select id, role, base_stat, formationorder from players where team_id = " + S(team));
    std::vector<double> w;
    for (auto &r : rows) {
      std::string role = r[1].substr(0, r[1].find(','));
      double base = role == "CF" ? 6 : role == "AM" ? 4 : (role == "LM" || role == "RM" || role == "LW" || role == "RW") ? 3.5 : role == "CM" ? 2.5 :
                    role == "DM" ? 1.5 : (role == "LB" || role == "RB") ? 1.2 : role == "CB" ? 0.8 : 0.03;
      double level = atof(r[2].c_str());
      w.push_back(base * level * level * level * (atoi(r[3].c_str()) < Starters() ? 1.0 : 0.25));
    }
    if (rows.empty()) return -1;
    return atoi(rows[std::discrete_distribution<int>(w.begin(), w.end())(rng)][0].c_str());
  }

  void SaveNews() { Q("update career set news = '" + Esc(news) + "'"); }

  void AddNews(const std::string &s) { news += (news.empty() ? "" : " ") + s; }

  // ---------- temporada ----------

  // todos contra todos por el método del círculo: el primero queda fijo y el resto rota
  std::vector<std::vector<std::pair<int, int>>> RoundRobin(std::vector<int> teams) {
    if (teams.size() % 2) teams.push_back(-1); // descanso
    int n = teams.size();
    std::vector<std::vector<std::pair<int, int>>> rounds;
    for (int r = 0; r < n - 1; r++) {
      std::vector<std::pair<int, int>> games;
      for (int i = 0; i < n / 2; i++) {
        int a = teams[i], b = teams[n - 1 - i];
        if (a < 0 || b < 0) continue;
        if ((r + i) % 2) std::swap(a, b);
        games.push_back({ a, b });
      }
      rounds.push_back(games);
      std::rotate(teams.begin() + 1, teams.end() - 1, teams.end());
    }
    return rounds;
  }

  int SlotOf(int season, int comp, int stage) { return QInt("select slot from schedule where season = " + S(season) + " and comp = " + S(comp) + " and stage = " + S(stage), -1); }

  std::string InsertFixture(int season, int comp, int stage, int group, int home, int away) {
    return "insert into fixtures (season, slot, comp, stage, grp, home, away) values (" + S(season) + "," + S(SlotOf(season, comp, stage)) + "," + S(comp) + "," + S(stage) + "," + S(group) + "," + S(home) + "," + S(away) + ");";
  }

  void CreateSeason(int season, bool first) {
    // orden de las fechas: la Copa va intercalada entre las de los torneos
    std::vector<std::pair<int, int>> order;
    for (int f = 1; f <= 3; f++) order.push_back({ C_Amistoso, f }); // pretemporada
    if (!first) order.push_back({ C_Supercopa, 1 });
    for (int a = 1; a <= 19; a++) { order.push_back({ C_Apertura, a }); if (a == 5) order.push_back({ C_Copa, 1 }); if (a == 16) order.push_back({ C_Copa, 2 }); }
    for (int i = 1; i <= 9; i++) { order.push_back({ C_Intermedio, i }); if (i == 4) order.push_back({ C_Copa, 3 }); }
    order.push_back({ C_Intermedio, 10 });
    for (int c = 1; c <= 19; c++) { order.push_back({ C_Clausura, c }); if (c == 6) order.push_back({ C_Copa, 4 }); if (c == 14) order.push_back({ C_Copa, 5 }); }
    order.push_back({ C_Definicion, 1 });
    order.push_back({ C_Definicion, 2 });
    order.push_back({ C_Final, 1 }); // campeón Creadores vs. campeón de los reales
    std::string sql = "begin transaction;";
    for (size_t i = 0; i < order.size(); i++) sql += "insert into schedule (season, slot, comp, stage) values (" + S(season) + "," + S(i + 1) + "," + S(order[i].first) + "," + S(order[i].second) + ");";
    Q(sql + "commit;");
    // Apertura y Clausura se conocen desde el principio: el Clausura es el Apertura con las localías al revés. Cada liga el suyo
    sql = "begin transaction;";
    for (int league : Leagues()) {
      std::vector<int> teams = TeamIDs(league);
      std::shuffle(teams.begin(), teams.end(), rng);
      auto rounds = RoundRobin(teams);
      for (size_t r = 0; r < rounds.size() && r < 19; r++)
        for (auto &g : rounds[r]) {
          sql += InsertFixture(season, C_Apertura, r + 1, 0, g.first, g.second);
          sql += InsertFixture(season, C_Clausura, r + 1, 0, g.second, g.first);
        }
    }
    // amistosos: el club del usuario contra tres al azar de cualquiera de las dos ligas
    std::vector<int> rivals;
    for (auto &row : Q("select id from teams where league_id in (select league_id from teams group by league_id having count(*) >= 4) and id <> " + S(ClubID()))) rivals.push_back(atoi(row[0].c_str()));
    std::shuffle(rivals.begin(), rivals.end(), rng);
    for (int f = 0; f < 3 && f < (int)rivals.size(); f++) sql += f % 2 ? InsertFixture(season, C_Amistoso, f + 1, 0, rivals[f], ClubID()) : InsertFixture(season, C_Amistoso, f + 1, 0, ClubID(), rivals[f]);
    sql += "update schedule set prepared = 1 where season = " + S(season) + " and comp in (" + S(C_Apertura) + "," + S(C_Clausura) + "," + S(C_Amistoso) + ");";
    Q(sql + "commit;");
  }

  // los cruces de una ronda de eliminación: en orden de la lista, de a dos
  std::string Ties(int season, int comp, int stage, std::vector<int> teams, bool draw) {
    if (draw) std::shuffle(teams.begin(), teams.end(), rng);
    std::string sql;
    for (size_t i = 0; i + 1 < teams.size(); i += 2) sql += InsertFixture(season, comp, stage, 0, teams[i], teams[i + 1]);
    return sql;
  }

  std::vector<int> Winners(int season, int comp, int stage, int league) {
    std::vector<int> out;
    for (const Fixture &f : Fixtures("season = " + S(season) + " and comp = " + S(comp) + " and stage = " + S(stage) + InLeague(league) + " order by id")) out.push_back(f.Winner());
    return out;
  }

  // el que llega a la final del Campeonato (o es campeón sin jugarla): el ganador de la semifinal, o quien ganó Apertura y Clausura
  int DefinitionFinalist(int season, int league) {
    auto semi = Winners(season, C_Definicion, 1, league);
    return semi.empty() ? TitleHolder(season, C_Apertura, league) : semi[0];
  }

  // arma los partidos de una fecha cuando le llega el turno (dependen de lo que ya se jugó)
  void Prepare(int season, int slot) {
    auto rows = Q("select comp, stage, prepared from schedule where season = " + S(season) + " and slot = " + S(slot));
    if (rows.empty() || atoi(rows[0][2].c_str())) return;
    int comp = atoi(rows[0][0].c_str()), stage = atoi(rows[0][1].c_str());
    std::string sql = "begin transaction;";
    if (comp == C_Final) {
      // los campeones de las dos ligas (el de la Liga Creadores de local)
      std::vector<int> champs;
      for (int league : Leagues()) { int c = TitleHolder(season, C_Definicion, league); if (c) champs.push_back(c); }
      if (champs.size() >= 2) sql += InsertFixture(season, comp, 1, 0, champs[0], champs[1]);
    } else for (int league : Leagues()) { // cada liga sus partidos
    if (comp == C_Supercopa) {
      int champ = TitleHolder(season - 1, C_Definicion, league), cup = TitleHolder(season - 1, C_Copa, league);
      if (cup == champ) { auto t = TableFor(season - 1, C_Anual, 0, league); for (auto &r : t) if (r.team != champ) { cup = r.team; break; } }
      if (champ && cup) sql += InsertFixture(season, comp, 1, 0, champ, cup);
    } else if (comp == C_Intermedio && stage == 1) {
      // grupos según el Apertura: los impares al A, los pares al B
      auto t = TableFor(season, C_Apertura, 0, league);
      for (int g = 1; g <= 2; g++) {
        std::vector<int> group;
        for (size_t i = g - 1; i < t.size(); i += 2) group.push_back(t[i].team);
        auto rounds = RoundRobin(group);
        for (size_t r = 0; r < rounds.size() && r < 9; r++) for (auto &p : rounds[r]) sql += InsertFixture(season, comp, r + 1, g, p.first, p.second);
      }
      sql += "update schedule set prepared = 1 where season = " + S(season) + " and comp = " + S(comp) + " and stage <= 9;";
    } else if (comp == C_Intermedio && stage == 10) {
      auto a = TableFor(season, C_Intermedio, 1, league), b = TableFor(season, C_Intermedio, 2, league);
      if (!a.empty() && !b.empty()) sql += InsertFixture(season, comp, 10, 0, a[0].team, b[0].team);
    } else if (comp == C_Copa) {
      std::vector<int> teams = TeamIDs(league);
      if (stage == 1) {
        // previa: los 8 últimos de la Anual pasada; en la primera temporada, 8 al azar (el club del usuario no la juega)
        std::vector<int> pool;
        auto last = TableFor(season - 1, C_Anual, 0, league);
        if (QInt("select count(*) from fixtures where season = " + S(season - 1)) > 0) for (size_t i = last.size() >= 8 ? last.size() - 8 : 0; i < last.size(); i++) pool.push_back(last[i].team);
        else { for (int t : teams) if (t != ClubID()) pool.push_back(t); std::shuffle(pool.begin(), pool.end(), rng); pool.resize(std::min<size_t>(8, pool.size())); }
        sql += Ties(season, comp, 1, pool, true);
      } else if (stage == 2) {
        std::vector<int> in = Winners(season, comp, 1, league), previa;
        for (const Fixture &f : Fixtures("season = " + S(season) + " and comp = " + S(comp) + " and stage = 1" + InLeague(league))) { previa.push_back(f.home); previa.push_back(f.away); }
        for (int t : teams) if (std::find(previa.begin(), previa.end(), t) == previa.end()) in.push_back(t);
        sql += Ties(season, comp, 2, in, true);
      } else sql += Ties(season, comp, stage, Winners(season, comp, stage - 1, league), stage < 5);
    } else if (comp == C_Definicion) {
      int a = TitleHolder(season, C_Apertura, league), c = TitleHolder(season, C_Clausura, league);
      auto anual = TableFor(season, C_Anual, 0, league);
      auto pos = [&](int team) { for (size_t i = 0; i < anual.size(); i++) if (anual[i].team == team) return (int)i; return 99; };
      if (stage == 1 && a && c && a != c) sql += pos(a) <= pos(c) ? InsertFixture(season, comp, 1, 0, a, c) : InsertFixture(season, comp, 1, 0, c, a);
      if (stage == 2) {
        int finalist = DefinitionFinalist(season, league), leader = anual.empty() ? 0 : anual[0].team;
        if (finalist && leader && finalist != leader) sql += InsertFixture(season, comp, 2, 0, leader, finalist);
      }
    }
    } // ligas
    sql += "update schedule set prepared = 1 where season = " + S(season) + " and slot = " + S(slot) + ";";
    Q(sql + "commit;");
  }

  void GiveAwards(int season);
  void StadiumNotice();

  // al terminar la última fecha de un torneo: el campeón a la vitrina
  void AfterStage(int season, int comp, int stage) {
    if (stage != CompStages(comp) || comp == C_Amistoso) return;
    if (comp == C_Final) { // la última de la temporada: campeón de campeones y premios
      auto w = Winners(season, comp, 1, 0);
      if (!w.empty()) {
        Q("insert into titles values (" + S(season) + "," + S(comp) + "," + S(w[0]) + ");");
        AddNews((w[0] == ClubID() ? Tr("¡SOMOS CAMPEONES DE CAMPEONES! ", "CHAMPIONS OF CHAMPIONS! ") : "") + TeamName(w[0]) + Tr(" ganó la ", " won the ") + CompName(comp) + " " + S(season) + ".");
      }
      GiveAwards(season);
      return;
    }
    for (int league : Leagues()) {
      int champ = 0;
      if (comp == C_Apertura || comp == C_Clausura) { auto t = TableFor(season, comp, 0, league); champ = t.empty() ? 0 : t[0].team; }
      else if (comp == C_Definicion) { auto w = Winners(season, comp, 2, league); champ = w.empty() ? DefinitionFinalist(season, league) : w[0]; }
      else { auto w = Winners(season, comp, stage, league); champ = w.empty() ? 0 : w[0]; }
      if (!champ) continue;
      Q("insert into titles values (" + S(season) + "," + S(comp) + "," + S(champ) + ");");
      bool mine = champ == ClubID();
      // de la otra liga sólo el campeón (el rival de la Final de Campeones)
      if (league == UserLeague()) AddNews((mine ? Tr("¡SOMOS CAMPEONES! ", "WE ARE CHAMPIONS! ") : "") + TeamName(champ) + Tr(" ganó el ", " won the ") + CompName(comp) + " " + S(season) + ".");
      else if (comp == C_Definicion) AddNews(TeamName(champ) + Tr(" es el campeón de la otra liga: el rival de la Final de Campeones.", " is the other league's champion: the Champions Final opponent."));
    }
  }

  void PlaySlot(int slot, bool withUser, int userHomeGoals, int userAwayGoals) {
    int season = Season(), club = ClubID();
    auto rows = Q("select comp, stage from schedule where season = " + S(season) + " and slot = " + S(slot));
    if (rows.empty()) return;
    int comp = atoi(rows[0][0].c_str()), stage = atoi(rows[0][1].c_str());
    FollowersCheckPeriod(season, slot); // si empezó otro bimestre, el premio del anterior
    std::string sql = "begin transaction;";
    for (Fixture &f : Fixtures("season = " + S(season) + " and slot = " + S(slot) + " and played = 0 order by id")) {
      int hg, ag, hp = -1, ap = -1;
      bool user = f.home == club || f.away == club;
      if (user && withUser) { hg = userHomeGoals; ag = userAwayGoals; }
      else QuickResult(f.home, f.away, hg, ag);
      if (Knockout(comp, stage) && hg == ag) Penalties(f.home, f.away, hp, ap);
      sql += "update fixtures set home_goals = " + S(hg) + ", away_goals = " + S(ag) + ", home_pens = " + S(hp) + ", away_pens = " + S(ap) + ", played = 1 where id = " + S(f.id) + ";";
      // goleadores: los del partido del usuario si se vieron; el resto, al azar según el puesto
      int need[2] = { hg, ag };
      std::map<int, int> scorers; // para la nota del partido
      bool friendly = comp == C_Amistoso; // amistoso: no va a los goleadores ni a las estadísticas
      if (user && withUser)
        for (auto &g : pendingGoals) {
          int side = g.first;
          if (side < 0 || side > 1 || need[side] <= 0) continue;
          need[side]--;
          scorers[g.second]++;
          if (!friendly) sql += "insert into goals values (" + S(season) + "," + S(f.id) + "," + S(side ? f.away : f.home) + "," + S(g.second) + ");";
        }
      for (int side = 0; side < 2; side++)
        for (int k = 0; k < need[side]; k++) {
          int scorer = RandomScorer(side ? f.away : f.home);
          scorers[scorer]++;
          if (!friendly) sql += "insert into goals values (" + S(season) + "," + S(f.id) + "," + S(side ? f.away : f.home) + "," + S(scorer) + ");";
        }
      FollowersAfterMatch(sql, f, hg, ag, scorers, user);
      if (user) {
        int mine = f.home == club ? hg : ag, theirs = f.home == club ? ag : hg;
        std::string score = TeamName(f.home) + " " + S(hg) + " - " + S(ag) + " " + TeamName(f.away);
        if (hp >= 0) score += Tr(" (penales ", " (penalties ") + S(hp) + "-" + S(ap) + ")";
        bool won = mine > theirs || (mine == theirs && hp >= 0 && (f.home == club ? hp > ap : ap > hp));
        bool lost = mine < theirs || (mine == theirs && hp >= 0 && !won);
        news = CompName(comp) + ", " + StageName(comp, stage) + ". " + (won ? Tr("Victoria", "Win") : lost ? Tr("Derrota", "Loss") : Tr("Empate", "Draw")) + ": " + score + ".";
        if (lost && Knockout(comp, stage) && comp != C_Definicion) news += Tr(" Quedamos afuera.", " We are out.");
      }
    }
    pendingGoals.clear();
    if (!pendingFollowersNews.empty()) { AddNews(pendingFollowersNews); pendingFollowersNews.clear(); }
    sql += "update schedule set done = 1 where season = " + S(season) + " and slot = " + S(slot) + ";";
    Q(sql + "commit;");
    FollowersSeasonEnd(season, slot);
    AfterStage(season, comp, stage);
    StadiumNotice();
    SaveNews();
  }

  Matchday Current() {
    Matchday m;
    int season = Season();
    for (int guard = 0; guard < 200; guard++) {
      int slot = QInt("select min(slot) from schedule where season = " + S(season) + " and done = 0", -1);
      if (slot < 0) { m.seasonOver = true; return m; }
      Prepare(season, slot);
      auto rows = Q("select comp, stage from schedule where season = " + S(season) + " and slot = " + S(slot));
      m.slot = slot; m.comp = atoi(rows[0][0].c_str()); m.stage = atoi(rows[0][1].c_str());
      if (QInt("select count(*) from fixtures where season = " + S(season) + " and slot = " + S(slot) + " and played = 0") > 0) {
        int club = ClubID();
        auto f = Fixtures("season = " + S(season) + " and slot = " + S(slot) + " and (home = " + S(club) + " or away = " + S(club) + ")");
        if (!f.empty()) m.user = f[0];
        return m;
      }
      // una fecha sin partidos (la Definición que no hace falta jugar): se da por jugada
      Q("update schedule set done = 1 where season = " + S(season) + " and slot = " + S(slot));
      AfterStage(season, m.comp, m.stage);
      SaveNews();
    }
    m.seasonOver = true;
    return m;
  }

  bool SeasonOver() { return Current().seasonOver; }

  void SimulateMatchday() {
    Matchday m = Current();
    if (m.seasonOver) return;
    news.clear();
    PlaySlot(m.slot, false, 0, 0);
    if (m.user.id < 0) AddNews(CompName(m.comp) + ", " + StageName(m.comp, m.stage) + Tr(": se jugó sin nosotros.", ": played without us."));
    if (Current().seasonOver) AddNews(Tr("Terminó la temporada: mirá la vitrina y los premios.", "The season is over: check the trophy room and the awards."));
    SaveNews();
  }

  void BeginUserMatch(int fixtureID) { pendingFixture = fixtureID; pendingGoals.clear(); }
  int PendingUserMatch() { return pendingFixture; }
  bool PendingKnockout() {
    if (pendingFixture < 0) return false;
    auto f = Fixtures("id = " + S(pendingFixture));
    return !f.empty() && Knockout(f[0].comp, f[0].stage);
  }
  void CancelUserMatch() { pendingFixture = -1; pendingGoals.clear(); Drill::Stop(); }

  void OnGoal(int side, int playerID, bool ownGoal) {
    if (active && pendingFixture >= 0) pendingGoals.push_back({ side, ownGoal ? -1 : playerID });
  }

  void FinishUserMatch(int homeGoals, int awayGoals) {
    if (pendingFixture < 0) return;
    auto f = Fixtures("id = " + S(pendingFixture));
    pendingFixture = -1;
    if (f.empty() || f[0].played) return;
    news.clear();
    PlaySlot(f[0].slot, true, homeGoals, awayGoals);
    if (Current().seasonOver) AddNews(Tr("Terminó la temporada: mirá la vitrina y los premios.", "The season is over: check the trophy room and the awards."));
    SaveNews();
  }

  void CreateTables() {
    Q("drop table if exists career; drop table if exists schedule; drop table if exists fixtures; drop table if exists goals;"
      "drop table if exists titles; drop table if exists awards; drop table if exists drills; drop table if exists estadio;"
      "drop table if exists seguidores; drop table if exists seguidores_estado;"
      "create table career (club_id INTEGER, season INTEGER, formation INTEGER, style INTEGER, training INTEGER, news TEXT);"
      "create table schedule (season INTEGER, slot INTEGER, comp INTEGER, stage INTEGER, prepared INTEGER DEFAULT 0, done INTEGER DEFAULT 0);"
      "create table fixtures (id INTEGER PRIMARY KEY AUTOINCREMENT, season INTEGER, slot INTEGER, comp INTEGER, stage INTEGER, grp INTEGER DEFAULT 0, home INTEGER, away INTEGER,"
      " home_goals INTEGER, away_goals INTEGER, home_pens INTEGER DEFAULT -1, away_pens INTEGER DEFAULT -1, played INTEGER DEFAULT 0);"
      "create table goals (season INTEGER, fixture_id INTEGER, team_id INTEGER, player_id INTEGER);"
      "create table titles (season INTEGER, comp INTEGER, team_id INTEGER);"
      "create table awards (season INTEGER, kind INTEGER, player_id INTEGER, team_id INTEGER, value TEXT);"
      "create table drills (round INTEGER PRIMARY KEY, kind INTEGER, score INTEGER);");
  }

  void TrimLeagues(int club) {
    Q("begin transaction; delete from teams where league_id = 4;"
      "delete from teams where league_id = 3 and id not in (select id from teams where league_id = 3 order by id = " + S(club) + " desc, random() limit 20);"
      "delete from players where team_id > 0 and team_id not in (select id from teams); commit;");
  }

  void New(bool asF11, int clubID) {
    Close();
    boost::filesystem::create_directories("saves");
    boost::filesystem::copy_file(BASE_FILE, SAVE_FILE, boost::filesystem::copy_options::overwrite_existing);
    Open();
    TrimLeagues(clubID);
    CreateTables();
    StadiumTable();   // CreateTables borra estas dos y la Supercopa simulada ya usa los seguidores
    FollowersTable();
    Q("insert into career values (" + S(clubID) + ", " + S(FIRST_SEASON) + ", 0, 1, 0, '');"
      "drop table if exists formato; create table formato (f11 INTEGER); insert into formato values (" + S(asF11 ? 1 : 0) + ");");
    f11 = asF11;
    CreateSeason(FIRST_SEASON, true);
    // la Supercopa 2027 ya se jugó: los dos más fuertes, sin el club del usuario
    Q("insert into schedule (season, slot, comp, stage, prepared, done) values (" + S(FIRST_SEASON) + ", 0, " + S(C_Supercopa) + ", 1, 1, 0);");
    for (int league : Leagues()) { // una Supercopa por liga
      std::vector<int> teams = TeamIDs(league);
      teams.erase(std::remove(teams.begin(), teams.end(), clubID), teams.end());
      std::stable_sort(teams.begin(), teams.end(), [](int a, int b) { return Strength(a) > Strength(b); });
      if (teams.size() >= 2)
        Q("insert into fixtures (season, slot, comp, stage, home, away) values (" + S(FIRST_SEASON) + ", 0, " + S(C_Supercopa) + ", 1, " + S(teams[0]) + ", " + S(teams[1]) + ");");
    }
    // la Supercopa (sin el club del usuario) se juega simulada; se arranca en la primera fecha del Apertura
    for (int guard = 0; guard < 40; guard++) {
      Matchday m = Current();
      if (m.seasonOver || m.comp == C_Amistoso || (m.comp == C_Apertura && m.stage >= START_STAGE)) break; // se arranca en la pretemporada
      PlaySlot(m.slot, false, 0, 0);
    }
    SetFormation(0);
    SetStyle(1);
    news = Tr("¡Bienvenido! Eres el nuevo técnico de ", "Welcome! You are the new manager of ") + TeamName(clubID) + Tr(". Primero, tres amistosos de pretemporada; después, el Apertura de tu liga.", ". First, three pre-season friendlies; then your league's Apertura.");
    SaveNews();
  }

  void NewSeason() {
    if (!Current().seasonOver) return;
    int season = Season() + 1;
    Q("update career set season = " + S(season));
    CreateSeason(season, false);
    news = Tr("Empieza la temporada ", "Season ") + S(season) + Tr(". Primero, la Supercopa.", " begins. First up, the Super Cup.");
    SaveNews();
  }

  // ---------- premios de fin de temporada ----------

  void GiveAwards(int season) {
    struct P { int id, team, goals = 0, order; float level; std::string role; int age; };
    std::vector<P> players;
    for (auto &r : Q("select id, team_id, base_stat, role, age, formationorder from players"))
      players.push_back({ atoi(r[0].c_str()), atoi(r[1].c_str()), 0, atoi(r[5].c_str()), (float)atof(r[2].c_str()), r[3].substr(0, r[3].find(',')), atoi(r[4].c_str()) });
    std::map<int, int> goals;
    for (auto &r : Q("select player_id, count(*) from goals where season = " + S(season) + " and player_id > 0 group by player_id")) goals[atoi(r[0].c_str())] = atoi(r[1].c_str());
    for (P &p : players) p.goals = goals[p.id];
    auto anual = TableFor(season, C_Anual, 0);
    std::map<int, int> pos, points, against, played, titles, cleanSheets;
    for (size_t i = 0; i < anual.size(); i++) { pos[anual[i].team] = i + 1; points[anual[i].team] = anual[i].points; against[anual[i].team] = anual[i].goalsAgainst; played[anual[i].team] = anual[i].played; }
    for (auto &r : Q("select team_id from titles where season = " + S(season))) titles[atoi(r[0].c_str())]++;
    for (const Fixture &f : Fixtures("season = " + S(season) + " and played = 1")) { if (f.awayGoals == 0) cleanSheets[f.home]++; if (f.homeGoals == 0) cleanSheets[f.away]++; }
    auto score = [&](const P &p) { return 20.0f * p.level + 1.2f * p.goals + points[p.team] / 10.0f + 3.0f * titles[p.team]; };
    auto best = [&](std::function<bool(const P &)> ok, std::function<float(const P &)> value) -> const P * {
      const P *b = 0;
      for (const P &p : players) if (ok(p) && (!b || value(p) > value(*b))) b = &p;
      return b;
    };
    std::string sql = "begin transaction;";
    auto give = [&](int kind, const P *p, int team, const std::string &value) {
      if (!p && !team) return;
      sql += "insert into awards values (" + S(season) + "," + S(kind) + "," + S(p ? p->id : -1) + "," + S(p ? p->team : team) + ",'" + Esc(value) + "');";
    };
    auto goalsText = [](int g) { return S(g) + (g == 1 ? Tr(" gol", " goal") : Tr(" goles", " goals")); };
    const P *balon = best([](const P &) { return true; }, score);
    if (balon) give(A_Balon, balon, 0, goalsText(balon->goals));
    const P *bota = best([](const P &p) { return p.goals > 0; }, [](const P &p) { return p.goals + p.level * 0.5f; });
    if (bota) give(A_Bota, bota, 0, goalsText(bota->goals));
    const P *guante = best([](const P &p) { return p.order == 0; }, [&](const P &p) { return cleanSheets[p.team] - against[p.team] / std::max(1.0f, (float)played[p.team]) + p.level * 0.1f; });
    if (guante) give(A_Guante, guante, 0, S(cleanSheets[guante->team]) + Tr(" vallas invictas", " clean sheets"));
    const P *joven = best([&](const P &p) { return p.age > 0 && p.age <= 21 && p.id != (balon ? balon->id : -1); }, score);
    if (joven) give(A_Joven, joven, 0, S(joven->age) + Tr(" años", " years old"));
    const P *defensor = best([](const P &p) { return p.role == "CB" || p.role == "LB" || p.role == "RB"; },
                             [&](const P &p) { return 20.0f * p.level - 4.0f * against[p.team] / std::max(1.0f, (float)played[p.team]) + 2.0f * titles[p.team] + 0.5f * p.goals; });
    if (defensor) give(A_Defensor, defensor, 0, S(against[defensor->team]) + Tr(" goles en contra en la Anual", " goals conceded (annual)"));
    // técnico: el club que más superó lo que su plantel prometía
    std::vector<int> byStrength = TeamIDs();
    std::stable_sort(byStrength.begin(), byStrength.end(), [](int a, int b) { return Strength(a) > Strength(b); });
    int coach = 0; float coachScore = -1e9f;
    for (size_t i = 0; i < byStrength.size(); i++) {
      int t = byStrength[i];
      float s = (float)(i + 1) - pos[t] + 3.0f * titles[t];
      if (s > coachScore) { coachScore = s; coach = t; }
    }
    give(A_Tecnico, 0, coach, Tr("Puesto ", "Position ") + S(pos[coach]) + Tr(" en la Anual", " in the annual table"));
    Q(sql + "commit;");
    int mine = QInt("select count(*) from awards where season = " + S(season) + " and team_id = " + S(ClubID()));
    AddNews(mine ? Tr("¡Ganamos ", "We won ") + S(mine) + Tr(" premios de la temporada! Están en la vitrina.", " season awards! They are in the trophy room.")
                 : Tr("Se entregaron los premios de la temporada.", "The season awards were handed out."));
  }

  // ---------- seguidores ----------
  // cada jugador es un creador de contenido: arranca con 400 a 20.000 seguidores y en cada partido gana o pierde según la nota
  // (5 o menos pierde, 7 o más gana, en el medio se mantiene). Cada bimestre, el que más ganó se lleva el Creador del Bimestre.

  std::mt19937 &FollowersRng() { static std::mt19937 rng(std::random_device{}()); return rng; }

  void FollowersTable() {
    Q("create table if not exists seguidores (player_id INTEGER PRIMARY KEY, total INTEGER, ultimo TEXT DEFAULT '0', nota REAL DEFAULT 0, bimestre TEXT DEFAULT '0');" // TEXT: el sqlite del juego guarda mal los enteros negativos menores a -128 (también en REAL)
      "create table if not exists seguidores_estado (season INTEGER, periodo INTEGER);");
    if (QInt("select count(*) from seguidores_estado", 0) == 0) Q("insert into seguidores_estado values (0, -1);");
    auto missing = Q("select id from players where id not in (select player_id from seguidores)");
    if (missing.empty()) return;
    std::uniform_int_distribution<int> start(400, 20000);
    std::string sql = "begin transaction;";
    for (auto &r : missing) sql += "insert into seguidores (player_id, total) values (" + r[0] + "," + S(start(FollowersRng())) + ");";
    Q(sql + "commit;");
  }

  // el calendario va de febrero a diciembre: cada fecha cae en un mes y cada 2 meses es un bimestre (0 feb-mar .. 5 dic)
  int PeriodOf(int season, int slot) {
    int last = std::max(1, QInt("select max(slot) from schedule where season = " + S(season), 1));
    int month = 2 + std::max(0, slot - 1) * 11 / last; // 2..12
    return std::min(5, (month - 2) / 2);
  }

  std::string PeriodName(int period) {
    const char *es[] = { "febrero-marzo", "abril-mayo", "junio-julio", "agosto-septiembre", "octubre-noviembre", "diciembre" };
    const char *en[] = { "February-March", "April-May", "June-July", "August-September", "October-November", "December" };
    return period >= 0 && period < 6 ? Tr(es[period], en[period]) : "?";
  }

  std::string FollowersText(int n) {
    std::string s = S(std::abs(n)), out;
    for (size_t i = 0; i < s.size(); i++) { if (i && (s.size() - i) % 3 == 0) out += "."; out += s[i]; }
    return (n < 0 ? "-" : "") + out;
  }

  // premio del bimestre: al que más seguidores ganó; después todos arrancan de cero
  void GivePeriodAward(int season, int period) {
    auto best = Q("select s.player_id, p.team_id, s.bimestre from seguidores s join players p on p.id = s.player_id order by cast(s.bimestre as integer) desc limit 1");
    if (!best.empty() && atoi(best[0][2].c_str()) > 0) {
      int player = atoi(best[0][0].c_str()), team = atoi(best[0][1].c_str()), gained = atoi(best[0][2].c_str());
      Q("insert into awards values (" + S(season) + "," + S(A_Bimestre) + "," + S(player) + "," + S(team) + ",'" + Esc("+" + FollowersText(gained) + Tr(" seguidores (", " followers (") + PeriodName(period) + ")") + "');");
      AddNews(Tr("Creador del Bimestre (", "Creator of the Bimester (") + PeriodName(period) + "): " + PlayerName(player) + " (" + TeamName(team) + Tr("), que ganó ", "), who gained ") +
              FollowersText(gained) + Tr(" seguidores.", " followers.") + (team == ClubID() ? Tr(" ¡Es nuestro!", " He is ours!") : ""));
    }
    Q("update seguidores set bimestre = 0;");
  }

  void FollowersCheckPeriod(int season, int slot) {
    auto st = Q("select season, periodo from seguidores_estado");
    int stSeason = st.empty() ? 0 : atoi(st[0][0].c_str()), stPeriod = st.empty() ? -1 : atoi(st[0][1].c_str());
    int period = PeriodOf(season, slot);
    if (stSeason == season && stPeriod == period) return;
    if (stPeriod >= 0) GivePeriodAward(stSeason, stPeriod);
    Q("update seguidores_estado set season = " + S(season) + ", periodo = " + S(period) + ";");
  }

  // la última fecha de la temporada cierra el bimestre de diciembre
  void FollowersSeasonEnd(int season, int slot) {
    if (slot < QInt("select max(slot) from schedule where season = " + S(season), 0)) return;
    GivePeriodAward(season, PeriodOf(season, slot));
    Q("update seguidores_estado set periodo = -1;");
  }

  // nota de los titulares de cada equipo (6 de base, goles, resultado, vallas y algo de azar) y sus seguidores
  void FollowersAfterMatch(std::string &sql, const Fixture &f, int hg, int ag, const std::map<int, int> &scorers, bool userFixture) {
    std::normal_distribution<float> noise(0.0f, 0.9f);
    std::uniform_int_distribution<int> extra(20, 120);
    struct Change { int player; int delta; float rating; };
    std::vector<Change> mine;
    for (int side = 0; side < 2; side++) {
      int team = side ? f.away : f.home, gf = side ? ag : hg, ga = side ? hg : ag;
      for (auto &r : Q("select p.id, p.role, s.total from players p join seguidores s on s.player_id = p.id where p.team_id = " + S(team) + " order by p.formationorder limit " + S(Starters()))) {
        int player = atoi(r[0].c_str()), total = atoi(r[2].c_str());
        std::string role = r[1].substr(0, r[1].find(','));
        auto sc = scorers.find(player);
        int goals = sc == scorers.end() ? 0 : sc->second;
        float rating = 6.0f + 1.2f * goals + (gf > ga ? 0.6f : gf < ga ? -0.6f : 0.0f) + std::max(-0.6f, std::min(0.6f, (gf - ga) * 0.15f)) + noise(FollowersRng());
        if (role == "GK" || role == "CB" || role == "LB" || role == "RB") rating += ga == 0 ? 0.5f : -0.25f * (ga - 1);
        rating = std::round(std::max(3.0f, std::min(10.0f, rating)) * 10.0f) / 10.0f;
        int delta = 0;
        if (rating >= 7.0f) delta = int(total * (0.015f + (rating - 7.0f) * 0.02f)) + extra(FollowersRng());
        else if (rating <= 5.0f) delta = -(int(total * (0.015f + (5.0f - rating) * 0.02f)) + extra(FollowersRng()));
        delta = std::max(delta, 100 - total); // nadie baja de 100
        sql += "update seguidores set total = total + " + S(delta) + ", ultimo = " + S(delta) + ", nota = " + real_to_str(rating) + ", bimestre = bimestre + " + S(delta) + " where player_id = " + S(player) + ";";
        if (userFixture && team == ClubID() && delta != 0) mine.push_back({ player, delta, rating });
      }
    }
    if (mine.empty()) return;
    std::sort(mine.begin(), mine.end(), [](const Change &a, const Change &b) { return std::abs(a.delta) > std::abs(b.delta); });
    std::string s = Tr("Seguidores: ", "Followers: ");
    for (size_t i = 0; i < mine.size() && i < 3; i++)
      s += (i ? ", " : "") + PlayerName(mine[i].player) + " " + (mine[i].delta > 0 ? "+" : "") + FollowersText(mine[i].delta) + Tr(" (nota ", " (rating ") + real_to_str(mine[i].rating).substr(0, 3) + ")";
    pendingFollowersNews = s + ".";
  }

  std::vector<Follower> SquadFollowers() {
    std::vector<Follower> out;
    for (auto &r : Q("select s.player_id, p.team_id, s.total, s.ultimo, s.bimestre, s.nota from seguidores s join players p on p.id = s.player_id where p.team_id = " + S(ClubID()) + " order by s.total desc")) {
      Follower f;
      f.player = atoi(r[0].c_str()); f.team = atoi(r[1].c_str()); f.total = atoi(r[2].c_str()); f.last = atoi(r[3].c_str()); f.period = atoi(r[4].c_str()); f.rating = (float)atof(r[5].c_str());
      out.push_back(f);
    }
    return out;
  }

  Follower PeriodLeader() {
    Follower f;
    auto r = Q("select s.player_id, p.team_id, s.total, s.bimestre from seguidores s join players p on p.id = s.player_id order by cast(s.bimestre as integer) desc limit 1");
    if (!r.empty()) { f.player = atoi(r[0][0].c_str()); f.team = atoi(r[0][1].c_str()); f.total = atoi(r[0][2].c_str()); f.period = atoi(r[0][3].c_str()); }
    return f;
  }

  // ---------- vitrina y estadísticas ----------

  std::vector<Title> Titles(int team) {
    std::vector<Title> out;
    // sin club: los títulos de la liga del usuario y la Final de Campeones (los de la otra liga no van a la vitrina)
    std::string where = team ? "where team_id = " + S(team) + " " : "where comp = " + S(C_Final) + " or team_id in (select id from teams where league_id = " + S(UserLeague()) + ") ";
    for (auto &r : Q("select season, comp, team_id from titles " + where + "order by season desc, comp"))
      out.push_back({ atoi(r[0].c_str()), atoi(r[1].c_str()), atoi(r[2].c_str()) });
    return out;
  }

  std::vector<Award> Awards(int season) {
    std::vector<Award> out;
    for (auto &r : Q("select season, kind, player_id, team_id, value from awards " + (season ? "where season = " + S(season) + " " : std::string()) + "order by season desc, kind")) {
      Award a;
      a.season = atoi(r[0].c_str()); a.kind = atoi(r[1].c_str()); a.player = atoi(r[2].c_str()); a.team = atoi(r[3].c_str()); a.value = r[4];
      out.push_back(a);
    }
    return out;
  }

  std::vector<Scorer> TopScorers(int season, int team, int limit) {
    std::string where = "player_id > 0";
    if (season) where += " and season = " + S(season);
    if (team) where += " and team_id = " + S(team);
    std::vector<Scorer> out;
    for (auto &r : Q("select player_id, team_id, count(*) n from goals where " + where + " group by player_id, team_id order by n desc limit " + S(limit)))
      out.push_back({ atoi(r[0].c_str()), atoi(r[1].c_str()), atoi(r[2].c_str()) });
    return out;
  }

  Record ClubRecord(int team, int comp, int venue) {
    std::string where = "played = 1 and " + std::string(venue == 1 ? "home = " + S(team) : venue == 2 ? "away = " + S(team) : "(home = " + S(team) + " or away = " + S(team) + ")");
    where += comp ? " and comp = " + S(comp) : " and comp <> " + S(C_Amistoso);
    Record rec;
    for (const Fixture &f : Fixtures(where)) {
      int mine = f.home == team ? f.homeGoals : f.awayGoals, theirs = f.home == team ? f.awayGoals : f.homeGoals;
      rec.played++; rec.goalsFor += mine; rec.goalsAgainst += theirs;
      if (mine > theirs) rec.won++; else if (mine < theirs) rec.lost++; else rec.drawn++;
    }
    return rec;
  }

  Fixture BiggestWin(int team, bool win) {
    Fixture best;
    int bestDiff = 0;
    for (const Fixture &f : Fixtures("played = 1 and comp <> " + S(C_Amistoso) + " and (home = " + S(team) + " or away = " + S(team) + ")")) {
      int diff = (f.home == team ? 1 : -1) * (f.homeGoals - f.awayGoals) * (win ? 1 : -1);
      if (diff > bestDiff) { bestDiff = diff; best = f; }
    }
    return best;
  }

  std::string Streak(int team) {
    auto last = Fixtures("played = 1 and (home = " + S(team) + " or away = " + S(team) + ") order by season desc, slot desc limit 40");
    if (last.empty()) return "-";
    auto outcome = [&](const Fixture &f) { int d = (f.home == team ? 1 : -1) * (f.homeGoals - f.awayGoals); return d > 0 ? 1 : d < 0 ? -1 : 0; };
    int kind = outcome(last[0]), n = 0;
    for (const Fixture &f : last) { if (outcome(f) != kind) break; n++; }
    std::string what = kind > 0 ? (n == 1 ? Tr("victoria", "win") : Tr("victorias", "wins")) : kind < 0 ? (n == 1 ? Tr("derrota", "loss") : Tr("derrotas", "losses")) : (n == 1 ? Tr("empate", "draw") : Tr("empates", "draws"));
    return S(n) + " " + what + (n > 1 ? Tr(" seguidas", " in a row") : "");
  }

  std::vector<int> Seasons() {
    std::vector<int> out;
    for (auto &r : Q("select distinct season from schedule order by season desc")) out.push_back(atoi(r[0].c_str()));
    return out;
  }


  // ---------- plantel, formación, táctica y entrenamiento ----------

  std::vector<SquadPlayer> Squad() {
    std::vector<SquadPlayer> out;
    for (auto &r : Q("select id, formationorder, firstname, lastname, role, base_stat, age from players where team_id = " + S(ClubID()) + " order by formationorder")) {
      SquadPlayer p;
      p.id = atoi(r[0].c_str()); p.order = atoi(r[1].c_str());
      p.name = r[2].substr(0, 1) + ". " + r[3];
      p.role = r[4].substr(0, r[4].find(','));
      p.level = (float)atof(r[5].c_str());
      p.age = atoi(r[6].c_str());
      out.push_back(p);
    }
    return out;
  }

  void SwapPlayers(int id1, int id2) {
    int o1 = QInt("select formationorder from players where id = " + S(id1));
    int o2 = QInt("select formationorder from players where id = " + S(id2));
    Q("update players set formationorder = " + S(o2) + " where id = " + S(id1) + "; update players set formationorder = " + S(o1) + " where id = " + S(id2) + ";");
  }

  int Formation() { return QInt("select formation from career"); }

  bool IsF11() { return f11; }
  int Outfield(bool asF11) { return asF11 ? 10 : 7; }
  int Starters() { return Outfield(f11) + 1; }
  const char *FormationName(int index, bool asF11) { return asF11 ? FORMATION_NAMES11[index] : FORMATION_NAMES[index]; }
  static const Slot &FormationAt(int formation, int slot, bool asF11) { return asF11 ? FORMATIONS11[formation][slot] : FORMATIONS[formation][slot]; }

  void FormationSlot(int formation, int slot, float &x, float &y, bool asF11) { x = FormationAt(formation, slot, asF11).x; y = FormationAt(formation, slot, asF11).y; }

  const char *FormationRole(int formation, int slot, bool asF11) { return FormationAt(formation, slot, asF11).role; }

  void SetFormation(int index) {
    // GF: x -1 (arco propio) .. 1 (arco rival); y +1 = izquierda
    std::string xml = "<p1><position>-1.00, 0.00</position><role>GK</role></p1>";
    for (int i = 0; i < Outfield(f11); i++) {
      const Slot &s = FormationAt(index, i, f11);
      char buf[160];
      snprintf(buf, sizeof(buf), "<p%d><position>%.2f, %.2f</position><role>%s</role></p%d>", i + 2, (s.x - 0.2f) / 0.55f * 2.0f - 1.0f, (0.5f - s.y) * 2.0f, s.role, i + 2);
      xml += buf;
    }
    Q("update teams set formation_xml = '" + xml + "' where id = " + S(ClubID()) + "; update career set formation = " + S(index) + ";");
  }

  int Style() { return QInt("select style from career", 1); }

  void SetStyle(int index) {
    const float *v = STYLES[index];
    std::string xml =
      "<dribble_centermagnet>0.500000</dribble_centermagnet>\n"
      "<dribble_offensiveness>" + F(v[0]) + "</dribble_offensiveness>\n"
      "<position_defense_depth_factor>" + F(v[1]) + "</position_defense_depth_factor>\n"
      "<position_defense_microfocus_strength>" + F(v[2]) + "</position_defense_microfocus_strength>\n"
      "<position_defense_midfieldfocus>0.600000</position_defense_midfieldfocus>\n"
      "<position_defense_sidefocus_strength>0.500000</position_defense_sidefocus_strength>\n"
      "<position_defense_width_factor>0.550000</position_defense_width_factor>\n"
      "<position_offense_depth_factor>" + F(v[3]) + "</position_offense_depth_factor>\n"
      "<position_offense_microfocus_strength>0.600000</position_offense_microfocus_strength>\n"
      "<position_offense_midfieldfocus>0.700000</position_offense_midfieldfocus>\n"
      "<position_offense_sidefocus_strength>0.400000</position_offense_sidefocus_strength>\n"
      "<position_offense_width_factor>" + F(v[4]) + "</position_offense_width_factor>\n";
    Q("update teams set tactics_xml = '" + xml + "' where id = " + S(ClubID()) + "; update career set style = " + S(index) + ";");
  }


  const std::string &News() {
    if (news.empty() && active) { auto rows = Q("select news from career"); if (!rows.empty()) news = rows[0][0]; }
    return news;
  }

  // ---------- entrenamiento: un minijuego por fecha (onthepitch/drill.hpp) ----------

  int DrillRound() { return Season() * 1000 + Current().slot; }

  bool DrillAvailable() {
    Matchday m = Current();
    return m.user.id >= 0 && QInt("select count(*) from drills where round = " + S(DrillRound())) == 0;
  }

  int DrillOpponent() {
    Matchday m = Current();
    if (m.user.id >= 0) return m.user.home == ClubID() ? m.user.away : m.user.home;
    return QInt("select id from teams where id <> " + S(ClubID()) + " limit 1");
  }

  void BeginDrill(int kind) {
    // la fecha queda usada al empezar: abandonar y repetir no sirve para sacar 5 de 5
    Q("insert or replace into drills values (" + S(DrillRound()) + ", " + S(kind) + ", 0);");
    Drill::Start((Drill::Kind)kind);
  }

  void FinishDrill(int score) {
    int kind = Drill::Active();
    Drill::Stop();
    if (kind < 0) return;
    const char *whereSQL[] = { "role like '%CF%'", "(role like '%CM%' or role like '%DM%' or role like '%LM%' or role like '%RM%' or role like '%AM%')", "(role like '%CB%' or role like '%LB%' or role like '%RB%' or role like '%GK%')" };
    const char *nameES[] = { "Penales", "Tiros libres", "Defender córners" }, *nameEN[] = { "Penalties", "Free kicks", "Defending corners" };
    const char *whoES[] = { "los delanteros", "los mediocampistas", "los defensas y el arquero" }, *whoEN[] = { "forwards", "midfielders", "defenders and keeper" };
    // cada acierto: +0.003 de base_stat (~ +0.3 de media en la carta); 5 de 5 = +1.5
    if (score > 0) Q("update players set base_stat = min(0.95, base_stat + " + F(0.003f * score) + ") where team_id = " + S(ClubID()) + " and " + whereSQL[kind]);
    Q("update drills set score = " + S(score) + " where round = " + S(DrillRound()));
    news = Tr(nameES[kind], nameEN[kind]) + ": " + S(score) + Tr(" de ", " of ") + S(Drill::ATTEMPTS) + ". " +
           (score > 0 ? Tr("Mejoran " + std::string(whoES[kind]) + ".", "The " + std::string(whoEN[kind]) + " improve.") : Tr("Nadie mejora esta vez.", "Nobody improves this time."));
    SaveNews();
  }

  // ---------- la cancha del club ----------

  void StadiumTable() {
    if (QInt("select count(*) from sqlite_master where type = 'table' and name = 'estadio'") == 0)
      Q("create table estadio (etapa INTEGER, avisado INTEGER); insert into estadio values (1, 0);");
  }

  int StadiumStage() { StadiumTable(); return std::max(1, std::min(STADIUM_STAGES, QInt("select etapa from estadio", 1))); }

  namespace {
    const char *STAGE_ES[] = { "", "Potrero del barrio", "Cancha alambrada", "Cancha con luces", "Primeros tablones", "Tablones y taludes",
                               "Tribuna de material", "Cancha cerrada", "Platea y palcos", "Estadio", "Súper Estadio" };
    const char *STAGE_EN[] = { "", "Neighbourhood pitch", "Fenced pitch", "Floodlit pitch", "First wooden stand", "Stands and banks",
                               "Concrete stand", "Enclosed ground", "Main stand and boxes", "Stadium", "Super Stadium" };
    const char *DESC_ES[] = { "",
      "Tierra en las áreas, un alambre bajo y la gente de pie. El vestuario de ladrillo con el cartel del club.",
      "Alambrado olímpico, bancos de suplentes con techo y la cantina.",
      "Columnas de luz, carteles de publicidad y el pasto parejo.",
      "Tablones de madera en el lateral del vestuario.",
      "Tablones en los dos laterales y taludes de tierra en las cabeceras.",
      "Tribuna de material techada con túnel de salida y torres de luz.",
      "Las dos populares de cemento para cada hinchada y el lateral de enfrente.",
      "Butacas negras y doradas, palcos vidriados, letrero y pantalla.",
      "Una bandeja cerrada con butacas, techo en los laterales y dos pantallas.",
      "Dos bandejas, anillo de palcos, techo entero con anillo de luz y pantallas gigantes." };
    const char *DESC_EN[] = { "",
      "Dirt in the boxes, a low wire and fans standing. A brick changing room with the club sign.",
      "Chain-link fence, covered benches and the canteen.",
      "Floodlights, advertising boards and an even pitch.",
      "Wooden terraces along the changing-room side.",
      "Wooden terraces on both sides and earth banks behind the goals.",
      "Covered concrete stand with a players' tunnel and light towers.",
      "Two concrete ends for each set of fans and the opposite side.",
      "Black and gold seats, glass boxes, a sign and a screen.",
      "A closed seated tier, roofs over both sides and two screens.",
      "Two tiers, a ring of boxes, a full roof with a light ring and giant screens." };

    enum GoalKind { G_WINS, G_GOALS, G_DAYS_TOP, G_FINISH_TOP, G_LEAGUE_HALF, G_CUP, G_CHAMPION, G_SUPERCUP };
    struct GoalDef { int kind, need, arg; };
    // objetivos para llegar a cada etapa (índice = etapa de destino); se cuentan desde que empezó la carrera
    const std::vector<GoalDef> GOALS[STADIUM_STAGES + 1] = {
      {}, {},
      { { G_WINS, 3, 0 }, { G_GOALS, 10, 0 } },
      { { G_WINS, 8, 0 }, { G_GOALS, 25, 0 }, { G_DAYS_TOP, 3, 8 } },
      { { G_WINS, 14, 0 }, { G_GOALS, 40, 0 }, { G_DAYS_TOP, 5, 5 } },
      { { G_WINS, 20, 0 }, { G_GOALS, 55, 0 }, { G_FINISH_TOP, 1, 4 } },
      { { G_WINS, 27, 0 }, { G_GOALS, 75, 0 }, { G_DAYS_TOP, 8, 3 }, { G_FINISH_TOP, 1, 2 } },
      { { G_WINS, 35, 0 }, { G_GOALS, 95, 0 }, { G_LEAGUE_HALF, 1, 0 } },
      { { G_WINS, 44, 0 }, { G_GOALS, 120, 0 }, { G_CUP, 1, 0 } },
      { { G_WINS, 54, 0 }, { G_GOALS, 150, 0 }, { G_DAYS_TOP, 10, 1 }, { G_CHAMPION, 1, 0 } },
      { { G_WINS, 66, 0 }, { G_GOALS, 185, 0 }, { G_SUPERCUP, 1, 0 }, { G_CHAMPION, 2, 0 } },
    };

    // fechas del Apertura y del Clausura terminadas con el club entre los "top" primeros (de todas las temporadas)
    int DaysInTop(int top) {
      int club = ClubID(), count = 0;
      struct Acc { int pts = 0, gd = 0, gf = 0; };
      for (auto &row : Q("select distinct season from fixtures")) {
        int season = atoi(row[0].c_str());
        for (int comp : { C_Apertura, C_Clausura }) {
          std::map<int, Acc> acc;
          std::vector<Fixture> fx = Fixtures("season = " + S(season) + " and comp = " + S(comp) + " and played = 1 order by stage");
          for (size_t i = 0; i < fx.size();) {
            int stage = fx[i].stage;
            for (; i < fx.size() && fx[i].stage == stage; i++) {
              const Fixture &f = fx[i];
              Acc &h = acc[f.home], &a = acc[f.away];
              h.gd += f.homeGoals - f.awayGoals; h.gf += f.homeGoals;
              a.gd += f.awayGoals - f.homeGoals; a.gf += f.awayGoals;
              if (f.homeGoals > f.awayGoals) h.pts += 3; else if (f.homeGoals < f.awayGoals) a.pts += 3; else { h.pts++; a.pts++; }
            }
            if (!acc.count(club)) continue;
            const Acc me = acc[club];
            int pos = 1;
            for (auto &kv : acc)
              if (kv.first != club && (kv.second.pts > me.pts || (kv.second.pts == me.pts && (kv.second.gd > me.gd || (kv.second.gd == me.gd && kv.second.gf > me.gf))))) pos++;
            if (pos <= top) count++;
          }
        }
      }
      return count;
    }

    // Aperturas y Clausuras terminados entre los "top" primeros
    int FinishedTop(int top) {
      int club = ClubID(), count = 0;
      for (auto &row : Q("select distinct season from fixtures")) {
        int season = atoi(row[0].c_str());
        for (int comp : { C_Apertura, C_Clausura }) {
          if (QInt("select count(*) from fixtures where season = " + S(season) + " and comp = " + S(comp) + " and played = 1 and stage = " + S(CompStages(comp))) == 0) continue;
          std::vector<TableRow> t = TableFor(season, comp, 0);
          for (size_t i = 0; i < t.size() && (int)i < top; i++) if (t[i].team == club) count++;
        }
      }
      return count;
    }

    int TitlesOf(const std::string &comps) { return QInt("select count(*) from titles where team_id = " + S(ClubID()) + " and comp in (" + comps + ")"); }

    StadiumGoal Evaluate(const GoalDef &g) {
      StadiumGoal out;
      out.need = g.need;
      int club = ClubID();
      switch (g.kind) {
        case G_WINS: case G_GOALS: {
          for (const Fixture &f : Fixtures("played = 1 and (home = " + S(club) + " or away = " + S(club) + ")")) {
            bool home = f.home == club;
            int mine = home ? f.homeGoals : f.awayGoals, theirs = home ? f.awayGoals : f.homeGoals;
            if (g.kind == G_GOALS) out.have += mine;
            else if (mine > theirs || (mine == theirs && f.homePens >= 0 && (home ? f.homePens > f.awayPens : f.awayPens > f.homePens))) out.have++;
          }
          out.text = g.kind == G_WINS ? Tr("Ganar " + S(g.need) + " partidos", "Win " + S(g.need) + " matches") : Tr("Meter " + S(g.need) + " goles", "Score " + S(g.need) + " goals");
          break;
        }
        case G_DAYS_TOP:
          out.have = DaysInTop(g.arg);
          out.text = g.arg == 1 ? Tr("Estar " + S(g.need) + " fechas en el 1.er puesto", "Top the table for " + S(g.need) + " rounds")
                                : Tr(S(g.need) + " fechas entre los " + S(g.arg) + " primeros", S(g.need) + " rounds in the top " + S(g.arg));
          break;
        case G_FINISH_TOP:
          out.have = FinishedTop(g.arg);
          out.text = Tr("Top " + S(g.arg) + " en Apertura o Clausura", "Top " + S(g.arg) + " in Apertura or Clausura");
          break;
        case G_LEAGUE_HALF:
          out.have = TitlesOf(S(C_Apertura) + "," + S(C_Clausura));
          out.text = Tr("Ganar el Apertura o el Clausura", "Win the Apertura or the Clausura");
          break;
        case G_CUP:
          out.have = TitlesOf(S(C_Copa));
          out.text = Tr("Ganar la ", "Win the ") + CompName(C_Copa);
          break;
        case G_CHAMPION:
          out.have = TitlesOf(S(C_Definicion));
          out.text = g.need == 1 ? Tr("Ganar el ", "Win the ") + CompName(C_Definicion) : Tr("Ganar " + S(g.need) + " Campeonatos", "Win " + S(g.need) + " Championships");
          break;
        case G_SUPERCUP:
          out.have = TitlesOf(S(C_Supercopa));
          out.text = Tr("Ganar la ", "Win the ") + CompName(C_Supercopa);
          break;
      }
      out.have = std::min(out.have, out.need);
      return out;
    }
  }

  std::string StadiumStageName(int stage) { stage = std::max(1, std::min(STADIUM_STAGES, stage)); return Tr(STAGE_ES[stage], STAGE_EN[stage]); }
  std::string StadiumStageDesc(int stage) { stage = std::max(1, std::min(STADIUM_STAGES, stage)); return Tr(DESC_ES[stage], DESC_EN[stage]); }
  std::string StadiumImage(int stage) { char buf[48]; snprintf(buf, sizeof(buf), "media/menu/career/estadio_%02d.jpg", std::max(1, std::min(STADIUM_STAGES, stage))); return buf; }

  std::vector<StadiumGoal> StadiumGoals() {
    std::vector<StadiumGoal> out;
    int next = StadiumStage() + 1;
    if (next > STADIUM_STAGES) return out;
    for (const GoalDef &g : GOALS[next]) out.push_back(Evaluate(g));
    return out;
  }

  bool CanUpgradeStadium() {
    std::vector<StadiumGoal> goals = StadiumGoals();
    if (goals.empty()) return false;
    for (const StadiumGoal &g : goals) if (!g.Done()) return false;
    return true;
  }

  void UpgradeStadium() {
    if (!CanUpgradeStadium()) return;
    int stage = StadiumStage() + 1;
    Q("update estadio set etapa = " + S(stage) + ", avisado = 0");
    news = Tr("¡Inauguramos la nueva cancha: ", "We open our new ground: ") + StadiumStageName(stage) + Tr("! La estrenamos en el próximo partido de local.", "! First home match there is next.");
    SaveNews();
  }

  // después de cada fecha: un aviso (una sola vez por etapa) cuando ya se puede mejorar
  void StadiumNotice() {
    if (!CanUpgradeStadium() || QInt("select avisado from estadio") != 0) return;
    Q("update estadio set avisado = 1");
    AddNews(Tr("¡Cumplimos todo para mejorar la cancha! Pasá por Estadio.", "We met every goal to upgrade the ground! Go to Stadium."));
  }

  std::string MatchStadium() {
    if (!active) return "";
    int club = ClubID();
    auto f = pendingFixture >= 0 ? Fixtures("id = " + S(pendingFixture)) : std::vector<Fixture>();
    if (f.empty() || f[0].home == club) { char buf[16]; snprintf(buf, sizeof(buf), "barrio%02d", StadiumStage()); return buf; } // el entrenamiento, en casa
    const char *AWAY[] = { "torre", "siglo", "bombonera", "centenario", "campeonsiglo", "parquecentral", "maracana", "wembley", "sansiro", "munich", "azteca" };
    return AWAY[f[0].home % (sizeof(AWAY) / sizeof(AWAY[0]))]; // cada rival juega siempre en el mismo
  }
}
