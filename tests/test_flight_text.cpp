#include <catch2/catch_amalgamated.hpp>

#include "atc/flight_text.hpp"

namespace ft = flight_text;

static const char *kCs = "November Romeo Charlie";

TEST_CASE("the callsign is dropped from what ATC said", "[flighttext]") {
  CHECK(ft::without_callsign("November Romeo Charlie, climb flight level 130.",
                             kCs) == "Climb flight level 130.");
  // Full form heard on first contact, abbreviated one kept by the session.
  CHECK(ft::without_callsign("November One One One Romeo Charlie, Annecy "
                             "Ground, cleared to Samedan.",
                             "November One One One Romeo Charlie") ==
        "Annecy Ground, cleared to Samedan.");
  // An instruction is never mistaken for a callsign.
  CHECK(ft::without_callsign("Climb, maintain", kCs) == "Climb, maintain");
  CHECK(ft::without_callsign("", kCs).empty());
}

TEST_CASE("the readback repeats the instruction, not the greeting",
          "[flighttext]") {
  CHECK(ft::readback("November Romeo Charlie, radar contact, climb flight "
                     "level 130.",
                     kCs) == "Climb flight level 130, November Romeo Charlie.");
  CHECK(ft::readback("November Romeo Charlie, descend 13000 feet, QNH 1024.",
                     "") == "November Romeo Charlie, descend 13000 feet, QNH "
                            "1024.");
}

TEST_CASE("readback items carry their value", "[flighttext]") {
  const char *c = "taxi to holding point Delta, runway 22, verify squawk 5763 "
                  "mode Charlie.";
  CHECK(ft::field_label("runway", c) == "runway 22");
  CHECK(ft::field_label("squawk", c) == "squawk 5763");
  CHECK(ft::field_label("fl", "climb flight level 130.") == "FL130");
  CHECK(ft::field_label("alt", "descend 13000 feet, QNH 1024.") ==
        "13000 feet");
  CHECK(ft::field_label("freq", "contact Geneva Approach on 119.530.") ==
        "119.530");
  CHECK(ft::field_label("speed", "reduce speed to 180 knots") == "180 knots");
  CHECK(ft::field_label("runway", "cleared to land runway 04 Left, wind") ==
        "runway 04 Left");
  CHECK(ft::field_label("fl", "nothing here") == "fl");
}

TEST_CASE("levels, limits and approaches in short form", "[flighttext]") {
  CHECK(ft::level(13000, 6500) == "FL130");
  CHECK(ft::level(13000, 16000) == "13000 ft"); // Samedan
  CHECK(ft::level(0, 5000).empty());
  CHECK(ft::zone_limits(0, 4000, 6500) == "0 - 4000 ft");
  CHECK(ft::zone_limits(9500, 19500, 10000) == "9500 ft - FL195");
  CHECK(ft::fix_limit(13000, false, false, true) == "13000 ft +");
  CHECK(ft::fix_limit(9000, true, true, false) == "FL90 -");
  CHECK(ft::fix_limit(0, false, false, true).empty());
  CHECK(ft::approach("RNAV Zulu approach runway 04") == "RNAV Z 04");
  CHECK(ft::approach("RNAV approach runway 03") == "RNAV 03");
  CHECK(ft::approach("").empty());
}

TEST_CASE("the filed route drops SimBrief's procedures", "[flighttext]") {
  CHECK(ft::filed_route("N0285F140 DCT ROMAM ROMA3P", {"ROMA3P"}) ==
        "N0285F140 DCT ROMAM");
  CHECK(ft::filed_route("", {}).empty());
}

TEST_CASE("suggestions follow the flight", "[flighttext]") {
  using S = ft::Stage;
  const ft::Speaker who{"Annecy Ground", kCs, "Samedan", "22", "6500 feet"};
  CHECK(ft::suggestion(S::NeedClearance, who) ==
        "Annecy Ground, November Romeo Charlie, request IFR clearance to "
        "Samedan.");
  CHECK(ft::suggestion(S::Taxi, who) ==
        "Annecy Ground, November Romeo Charlie, holding point runway 22, ready "
        "for departure.");
  CHECK(ft::suggestion(S::NewFrequency, who) ==
        "Annecy Ground, November Romeo Charlie, 6500 feet.");
  CHECK(ft::suggestion(S::Landed, who) ==
        "November Romeo Charlie, runway 22 vacated.");
  CHECK(ft::suggestion(S::None, who).empty());
  CHECK(ft::suggestion(S::Taxi, ft::Speaker{}).empty()); // no callsign yet
  CHECK(ft::suggestion(S::NeedClearance, {"A", kCs, "", "", ""}).empty());
}

TEST_CASE("flight_text: two sectors with the same name", "[flight_text]") {
  // LFLP->LSZS 2027-01-01: Swiss Radar 124.225, then Swiss Radar 128.050.
  const std::string swiss = "Swiss Radar";
  ft::ContactLatch latch;
  auto c = ft::contact(latch, "Geneva Approach", swiss, 124.225f, 119.530f);
  CHECK(c.transfer);
  c = ft::contact(latch, swiss, "", 124.225f, 124.225f);
  CHECK(c.mhz == 124.225f);
  // The transfer is shown although the name does not change.
  c = ft::contact(latch, swiss, swiss, 128.050f, 124.225f);
  CHECK(c.transfer);
  CHECK(c.mhz == 124.225f);
  // Tuned, not called yet: no reproach.
  c = ft::contact(latch, swiss, swiss, 128.050f, 128.050f);
  CHECK_FALSE(c.transfer);
  CHECK(c.tuned);
  CHECK(c.mhz == 128.050f);
  // Called: the controller is on the new frequency, and stays on it when the
  // pilot turns the knob away.
  c = ft::contact(latch, swiss, "", 128.050f, 128.050f);
  CHECK(c.mhz == 128.050f);
  c = ft::contact(latch, swiss, "", 128.050f, 121.500f);
  CHECK(c.mhz == 128.050f);
  CHECK_FALSE(c.transfer);
  // A controller reached without a handoff is on the frequency in use.
  c = ft::contact(latch, "Samedan Information", "", 128.050f, 135.325f);
  CHECK(c.mhz == 135.325f);
}

TEST_CASE("flight_text: initial climb and QNH of the clearance", "[flight_text]") {
  const std::string said =
      "Foxtrot Charlie Papa Oscar Tango, Annecy Ground, cleared to Samedan as "
      "filed via VENAT 2 Alpha, initial climb to 6500 feet, squawk 1354, QNH 1004.";
  CHECK(ft::spoken_initial_climb_ft(said) == 6500);
  CHECK(ft::spoken_qnh(said) == "1004");
  CHECK(ft::spoken_initial_climb_ft("initial climb to FL070, squawk 1354") == 7000);
  CHECK(ft::spoken_initial_climb_ft("initial climb to flight level 100") == 10000);
  CHECK(ft::spoken_initial_climb_ft("climb flight level 130") == 0);
  CHECK(ft::spoken_qnh("descend flight level 160").empty());
}
