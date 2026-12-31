/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#ifndef UI2_FLIGHT_DATA_HPP
#define UI2_FLIGHT_DATA_HPP

#include "ui2/flight_model.hpp"

// Plugin-only. Reads the flight as it stands into the Flight view's model.
namespace atc_ui2 {

void fill_flight_model(FlightModel &m, bool french);
void set_transfer_standby(); // the "Set standby" button

} // namespace atc_ui2

#endif // UI2_FLIGHT_DATA_HPP
