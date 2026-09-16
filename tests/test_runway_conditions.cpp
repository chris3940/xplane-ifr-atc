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

  // Wind from 050: runway 04 has the headwind, 22 a 7 kt tailwind.
  const float wdir = 50.0f, wspd = 7.0f;

  // Daylight, 10 km, no ceiling -> the 04 row matches.
  REQUIRE(airport_overrides::departure_runway("LFLP", wdir, wspd, 10000.0f,
                                              99999.0f, true) == "04");

  // Visibility below the published 5000 m -> falls back to the SID runway.
  REQUIRE(airport_overrides::departure_runway("LFLP", wdir, wspd, 3000.0f,
                                              99999.0f, true) == "22");

  // Ceiling below 1500 ft -> same.
  REQUIRE(airport_overrides::departure_runway("LFLP", wdir, wspd, 10000.0f,
                                              800.0f, true) == "22");

  // Night -> same, whatever the weather.
  REQUIRE(airport_overrides::departure_runway("LFLP", wdir, wspd, 10000.0f,
                                              99999.0f, false) == "22");

  // A caller that passes no weather cannot verify the condition, so it is not
  // met and the unconditioned row wins. Existing callers keep their behaviour.
  REQUIRE(airport_overrides::departure_runway("LFLP", wdir, wspd) == "22");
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
  REQUIRE(airport_overrides::visual_departure("LFLP", "04", &fix, &alt, &spd));
  REQUIRE(fix == "SOCOF");
  REQUIRE(alt == 4000);
  REQUIRE(spd == 180);

  // Runway 22 has a SID -- nothing visual about it.
  REQUIRE_FALSE(
      airport_overrides::visual_departure("LFLP", "22", &fix, &alt, &spd));

  // An airport with no such row says no.
  REQUIRE_FALSE(
      airport_overrides::visual_departure("LFMN", "04R", &fix, &alt, &spd));
}
