/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#include "atc/flight_text.hpp"

#include <cctype>
#include <cmath>
#include <regex>
#include <sstream>

namespace flight_text {

namespace {

std::string lower(std::string s) {
  for (char &c : s)
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::string capitalised(std::string s) {
  if (!s.empty())
    s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
  return s;
}

// Every word of `part` belongs to the callsign (full or abbreviated).
bool is_callsign(const std::string &part, const std::string &callsign) {
  const std::string known = " " + lower(callsign) + " ";
  std::istringstream words(lower(part));
  std::string w;
  int n = 0;
  while (words >> w) {
    if (known.find(" " + w + " ") == std::string::npos)
      return false;
    ++n;
  }
  return n > 0;
}

std::string first_match(const std::string &text, const char *pattern) {
  std::smatch m;
  const std::regex re(pattern, std::regex::icase);
  return std::regex_search(text, m, re) ? m[1].str() : std::string();
}

std::string strip_stop(std::string s) {
  while (!s.empty() && (s.back() == '.' || s.back() == ' '))
    s.pop_back();
  return s;
}

} // namespace

std::string without_callsign(const std::string &spoken,
                             const std::string &callsign) {
  const auto comma = spoken.find(", ");
  if (comma == std::string::npos || callsign.empty() ||
      !is_callsign(spoken.substr(0, comma), callsign))
    return capitalised(spoken);
  return capitalised(spoken.substr(comma + 2));
}

std::string readback(const std::string &clearance,
                     const std::string &callsign) {
  std::string body = strip_stop(without_callsign(clearance, callsign));
  // What informs rather than instructs is not repeated.
  static const std::regex kInfo(
      R"(^(radar contact|roger|readback correct|identified)\s*,\s*)",
      std::regex::icase);
  body = capitalised(std::regex_replace(body, kInfo, ""));
  if (body.empty())
    return {};
  return callsign.empty() ? body + "." : body + ", " + callsign + ".";
}

std::string field_label(const std::string &field,
                        const std::string &clearance) {
  if (field == "runway") {
    const auto v = first_match(
        clearance, R"(runway (\d{1,2}(?: ?(?:left|right|center|[LRC])\b)?))");
    return v.empty() ? field : "runway " + v;
  }
  if (field == "fl") {
    const auto v = first_match(clearance, R"(flight level (\d{1,3}))");
    return v.empty() ? field : "FL" + v;
  }
  if (field == "alt") {
    const auto v = first_match(clearance, R"((\d{3,5}) feet)");
    return v.empty() ? "altitude" : v + " feet";
  }
  if (field == "freq") {
    const auto v = first_match(clearance, R"((1\d{2}\.\d{1,3}))");
    return v.empty() ? "frequency" : v;
  }
  if (field == "squawk") {
    const auto v = first_match(clearance, R"(squawk (\d{4}))");
    return v.empty() ? field : "squawk " + v;
  }
  if (field == "speed") {
    const auto v = first_match(clearance, R"((\d{2,3}) knots)");
    return v.empty() ? field : v + " knots";
  }
  return field;
}

std::string level(int altitude_ft, int transition_ft) {
  if (altitude_ft <= 0)
    return {};
  if (transition_ft > 0 && altitude_ft >= transition_ft)
    return "FL" + std::to_string(altitude_ft / 100);
  return std::to_string(altitude_ft) + " ft";
}

std::string zone_limits(int floor_ft, int ceiling_ft, int transition_ft) {
  const std::string low =
      floor_ft <= 0 ? std::string("0") : level(floor_ft, transition_ft);
  return low + " - " + level(ceiling_ft, transition_ft);
}

std::string fix_limit(int altitude_ft, bool is_flight_level, bool at_or_below,
                      bool at_or_above) {
  if (altitude_ft <= 0)
    return {};
  const std::string value = is_flight_level
                                ? "FL" + std::to_string(altitude_ft / 100)
                                : std::to_string(altitude_ft) + " ft";
  return value + (at_or_above ? " +" : at_or_below ? " -" : "");
}

std::string approach(const std::string &spoken) {
  std::istringstream words(spoken);
  std::string out, w;
  while (words >> w) {
    if (w == "approach" || w == "runway")
      continue;
    if (w == "Zulu" || w == "Yankee" || w == "X-ray" || w == "Whiskey" ||
        w == "Alpha" || w == "Bravo" || w == "Charlie")
      w = w.substr(0, 1);
    out += (out.empty() ? "" : " ") + w;
  }
  return out;
}

std::string suggestion(Stage stage, const Speaker &who) {
  if (who.callsign.empty())
    return {};
  const std::string call =
      (who.controller.empty() ? "" : who.controller + ", ") + who.callsign;
  const std::string runway =
      who.runway.empty() ? std::string() : " runway " + who.runway;
  switch (stage) {
  case Stage::NeedClearance:
    return who.destination.empty()
               ? std::string()
               : call + ", request IFR clearance to " + who.destination + ".";
  case Stage::Cleared:
    return call + ", request taxi.";
  case Stage::Taxi:
    return call + ", holding point" + runway + ", ready for departure.";
  case Stage::NewFrequency:
    return call + (who.level.empty() ? "" : ", " + who.level) + ".";
  case Stage::Tower:
    return call + ", established" + runway + ".";
  case Stage::Landed:
    return who.callsign + "," + runway + " vacated.";
  case Stage::None:
    break;
  }
  return {};
}

int spoken_initial_climb_ft(const std::string &clearance) {
  static const std::regex re(
      "initial climb to (?:(\\d{3,5}) feet|(?:FL|flight level ) ?(\\d{2,3}))",
      std::regex::icase);
  std::smatch m;
  if (!std::regex_search(clearance, m, re))
    return 0;
  return m[1].matched ? std::stoi(m[1].str()) : std::stoi(m[2].str()) * 100;
}

std::string spoken_qnh(const std::string &transmission) {
  static const std::regex re("QNH (\\d{3,4})\\b");
  std::smatch m;
  return std::regex_search(transmission, m, re) ? m[1].str() : std::string();
}

Contact contact(ContactLatch &latch, const std::string &controller,
                const std::string &next, float pending, float active) {
  const auto same = [](float a, float b) { return std::fabs(a - b) < 0.006f; };
  const bool open = pending >= 100.0f && !next.empty();
  const float reached = open || pending < 100.0f ? 0.0f : pending;
  if (controller != latch.controller)
    latch.mhz = active;
  if (reached > 0.0f && !same(reached, latch.reached))
    latch.mhz = reached;
  latch.controller = controller;
  if (reached > 0.0f)
    latch.reached = reached;
  else if (!open)
    latch.reached = 0.0f;

  if (open && same(pending, active))
    return {next, pending, false, true};
  return {controller, latch.mhz, open, false};
}

std::string filed_route(const std::string &raw,
                        const std::set<std::string> &procedures) {
  std::istringstream words(raw);
  std::string out, w;
  while (words >> w)
    if (procedures.count(w) == 0)
      out += (out.empty() ? "" : " ") + w;
  return out;
}

} // namespace flight_text
