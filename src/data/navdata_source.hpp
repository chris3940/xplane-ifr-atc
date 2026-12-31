/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#ifndef DATA_NAVDATA_SOURCE_HPP
#define DATA_NAVDATA_SOURCE_HPP

#include <string>

// WHICH NAVIGATION DATA DO WE READ? ONE ANSWER, ONE PLACE.
//
// X-Plane 12 ships a full worldwide set under "Resources/default data" and lets
// "Custom Data" replace it. The plugin only ever looked in Custom Data, so
// without an updated set installed it had no SID, STAR or approach at all.
//
// Procedures, fixes, navaids and holds reference one another and must come from
// ONE set: Custom Data when it is complete, X-Plane's own otherwise, never a
// mix. Airspace, safety altitudes and atc.dat reference nothing in that set, so
// each falls back on its own. SDK-free. [C. P. Potter]
namespace navdata_source {

struct Sources {
  std::string cifp_dir; // earth_fix/nav/hold.dat are read from its parent
  std::string msa_file;
  std::string mora_file;
  std::string airspace_file;
  std::string atc_file;
  bool from_xplane = false; // procedures come from X-Plane's own set
  std::string cycle;        // "2605", empty when the file does not say
};

// `system_path` is the X-Plane root, with a trailing separator.
// `force_xplane` ignores Custom Data altogether.
Sources resolve(const std::string &system_path, bool force_xplane);

// Resolve and remember, once at startup. current() is empty before that.
void init(const std::string &system_path, bool force_xplane);
const Sources &current();

// Last day an AIRAC cycle is in force, "2026-06-10" for "2605". Empty when the
// text is not a cycle. ISO dates compare as strings.
std::string cycle_last_day(const std::string &cycle);

} // namespace navdata_source

#endif // DATA_NAVDATA_SOURCE_HPP
