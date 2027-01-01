/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#include "data/plan_handover.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>

namespace plan_handover {

Action decide(const Situation &s) {
  if (s.plan_origin.empty() || s.plan_destination.empty())
    return Action::None;
  const bool from_here = s.plan_origin == s.departure_field;

  if (s.have_plan) {
    if (!s.written_this_session || !s.newer_than_ours)
      return Action::None;
    const bool same_flight = s.plan_origin == s.our_origin &&
                             s.plan_destination == s.our_destination;
    // Never swap the route under a clearance.
    if (s.clearance_given)
      return same_flight ? Action::None : Action::Offer;
    return from_here && !s.dismissed ? Action::Adopt : Action::Offer;
  }

  if (!s.written_this_session)
    return from_here ? Action::Offer : Action::None;
  return from_here && !s.dismissed ? Action::Adopt : Action::Offer;
}

std::string registration_from_glyphs(const float (&codes)[kGlyphs]) {
  static const std::string kAlphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
  std::string out;
  for (int i = kGlyphs / 2; i < kGlyphs; ++i) {
    const int code = static_cast<int>(std::lround(codes[i]));
    if (code < 1 || code > static_cast<int>(kAlphabet.size()))
      break;
    out += kAlphabet[static_cast<std::size_t>(code - 1)];
  }
  return out;
}

int pilot_id_from_prefs(const std::string &prefs_text) {
  std::istringstream in(prefs_text);
  std::string key, value;
  while (in >> key >> value) {
    if (key != "simbrief")
      continue;
    const bool digits =
        value.size() <= 9 &&
        std::all_of(value.begin(), value.end(), [](unsigned char c) {
          return std::isdigit(c) != 0;
        });
    return digits ? std::stoi(value) : 0;
  }
  return 0;
}

} // namespace plan_handover
