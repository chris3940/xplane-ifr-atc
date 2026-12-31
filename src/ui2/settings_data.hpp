/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#ifndef UI2_SETTINGS_DATA_HPP
#define UI2_SETTINGS_DATA_HPP

#include "ui2/settings_model.hpp"

#include <string>

// Plugin-only. The Settings tab's reads and writes. Every write goes through the
// same functions as the former window, so both always agree.
namespace atc_ui2 {

void fill_settings_model(SettingsModel &m, bool french);
// A button of the tab. False when the name is not one of its own.
bool settings_action(const std::string &action, const std::string &arg,
                     bool french);
// Runs the microphone test. Every frame, main thread.
void settings_tick(double wall_secs);
// A text field was left or validated.
void settings_commit(const std::string &field, const std::string &value,
                     bool enter);

} // namespace atc_ui2

#endif // UI2_SETTINGS_DATA_HPP
