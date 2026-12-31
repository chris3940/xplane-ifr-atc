/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#ifndef UI2_ATC_WINDOW_HPP
#define UI2_ATC_WINDOW_HPP

// Plugin-only. The Flight view in an X-Plane floating window.
namespace atc_window {

void toggle(); // creates it the first time
void update(); // every frame
void stop();   // main thread, at plugin stop

} // namespace atc_window

#endif // UI2_ATC_WINDOW_HPP
