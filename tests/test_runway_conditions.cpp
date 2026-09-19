// SPDX-License-Identifier: GPL-3.0-or-later
// Runway selection under published conditions. Copyright (C) 2026 Christopher P. Potter.

// A RUNWAY IS NOT CHOSEN BY WIND ALONE.
//
// Annecy publishes no SID for runway 04. A 04 departure is an IFR departure
// with a visual segment, allowed only in daylight with 5000 m visibility and a
// 1500 ft ceiling; the pilot is responsible for obstacle clearance until SOCOF
// at or above 4000 ft, then complies with the allocated RWY 22 SID. Until these
// conditions were expressible the engine picked 04 on the wind alone -- at
// night, under an 800 ft ceiling, whatever the chart says.

#include "data/airport_overrides.hpp"
#include "core/xplane_context.hpp"

#include <catch2/catch_amalgamated.hpp>

#include <cmath>
#include <string>

TEST_CASE("a conditioned runway row is refused when its minima are not met",
          "[runway][overrides]") {
  airport_overrides::init("Resources/airport+.json");

  // RUNWAY 22 IS THE DEFAULT: it is the one with a SID, and it keeps the
  // departure while its tailwind stays inside the limit. Runway 04 is the
  // exception, not the preference -- a 3 kt tailwind on 04 while 22 had a 3 kt
  // headwind is what sent an aircraft off the wrong runway on 2026-09-16.
  REQUIRE(airport_overrides::departure_runway("LFLP", 221.0f, 3.0f, 10000.0f,
                                              99999.0f, true) == "22");
  // Even at the tailwind limit, 22 keeps it.
  REQUIRE(airport_overrides::departure_runway("LFLP", 50.0f, 7.0f, 10000.0f,
                                              99999.0f, true) == "22");

  // CALM WIND -> 22. With no wind there is no tailwind, so the first row
  // matches and the SID runway keeps the departure. This is the case the user
  // asked about directly: "par vent calme ne propose plus la 04 ?" -- no.
  REQUIRE(airport_overrides::departure_runway("LFLP", 0.0f, 0.0f, 10000.0f,
                                              99999.0f, true) == "22");
  REQUIRE(airport_overrides::departure_runway("LFLP", 180.0f, 2.0f, 10000.0f,
                                              99999.0f, true) == "22");
  // ... while the ARRIVAL stays 04, as the original configuration paired them:
  // land towards the lake, depart away from it. Two separate rows now, same
  // pairing.
  REQUIRE(airport_overrides::arrival_runway("LFLP", 0.0f, 0.0f) == "04");

  // Out of limits on 22 (15 kt tailwind), in good conditions -> 04.
  const float wdir = 40.0f, wspd = 15.0f;
  REQUIRE(airport_overrides::departure_runway("LFLP", wdir, wspd, 10000.0f,
                                              99999.0f, true) == "04");

  // ... but not below the published minima, nor at night. No row then matches,
  // and the caller keeps its own wind-based pick.
  REQUIRE(airport_overrides::departure_runway("LFLP", wdir, wspd, 3000.0f,
                                              99999.0f, true).empty());
  REQUIRE(airport_overrides::departure_runway("LFLP", wdir, wspd, 10000.0f,
                                              800.0f, true).empty());
  REQUIRE(airport_overrides::departure_runway("LFLP", wdir, wspd, 10000.0f,
                                              99999.0f, false).empty());
  // A caller that passes no weather cannot verify the condition either.
  REQUIRE(airport_overrides::departure_runway("LFLP", wdir, wspd).empty());
}

TEST_CASE("daylight is computed, not assumed", "[runway][daylight]") {
  using xplane_context::is_daylight;
  // Annecy, 45.93 N 6.10 E. Midsummer (day 171) at 12:00 UTC: high sun.
  REQUIRE(is_daylight(45.93, 6.10, 171, 12.0f * 3600.0f));
  // Same day at 01:00 UTC: night.
  REQUIRE_FALSE(is_daylight(45.93, 6.10, 171, 1.0f * 3600.0f));
  // Midwinter (day 355) at 17:00 UTC is already dark at this latitude.
  REQUIRE_FALSE(is_daylight(45.93, 6.10, 355, 17.0f * 3600.0f));
  // ... and the same clock time in midsummer is not.
  REQUIRE(is_daylight(45.93, 6.10, 171, 17.0f * 3600.0f));

  // An unknown date is not a daylight claim.
  REQUIRE_FALSE(is_daylight(45.93, 6.10, -1, 12.0f * 3600.0f));
}

TEST_CASE("the visual segment is published with the runway that needs it",
          "[runway][overrides][visual]") {
  airport_overrides::init("Resources/airport+.json");

  std::string fix;
  int alt = 0, spd = 0;
  // In the conditions the chart requires.
  REQUIRE(airport_overrides::visual_departure("LFLP", "04", &fix, &alt, &spd,
                                              40.0f, 15.0f, 10000.0f, 99999.0f,
                                              true));
  REQUIRE(fix == "SOCOF");
  REQUIRE(alt == 4000);
  REQUIRE(spd == 180);

  // THE SAME CONDITIONS, OR THE TOWER APPROVES WHAT THE WEATHER FORBIDS. If the
  // engine reached runway 04 by its own wind logic in worse weather, there is
  // nothing to approve.
  REQUIRE_FALSE(airport_overrides::visual_departure(
      "LFLP", "04", &fix, &alt, &spd, 40.0f, 15.0f, 10000.0f, 99999.0f, false));
  REQUIRE_FALSE(airport_overrides::visual_departure(
      "LFLP", "04", &fix, &alt, &spd, 40.0f, 15.0f, 3000.0f, 99999.0f, true));

  // Runway 22 has a SID -- nothing visual about it.
  REQUIRE_FALSE(airport_overrides::visual_departure(
      "LFLP", "22", &fix, &alt, &spd, 40.0f, 15.0f, 10000.0f, 99999.0f, true));

  // An airport with no such row says no.
  REQUIRE_FALSE(airport_overrides::visual_departure(
      "LFMN", "04R", &fix, &alt, &spd, 40.0f, 15.0f, 10000.0f, 99999.0f, true));
}
