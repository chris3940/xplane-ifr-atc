/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#include "data/departure_sid.hpp"

#include "data/airport_overrides.hpp"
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
      const auto last_choice = airport_overrides::sid_last_choice(
          dep_icao,
          ctx.aircraft_engine_kind == xplane_context::EngineKind::Jet);
      ctx.ifr_cifp_sid = cifp_reader::sid_name_for_last_fix(
          ctx.cifp_dir, dep_icao, dep_rwy, ctx.ifr_fpl_first_fix, last_choice);
      if (ctx.ifr_cifp_sid.empty())
        ctx.ifr_cifp_sid = cifp_reader::sid_name_for_last_fix(
            ctx.cifp_dir, dep_icao, /*any runway*/ "",
            ctx.ifr_fpl_first_fix, last_choice);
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

cifp_reader::CifpAlt
initial_altitude(const xplane_context::XPlaneContext &ctx,
                 const std::string &icao, const std::string &rwy) {
  auto init = cifp_reader::initial_altitude(ctx.cifp_dir, icao, rwy);
  if (init.feet <= 0 || init.is_fl || ctx.ifr_cifp_sid.empty())
    return init;
  // Turin 36: the first figure is 2000 ft, the height of the first turn, while
  // KUKE1Z and TOP1A both require 6000 ft further on. Flight levels are left to
  // the next clearances; a ceiling stops the climb where it is published.
  int ta = ctx.transition_alt_ft;
  if (ta <= 0)
    ta = cifp_reader::published_transition_altitude_ft(ctx.cifp_dir, icao);
  for (const auto &w :
       cifp_reader::sid_waypoints(ctx.cifp_dir, icao, ctx.ifr_cifp_sid, rwy,
                                  /*constrained_only=*/true)) {
    if (w.is_ceiling || w.alt.is_fl)
      break;
    if (w.is_floor && w.alt.feet > init.feet && w.alt.feet <= ta)
      init.feet = w.alt.feet;
  }
  return init;
}

} // namespace departure_sid
