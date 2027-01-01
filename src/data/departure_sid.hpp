/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

// The runway and the SID the aircraft departs with. SDK-free, so that the
// replays run the same code as the plugin. [C. P. Potter]
#pragma once

#include "core/xplane_context.hpp"
#include "data/cifp_reader.hpp"

#include <string>

namespace departure_sid {

// Call while on the ground at the departure field. Once ATC has given a runway
// it is that one, whatever the wind does next; before that, the wind runway.
// LFLP 2027-01-01: cleared for take-off on 22, the wind runway turned to 04
// during the roll, 04 has no SID, and the FL130 minimum of VENA2A was lost.
void latch_runway(xplane_context::XPlaneContext &ctx,
                  const std::string &assigned_runway);

// The latched runway, or the wind runway when nothing is latched.
const std::string &runway(const xplane_context::XPlaneContext &ctx);

// Fills ifr_cifp_sid, its minima and its last fix from the CIFP.
void resolve(xplane_context::XPlaneContext &ctx);

// Altitude of the departure clearance when no chart value is known: the CIFP
// initial altitude of the runway, never below a minimum the assigned SID
// publishes under the transition altitude. feet = 0 when nothing is published.
cifp_reader::CifpAlt
initial_altitude(const xplane_context::XPlaneContext &ctx,
                 const std::string &icao, const std::string &runway);

} // namespace departure_sid
