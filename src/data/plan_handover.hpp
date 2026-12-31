/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#ifndef DATA_PLAN_HANDOVER_HPP
#define DATA_PLAN_HANDOVER_HPP

#include <string>

// WHEN MAY A FLIGHT PLAN IMPORTED BY ANOTHER PLUGIN BECOME OURS?
//
// OpenTBM keeps SimBrief's answer in Output/. On 2026-12-30 it had imported the
// plan long before the first call to Annecy Ground, and ATC knew nothing of it.
// The file also outlives the flight, and an old plan taken in silence is worse
// than none: hence three answers, not two. Pure decision, no I/O.
// [C. P. Potter]
namespace plan_handover {

enum class Action {
  None,  // nothing useful in it
  Adopt, // take it, say so
  Offer, // show it, let the pilot decide
};

struct Situation {
  std::string plan_origin, plan_destination; // the file's
  bool written_this_session = false;         // since X-Plane started
  bool dismissed = false;                    // the pilot cleared this very plan
  std::string departure_field; // where the flight starts (or started)

  bool have_plan = false; // ours, now
  std::string our_origin, our_destination;
  bool newer_than_ours = false;
  bool clearance_given = false;
};

Action decide(const Situation &s);

// SimBrief pilot ID out of OpenTBM.prf ("simbrief 1234567"). 0 when absent or
// when a user name was typed instead of a number.
int pilot_id_from_prefs(const std::string &prefs_text);

// The registration OpenTBM paints, out of its "opentbm/registration/glyph"
// dataref: 16 codes, the right side (first letter first) in the last eight.
// 0 = blank, else 1 + index in A-Z, 0-9, hyphen. "" when none is typed.
constexpr int kGlyphs = 16;
std::string registration_from_glyphs(const float (&codes)[kGlyphs]);

} // namespace plan_handover

#endif // DATA_PLAN_HANDOVER_HPP
