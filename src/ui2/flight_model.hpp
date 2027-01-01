/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#ifndef UI2_FLIGHT_MODEL_HPP
#define UI2_FLIGHT_MODEL_HPP

#include <string>
#include <vector>

// What the Flight view shows, as text ready to display. No SDK, no engine type:
// the view cannot tell where a value comes from, and the off-screen checker can
// fill it by hand. [C. P. Potter]
namespace atc_ui2 {

struct Chip {
  std::string label;
  bool done = false;

  template <class F> static void each(F f) {
    f("label", &Chip::label);
    f("done", &Chip::done);
  }
  bool operator==(const Chip &o) const {
    return label == o.label && done == o.done;
  }
};

struct FlightModel {
  // Problem or missing step, at the top. notice_act: "" = no button.
  std::string notice, notice_text, notice_button, notice_act;
  bool notice_bad = false;

  // Who we talk to
  bool talking = false;
  std::string controller, frequency;
  std::string status, status_tone; // "On air" / "bad"
  bool wrong_frequency = false;
  bool corrected = false; // frequency from the plugin's files, not the AIRAC
  std::string zone, zone_limits;
  bool zone_foreign = false; // worked by someone else
  std::string com, active, standby;

  // Transfer in progress
  bool transfer = false, transfer_set = false;
  bool next_corrected = false;
  std::string next_controller, next_frequency;

  // Last instruction and what is still to be read back
  std::string instruction;
  bool to_read_back = false, read_back = false;
  std::vector<Chip> items;
  std::string say;
  std::string suggestion; // what may be said when nothing is awaited

  // In force
  std::string level, route, speed, squawk;
  std::string level_name; // "Level", or the QNH the altitude goes with
  bool level_new = false;
  std::string heading; // assigned by ATC; takes the place of the fix
  std::string fix, fix_limit, fix_distance;

  bool compact = false;
  std::string tab = "flight"; // "flight", "freq", "radio", "plan", "settings", "about"
  std::string version;

  template <class F> static void each(F f) {
    using M = FlightModel;
    f("notice", &M::notice);
    f("notice_text", &M::notice_text);
    f("notice_button", &M::notice_button);
    f("notice_act", &M::notice_act);
    f("notice_bad", &M::notice_bad);
    f("talking", &M::talking);
    f("controller", &M::controller);
    f("frequency", &M::frequency);
    f("status", &M::status);
    f("status_tone", &M::status_tone);
    f("wrong_frequency", &M::wrong_frequency);
    f("corrected", &M::corrected);
    f("zone", &M::zone);
    f("zone_limits", &M::zone_limits);
    f("zone_foreign", &M::zone_foreign);
    f("com", &M::com);
    f("active", &M::active);
    f("standby", &M::standby);
    f("transfer", &M::transfer);
    f("transfer_set", &M::transfer_set);
    f("next_controller", &M::next_controller);
    f("next_frequency", &M::next_frequency);
    f("next_corrected", &M::next_corrected);
    f("instruction", &M::instruction);
    f("to_read_back", &M::to_read_back);
    f("read_back", &M::read_back);
    f("items", &M::items);
    f("say", &M::say);
    f("suggestion", &M::suggestion);
    f("level", &M::level);
    f("level_name", &M::level_name);
    f("route", &M::route);
    f("speed", &M::speed);
    f("squawk", &M::squawk);
    f("level_new", &M::level_new);
    f("heading", &M::heading);
    f("fix", &M::fix);
    f("fix_limit", &M::fix_limit);
    f("fix_distance", &M::fix_distance);
    f("compact", &M::compact);
    f("tab", &M::tab);
    f("version", &M::version);
  }
  bool operator==(const FlightModel &o) const {
    bool same = true;
    each([&](const char *, auto member) {
      same = same && this->*member == o.*member;
    });
    return same;
  }
};

} // namespace atc_ui2

#endif // UI2_FLIGHT_MODEL_HPP
