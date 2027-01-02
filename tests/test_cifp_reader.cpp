/*
 * Unit tests for cifp_reader — SID selection, initial altitude, last-fix lookup.
 * Uses a minimal CIFP fixture at tests/fixtures/cifp/LFLP.dat containing:
 *   BULO2A (last fix: BULOS), ODIK2A (last fix: ODIKI),
 *   LTP2A  (last fix: LTPNO), ROMA2A (last fix: ROMAM)
 *   All on RW22. Initial altitude 6500 ft (CF record at seq 010).
 */

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include "data/cifp_reader.hpp"

#include <catch2/catch_amalgamated.hpp>
#include <string>

// Fixture directory injected by CMake.
#ifndef XP_WELLYS_ATC_TEST_FIXTURES_DIR
#define XP_WELLYS_ATC_TEST_FIXTURES_DIR "tests/fixtures"
#endif

static const std::string kCifpDir =
    std::string(XP_WELLYS_ATC_TEST_FIXTURES_DIR) + "/cifp";

// Clear the reader cache between test cases so each test is independent.
static void reset() { cifp_reader::clear_cache(); }

// ── initial_altitude ──────────────────────────────────────────────────

TEST_CASE("cifp: initial_altitude returns 6500 ft for LFLP RW22", "[cifp][lflp]") {
  reset();
  auto alt = cifp_reader::initial_altitude(kCifpDir, "LFLP", "22");
  REQUIRE(alt.feet == 6500);
  REQUIRE(!alt.is_fl);
}

TEST_CASE("cifp: initial_altitude returns cached result on second call", "[cifp][lflp]") {
  reset();
  auto a1 = cifp_reader::initial_altitude(kCifpDir, "LFLP", "22");
  auto a2 = cifp_reader::initial_altitude(kCifpDir, "LFLP", "22");
  REQUIRE(a1.feet == a2.feet);
}

TEST_CASE("cifp: initial_altitude returns 0 for unknown airport", "[cifp]") {
  reset();
  auto alt = cifp_reader::initial_altitude(kCifpDir, "ZZZZ", "22");
  REQUIRE(alt.feet == 0);
}

TEST_CASE("cifp: initial_altitude returns 0 for empty inputs", "[cifp]") {
  reset();
  REQUIRE(cifp_reader::initial_altitude("", "LFLP", "22").feet == 0);
  REQUIRE(cifp_reader::initial_altitude(kCifpDir, "", "22").feet == 0);
  REQUIRE(cifp_reader::initial_altitude(kCifpDir, "LFLP", "").feet == 0);
}

// ── sid_name_for_runway (alphabetically first) ────────────────────────

TEST_CASE("cifp: sid_name_for_runway returns alphabetically first SID", "[cifp][lflp]") {
  reset();
  // BULO2A < LTP2A < ODIK2A < ROMA2A
  std::string sid = cifp_reader::sid_name_for_runway(kCifpDir, "LFLP", "22");
  REQUIRE(sid == "BULO2A");
}

TEST_CASE("cifp: sid_name_for_runway returns empty for unknown runway", "[cifp]") {
  reset();
  std::string sid = cifp_reader::sid_name_for_runway(kCifpDir, "LFLP", "04");
  REQUIRE(sid.empty());
}

// ── sid_name_for_last_fix ─────────────────────────────────────────────

TEST_CASE("cifp: sid_name_for_last_fix finds ODIK2A when last fix is ODIKI", "[cifp][lflp]") {
  reset();
  std::string sid =
      cifp_reader::sid_name_for_last_fix(kCifpDir, "LFLP", "22", "ODIKI");
  REQUIRE(sid == "ODIK2A");
}

TEST_CASE("cifp: sid_name_for_last_fix finds LTP2A when last fix is LTPNO", "[cifp][lflp]") {
  reset();
  std::string sid =
      cifp_reader::sid_name_for_last_fix(kCifpDir, "LFLP", "22", "LTPNO");
  REQUIRE(sid == "LTP2A");
}

TEST_CASE("cifp: sid_name_for_last_fix finds ROMA2A when last fix is ROMAM", "[cifp][lflp]") {
  reset();
  std::string sid =
      cifp_reader::sid_name_for_last_fix(kCifpDir, "LFLP", "22", "ROMAM");
  REQUIRE(sid == "ROMA2A");
}

TEST_CASE("cifp: sid_name_for_last_fix returns empty for unknown last fix", "[cifp][lflp]") {
  reset();
  std::string sid =
      cifp_reader::sid_name_for_last_fix(kCifpDir, "LFLP", "22", "AMBET");
  REQUIRE(sid.empty());
}

TEST_CASE("cifp: sid_name_for_last_fix returns empty for unknown airport", "[cifp]") {
  reset();
  std::string sid =
      cifp_reader::sid_name_for_last_fix(kCifpDir, "ZZZZ", "22", "ODIKI");
  REQUIRE(sid.empty());
}

TEST_CASE("cifp: sid_name_for_last_fix returns empty for empty inputs", "[cifp]") {
  reset();
  REQUIRE(cifp_reader::sid_name_for_last_fix("", "LFLP", "22", "ODIKI").empty());
  REQUIRE(cifp_reader::sid_name_for_last_fix(kCifpDir, "", "22", "ODIKI").empty());
  // Note: an empty active_runway is NOT an empty input -- it triggers an
  // any-runway search (see "empty runway searches all runways" below).
  REQUIRE(cifp_reader::sid_name_for_last_fix(kCifpDir, "LFLP", "22", "").empty());
}

TEST_CASE("cifp: empty runway searches all runways", "[cifp]") {
  reset();
  // active_runway="" means "search every runway at the airport" (used by the
  // SimBrief navlog path before the active runway is known). ODIKI is the last
  // fix of SID ODIK2A, so it must still resolve.
  REQUIRE(cifp_reader::sid_name_for_last_fix(kCifpDir, "LFLP", "", "ODIKI") ==
          "ODIK2A");
}

// ── is_sid_valid_for_runway ───────────────────────────────────────────

TEST_CASE("cifp: is_sid_valid_for_runway accepts known SID", "[cifp][lflp]") {
  reset();
  REQUIRE(cifp_reader::is_sid_valid_for_runway(kCifpDir, "LFLP", "ODIK2A", "22"));
  REQUIRE(cifp_reader::is_sid_valid_for_runway(kCifpDir, "LFLP", "LTP2A",  "22"));
}

TEST_CASE("cifp: is_sid_valid_for_runway rejects SID not in CIFP", "[cifp][lflp]") {
  reset();
  REQUIRE(!cifp_reader::is_sid_valid_for_runway(kCifpDir, "LFLP", "AMBET2A", "22"));
}

TEST_CASE("cifp: is_sid_valid_for_runway returns false for unknown airport", "[cifp]") {
  reset();
  REQUIRE(!cifp_reader::is_sid_valid_for_runway(kCifpDir, "ZZZZ", "ODIK2A", "22"));
}

// ── approach_suffix ──────────────────────────────────────────────────
// Extracts the trailing variant letter (Z, Y, X, ...) from an approach
// designator. Must handle both the compact form ("I04LZ") and the
// dash-separated form some AIRAC vendors emit for LFLP ("R04-Y").
// Returns 0 when no variant letter is present.

TEST_CASE("cifp: approach_suffix extracts trailing letter", "[cifp][approach]") {
  CHECK(cifp_reader::approach_suffix("I04LZ") == 'Z');
  CHECK(cifp_reader::approach_suffix("I04LY") == 'Y');
  CHECK(cifp_reader::approach_suffix("R04-Y") == 'Y');
  CHECK(cifp_reader::approach_suffix("R04-Z") == 'Z');
  CHECK(cifp_reader::approach_suffix("R04Z")  == 'Z');
  CHECK(cifp_reader::approach_suffix("I04L")  == 0);     // no variant
  CHECK(cifp_reader::approach_suffix("R22")   == 0);
  CHECK(cifp_reader::approach_suffix("")      == 0);
}

// ── ils_approach: backs the "force ILS if available" setting ──────────
// The setting short-circuits the whole approach-selection chain when the
// ARRIVAL RUNWAY has an ILS published, and must stay out of the way when it
// does not. Fixture: LFMN.dat, 04L with ILS + RNAV, 22L with RNAV/VOR only.

TEST_CASE("cifp: ils_approach picks the Z variant on a runway with an ILS",
          "[cifp][approach][ils]") {
  reset();
  const auto a = cifp_reader::ils_approach(kCifpDir, "LFMN", "04L");
  CHECK(a.designator == "I04LZ"); // Z beats Y, same tie-break as best_approach
  CHECK(a.type_str == "ILS");
  CHECK(a.runway == "04L");
}

TEST_CASE("cifp: ils_approach returns nothing on a runway with no ILS",
          "[cifp][approach][ils]") {
  reset();
  // 22L publishes RNAV (R22LD/R22LZ) and VOR/DME (D22LB) only. Force-ILS must
  // fall through here rather than dragging in the OTHER end's ILS -- landing
  // 22L on the 04L localizer would be the worst possible failure mode.
  const auto a = cifp_reader::ils_approach(kCifpDir, "LFMN", "22L");
  CHECK(a.designator.empty());
  CHECK(a.type_str.empty());
}

TEST_CASE("cifp: ils_approach is empty for unknown airport / empty inputs",
          "[cifp][approach][ils]") {
  reset();
  CHECK(cifp_reader::ils_approach(kCifpDir, "ZZZZ", "04L").type_str.empty());
  CHECK(cifp_reader::ils_approach(kCifpDir, "LFMN", "").type_str.empty());
  CHECK(cifp_reader::ils_approach("", "LFMN", "04L").type_str.empty());
}

// ── approach_procedure_waypoints: the final body of a NON-RNAV approach ──
// The route type of an APPCH record is the APPROACH TYPE letter (I = ILS,
// R = RNAV, D = VOR/DME, L = LOC, N = NDB), not a fixed "R". The reader used to
// accept only "R", so every non-RNAV approach silently lost its whole final
// segment: EDLW ILS 06 yielded just the two transition legs, the FAF index came
// out -1, and the Tower handoff -- which triggers at the FAF -- could never fire
// (real vol 2026-08-14). RNAV arrivals hid it because they were the only match.

TEST_CASE("cifp: ILS approach keeps its final segment, not just the transition",
          "[cifp][approach][ils]") {
  reset();
  const auto wps = cifp_reader::approach_procedure_waypoints(
      kCifpDir, "LFMN", "I04LZ", "MUS");
  // Transition (IF04L via the MUS transition) plus the final body. Without the
  // fix only the transition legs survived.
  REQUIRE(wps.size() >= 3);
  std::vector<std::string> idents;
  for (const auto &w : wps)
    idents.push_back(w.ident);
  const auto has = [&](const std::string &s) {
    return std::find(idents.begin(), idents.end(), s) != idents.end();
  };
  CHECK(has("FN04L")); // the FAF -- descriptor "E  F"
  CHECK(has("RW04L")); // the MAP  -- descriptor "G  M"
}

TEST_CASE("cifp: the ILS final body sorts after the transition",
          "[cifp][approach][ils]") {
  reset();
  const auto wps = cifp_reader::approach_procedure_waypoints(
      kCifpDir, "LFMN", "I04LZ", "MUS");
  REQUIRE(wps.size() >= 3);
  // The +10000 sequence offset must key on "not a transition", not on "R", or
  // an ILS final body interleaves with its own transition. Expected order:
  // MUS, IF04L (transition) then FN04L, RW04L (final body).
  CHECK(wps.front().ident == "MUS");
  CHECK(wps.back().ident == "RW04L");
}

TEST_CASE("cifp: the MAP is flagged on a non-RNAV approach",
          "[cifp][approach][ils]") {
  reset();
  const auto wps = cifp_reader::approach_procedure_waypoints(
      kCifpDir, "LFMN", "I04LZ", "MUS");
  bool map_seen = false;
  for (const auto &w : wps)
    if (w.ident == "RW04L")
      map_seen = w.is_map;
  CHECK(map_seen);
}

// ── star_waypoints: STAR-lookahead constraint scan (P0-A) ─────────────
// build_descent_clearance's STAR-lookahead clears the initial descent to
// the first "at or below" constraint on the STAR (LUVOB FL090 on SALE3P)
// instead of the cruise*0.66 fallback. This pins the data source: the
// first is_ceiling waypoint must be LUVOB at FL090.

TEST_CASE("cifp: star_waypoints SALE3P first at-or-below is LUVOB FL090",
          "[cifp][lflp][star]") {
  reset();
  auto wps = cifp_reader::star_waypoints(kCifpDir, "LFLP", "SALE3P");
  // Only constrained waypoints are returned (LUVOB, GOVNA, PIRUV).
  REQUIRE(wps.size() >= 3);
  // First "at or below" (is_ceiling) constraint governs the initial descent.
  const cifp_reader::StarWaypoint *first_ceiling = nullptr;
  for (const auto &w : wps) {
    if (w.is_ceiling && w.alt.feet > 0) {
      first_ceiling = &w;
      break;
    }
  }
  REQUIRE(first_ceiling != nullptr);
  CHECK(first_ceiling->ident == "LUVOB");
  CHECK(first_ceiling->alt.feet == 9000);
  CHECK(first_ceiling->alt.is_fl);
}

// ── best_approach: Zulu tie-break ────────────────────────────────────
// LFLP fixture has both R04-Y and R04-Z with identical RNAV type on
// runway 04. Before the tie-break fix, the file-order-first entry won
// (Y). ICAO convention is Z = first published = primary, so best_approach
// must return R04-Z regardless of file order.

TEST_CASE("cifp: best_approach prefers Zulu variant on same-type tie",
          "[cifp][lflp][approach]") {
  reset();
  auto appr = cifp_reader::best_approach(kCifpDir, "LFLP", "04");
  REQUIRE(!appr.designator.empty());
  CHECK(appr.designator == "R04-Z");
  CHECK(appr.runway == "04");
  CHECK(appr.type_str == "RNAV");
}

// AN IFR ARRIVAL RUNWAY MUST HAVE AN APPROACH.
//
// LFLP publishes R04-Y and R04-Z and nothing for 22. The airport+.json wind
// configuration nonetheless offers "arrival": "22", and on 2026-09-08 the wind
// selected it: the approach lookup returned nothing, so the arrival clearance
// went out as a bare "cleared via ROMAM Three Papa arrival" with no "expect RNAV
// Zulu approach runway 04" -- the pilot learned his approach ten minutes later.
// pick_arrival_runway now probes the overlay's runway and falls back to
// best_runway_for_approach, which only ever considers runways that have APPCH
// records. These two facts are what that fallback rests on. [C. P. Potter]
TEST_CASE("cifp: a runway with no published approach is detectable",
          "[cifp][lflp][approach]") {
  const std::string dir = "tests/fixtures/cifp";

  // 22 publishes nothing, at any visibility.
  REQUIRE(cifp_reader::best_approach(dir, "LFLP", "22", 99999.0f)
              .type_str.empty());
  // 04 does.
  REQUIRE_FALSE(cifp_reader::best_approach(dir, "LFLP", "04", 99999.0f)
                    .type_str.empty());
  // And the runway picker only ever offers a runway that has one.
  REQUIRE(cifp_reader::best_runway_for_approach(dir, "LFLP", 220.0f, 10000.0f) ==
          "04");
}

// AN APPROACH THAT STOPS AT THE MISSED-APPROACH POINT HAS A VISUAL LAST
// SEGMENT, WHATEVER ITS DESCENT ANGLE.
//
// LFQA's RNAV 25 is coded IQA25 -> FQA25 -> MQA25 and then straight into the
// missed approach: there is no RW25 leg. It also publishes a descent angle, as
// any modern RNAV does, and the engine used to require BOTH "no runway leg" AND
// "no vertical guidance" before calling the final visual -- so the angle vetoed
// the verdict and the pilot was asked to confirm established on a track the
// procedure never joins (user 2026-09-17). The question is LATERAL.
TEST_CASE("an RNAV ending at the MAP does not terminate at the runway",
          "[cifp][approach][visual]") {
  const std::string cifp = std::string(std::getenv("HOME")) +
                           "/X-Plane 12/Custom Data/CIFP";
  if (!std::ifstream(cifp + "/LFQA.dat").good())
    return; // no local navdata -- nothing to assert against

  REQUIRE_FALSE(
      cifp_reader::approach_terminates_at_runway(cifp, "LFQA", "R25"));
}

// XTST.dat is synthetic: R03 has a named transition, R21 has none.
TEST_CASE("cifp: an approach without transitions is entered on its first fix",
          "[cifp][entry]") {
  reset();
  using V = std::vector<std::string>;
  REQUIRE(cifp_reader::approach_entry_idents(kCifpDir, "XTST", "R21") ==
          V{"ENTRY"});
  REQUIRE(cifp_reader::approach_entry_idents(kCifpDir, "XTST", "R03") ==
          V{"NORTH"});
  REQUIRE(cifp_reader::approach_transition_idents(kCifpDir, "XTST", "R21")
              .empty());
  REQUIRE(cifp_reader::approach_iaf_fix(kCifpDir, "XTST", "R21", "ENTRY")
              .alt.feet == 14000);
  REQUIRE(cifp_reader::approach_iaf_fix(kCifpDir, "XTST", "R03", "NORTH")
              .alt.feet == 16000);
}

TEST_CASE("cifp: transition altitude comes from the SID records", "[cifp]") {
  reset();
  // 9000 published, although constraints are coded in feet up to 16000.
  REQUIRE(cifp_reader::published_transition_altitude_ft(kCifpDir, "XTST") ==
          9000);
  REQUIRE(cifp_reader::published_transition_altitude_ft(kCifpDir, "ZZZZ") == 0);
}

// ── SID choice and enroute transitions ────────────────────────────────

// Fictional ZZTS, laid out like Turin: three SIDs of runway 36 reach EXITT.
// The conventional one gets there through the transition EXI8L; its other
// transition must never leak into the clearance (ground test of 2027-01-01).
// [C. P. Potter]
TEST_CASE("cifp: SID choice is stable and honours transitions", "[cifp][sid]") {
  reset();
  auto row = [](const std::string &seq, const std::string &type,
                const std::string &sid, const std::string &seg,
                const std::string &fix, const std::string &alt) {
    return "SID:" + seq + "," + type + "," + sid + "," + seg + "," + fix +
           ",LI,E,A,E   , ,   ,TF, , , , , ,      ,    ,    ,    ,    ," +
           (alt.empty() ? " ,     " : "+," + alt) +
           ",     ,     , ,   ,    ,   , , , , , , , , ;\n";
  };
  {
    std::ofstream f("./ZZTS.dat");
    f << row("010", "2", "AVOR1A", "RW36", "VORRR", "06000")
      << row("010", "3", "AVOR1A", "EXI8L", "VORRR", "06000")
      << row("020", "3", "AVOR1A", "EXI8L", "MIDDL", "FL110")
      << row("030", "3", "AVOR1A", "EXI8L", "EXITT", "")
      << row("010", "3", "AVOR1A", "OTH2L", "VORRR", "06000")
      << row("020", "3", "AVOR1A", "OTH2L", "WRONG", "FL200")
      << row("040", "3", "AVOR1A", "OTH2L", "OTHER", "")
      << row("010", "5", "EXIT1X", "RW36", "AAAAA", "05000")
      << row("020", "5", "EXIT1X", "RW36", "EXITT", "FL200")
      << row("010", "5", "EXIT1Z", "RW36", "BBBBB", "05000")
      << row("020", "5", "EXIT1Z", "RW36", "EXITT", "FL200");
  }
  using cifp_reader::sid_name_for_last_fix;
  CHECK(sid_name_for_last_fix(".", "ZZTS", "36", "EXITT") == "EXIT1X");
  CHECK(sid_name_for_last_fix(".", "ZZTS", "36", "EXITT", {"EXIT#X"}) ==
        "EXIT1Z");
  // Kept for last, yet still better than nothing.
  CHECK(sid_name_for_last_fix(".", "ZZTS", "36", "OTHER", {"AVOR#A"}) ==
        "AVOR1A.OTH2L");
  CHECK(sid_name_for_last_fix(".", "ZZTS", "36", "VORRR") == "AVOR1A");

  CHECK(cifp_reader::sid_last_fix(".", "ZZTS", "AVOR1A") == "VORRR");
  CHECK(cifp_reader::sid_last_fix(".", "ZZTS", "AVOR1A.EXI8L") == "EXITT");

  const auto wps =
      cifp_reader::sid_waypoints(".", "ZZTS", "AVOR1A.EXI8L", "36", false);
  REQUIRE(wps.size() == 3);
  CHECK(wps[0].ident == "VORRR");
  CHECK(wps[1].ident == "MIDDL");
  CHECK(wps[2].ident == "EXITT");

  const auto bind =
      cifp_reader::sid_binding_altitude(".", "ZZTS", "36", "AVOR1A.EXI8L");
  CHECK(bind.floor_alt.feet == 6000);
  CHECK(bind.alt.feet == 11000);

  // "RW04B": one record for both parallels, as at Nice.
  {
    std::ofstream f("./ZZTP.dat");
    f << row("010", "5", "BOTH1A", "RW04B", "AAAAA", "06000")
      << row("020", "5", "BOTH1A", "RW04B", "BOTHH", "");
  }
  for (const char *rwy : {"04L", "04R"}) {
    CHECK(cifp_reader::sid_waypoints(".", "ZZTP", "BOTH1A", rwy, false).size() ==
          2);
    CHECK(cifp_reader::sid_binding_altitude(".", "ZZTP", rwy, "BOTH1A")
              .floor_alt.feet == 6000);
    CHECK(cifp_reader::is_sid_valid_for_runway(".", "ZZTP", "BOTH1A", rwy));
  }
  CHECK(cifp_reader::sid_waypoints(".", "ZZTP", "BOTH1A", "22L", false).empty());
  std::remove("./ZZTP.dat");
  std::remove("./ZZTS.dat");
}

// LIMF -> LFLP 2027-01-01: PINOT, on the SALEV 3P, got the hold of PINOT near
// Shanghai.
TEST_CASE("a published hold belongs to the region of its fix", "[cifp][hold]") {
  std::filesystem::create_directories("./zzhold/CIFP");
  {
    std::ofstream f("./zzhold/earth_hold.dat");
    f << "I\n1140 Version - data cycle 2605\n\n"
      << "PINOT ZS ENRT 11 266.0 1.0 0.0 L 0 0 225\n"
      << "PIRUV LF ENRT 11 74.0 0.0 4.5 R 6500 9000 195\n"
      << "PIRUV LF ENRT 11 96.0 0.0 4.0 R 10000 14000 210\n"
      << "TERMI LF LFBM 11 90.0 1.0 0.0 R 3000 5000 220\n99\n";
  }
  cifp_reader::clear_cache();
  const std::string d = "./zzhold/CIFP";
  CHECK_FALSE(cifp_reader::published_hold(d, "PINOT", "LF", "LFLP", 9000).valid);
  CHECK(cifp_reader::published_hold(d, "PINOT", "ZS", "ZSPD", 9000).valid);
  CHECK(cifp_reader::published_hold(d, "PIRUV", "LF", "LFLP", 8000)
            .inbound_course_deg == 74);
  // Same fix, other band: the cache keeps every row.
  CHECK(cifp_reader::published_hold(d, "PIRUV", "LF", "LFLP", 12000)
            .inbound_course_deg == 96);
  // Between or above the bands: the nearest one below, never a climb.
  CHECK(cifp_reader::published_hold(d, "PIRUV", "LF", "LFLP", 15000).max_alt_ft ==
        14000);
  CHECK(cifp_reader::published_hold(d, "PIRUV", "LF", "LFLP", 9500).max_alt_ft ==
        9000);
  CHECK_FALSE(cifp_reader::published_hold(d, "TERMI", "LF", "LFLP", 4000).valid);
  CHECK(cifp_reader::published_hold(d, "TERMI", "LF", "LFBM", 4000).valid);
  CHECK_FALSE(cifp_reader::published_hold(d, "PIRUV", "", "LFLP", 8000).valid);
  cifp_reader::clear_cache();
  std::filesystem::remove_all("./zzhold");
}
