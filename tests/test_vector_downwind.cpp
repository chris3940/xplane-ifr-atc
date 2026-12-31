/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "atc/engine.hpp"

#include <catch2/catch_amalgamated.hpp>

// THE DOWNWIND PAID TWICE FOR THE SAME MILES.
//
// LFQA, 2026-09-19, real flight. The aircraft was handed to the vectoring
// pattern 16.9 NM off the final approach track at 7760 ft, with a 2700 ft
// platform to reach. The whole descent was charged to the downwind alone --
// 21.1 NM -- although the base leg and the 30 degree intercept that follow it
// already offer 21.7 NM of descending track. The leg therefore ran on, the base
// turn fired 27.9 NM from the FAF, and the aircraft flew a thirty-mile final at
// the platform, eight thousand feet below the glide path. The user's words:
// "une ouverture beaucoup trop grande pour le 1er vecteur alors qu'il me
// semblait on visait 5NM plus ou moins du FAF". [C. P. Potter]
TEST_CASE("the downwind is sized on what it alone must buy", "[vector][downwind]") {
  SECTION("LFQA: the pattern that follows already covers the descent") {
    engine::VecDownwindSizing d{};
    const double need = engine::vec_downwind_need_nm(16.9, 7760.0, 2700, &d);

    // The whole descent, as it was measured before the fix.
    REQUIRE(d.descent_nm == Catch::Approx(21.1).margin(0.2));
    // The base leg plus the intercept run -- descending miles, every one.
    REQUIRE(d.credit_nm == Catch::Approx(21.7).margin(0.2));
    // So the downwind itself owes the descent nothing.
    REQUIRE(d.descent_after_credit_nm == 0.0);
    // ... and is sized on the intercept geometry alone.
    REQUIRE(need == Catch::Approx(d.lateral_nm).margin(0.01));
    REQUIRE(need == Catch::Approx(13.7).margin(0.3));
    // The defect: the old sizing demanded 21.1 NM here and turned base at 27.9.
    REQUIRE(need < 15.0);
  }

  SECTION("a genuinely high aircraft still extends the leg") {
    // Small offset, so the pattern that follows buys almost nothing, and
    // 9300 ft to lose. The leg must still run -- up to its cap.
    engine::VecDownwindSizing d{};
    const double need = engine::vec_downwind_need_nm(2.5, 12000.0, 2700, &d);
    REQUIRE(d.descent_after_credit_nm > d.lateral_nm);
    REQUIRE(need > d.lateral_nm);
    REQUIRE(need == Catch::Approx(d.cap_nm).margin(0.01)); // the cap, not a runaway
  }

  SECTION("an aircraft already at the platform flies the lateral requirement") {
    engine::VecDownwindSizing d{};
    const double need = engine::vec_downwind_need_nm(8.0, 2700.0, 2700, &d);
    REQUIRE(d.descent_nm == 0.0);
    REQUIRE(need == Catch::Approx(d.lateral_nm).margin(0.01));
  }

  SECTION("no platform published -- geometry decides alone") {
    engine::VecDownwindSizing d{};
    const double need = engine::vec_downwind_need_nm(6.0, 9000.0, 0, &d);
    REQUIRE(d.descent_nm == 0.0);
    REQUIRE(need == Catch::Approx(d.lateral_nm).margin(0.01));
  }
}

// A FIRST VECTOR ON THE RECIPROCAL OF THE FINAL APPROACH COURSE.
//
// LFQA, 2026-09-21. The aircraft reached the terminal area 28.7 NM off the
// final approach track with 10.1 NM still to run along it, at 11872 ft with a
// 2700 ft platform. It was turned onto 265 -- the exact reciprocal of the 065
// it was going to land on -- then given two more vectors, then told to resume
// own navigation. The user: "proposer un 1er vecteur presque // a l'approche
// n'a aucun sens", and "le vectoring n'a pas vraiment de vent arriere, base ...
// en gros on t'emmene quelques NM avant le FAF".
//
// So there is one closing heading, and it is the bearing to the point the
// intercept starts from. [C. P. Potter]
TEST_CASE("one heading to the intercept entry point", "[vector][shape]") {
  using engine::VecShape;
  using engine::vec_closing_rel_deg;
  using engine::vec_entry_s_nm;
  using engine::vec_shape_for;

  SECTION("LFQA: one closing vector, 59 degrees of turn, not 98") {
    const double s = 10.1, y = 28.7, alt = 11872.0;
    const int platform = 2700;
    REQUIRE(vec_shape_for(s, y, alt, platform) == VecShape::Closing);

    // The entry point moves out to swallow the 9172 ft of descent: the closing
    // leg plus the intercept then measure exactly the 2.5 degree requirement.
    const double s_need = vec_entry_s_nm(s, y, alt, platform);
    REQUIRE(s_need == Catch::Approx(22.7).margin(0.3));

    const double rel = vec_closing_rel_deg(s, y, s_need);
    REQUIRE(rel == Catch::Approx(117.8).margin(1.0));
    // Final approach course 065 and the aircraft to the right of it -> turn
    // left: 065 - 118 = 307.
    const double hdg = std::fmod(65.0 - rel + 360.0, 360.0);
    REQUIRE(hdg == Catch::Approx(307.0).margin(1.0));
    // and it is nowhere near the reciprocal it used to be given.
    REQUIRE(std::fabs(hdg - 265.0) > 30.0);
  }

  SECTION("the entry point only moves out when the descent needs it") {
    // Same geometry, already at the platform: the entry point stays at the
    // nominal 13.3 NM and the heading is far less aft.
    const double s_need = vec_entry_s_nm(10.1, 28.7, 2700.0, 2700);
    REQUIRE(s_need == Catch::Approx(13.3).margin(0.2));
    REQUIRE(vec_closing_rel_deg(10.1, 28.7, s_need) < 100.0);
  }

  SECTION("converging when there is room, aft of the point when there is not") {
    // ds > 0: the closing heading converges toward the FAF.
    REQUIRE(vec_closing_rel_deg(30.0, 20.0, 13.3) < 90.0);
    // ds = 0: perpendicular, the old right angle, as one case among many.
    REQUIRE(vec_closing_rel_deg(13.3, 20.0, 13.3) == Catch::Approx(90.0).margin(0.1));
    // ds < 0: aft of the entry point -- buying axis distance with no extra leg.
    REQUIRE(vec_closing_rel_deg(8.0, 20.0, 13.3) > 90.0);
  }

  SECTION("a STAR-aligned arrival is still turned straight onto the course") {
    // LOWI, measured when the vectoring arms: nothing to set up.
    REQUIRE(vec_shape_for(28.4, 11.9, 12000.0, 7000) == VecShape::Intercept);
  }

  SECTION("the extension survives as the declared exception") {
    // LSGG BELU3R: 1.5 NM of offset left to close but 5 NM short of the entry
    // point, so the closing heading would be 163 degrees -- the reciprocal with
    // a squint on it. That is an extension and has to be given as one.
    REQUIRE(vec_shape_for(8.3, -6.3, 7000.0, 7000) == VecShape::Extend);
  }

  SECTION("already on the axis -- step off it first") {
    REQUIRE(vec_shape_for(25.0, 0.5, 4000.0, 2700) == VecShape::Displace);
    REQUIRE(vec_shape_for(25.0, -1.9, 4000.0, 2700) == VecShape::Displace);
  }

  SECTION("a closing heading is never chosen past the reciprocal") {
    for (double y = 2.0; y <= 40.0; y += 0.5)
      for (double si = -10.0; si <= 60.0; si += 0.5)
        if (vec_shape_for(si, y, 4000.0, 2700) == VecShape::Closing)
          REQUIRE(vec_closing_rel_deg(si, y, vec_entry_s_nm(si, y, 4000.0, 2700)) <=
                  135.0);
  }
}

