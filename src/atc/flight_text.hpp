/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#ifndef ATC_FLIGHT_TEXT_HPP
#define ATC_FLIGHT_TEXT_HPP

#include <set>
#include <string>

// Short forms of what ATC said and cleared, for the Flight view. Pure text,
// SDK-free. [C. P. Potter]
namespace flight_text {

// "November Romeo Charlie, climb flight level 130." -> "Climb flight level 130."
std::string without_callsign(const std::string &spoken,
                             const std::string &callsign);

// What to answer: the clearance, then the callsign.
std::string readback(const std::string &clearance, const std::string &callsign);

// A readback field ("fl", "runway", ...) with its value in this clearance:
// "FL130", "runway 22". The bare field name when the value is not found.
std::string field_label(const std::string &field, const std::string &clearance);

// "FL130" at or above the transition level, else "6500 ft". "" for 0.
std::string level(int altitude_ft, int transition_ft);

// "0 - 4000 ft", "9500 ft - FL195".
std::string zone_limits(int floor_ft, int ceiling_ft, int transition_ft);

// "13000 ft +" (at or above), "FL90 -" (at or below), "6500 ft".
std::string fix_limit(int altitude_ft, bool is_flight_level, bool at_or_below,
                      bool at_or_above);

// "RNAV Zulu approach runway 04" -> "RNAV Z 04".
std::string approach(const std::string &spoken);

// What an IFR pilot may say now, when nothing is waiting for a readback.
enum class Stage {
  None,
  NeedClearance, // on the ground, plan loaded, not cleared
  Cleared,       // cleared, not taxiing yet
  Taxi,          // taxiing or at the holding point
  NewFrequency,  // just tuned after a handoff
  Tower,         // on final, Tower not called yet
  Landed,        // on the runway after landing
};
struct Speaker {
  std::string controller, callsign, destination, runway, level;
};
// One sentence, "" when there is nothing to suggest.
std::string suggestion(Stage stage, const Speaker &who);

// The filed route without SimBrief's own procedure names.
std::string filed_route(const std::string &raw,
                        const std::set<std::string> &procedures);

} // namespace flight_text

#endif // ATC_FLIGHT_TEXT_HPP
