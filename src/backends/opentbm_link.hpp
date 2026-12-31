/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#ifndef BACKENDS_OPENTBM_LINK_HPP
#define BACKENDS_OPENTBM_LINK_HPP

#include <string>

// Plugin-only. Watches the SimBrief answer OpenTBM leaves in Output/ and hands
// it to our own parser. See data/plan_handover.hpp for when. [C. P. Potter]
namespace opentbm_link {

void init(const std::string &system_path);
void update(); // main thread, every ~2 s
void stop();   // joins the reader

struct Offer {
  std::string origin, destination; // empty = nothing to offer
};
Offer offer();
void accept();  // the pilot takes the offered plan
void dismiss(); // the pilot cleared the plan: do not take it back by itself

// The registration painted by OpenTBM now, "" when it is not loaded or when
// none was typed there.
std::string registration();

// "LFLP - LSZS" while the plan in use came from OpenTBM, else "".
std::string in_use();

} // namespace opentbm_link

#endif // BACKENDS_OPENTBM_LINK_HPP
