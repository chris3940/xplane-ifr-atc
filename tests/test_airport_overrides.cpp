// Coverage for the hand-maintained airport+.json overrides.
//
// WRITTEN AFTER THE FACT, and that is the point. The SID initial-climb table
// carries seventeen rules for LFMN alone, was shipped as "reader wired", and had
// no test of any kind -- so nobody noticed that a real departure never reached
// it: the clearance announced "initial climb to 5000 feet" for BASI8A, which
// publishes FL100 for jets and FL070 for props (real flight 2026-08-26, user:
// "c'est fou que tu ne testes pas plus tes dev"). A table this size with no
// assertion is a promise, not a feature. [C. P. Potter]

#include <algorithm>
#include <catch2/catch_amalgamated.hpp>

#include "data/airport_overrides.hpp"

#include <string>

namespace {
// init() takes the FILE, not the directory -- it opens the path verbatim and
// stays silent when it cannot, which is how a wrong argument reads exactly like
// an empty table. Relative: the suite runs from the repository root, on any
// machine (an absolute path here only ever passed on the author's own PC).
constexpr const char *kOverridesFile = "Resources/airport+.json";
} // namespace

TEST_CASE("airport+.json: LFMN publishes a SID initial climb per departure",
          "[overrides][sid]") {
  airport_overrides::init(kOverridesFile);

  // BASI8A -- the departure flown on 2026-08-26. Jet and prop differ.
  REQUIRE(airport_overrides::sid_initial_climb_ft("LFMN", "BASI8A", true) == 10000);
  REQUIRE(airport_overrides::sid_initial_climb_ft("LFMN", "BASI8A", false) == 7000);

  // A single-value rule answers the same whatever the aircraft.
  REQUIRE(airport_overrides::sid_initial_climb_ft("LFMN", "PERU8A", true) == 13000);
  REQUIRE(airport_overrides::sid_initial_climb_ft("LFMN", "PERU8A", false) == 13000);

  // The jet/prop split exists on more than one departure.
  REQUIRE(airport_overrides::sid_initial_climb_ft("LFMN", "EPOL8A", true) == 10000);
  REQUIRE(airport_overrides::sid_initial_climb_ft("LFMN", "EPOL8B", true) == 7000);

  // No rule -> 0, so the caller keeps the CIFP value rather than inventing one.
  REQUIRE(airport_overrides::sid_initial_climb_ft("LFMN", "ZZZZ9Z", true) == 0);
  REQUIRE(airport_overrides::sid_initial_climb_ft("EDLW", "ANYTHING", true) == 0);
}

// The overlay must be able to name its own frequencies. The plugin hands the
// pilot 128.975 at Innsbruck -- a frequency that exists nowhere but this file --
// and then has to recognise it when the pilot tunes it, or the whole arrival
// classifies as UNKNOWN and no clearance is ever due (real flight 2026-08-28).
// [C. P. Potter]
TEST_CASE("airport+.json can classify its own frequencies",
          "[airport_overrides][freq]") {
  // Loaded here too: this case must not depend on the one before it.
  airport_overrides::init(kOverridesFile);
  std::string role, name;

  SECTION("the primary approach frequency") {
    REQUIRE(airport_overrides::role_for_freq("LOWI", 128.975f, &role, &name));
    REQUIRE(role == "APPROACH");
    REQUIRE(name == "Innsbruck Radar");
  }
  SECTION("an alt_freqs_mhz alternate, which nothing read before") {
    REQUIRE(airport_overrides::role_for_freq("LOWI", 119.275f, &role, &name));
    REQUIRE(role == "APPROACH");
  }
  SECTION("the tower") {
    REQUIRE(airport_overrides::role_for_freq("LOWI", 120.100f, &role, &name));
    REQUIRE(role == "TOWER");
    REQUIRE(name == "Innsbruck Tower");
  }
  SECTION("an 8.33 kHz channel designator names the same channel") {
    REQUIRE(airport_overrides::role_for_freq("LFLP", 121.205f, &role, &name));
    REQUIRE(role == "APPROACH");
  }
  SECTION("a frequency belonging to no overlay controller") {
    REQUIRE_FALSE(airport_overrides::role_for_freq("LOWI", 121.500f, &role, &name));
  }
  SECTION("an airport with no overlay at all") {
    REQUIRE_FALSE(airport_overrides::role_for_freq("EDDM", 128.975f, &role, &name));
  }
}

// AN AFIS FIELD MUST BE DECLARED, OR IT IS WORKED AS A TOWER.
//
// LFQA Reims-Prunay had no entry at all. Its apt.dat carries a TOWER frequency
// and no separate Ground, so the raw "no Ground AND no Approach" test read
// tower_only=1: the arrival was worked by a "Reims Tower" that does not exist,
// and the aircraft was CLEARED TO LAND by a station with no authority to issue
// one (user 2026-09-20). The info role is what marks a field AFIS.
TEST_CASE("LFQA is declared an AFIS field", "[overrides][afis]") {
  airport_overrides::init("Resources/airport+.json");

  std::string name;
  float freq = 0.0f;
  REQUIRE(airport_overrides::controller("LFQA", "info", &name, &freq));
  REQUIRE(name == "Reims Prunay Information");
  REQUIRE(freq == Catch::Approx(134.925f));

  // An AFIS field has no delivery role of its own: the IFR clearance comes from
  // the overlying ACC, and for LFQA that is not modelled here.
  REQUIRE_FALSE(airport_overrides::controller("LFQA", "tower", &name, &freq));
}

// Nice publishes the same departure twice on the 04 runways: A for jets, B for
// propellers. Either is a last choice for the other. [C. P. Potter]
TEST_CASE("airport+.json: each aircraft keeps its own SID", "[overrides][sid]") {
  airport_overrides::init(kOverridesFile);
  auto has = [](const std::vector<std::string> &v, const std::string &s) {
    return std::find(v.begin(), v.end(), s) != v.end();
  };
  const auto prop = airport_overrides::sid_last_choice("LFMN", false);
  const auto jet = airport_overrides::sid_last_choice("LFMN", true);
  REQUIRE(has(prop, "EPOL#A"));
  REQUIRE(!has(prop, "EPOL#B"));
  REQUIRE(has(jet, "EPOL#B"));
  REQUIRE(!has(jet, "EPOL#A"));
  REQUIRE(has(airport_overrides::sid_last_choice("LIMF", true), "KUKE#X"));
  REQUIRE(airport_overrides::sid_last_choice("LFLP", false).empty());

  // The published climb belongs to the procedure, transition or not.
  REQUIRE(airport_overrides::sid_initial_climb_ft("LFMN", "BASI8A.XXX1A",
                                                  false) == 7000);
}
