/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#ifndef UI2_RADIO_DATA_HPP
#define UI2_RADIO_DATA_HPP

#include "ui2/radio_model.hpp"

#include <string>

// Plugin-only. Same contract as settings_data.hpp.
namespace atc_ui2 {

void fill_frequencies(RadioModel &m, bool french);
void fill_radio_log(RadioModel &m, bool french);
bool radio_action(const std::string &action, const std::string &arg,
                  bool french);
void radio_commit(const std::string &field, const std::string &value,
                  bool enter);

} // namespace atc_ui2

#endif // UI2_RADIO_DATA_HPP
