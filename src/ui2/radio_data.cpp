/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#include "ui2/radio_data.hpp"

#include "atc/atc_session.hpp"
#include "atc/engine.hpp"
#include "atc/flight_text.hpp"
#include "core/logging.hpp"
#include "core/xplane_context.hpp"
#include "data/airport_overrides.hpp"
#include "data/airspace_db.hpp"
#include "data/openair_db.hpp"
#include "data/simbrief_ofp.hpp"
#include "persistence/settings.hpp"

#include <XPLMUtilities.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace atc_ui2 {

namespace {

using FT = xplane_context::FrequencyType;
using Context = xplane_context::XPlaneContext;

constexpr std::size_t kMaxFrequencies = 14;
constexpr std::size_t kMaxZones = 6;
constexpr std::size_t kMaxLines = 60;

std::string s_text; // typed, not sent yet

int to_khz(float mhz) {
  return static_cast<int>(std::lround(static_cast<double>(mhz) * 1000.0));
}

struct Tuned {
  int active, standby;
};

Tuned tuned(const Context &ctx) {
  return ctx.active_com == 2
             ? Tuned{to_khz(ctx.com2_freq_mhz), to_khz(ctx.com2_standby_mhz)}
             : Tuned{to_khz(ctx.com1_freq_mhz), to_khz(ctx.com1_standby_mhz)};
}

void add(std::vector<Freq> &list, const std::string &label, int khz,
         const Tuned &radio) {
  if (khz < 100000 || list.size() >= kMaxFrequencies)
    return;
  const std::string id = std::to_string(khz);
  for (const Freq &f : list)
    if (f.khz == id)
      return;
  char mhz[16];
  std::snprintf(mhz, sizeof(mhz), "%.3f", khz / 1000.0);
  list.push_back({id, label, mhz, std::abs(khz - radio.active) <= 1,
                  std::abs(khz - radio.standby) <= 1});
}

// An oceanic or worldwide volume is nobody's controller here.
bool too_wide(const airspace_db::Controller &c) {
  return c.bbox_max_lat - c.bbox_min_lat > 40.0 ||
         c.bbox_max_lon - c.bbox_min_lon > 40.0 ||
         c.name.find("OCEANIC") != std::string::npos;
}

void fill_here(RadioModel &m, const Context &ctx, const Tuned &radio,
               bool fr) {
  if (engine::pending_handoff_freq() >= 100.0f &&
      !engine::pending_controller_label().empty())
    add(m.here,
        (fr ? "Transfert : " : "Handoff: ") +
            engine::pending_controller_label(),
        to_khz(engine::pending_handoff_freq()), radio);
  const int ta = engine::transition_level_ft(ctx);
  const int alt = static_cast<int>(
      ctx.pressure_alt_ft >= static_cast<float>(ta) ? ctx.pressure_alt_ft
                                                   : ctx.altitude_ft_msl);
  for (const auto &z :
       openair_db::find_all_enclosing(ctx.latitude, ctx.longitude, alt))
    if (!z.station.empty())
      add(m.here, z.station, static_cast<int>(z.freq_khz), radio);
  for (const auto *c : ctx.enclosing_airspaces) {
    if (c == nullptr || too_wide(*c))
      continue;
    const bool approach = c->role == airspace_db::ControllerRole::TRACON;
    std::size_t n = 0;
    for (const auto khz : c->freqs_khz)
      if (n++ < 3)
        add(m.here, c->name + (approach ? " Approach" : ""),
            static_cast<int>(khz), radio);
  }
}

std::string titled(const std::string &icao) {
  const std::string name = xplane_context::airport_name_for(icao);
  return name.empty() ? icao : icao + " - " + name;
}

void fill_destination(RadioModel &m, const std::string &icao,
                      const Tuned &radio) {
  m.destination_name = titled(icao);
  // The overlay first: it exists to correct the airport file.
  for (const char *role : {"atis", "approach", "tower", "ground", "info"}) {
    std::string name;
    float mhz = 0.0f;
    if (airport_overrides::controller(icao, role, &name, &mhz))
      add(m.destination, name, to_khz(mhz), radio);
  }
  for (const FT type : {FT::ATIS, FT::APPROACH, FT::TOWER, FT::GROUND}) {
    const float mhz = xplane_context::freq_mhz_for(icao, type);
    if (mhz >= 100.0f)
      add(m.destination, xplane_context::frequency_type_name(type),
          to_khz(mhz), radio);
  }
}

void fill_zones(RadioModel &m, const Context &ctx) {
  if (!openair_db::ready())
    return;
  const int ta = engine::transition_level_ft(ctx);
  const int alt = static_cast<int>(
      ctx.pressure_alt_ft >= static_cast<float>(ta) ? ctx.pressure_alt_ft
                                                   : ctx.altitude_ft_msl);
  const auto inner =
      openair_db::find_enclosing(ctx.latitude, ctx.longitude, alt);
  for (const auto &z :
       openair_db::find_all_enclosing(ctx.latitude, ctx.longitude, alt)) {
    if (m.zones.size() >= kMaxZones)
      break;
    const bool ours = z.name == inner.name && z.floor_ft == inner.floor_ft;
    m.zones.push_back({z.name, "",
                       flight_text::zone_limits(z.floor_ft, z.ceiling_ft, ta),
                       ours ? "atc" : "note"});
  }
}

void flip() {
  const bool second = xplane_context::get().active_com == 2;
  // "standy": X-Plane's own spelling.
  const XPLMCommandRef cmd = XPLMFindCommand(
      second ? "sim/radios/com2_standy_flip" : "sim/radios/com1_standy_flip");
  if (cmd != nullptr)
    XPLMCommandOnce(cmd);
  else
    logging::error("[window] no X-Plane command to swap the frequencies");
}

} // namespace

void fill_frequencies(RadioModel &m, bool fr) {
  const Context &ctx = xplane_context::get();
  const Tuned radio = tuned(ctx);
  m.powered = ctx.com_radio_powered;
  fill_here(m, ctx, radio, fr);
  m.nobody = m.here.empty();
  if (!ctx.nearest_airport_id.empty() && !ctx.airport_freqs.all.empty()) {
    m.field_name = titled(ctx.nearest_airport_id);
    for (const auto &f : ctx.airport_freqs.all)
      add(m.field, xplane_context::frequency_type_name(f.type),
          static_cast<int>(f.freq_khz), radio);
  }
  const auto ofp = simbrief_ofp::get();
  if (ofp.valid && ofp.destination_icao != ctx.nearest_airport_id)
    fill_destination(m, ofp.destination_icao, radio);
  fill_zones(m, ctx);
  m.no_zone = m.zones.empty();
  for (auto *list : {&m.here, &m.field, &m.destination})
    for (Freq &f : *list) {
      f.corrected = engine::frequency_is_corrected(
          ctx, std::strtof(f.mhz.c_str(), nullptr));
      m.corrected = m.corrected || f.corrected;
    }
}

void fill_radio_log(RadioModel &m, bool fr) {
  using Kind = atc_session::TranscriptKind;
  m.typing = settings::debug_text_input();
  m.text = s_text;
  const auto &log = atc_session::transcript_entries();
  m.empty = log.empty();
  for (auto e = log.rbegin(); e != log.rend() && m.lines.size() < kMaxLines;
       ++e) {
    const int secs = static_cast<int>(e->sim_time);
    char time[48];
    std::snprintf(time, sizeof(time), "%02d:%02d  %s", secs / 60, secs % 60,
                  e->frequency.c_str());
    Line line{e->label, time, e->text, "atc"};
    if (e->kind == Kind::Pilot) {
      line.label = fr ? "Vous" : "You";
      line.tone = "me";
    } else if (e->kind == Kind::System) {
      line.label = "Info";
      line.tone = "note";
    } else if (line.label.empty()) {
      line.label = "ATC";
    }
    m.lines.push_back(std::move(line));
  }
}

bool radio_action(const std::string &action, const std::string &arg, bool) {
  if (action == "freq") {
    const long khz = std::strtol(arg.c_str(), nullptr, 10);
    if (khz >= 100000 && xplane_context::get().com_radio_powered)
      xplane_context::set_standby_freq(static_cast<std::uint32_t>(khz));
  } else if (action == "flip") {
    flip();
  } else if (action == "log_clear") {
    atc_session::clear_transcript();
  } else {
    return false;
  }
  return true;
}

void radio_commit(const std::string &field, const std::string &value,
                  bool enter) {
  if (field != "r_text")
    return;
  const bool sent =
      enter && atc_session::ptt_state() == atc_session::PTTState::IDLE;
  if (sent)
    atc_session::submit_text(value);
  s_text = sent ? std::string() : value;
}

} // namespace atc_ui2
