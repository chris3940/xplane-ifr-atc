/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#ifndef UI2_RADIO_MODEL_HPP
#define UI2_RADIO_MODEL_HPP

#include <string>
#include <vector>

// The Frequencies and Radio tabs, as text ready to display. Same rules as
// flight_model.hpp; names start with "r_". [C. P. Potter]
namespace atc_ui2 {

struct Freq {
  std::string khz, label, mhz;
  bool active = false, standby = false;
  bool corrected = false; // from the plugin's files, not from the AIRAC

  template <class F> static void each(F f) {
    f("khz", &Freq::khz);
    f("label", &Freq::label);
    f("mhz", &Freq::mhz);
    f("active", &Freq::active);
    f("standby", &Freq::standby);
    f("corrected", &Freq::corrected);
  }
  bool operator==(const Freq &o) const {
    return khz == o.khz && label == o.label && mhz == o.mhz &&
           active == o.active && standby == o.standby &&
           corrected == o.corrected;
  }
};

struct Line {
  std::string label, time, text;
  std::string tone; // "me", "atc", "note"

  template <class F> static void each(F f) {
    f("label", &Line::label);
    f("time", &Line::time);
    f("text", &Line::text);
    f("tone", &Line::tone);
  }
  bool operator==(const Line &o) const {
    return label == o.label && time == o.time && text == o.text &&
           tone == o.tone;
  }
};

struct RadioModel {
  // Frequencies
  bool powered = true;
  bool nobody = false;  // "here" is empty
  bool no_zone = false; // "zones" is empty
  bool corrected = false; // at least one corrected frequency is listed
  std::vector<Freq> here, field, destination;
  std::string field_name, destination_name;
  std::vector<Line> zones; // label = name, text = limits, tone "atc" = ours

  // Radio
  std::vector<Line> lines; // newest first
  bool empty = true;
  bool typing = false; // write instead of speaking
  std::string text;    // text field "r_text"

  template <class F> static void each(F f) {
    using M = RadioModel;
    f("r_powered", &M::powered);
    f("r_nobody", &M::nobody);
    f("r_no_zone", &M::no_zone);
    f("r_corrected", &M::corrected);
    f("r_here", &M::here);
    f("r_field", &M::field);
    f("r_destination", &M::destination);
    f("r_field_name", &M::field_name);
    f("r_destination_name", &M::destination_name);
    f("r_zones", &M::zones);
    f("r_lines", &M::lines);
    f("r_empty", &M::empty);
    f("r_typing", &M::typing);
    f("r_text", &M::text);
  }
  bool operator==(const RadioModel &o) const {
    bool same = true;
    each([&](const char *, auto member) {
      same = same && this->*member == o.*member;
    });
    return same;
  }
};

} // namespace atc_ui2

#endif // UI2_RADIO_MODEL_HPP
