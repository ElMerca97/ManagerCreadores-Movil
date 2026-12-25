#include "legend.hpp"
#include "../lang.hpp"

#include <algorithm>
#include <random>
#include <cmath>
#include <boost/filesystem.hpp>

#include "../main.hpp"
#include "utils/database.hpp"
#include "base/utils.hpp"
#include "base/log.hpp"

using namespace blunted;

namespace Legend {

  namespace {
    const char *SAVE_FILE = "saves/leyenda.sqlite";
    const char *BASE_FILE = "databases/default/database.sqlite";
    bool active = false;
    int pendingRival = -1;
    std::mt19937 rng(std::random_device{}());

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
    float QFloat(const std::string &sql) {
      auto rows = Q(sql);
      return rows.empty() || rows[0].empty() ? 0 : (float)atof(rows[0][0].c_str());
    }
    std::string S(int i) { return int_to_str(i); }
    std::string F(float f) { char b[32]; snprintf(b, sizeof(b), "%.3f", f); return b; }
    std::string Quote(const std::string &s) {
      std::string out = "'";
      for (char c : s) { if (c == '\'') out += "''"; else out += c; }
      return out + "'";
    }
    std::string Primary(const std::string &role) { return role.substr(0, role.find(',')); }
    void SetNews(const std::string &text) { Q("update leyenda set news = " + Quote(text) + ";"); }
    int Season() { return QInt("select season from leyenda"); }
    int Club() { return QInt("select club from leyenda", -1); }

    bool HasColumn(const std::string &table, const std::string &column) {
      for (auto &r : Q("pragma table_info(" + table + ")")) if (r.size() > 1 && r[1] == column) return true;
      return false;
    }

    // ---------- temporada ----------

    float Strength(int team) { // como en la carrera: el nivel medio de los 8 titulares
      return QFloat("select avg(base_stat) from (select base_stat from players where team_id = " + S(team) + " order by formationorder limit 8)");
    }
    void QuickResult(int home, int away, int &hg, int &ag) {
      float d = Strength(home) - Strength(away);
      hg = std::poisson_distribution<int>(std::min(5.0f, std::max(0.3f, 1.55f * std::exp(3.5f * d) + 0.15f)))(rng);
      ag = std::poisson_distribution<int>(std::min(5.0f, std::max(0.3f, 1.35f * std::exp(-3.5f * d) + 0.1f)))(rng);
    }

    // todos contra todos (método del círculo), una rueda; la localía se alterna
    void MakeFixtures(int season) {
      std::vector<int> teams;
      for (auto &r : Q("select id from teams")) teams.push_back(atoi(r[0].c_str()));
      std::shuffle(teams.begin(), teams.end(), rng);
      if (teams.size() % 2) teams.push_back(-1); // libre
      int n = teams.size();
      std::string sql;
      for (int round = 0; round < n - 1; round++) {
        for (int i = 0; i < n / 2; i++) {
          int a = teams[i], b = teams[n - 1 - i];
          if (a < 0 || b < 0) continue;
          if ((round + i) % 2) std::swap(a, b);
          sql += "insert into leyenda_fixtures values (" + S(season) + ", " + S(round + 1) + ", " + S(a) + ", " + S(b) + ", -1, -1);";
        }
        std::rotate(teams.begin() + 1, teams.end() - 1, teams.end());
      }
      Q(sql);
    }

    int CurrentRound() { return QInt("select min(round) from leyenda_fixtures where season = " + S(Season()) + " and hg < 0", 0); }

    // el resto de la fecha (los partidos que no son de tu club)
    void PlayRound(int round, int club) {
      for (auto &f : Q("select rowid, home, away from leyenda_fixtures where season = " + S(Season()) + " and round = " + S(round) +
                       " and hg < 0 and home != " + S(club) + " and away != " + S(club))) {
        int hg, ag;
        QuickResult(atoi(f[1].c_str()), atoi(f[2].c_str()), hg, ag);
        Q("update leyenda_fixtures set hg = " + S(hg) + ", ag = " + S(ag) + " where rowid = " + f[0] + ";");
      }
    }

    // tu partido de la fecha: resultado, el resto de la fecha, la confianza del DT y la noticia
    void RecordClubMatch(int goalsFor, int goalsAgainst, bool started, bool simulated, bool played, float rating, int goals) {
      int club = Club(), round = CurrentRound(), season = Season();
      auto f = Q("select rowid, home, away from leyenda_fixtures where season = " + S(season) + " and round = " + S(round) +
                 " and (home = " + S(club) + " or away = " + S(club) + ")");
      if (f.empty()) return;
      bool home = atoi(f[0][1].c_str()) == club;
      int rival = atoi(f[0][home ? 2 : 1].c_str());
      Q("update leyenda_fixtures set hg = " + S(home ? goalsFor : goalsAgainst) + ", ag = " + S(home ? goalsAgainst : goalsFor) + " where rowid = " + f[0][0] + ";");
      PlayRound(round, club);
      std::string text = Tr("Fecha ", "Round ") + S(round) + ": " + TeamName(club) + " " + S(goalsFor) + " - " + S(goalsAgainst) + " " + TeamName(rival) + ". ";
      float trust = QFloat("select trust from leyenda");
      if (played) {
        Q("insert into leyenda_partidos values (" + S(club) + ", " + S(rival) + ", " + S(goalsFor) + ", " + S(goalsAgainst) + ", " + F(rating) + ", " + S(goals) + ", 0, " +
          S(season) + ", " + S(round) + ", " + S(started) + ", " + S(simulated) + ");"
          "update leyenda set matches = matches + 1, goals = goals + " + S(goals) + ", rating_sum = rating_sum + " + F(rating) + ", last_rating = " + F(rating) + ";");
        trust += (rating - 6.0f) * (started ? 10 : 6); // 6: la nota de un partido normal de un pibe que recién empieza
        text += (started ? Tr("Titular", "Started") : Tr("Entraste desde el banco", "Came off the bench")) + Tr(", nota ", ", rating ") + F(rating).substr(0, 3) +
                (goals > 0 ? " (" + S(goals) + (goals == 1 ? Tr(" gol)", " goal)") : Tr(" goles)", " goals)")) : "") + ". ";
      } else {
        trust += 3; // entrenás y esperás tu oportunidad
        text += Tr("No entraste. ", "You didn't come on. ");
      }
      trust = std::min(100.0f, std::max(0.0f, trust));
      Q("update leyenda set trust = " + F(trust) + ";");
      std::vector<Career::TableRow> table = Table();
      int pos = 0;
      for (size_t i = 0; i < table.size(); i++) if (table[i].team == club) pos = i + 1;
      if (CurrentRound() == 0)
        text += Tr("¡Terminó la temporada! ", "The season is over! ") + TeamName(club) + Tr(" terminó ", " finished ") + S(pos) + Tr("°. Campeón: ", ". Champions: ") + table[0].name + ".";
      else
        text += TeamName(club) + Tr(" va ", " is ") + S(pos) + Tr("° en la tabla.", " in the table.");
      text += trust >= STARTER_TRUST ? Tr(" El DT te pone de titular.", " The coach picks you to start.") : Tr(" El DT te manda al banco.", " The coach puts you on the bench.");
      SetNews(text);
    }

    void StartSeason(int season) {
      Q("update leyenda set season = " + S(season) + ";");
      if (QInt("select count(*) from leyenda_fixtures where season = " + S(season)) == 0) MakeFixtures(season);
    }

    // partidas de la fase 1: columnas y tablas nuevas
    void EnsureSchema() {
      if (!HasColumn("leyenda", "season")) Q("alter table leyenda add column season INTEGER default 0; alter table leyenda add column trust REAL default 55;");
      if (!HasColumn("leyenda_partidos", "season"))
        Q("alter table leyenda_partidos add column season INTEGER default 0; alter table leyenda_partidos add column round INTEGER default 0;"
          "alter table leyenda_partidos add column started INTEGER default 1; alter table leyenda_partidos add column sim INTEGER default 0;");
      Q("create table if not exists leyenda_fixtures (season INTEGER, round INTEGER, home INTEGER, away INTEGER, hg INTEGER, ag INTEGER);");
      if (QInt("select state from leyenda") == Signed && Season() == 0) StartSeason(FIRST_YEAR);
    }

    // la leyenda entra de titular en el puesto de su línea; el que lo ocupaba pasa al banco
    void PlaceAsStarter(int club) {
      int pid = PlayerID();
      std::string role = Primary(Q("select role from players where id = " + S(pid))[0][0]);
      Q("update players set team_id = " + S(club) + ", formationorder = 99 where id = " + S(pid) + ";");
      auto slots = Q("select id, formationorder, role from players where team_id = " + S(club) + " and id != " + S(pid) +
                     " and formationorder between 1 and 7 order by formationorder");
      if (slots.empty()) return;
      const std::vector<std::string> *pick = &slots.back();
      for (auto &s : slots) if (Primary(s[2]) == role) { pick = &s; break; }
      int last = QInt("select max(formationorder) from players where team_id = " + S(club) + " and id != " + S(pid)) + 1;
      Q("update players set formationorder = " + S(last) + " where id = " + (*pick)[0] + ";"
        "update players set formationorder = " + (*pick)[1] + " where id = " + S(pid) + ";");
    }

    // sin club: fuera de todo plantel (y se olvidan los clubes que ya te probaron si te probaron todos)
    void ToFreeAgent(int lastClub) {
      Q("update players set team_id = -1, formationorder = 0 where id = " + S(PlayerID()) + ";"
        "insert into leyenda_pruebas values (" + S(lastClub) + ");"
        "update leyenda set state = " + S(FreeAgent) + ", club = -1, trial_played = 0, trial_sum = 0;");
      if (QInt("select count(*) from teams where id not in (select club from leyenda_pruebas)") == 0) Q("delete from leyenda_pruebas;");
    }
  }

  bool SaveExists() { return boost::filesystem::exists(SAVE_FILE); }
  bool IsActive() { return active; }

  void Open() {
    if (!GetDB()->Load(SAVE_FILE)) Log(e_FatalError, "Legend", "Open", "No se pudo abrir la partida de Ser Leyenda");
    active = true;
    pendingRival = -1;
    if (QInt("select count(*) from sqlite_master where name = 'leyenda'")) EnsureSchema();
  }

  void Close() {
    if (!active) return;
    GetDB()->Load(BASE_FILE);
    active = false;
    pendingRival = -1;
  }

  void New(const std::string &firstName, const std::string &lastName, const std::string &role, int age, int skin,
           const std::string &hairstyle, const std::string &haircolor, float height) {
    Close();
    boost::filesystem::create_directories("saves");
    boost::filesystem::copy_file(BASE_FILE, SAVE_FILE, boost::filesystem::copy_options::overwrite_existing);
    Open();
    Career::TrimLeagues(-1);
    Q("create table leyenda (player_id INTEGER, state INTEGER, club INTEGER, trial_played INTEGER, trial_sum REAL,"
      " matches INTEGER, goals INTEGER, rating_sum REAL, last_rating REAL, news TEXT, season INTEGER, trust REAL);"
      "create table leyenda_pruebas (club INTEGER);"
      "create table leyenda_partidos (club INTEGER, rival INTEGER, gf INTEGER, ga INTEGER, rating REAL, goals INTEGER, trial INTEGER,"
      " season INTEGER, round INTEGER, started INTEGER, sim INTEGER);"
      "create table leyenda_fixtures (season INTEGER, round INTEGER, home INTEGER, away INTEGER, hg INTEGER, ag INTEGER);");
    // perfil (cómo juega) de un jugador del mismo puesto, con la media de un pibe que recién empieza
    int tpl = QInt("select id from players where role like " + Quote(role + "%") + " order by abs(base_stat - 0.62) limit 1", 1);
    Q("insert into players (team_id, nationalteam_id, firstname, lastname, role, age, base_stat, profile_xml, skincolor, hairstyle, haircolor, height, weight,"
      " formationorder, nationalteamformationorder) select -1, -1, " + Quote(firstName) + ", " + Quote(lastName) + ", " + Quote(role) + ", " + S(age) +
      ", 0.58, profile_xml, " + S(skin) + ", " + Quote(hairstyle) + ", " + Quote(haircolor) + ", " + F(height) + ", " + F(height * 100 - 105) +
      ", 0, 0 from players where id = " + S(tpl) + ";");
    int pid = QInt("select max(id) from players");
    Q("insert into leyenda values (" + S(pid) + ", " + S(FreeAgent) + ", -1, 0, 0, 0, 0, 0, 0, " +
      Quote(Tr("Sos agente libre. Esperá el llamado de algún club para probarte.", "You're a free agent. Wait for a club to call you for a trial.")) + ", 0, 55);");
  }

  int PlayerID() { return QInt("select player_id from leyenda", -1); }
  int LockedPlayerID() { return active && pendingRival >= 0 ? PlayerID() : -1; }

  std::string TeamName(int teamID) {
    auto rows = Q("select name from teams where id = " + S(teamID));
    return rows.empty() ? "" : rows[0][0];
  }

  Info Get() {
    Info info;
    auto p = Q("select firstname, lastname, role, age, base_stat from players where id = " + S(PlayerID()));
    if (!p.empty()) { info.firstName = p[0][0]; info.lastName = p[0][1]; info.role = Primary(p[0][2]); info.age = atoi(p[0][3].c_str()); info.stat = (float)atof(p[0][4].c_str()); }
    auto l = Q("select state, club, trial_played, trial_sum, matches, goals, rating_sum, last_rating, season, trust from leyenda");
    if (l.empty()) return info;
    info.state = atoi(l[0][0].c_str()); info.club = atoi(l[0][1].c_str()); info.trialPlayed = atoi(l[0][2].c_str());
    info.trialAverage = info.trialPlayed > 0 ? (float)atof(l[0][3].c_str()) / info.trialPlayed : 0;
    info.matches = atoi(l[0][4].c_str()); info.goals = atoi(l[0][5].c_str());
    info.ratingAverage = info.matches > 0 ? (float)atof(l[0][6].c_str()) / info.matches : 0;
    info.lastRating = (float)atof(l[0][7].c_str());
    info.season = atoi(l[0][8].c_str());
    info.trust = int((float)atof(l[0][9].c_str()) + 0.5f);
    return info;
  }

  std::string News() { auto r = Q("select news from leyenda"); return r.empty() ? "" : r[0][0]; }

  void CallTrial() {
    auto clubs = Q("select id from teams where id not in (select club from leyenda_pruebas)");
    if (clubs.empty()) return;
    int club = atoi(clubs[std::uniform_int_distribution<int>(0, clubs.size() - 1)(rng)][0].c_str());
    Q("update leyenda set state = " + S(Trial) + ", club = " + S(club) + ", trial_played = 0, trial_sum = 0;");
    PlaceAsStarter(club);
    SetNews(Tr("¡Te llamó ", "") + TeamName(club) + Tr(" para una prueba! Jugás " + S(TRIAL_MATCHES) + " partidos: con nota media de " + F(SIGN_RATING).substr(0, 3) + " o más, te ofrecen contrato.",
            " called you for a trial! Play " + S(TRIAL_MATCHES) + " matches: average rating " + F(SIGN_RATING).substr(0, 3) + " or more gets you a contract."));
  }

  int StartMatch(bool *clubHome) {
    int club = Club();
    if (club < 0) return -1;
    if (QInt("select state from leyenda") == Signed) {
      Next next = NextMatch();
      if (next.seasonOver || next.rival < 0) return -1;

      if (clubHome) *clubHome = next.home;
      return pendingRival = next.rival;
    }
    if (clubHome) *clubHome = true;
    auto rivals = Q("select id from teams where id != " + S(club));
    pendingRival = atoi(rivals[std::uniform_int_distribution<int>(0, rivals.size() - 1)(rng)][0].c_str());
    return pendingRival;
  }

  bool MatchPending() { return active && pendingRival >= 0; }
  void CancelMatch() { pendingRival = -1; }

  void FinishMatch(int goalsFor, int goalsAgainst, float rating, int goals) {
    if (!MatchPending()) return;
    Info info = Get();
    bool trial = info.state == Trial;
    if (!trial) { pendingRival = -1; RecordClubMatch(goalsFor, goalsAgainst, true, false, true, rating, goals); return; }
    Q("insert into leyenda_partidos values (" + S(info.club) + ", " + S(pendingRival) + ", " + S(goalsFor) + ", " + S(goalsAgainst) + ", " + F(rating) + ", " + S(goals) + ", 1, 0, 0, 1, 0);"
      "update leyenda set last_rating = " + F(rating) + ";");
    std::string result = TeamName(info.club) + " " + S(goalsFor) + " - " + S(goalsAgainst) + " " + TeamName(pendingRival) + Tr(". Tu nota: ", ". Your rating: ") + F(rating).substr(0, 3) +
                         (goals > 0 ? Tr(" (", " (") + S(goals) + (goals == 1 ? Tr(" gol)", " goal)") : Tr(" goles)", " goals)")) : "") + ". ";
    pendingRival = -1;
    {
      Q("update leyenda set trial_played = trial_played + 1, trial_sum = trial_sum + " + F(rating) + ";");
      info = Get();
      if (info.trialPlayed < TRIAL_MATCHES) {
        SetNews(result + Tr("Prueba: ", "Trial: ") + S(info.trialPlayed) + "/" + S(TRIAL_MATCHES) + Tr(", nota media ", ", average ") + F(info.trialAverage).substr(0, 3) + ".");
      } else if (info.trialAverage >= SIGN_RATING) {
        Q("update leyenda set state = " + S(Offer) + ";");
        SetNews(result + Tr("¡Pasaste la prueba con ", "You passed the trial with ") + F(info.trialAverage).substr(0, 3) + Tr(" de media! ", " average! ") + TeamName(info.club) +
                Tr(" te ofrece contrato.", " offers you a contract."));
      } else {
        ToFreeAgent(info.club);
        SetNews(result + TeamName(info.club) + Tr(" no te ofreció contrato (media ", " didn't offer you a contract (average ") + F(info.trialAverage).substr(0, 3) +
                Tr("; hace falta ", "; you need ") + F(SIGN_RATING).substr(0, 3) + Tr("). Volvés a ser agente libre.", "). You're a free agent again."));
      }
    }
  }

  void Sign() {
    int club = QInt("select club from leyenda", -1);
    Q("update leyenda set state = " + S(Signed) + ", trust = 55;");
    StartSeason(FIRST_YEAR);
    SetNews(Tr("¡Firmaste con ", "You signed with ") + TeamName(club) + Tr("! Arranca la Liga Creadores " + S(FIRST_YEAR) + " y el DT te pone de titular. Si jugás mal, vas al banco.",
            "! The " + S(FIRST_YEAR) + " Creadores League starts and the coach picks you to start. Play badly and you'll be benched."));
  }

  Next NextMatch() {
    Next next;
    int club = Club(), season = Season();
    next.rounds = QInt("select max(round) from leyenda_fixtures where season = " + S(season));
    next.round = CurrentRound();
    next.seasonOver = next.round == 0;
    next.starter = QFloat("select trust from leyenda") >= STARTER_TRUST;
    if (next.seasonOver) return next;
    auto f = Q("select home, away from leyenda_fixtures where season = " + S(season) + " and round = " + S(next.round) + " and (home = " + S(club) + " or away = " + S(club) + ")");
    if (f.empty()) return next;
    next.home = atoi(f[0][0].c_str()) == club;
    next.rival = atoi(f[0][next.home ? 1 : 0].c_str());
    return next;
  }

  void SimulateMatch() {
    Next next = NextMatch();
    if (next.seasonOver || next.rival < 0) return;
    int club = Club(), hg, ag;
    QuickResult(next.home ? club : next.rival, next.home ? next.rival : club, hg, ag);
    int gf = next.home ? hg : ag, ga = next.home ? ag : hg;
    Info info = Get();
    // desde el banco entrás más seguido cuanto más confía el DT
    bool played = next.starter || std::bernoulli_distribution(0.25 + info.trust / 200.0)(rng);
    float rating = 0;
    int goals = 0;
    if (played) {
      float mean = 6.1f + (info.stat - 0.6f) * 5 + (gf - ga) * 0.15f;
      rating = std::min(9.5f, std::max(4.0f, std::normal_distribution<float>(mean, next.starter ? 0.6f : 0.4f)(rng)));
      float share = (info.role == "CF" ? 0.3f : info.role == "CB" ? 0.06f : 0.15f) * (next.starter ? 1.0f : 0.4f);
      for (int g = 0; g < gf; g++) goals += std::bernoulli_distribution(share)(rng);
      rating = std::min(10.0f, rating + goals * 0.8f);
    }
    RecordClubMatch(gf, ga, next.starter, true, played, rating, goals);
  }

  void NewSeason() {
    if (!NextMatch().seasonOver) return;
    int season = Season() + 1;
    Q("update players set age = age + 1 where id = " + S(PlayerID()) + ";");
    StartSeason(season);
    SetNews(Tr("Arranca la Liga Creadores ", "The Creadores League ") + S(season) + Tr(". Cumpliste un año más.", " starts. You're a year older."));
  }

  std::vector<Career::TableRow> Table() {
    std::vector<Career::TableRow> rows;
    for (auto &t : Q("select id, name from teams")) { Career::TableRow r; r.team = atoi(t[0].c_str()); r.name = t[1]; rows.push_back(r); }
    for (auto &f : Q("select home, away, hg, ag from leyenda_fixtures where season = " + S(Season()) + " and hg >= 0")) {
      int h = atoi(f[0].c_str()), a = atoi(f[1].c_str()), hg = atoi(f[2].c_str()), ag = atoi(f[3].c_str());
      for (auto &r : rows) {
        if (r.team != h && r.team != a) continue;
        int mine = r.team == h ? hg : ag, theirs = r.team == h ? ag : hg;
        r.played++; r.goalsFor += mine; r.goalsAgainst += theirs;
        if (mine > theirs) { r.won++; r.points += 3; } else if (mine == theirs) { r.drawn++; r.points++; } else r.lost++;
      }
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Career::TableRow &a, const Career::TableRow &b) {
      if (a.points != b.points) return a.points > b.points;
      int da = a.goalsFor - a.goalsAgainst, db = b.goalsFor - b.goalsAgainst;
      if (da != db) return da > db;
      if (a.goalsFor != b.goalsFor) return a.goalsFor > b.goalsFor;
      return a.name < b.name;
    });
    return rows;
  }

  SeasonStats Stats(int season) {
    SeasonStats s;
    auto r = Q("select count(*), sum(started), sum(goals), avg(rating) from leyenda_partidos where trial = 0" + (season ? " and season = " + S(season) : std::string()));
    if (r.empty()) return s;
    s.matches = atoi(r[0][0].c_str()); s.starts = atoi(r[0][1].c_str()); s.goals = atoi(r[0][2].c_str()); s.average = (float)atof(r[0][3].c_str());
    return s;
  }

  void Reject() {
    int club = QInt("select club from leyenda", -1);
    ToFreeAgent(club);
    SetNews(Tr("Rechazaste la oferta de ", "You turned down ") + TeamName(club) + Tr(". Sos agente libre otra vez.", "'s offer. You're a free agent again."));
  }
}
