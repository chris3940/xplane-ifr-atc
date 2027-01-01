/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#include "ui2/flight_data.hpp"

#include "atc/atc_session.hpp"
#include "atc/atc_state_machine.hpp"
#include "atc/engine.hpp"
#include "atc/flight_text.hpp"
#include "atc/readback_verifier.hpp"
#include "backends/loader.hpp"
#include "backends/manager.hpp"
#include "backends/opentbm_link.hpp"
#include "core/xplane_context.hpp"
#include "data/openair_db.hpp"
#include "data/simbrief_ofp.hpp"
#include "data/traffic_geometry.hpp"
#include "persistence/settings.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>

namespace atc_ui2 {

namespace {

namespace sm = atc_state_machine;
using State = sm::ATCState;

// A level stays highlighted this long after it changes.
constexpr double kNewLevelSecs = 60.0;

std::string mhz(float f) {
  if (f < 100.0f)
    return "---";
  char buf[16];
  std::snprintf(buf, sizeof(buf), "%.3f", static_cast<double>(f));
  return buf;
}

bool same_freq(float a, float b) { return std::fabs(a - b) < 0.006f; }

float active_mhz(const xplane_context::XPlaneContext &ctx) {
  return ctx.active_com == 2 ? ctx.com2_freq_mhz : ctx.com1_freq_mhz;
}
float standby_mhz(const xplane_context::XPlaneContext &ctx) {
  return ctx.active_com == 2 ? ctx.com2_standby_mhz : ctx.com1_standby_mhz;
}

std::string first_word(const std::string &s) {
  std::string w = s.substr(0, s.find(' '));
  for (char &c : w)
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return w;
}

void fill_notice(FlightModel &m, const xplane_context::XPlaneContext &ctx,
                 bool fr) {
  if (settings::backend_mode() == "mistral" &&
      !settings::mistral_api_key_saved()) {
    m.notice = fr ? "IL MANQUE LA CLÉ MISTRAL" : "THE MISTRAL KEY IS MISSING";
    m.notice_text =
        fr ? "Sans elle, l'ATC ne peut ni vous entendre ni vous répondre."
           : "Without it ATC can neither hear nor answer you.";
    m.notice_button = fr ? "Ouvrir les réglages" : "Open settings";
    m.notice_act = "settings";
    m.notice_bad = true;
    return;
  }
  if (const std::string err = backends::last_backend_error(); !err.empty()) {
    m.notice = fr ? "LE SERVICE VOCAL NE RÉPOND PAS"
                  : "THE VOICE SERVICE DOES NOT ANSWER";
    m.notice_text = err;
    m.notice_bad = true;
    return;
  }
  if (const auto offer = opentbm_link::offer(); !offer.origin.empty()) {
    m.notice = fr ? "PLAN DE VOL" : "FLIGHT PLAN";
    m.notice_text = (fr ? "OpenTBM a un plan : " : "OpenTBM has a plan: ") +
                    offer.origin + " - " + offer.destination + ".";
    m.notice_button = fr ? "L'utiliser" : "Use it";
    m.notice_act = "take_plan";
    return;
  }
  if (ctx.on_ground && !simbrief_ofp::get().valid) {
    m.notice = fr ? "AUCUN PLAN DE VOL" : "NO FLIGHT PLAN";
    m.notice_text = fr ? "Importez votre vol SimBrief avant de demander la "
                         "clairance."
                       : "Import your SimBrief flight before asking for the "
                         "clearance.";
    m.notice_button = fr ? "Importer un vol" : "Import a flight";
    m.notice_act = "plan";
  }
}

void fill_status(FlightModel &m, bool fr) {
  using P = atc_session::PTTState;
  m.status_tone = "idle";
  switch (atc_session::ptt_state()) {
  case P::RECORDING:
  case P::TAIL_RECORDING:
    m.status = fr ? "Vous parlez" : "You are speaking";
    m.status_tone = "bad";
    break;
  case P::PROCESSING:
    m.status = fr ? "Compréhension" : "Working";
    m.status_tone = "warn";
    break;
  case P::PLAYING:
    m.status = fr ? "L'ATC parle" : "ATC speaking";
    m.status_tone = "info";
    break;
  case P::IDLE:
    m.status = fr ? "À l'écoute" : "Listening";
    break;
  }
}

flight_text::Contact contact_now(float active) {
  static flight_text::ContactLatch s_latch;
  return flight_text::contact(s_latch, atc_session::controller_name(),
                              engine::pending_controller_label(),
                              engine::pending_handoff_freq(), active);
}

void fill_radio(FlightModel &m, const xplane_context::XPlaneContext &ctx) {
  const float active = active_mhz(ctx);
  m.com = ctx.active_com == 2 ? "COM2" : "COM1";
  m.active = mhz(active);
  m.standby = mhz(standby_mhz(ctx));
  const flight_text::Contact who = contact_now(active);
  m.controller = who.controller;
  m.talking = !m.controller.empty();

  const float pending = engine::pending_handoff_freq();
  const std::string &next = engine::pending_controller_label();
  m.transfer = who.transfer;
  if (m.transfer) {
    m.next_controller = next;
    m.next_frequency = mhz(pending);
    m.transfer_set = same_freq(standby_mhz(ctx), pending);
    m.next_corrected = engine::frequency_is_corrected(ctx, pending);
  }
  const float ours = m.talking ? who.mhz : active;
  m.frequency = mhz(ours);
  m.corrected = m.talking && engine::frequency_is_corrected(ctx, ours);
  // Airborne only: on the ground the controller follows the frequency.
  m.wrong_frequency =
      m.talking && !m.transfer && !ctx.on_ground && !same_freq(ours, active);
}

void fill_zone(FlightModel &m, const xplane_context::XPlaneContext &ctx,
               int transition_ft) {
  if (!openair_db::ready())
    return;
  const float alt = ctx.pressure_alt_ft >= static_cast<float>(transition_ft)
                        ? ctx.pressure_alt_ft
                        : ctx.altitude_ft_msl;
  const auto zone = openair_db::find_enclosing(ctx.latitude, ctx.longitude,
                                               static_cast<int>(alt));
  if (zone.name.empty())
    return;
  m.zone = zone.name;
  m.zone_limits = flight_text::zone_limits(zone.floor_ft, zone.ceiling_ft,
                                           transition_ft);
  m.zone_foreign =
      m.transfer && first_word(zone.name) == first_word(m.next_controller);
}

void fill_instruction(FlightModel &m) {
  const std::string &callsign = sm::session_callsign();
  if (sm::is_readback_pending()) {
    const std::string &clearance = sm::last_clearance_text();
    m.to_read_back = true;
    m.instruction = flight_text::without_callsign(clearance, callsign);
    const auto &done = sm::readback_done_fields();
    for (const auto &f : readback_verifier::fields_present(clearance))
      m.items.push_back(
          {flight_text::field_label(f, clearance), done.count(f) > 0});
    m.say = flight_text::readback(clearance, callsign);
  } else {
    bool answered = false;
    const auto &log = atc_session::transcript_entries();
    for (auto e = log.rbegin(); e != log.rend(); ++e) {
      if (e->kind == atc_session::TranscriptKind::Pilot)
        answered = true;
      if (e->kind != atc_session::TranscriptKind::Tower)
        continue;
      m.instruction = flight_text::without_callsign(e->text, callsign);
      m.read_back =
          answered && !readback_verifier::fields_present(e->text).empty();
      break;
    }
  }
  if (m.transfer) { // the blue card says it already
    m.instruction = m.compact ? m.instruction : std::string();
    m.items.clear();
    m.read_back = false;
  }
}

flight_text::Stage stage_now(const xplane_context::XPlaneContext &ctx) {
  using flight_text::Stage;
  const State st = sm::get_state();
  if (!ctx.on_ground) {
    const float pending = engine::pending_handoff_freq();
    if (pending >= 100.0f && same_freq(pending, active_mhz(ctx)) &&
        !engine::pending_controller_label().empty()) // not called yet
      return Stage::NewFrequency;
    return st == State::IFR_APPROACH_TOWER ? Stage::Tower : Stage::None;
  }
  if (st == State::IFR_LANDING_CLEARED)
    return Stage::Landed;
  if (!sm::ifr_clearance_given())
    return simbrief_ofp::get().valid ? Stage::NeedClearance : Stage::None;
  if (st == State::TAXI_CLEARED || st == State::TOWER_CONTACT)
    return Stage::Taxi;
  return st == State::IFR_CLEARED ? Stage::Cleared : Stage::None;
}

// The last thing ATC said that `read` finds something in.
template <class F> auto last_said(F read) -> decltype(read(std::string())) {
  const auto &log = atc_session::transcript_entries();
  for (auto e = log.rbegin(); e != log.rend(); ++e)
    if (e->kind == atc_session::TranscriptKind::Tower)
      if (auto found = read(e->text); found != decltype(found){})
        return found;
  return {};
}

// The level in force. Before the first climb given in the air it is the initial
// climb of the departure clearance.
int cleared_ft() {
  const int feet = engine::current_cleared_alt_ft();
  if (feet > 0 || !sm::ifr_clearance_given())
    return feet;
  return last_said(flight_text::spoken_initial_climb_ft);
}

void fill_suggestion(FlightModel &m, const xplane_context::XPlaneContext &ctx,
                     int transition_ft) {
  if (m.to_read_back || m.transfer || !settings::show_phraseology_hints())
    return;
  const auto stage = stage_now(ctx);
  if (stage == flight_text::Stage::None)
    return;
  flight_text::Speaker who;
  who.callsign = settings::pilot_callsign();
  who.controller = m.controller;
  who.runway = sm::effective_runway(ctx);
  who.destination = xplane_context::airport_name_for(
      simbrief_ofp::get().destination_icao);
  if (who.destination.empty())
    who.destination = simbrief_ofp::get().destination_icao;
  const int feet = cleared_ft();
  if (feet > 0)
    who.level = feet >= transition_ft
                    ? "flight level " + std::to_string(feet / 100)
                    : std::to_string(feet) + " feet";
  m.suggestion = flight_text::suggestion(stage, who);
}

// What the aircraft is following: the approach, the arrival, the departure, or
// simply where it is going.
std::string route_in_force(const xplane_context::XPlaneContext &ctx) {
  const State st = sm::get_state();
  const std::string approach =
      flight_text::approach(engine::assigned_approach_spoken(ctx));
  if (!approach.empty() &&
      (st == State::IFR_ARRIVAL || st == State::IFR_APPROACH_CONTACT ||
       st == State::IFR_APPROACH_DESCENT || st == State::IFR_APPROACH_TOWER ||
       st == State::IFR_LANDING_CLEARED))
    return approach;
  if (!engine::assigned_star_name().empty())
    return engine::assigned_star_name();
  const auto ofp = simbrief_ofp::get();
  if (st != State::IFR_ENROUTE_CRUISE && st != State::IFR_DESCENT &&
      !ctx.ifr_cifp_sid.empty())
    return ctx.ifr_cifp_sid;
  return ofp.valid ? ofp.destination_icao : std::string("---");
}

void fill_in_force(FlightModel &m, const xplane_context::XPlaneContext &ctx,
                   int transition_ft, bool fr) {
  m.squawk = sm::session_squawk();
  if (m.squawk.empty()) {
    if (engine::current_cleared_alt_ft() <= 0)
      return;
    m.squawk = "-"; // resumed in flight: no clearance, but a level
  }
  static std::string s_level;
  static double s_since = -1.0e9;
  const int feet = cleared_ft();
  m.level = flight_text::level(feet, transition_ft);
  if (m.level.empty())
    m.level = "---";
  m.level_name = fr ? "Niveau" : "Level";
  if (feet > 0 && m.level.rfind("FL", 0) != 0) {
    const std::string qnh = last_said(flight_text::spoken_qnh);
    m.level_name = qnh.empty() ? "Altitude" : "QNH " + qnh;
  }
  if (m.level != s_level) {
    s_level = m.level;
    s_since = ctx.now_secs;
  }
  m.level_new = m.level != "---" && ctx.now_secs >= s_since &&
                ctx.now_secs - s_since < kNewLevelSecs;
  m.route = route_in_force(ctx);
  const int kt = engine::current_speed_restriction_kt();
  m.speed = kt > 0 ? std::to_string(kt) + " kt" : fr ? "libre" : "free";

  const auto steer = engine::steering_in_force(ctx);
  if (steer.heading_deg >= 0) {
    char hdg[8];
    std::snprintf(hdg, sizeof hdg, "%03d", steer.heading_deg);
    m.heading = hdg;
    return;
  }
  m.fix = steer.fix;
  if (steer.lat != 0.0 || steer.lon != 0.0)
    m.fix_distance =
        std::to_string(std::lround(traffic_geometry::distance_nm(
            ctx.latitude, ctx.longitude, steer.lat, steer.lon))) +
        " NM";
  m.fix_limit = flight_text::fix_limit(steer.alt_ft, steer.is_fl,
                                       steer.is_ceiling, steer.is_floor);
  const auto fixes = engine::route_fixes_info(nullptr);
  if (steer.route_idx < 0 || steer.route_idx >= static_cast<int>(fixes.size()))
    return;
  const auto &fix = fixes[static_cast<std::size_t>(steer.route_idx)];
  m.fix_limit = flight_text::fix_limit(fix.alt_ft, fix.is_fl, fix.is_ceiling,
                                       fix.is_floor);
}

} // namespace

void fill_flight_model(FlightModel &m, bool french) {
  const auto &ctx = xplane_context::get();
  const int transition_ft = engine::transition_level_ft(ctx);
  fill_notice(m, ctx, french);
  fill_status(m, french);
  fill_radio(m, ctx);
  fill_zone(m, ctx, transition_ft);
  fill_instruction(m);
  fill_suggestion(m, ctx, transition_ft);
  fill_in_force(m, ctx, transition_ft, french);
}

void set_transfer_standby() {
  const float pending = engine::pending_handoff_freq();
  if (pending >= 100.0f)
    xplane_context::set_standby_freq(static_cast<std::uint32_t>(
        std::lround(static_cast<double>(pending) * 1000.0)));
}

} // namespace atc_ui2
