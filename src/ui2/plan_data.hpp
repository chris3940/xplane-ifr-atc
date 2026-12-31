/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#ifndef UI2_PLAN_DATA_HPP
#define UI2_PLAN_DATA_HPP

#include "ui2/plan_model.hpp"

#include <string>

// Plugin-only. Same contract as settings_data.hpp.
namespace atc_ui2 {

void fill_plan_model(PlanModel &m, bool french);
bool plan_action(const std::string &action, const std::string &arg,
                  bool french);
void plan_commit(const std::string &field, const std::string &value,
                  bool enter);

} // namespace atc_ui2

#endif // UI2_PLAN_DATA_HPP
