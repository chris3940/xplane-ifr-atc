/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#include "data/departure_sid.hpp"

#include "data/cifp_reader.hpp"

#include <algorithm>

namespace departure_sid {

void latch_runway(xplane_context::XPlaneContext &ctx,
                  const std::string &assigned_runway) {
  // An assigned runway left over from another field is not one of ours.
  const bool ours =
      !assigned_runway.empty() &&
      (ctx.runways.empty() ||
       std::any_of(ctx.runways.begin(), ctx.runways.end(),
                   [&](const xplane_context::RunwayInfo &r) {
                     return r.end1.number == assigned_runway ||
                            r.end2.number == assigned_runway;
                   }));
  const std::string &rwy = ours ? assigned_runway : ctx.active_runway;
  if (!rwy.empty())
    ctx.ifr_departure_runway = rwy;
}

const std::string &runway(const xplane_context::XPlaneContext &ctx) {
  return ctx.ifr_departure_runway.empty() ? ctx.active_runway
                                          : ctx.ifr_departure_runway;
}

void resolve(xplane_context::XPlaneContext &ctx) {
  const std::string &dep_icao = ctx.ifr_departure_icao.empty()
                                    ? ctx.nearest_airport_id
                                    : ctx.ifr_departure_icao;
  const std::string &dep_rwy = runway(ctx);
  if (!ctx.cifp_dir.empty() && !dep_icao.empty() && !dep_rwy.empty()) {
    // SID resolution — three-step search when FPL first fix is known:
    // 1. Exact last-fix match on active runway (fastest, most precise).
    // 2. Exact last-fix match on ANY runway — handles airports like LFLP
    //    where CIFP publishes SIDs only for one runway end (RW22) even when
    //    the wind-based active runway is the opposite end (RW04).
    // 3. Prefix match: first 3 chars of fpl_first_fix against SID names —
    //    implements the ICAO SID naming convention (e.g. "LTP" → "LTP2A")
    //    and handles SimBrief routes where the first token after the SID is
    //    a downstream fix rather than the SID exit fix itself.
    // Fallback: alphabetically first SID for the active runway.
    // Resolved afresh: a leftover from the previous field was read out at Annecy
    // as "PELA 1 Victor", a Samedan SID.
    ctx.ifr_cifp_sid.clear();
    if (!ctx.ifr_fpl_first_fix.empty()) {
      ctx.ifr_cifp_sid = cifp_reader::sid_name_for_last_fix(
          ctx.cifp_dir, dep_icao, dep_rwy,
          ctx.ifr_fpl_first_fix);
      if (ctx.ifr_cifp_sid.empty())
        ctx.ifr_cifp_sid = cifp_reader::sid_name_for_last_fix(
            ctx.cifp_dir, dep_icao, /*any runway*/ "",
            ctx.ifr_fpl_first_fix);
      if (ctx.ifr_cifp_sid.empty() && ctx.ifr_fpl_first_fix.size() >= 3)
        ctx.ifr_cifp_sid = cifp_reader::sid_name_for_fix_prefix(
            ctx.cifp_dir, dep_icao,
            ctx.ifr_fpl_first_fix.substr(0, 3));
    }
    if (ctx.ifr_cifp_sid.empty())
      ctx.ifr_cifp_sid = cifp_reader::sid_name_for_runway(
          ctx.cifp_dir, dep_icao, dep_rwy);
    auto bind = cifp_reader::sid_binding_altitude(
        ctx.cifp_dir, dep_icao, dep_rwy,
        ctx.ifr_cifp_sid);
    ctx.ifr_sid_min_alt_ft = bind.alt.feet;
    ctx.ifr_sid_min_is_fl = bind.alt.is_fl;
    ctx.ifr_sid_min_waypoint = bind.waypoint;
    ctx.ifr_sid_floor_alt_ft = bind.floor_alt.feet;
    ctx.ifr_sid_floor_waypoint = bind.floor_waypoint;
    ctx.ifr_sid_last_fix = cifp_reader::sid_last_fix(
        ctx.cifp_dir, dep_icao, ctx.ifr_cifp_sid);
  } else {
    ctx.ifr_cifp_sid.clear();
    ctx.ifr_sid_min_alt_ft = 0;
    ctx.ifr_sid_min_is_fl = false;
    ctx.ifr_sid_min_waypoint.clear();
    ctx.ifr_sid_floor_alt_ft = 0;
    ctx.ifr_sid_floor_waypoint.clear();
    ctx.ifr_sid_last_fix.clear();
  }
}

} // namespace departure_sid
