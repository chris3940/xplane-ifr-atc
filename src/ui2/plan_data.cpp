/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#include "ui2/plan_data.hpp"

#include "atc/atc_state_machine.hpp"
#include "atc/engine.hpp"
#include "atc/flight_text.hpp"
#include "backends/opentbm_link.hpp"
#include "backends/simbrief_client.hpp"
#include "core/xplane_context.hpp"
#include "data/simbrief_ofp.hpp"
#include "persistence/settings.hpp"

#include <cstdio>
#include <set>

namespace atc_ui2 {

namespace {

using Fetch = simbrief_client::FetchStatus;

std::string s_phase_note;

const char *pick(bool fr, const char *french, const char *english) {
  return fr ? french : english;
}

void fill_simbrief(PlanModel &m, const simbrief_ofp::OfpData &ofp, bool fr) {
  const int id = settings::simbrief_pilot_id();
  const auto offer = opentbm_link::offer();
  m.pilot_id = id > 0 ? std::to_string(id) : std::string();
  m.ok = ofp.valid;
  m.offer = !offer.origin.empty();
  m.busy = simbrief_client::status() == Fetch::FETCHING;
  if (m.offer)
    m.note = std::string(pick(fr, "OpenTBM a un plan : ",
                              "OpenTBM has a plan: ")) +
             offer.origin + " - " + offer.destination;
  else if (m.busy)
    m.note = pick(fr, "Import en cours...", "Importing...");
  else if (!ofp.valid && simbrief_client::status() == Fetch::FAILED)
    m.note = simbrief_client::last_error();
  else if (!opentbm_link::in_use().empty())
    m.note = pick(fr, "Repris d'OpenTBM", "Taken from OpenTBM");
  if (!ofp.valid) {
    m.plan = pick(fr, "Aucun vol importé", "No flight imported");
    return;
  }
  m.plan = ofp.origin_icao + " - " + ofp.destination_icao;
  if (ofp.cruise_alt_ft > 0)
    m.plan += ", " + flight_text::level(ofp.cruise_alt_ft, 9999);
  m.aircraft = ofp.aircraft_reg +
               (ofp.aircraft_type.empty() ? "" : " (" + ofp.aircraft_type + ")");
  // SimBrief's own SID and STAR are not what ATC assigns: left out.
  std::set<std::string> procedures;
  if (!ofp.sid_name.empty())
    procedures.insert(ofp.sid_name);
  for (const auto &f : ofp.navlog)
    if (f.is_sid_star && !f.via_airway.empty() && f.via_airway != "DCT")
      procedures.insert(f.via_airway);
  m.filed = flight_text::filed_route(ofp.raw_route, procedures);
}

void fill_route(PlanModel &m, const xplane_context::XPlaneContext &ctx) {
  const auto or_dash = [](const std::string &s) {
    return s.empty() ? std::string("-") : s;
  };
  // The SID is looked up before the clearance: not ATC's word yet.
  m.sid = or_dash(atc_state_machine::ifr_clearance_given() ? ctx.ifr_cifp_sid
                                                           : std::string());
  m.star = or_dash(engine::assigned_star_name());
  m.approach =
      or_dash(flight_text::approach(engine::assigned_approach_spoken(ctx)));
  int next = 0;
  const auto fixes = engine::route_fixes_info(&next);
  m.no_fix = fixes.empty();
  for (std::size_t i = 0; i < fixes.size(); ++i) {
    const auto &f = fixes[i];
    const int at = static_cast<int>(i);
    m.fixes.push_back({f.ident,
                       flight_text::fix_limit(f.alt_ft, f.is_fl, f.is_ceiling,
                                              f.is_floor),
                       f.speed_kt > 0 ? std::to_string(f.speed_kt) + " kt" : "",
                       at == next, at < next, f.is_approach});
  }
}

// Which of the four buttons the flight is in now.
std::string current_phase() {
  using State = atc_state_machine::ATCState;
  switch (atc_state_machine::get_state()) {
  case State::IFR_PREDEP_CLEARANCE:
  case State::IFR_CLEARED:
    return "predep";
  case State::IFR_ENROUTE_CRUISE:
  case State::IFR_RADAR_CONTACT:
  case State::IFR_EN_ROUTE:
    return "enroute";
  case State::IFR_ARRIVAL:
  case State::IFR_DESCENT:
    return "arrival";
  case State::IFR_APPROACH_CONTACT:
  case State::IFR_APPROACH_DESCENT:
  case State::IFR_APPROACH_TOWER:
    return "approach";
  default:
    return {};
  }
}

void fill_phases(PlanModel &m, bool on_ground) {
  const bool flying = !on_ground && m.ok;
  const std::string now = current_phase();
  const auto button = [&](const char *id, const char *label, bool usable) {
    m.phases.push_back({id, label, "", now == id, !usable});
  };
  button("predep", "DEP", on_ground);
  button("enroute", "ENR", flying);
  button("arrival", "ARR", flying);
  button("approach", "APP", flying);
  m.phase_note = s_phase_note;
}

bool jump(const std::string &phase) {
  const bool on_ground = xplane_context::get().on_ground;
  const auto ofp = simbrief_ofp::get();
  if (phase == "predep") {
    if (on_ground)
      engine::training_jump_predep();
    return on_ground;
  }
  if (on_ground || !ofp.valid)
    return false;
  if (phase == "enroute")
    engine::training_jump_enroute(ofp.cruise_alt_ft > 0 ? ofp.cruise_alt_ft
                                                        : 18000);
  else if (phase == "arrival")
    engine::training_jump_arrival();
  else if (phase == "approach")
    engine::training_jump_approach();
  return true;
}

// The jump moves the ATC state, not the radio: say what to tune.
void note_jump_frequency(bool fr) {
  const float mhz = engine::jump_switch_freq_mhz();
  s_phase_note.clear();
  if (mhz < 100.0f)
    return;
  char buf[64];
  std::snprintf(buf, sizeof(buf),
                pick(fr, "Passez sur %.3f, puis appelez.",
                     "Tune %.3f, then check in."),
                static_cast<double>(mhz));
  s_phase_note = buf;
}

void import_plan() {
  const int id = settings::simbrief_pilot_id();
  if (id <= 0 || simbrief_client::status() == Fetch::FETCHING)
    return;
  simbrief_ofp::clear();
  simbrief_client::fetch_async(id);
}

} // namespace

void fill_plan_model(PlanModel &m, bool fr) {
  const auto &ctx = xplane_context::get();
  fill_simbrief(m, simbrief_ofp::get(), fr);
  fill_route(m, ctx);
  fill_phases(m, ctx.on_ground);
}

bool plan_action(const std::string &action, const std::string &arg, bool fr) {
  if (action == "import") {
    import_plan();
  } else if (action == "take_plan") {
    opentbm_link::accept();
  } else if (action == "plan_clear") {
    simbrief_ofp::clear();
    opentbm_link::dismiss();
  } else if (action == "phase") {
    if (jump(arg))
      note_jump_frequency(fr);
  } else {
    return false;
  }
  return true;
}

void plan_commit(const std::string &field, const std::string &value,
                 bool enter) {
  if (field != "p_pilot_id")
    return;
  int id = 0;
  for (const char c : value)
    if (c >= '0' && c <= '9' && id < 100000000)
      id = id * 10 + (c - '0');
  if (id != settings::simbrief_pilot_id())
    settings::set_simbrief_pilot_id(id);
  if (enter)
    import_plan();
}

} // namespace atc_ui2
