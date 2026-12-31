/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#ifndef UI2_SETTINGS_MODEL_HPP
#define UI2_SETTINGS_MODEL_HPP

#include <string>
#include <vector>

// The Settings tab, as text and switches ready to display. Same rules as
// flight_model.hpp. Names start with "s_": both models share one RmlUi data
// model. [C. P. Potter]
namespace atc_ui2 {

struct Option {
  std::string id, label, note;
  bool on = false;
  bool off = false; // cannot be used now

  template <class F> static void each(F f) {
    f("id", &Option::id);
    f("label", &Option::label);
    f("note", &Option::note);
    f("on", &Option::on);
    f("off", &Option::off);
  }
  bool operator==(const Option &o) const {
    return id == o.id && label == o.label && note == o.note && on == o.on &&
           off == o.off;
  }
};

struct SettingsModel {
  // Voice (Mistral)
  bool key_saved = false, key_confirm = false;
  std::string key_note;

  // Navigation data
  std::string nav, nav_state;
  bool nav_ok = false;
  std::vector<Option> nav_rows; // note = found / missing

  // Aircraft and radio
  std::string callsign; // text field "s_callsign"
  std::string callsign_spoken;
  bool callsign_opentbm = false;
  bool com2 = false;
  std::string volume = "0%"; // also the bar's width

  std::vector<Option> atc, advanced, engines, models, profiles;
  std::vector<Option> voices; // id = role, label = role, note = voice
  bool open = false; // Advanced unfolded
  bool unsupported = false;
  std::string test_note; // microphone and speaker test

  template <class F> static void each(F f) {
    using M = SettingsModel;
    f("s_key_saved", &M::key_saved);
    f("s_key_confirm", &M::key_confirm);
    f("s_key_note", &M::key_note);
    f("s_nav", &M::nav);
    f("s_nav_state", &M::nav_state);
    f("s_nav_ok", &M::nav_ok);
    f("s_nav_rows", &M::nav_rows);
    f("s_callsign", &M::callsign);
    f("s_callsign_spoken", &M::callsign_spoken);
    f("s_callsign_opentbm", &M::callsign_opentbm);
    f("s_com2", &M::com2);
    f("s_volume", &M::volume);
    f("s_atc", &M::atc);
    f("s_advanced", &M::advanced);
    f("s_engines", &M::engines);
    f("s_models", &M::models);
    f("s_profiles", &M::profiles);
    f("s_voices", &M::voices);
    f("s_open", &M::open);
    f("s_unsupported", &M::unsupported);
    f("s_test_note", &M::test_note);
  }
  bool operator==(const SettingsModel &o) const {
    bool same = true;
    each([&](const char *, auto member) {
      same = same && this->*member == o.*member;
    });
    return same;
  }
};

} // namespace atc_ui2

#endif // UI2_SETTINGS_MODEL_HPP
