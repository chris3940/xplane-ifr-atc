/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#include "backends/opentbm_link.hpp"

#include "atc/atc_state_machine.hpp"
#include "backends/simbrief_client.hpp"
#include "core/logging.hpp"
#include "core/xplane_context.hpp"
#include "data/plan_handover.hpp"
#include "data/simbrief_ofp.hpp"
#include "persistence/settings.hpp"

#include <XPLMDataAccess.h>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <regex>
#include <system_error>
#include <thread>

namespace opentbm_link {

namespace {

namespace fs = std::filesystem;
using FileTime = fs::file_time_type;

std::string s_file;
FileTime s_session_start;

// One version of the file, read and parsed.
struct Plan {
  FileTime written{};
  simbrief_ofp::OfpData ofp;
  int pilot_id = 0;
  bool ok = false;
};

std::mutex s_mutex;
Plan s_plan; // guarded by s_mutex
std::thread s_reader;
std::atomic<bool> s_reading{false};

FileTime s_seen_time{}; // last poll: the file must hold still before it is read
std::uintmax_t s_seen_size = 0;
FileTime s_read_time{}; // version already handed to the reader

bool s_dismissed = false;
bool s_offered = false;
std::string s_offer_logged;
std::string s_adopted; // "LFLP - LSZS"

std::string slurp(const std::string &path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void read_file(FileTime written) {
  Plan plan;
  plan.written = written;
  std::string err;
  const std::string body = slurp(s_file);
  plan.ok = simbrief_client::parse_ofp(body, plan.ofp, err) && plan.ofp.valid;
  static const std::regex kUser(R"re("userid"\s*:\s*"?(\d{1,9})\b)re");
  std::smatch m;
  if (std::regex_search(body, m, kUser))
    plan.pilot_id = std::stoi(m[1].str());
  if (!plan.ok)
    logging::info("[opentbm] the SimBrief file is not a usable plan (%s)",
                  err.empty() ? "rejected" : err.c_str());
  {
    std::lock_guard<std::mutex> lk(s_mutex);
    s_plan = std::move(plan);
  }
  s_reading = false;
}

// Starts a read when the file changed and has stopped changing.
void poll_file() {
  std::error_code ec;
  const FileTime written = fs::last_write_time(s_file, ec);
  if (ec)
    return;
  const std::uintmax_t size = fs::file_size(s_file, ec);
  if (ec || size == 0)
    return;
  const bool still = written == s_seen_time && size == s_seen_size;
  s_seen_time = written;
  s_seen_size = size;
  if (!still || written == s_read_time || s_reading)
    return;
  if (s_reader.joinable())
    s_reader.join();
  s_read_time = written;
  s_dismissed = false; // a new import is a new decision
  s_reading = true;
  s_reader = std::thread(read_file, written);
}

void take(const Plan &plan, const char *why) {
  simbrief_client::adopt(plan.ofp);
  s_adopted = plan.ofp.origin_icao + " - " + plan.ofp.destination_icao;
  s_offered = false;
  if (settings::simbrief_pilot_id() == 0 && plan.pilot_id > 0)
    settings::set_simbrief_pilot_id(plan.pilot_id);
  logging::info("[opentbm] flight plan %s taken from OpenTBM (%s)",
                s_adopted.c_str(), why);
}

} // namespace

void init(const std::string &system_path) {
  s_file = system_path + "Output/OpenTBM_simbrief_last.json";
  s_session_start = FileTime::clock::now();
  if (settings::simbrief_pilot_id() == 0) {
    const int id = plan_handover::pilot_id_from_prefs(
        slurp(system_path + "Output/preferences/OpenTBM.prf"));
    if (id > 0) {
      settings::set_simbrief_pilot_id(id);
      logging::info("[opentbm] SimBrief pilot ID taken from OpenTBM");
    }
  }
}

std::string registration() {
  // Looked up each time: the dataref comes and goes with the aircraft.
  const XPLMDataRef ref = XPLMFindDataRef("opentbm/registration/glyph");
  float codes[plan_handover::kGlyphs] = {};
  if (ref == nullptr ||
      XPLMGetDatavf(ref, codes, 0, plan_handover::kGlyphs) !=
          plan_handover::kGlyphs)
    return {};
  return plan_handover::registration_from_glyphs(codes);
}

// Taken once per value typed in OpenTBM, never under a clearance: a callsign
// the pilot types here afterwards stays.
static void follow_registration() {
  const std::string reg = registration();
  if (reg.empty() || reg == settings::opentbm_registration() ||
      atc_state_machine::ifr_clearance_given())
    return;
  settings::set_opentbm_registration(reg);
  if (reg != settings::pilot_callsign_raw()) {
    settings::set_pilot_callsign_raw(reg);
    atc_state_machine::set_session_callsign(settings::pilot_callsign());
    logging::info("[opentbm] callsign %s taken from OpenTBM", reg.c_str());
  }
  settings::save();
}

void update() {
  if (s_file.empty())
    return;
  follow_registration();
  poll_file();
  if (s_reading ||
      simbrief_client::status() == simbrief_client::FetchStatus::FETCHING)
    return;

  Plan plan;
  {
    std::lock_guard<std::mutex> lk(s_mutex);
    if (!s_plan.ok) {
      s_offered = false;
      return;
    }
    plan = s_plan;
  }
  const auto ours = simbrief_ofp::get();
  const auto &ctx = xplane_context::get();

  plan_handover::Situation s;
  s.plan_origin = plan.ofp.origin_icao;
  s.plan_destination = plan.ofp.destination_icao;
  s.written_this_session = plan.written >= s_session_start;
  s.dismissed = s_dismissed;
  s.departure_field = ctx.ifr_departure_icao.empty() ? ctx.nearest_airport_id
                                                     : ctx.ifr_departure_icao;
  s.have_plan = ours.valid;
  s.our_origin = ours.origin_icao;
  s.our_destination = ours.destination_icao;
  s.newer_than_ours = plan.written > simbrief_client::loaded_at();
  s.clearance_given = atc_state_machine::ifr_clearance_given();

  const auto action = plan_handover::decide(s);
  s_offered = action == plan_handover::Action::Offer;
  if (action == plan_handover::Action::Adopt)
    take(plan, "imported this session, from this airport");
  const std::string key =
      s_offered ? s.plan_origin + " - " + s.plan_destination : std::string();
  if (key != s_offer_logged) {
    s_offer_logged = key;
    if (s_offered)
      logging::info("[opentbm] plan %s found but not taken: %s", key.c_str(),
                    !s.written_this_session ? "from an earlier session"
                    : s.dismissed           ? "cleared by the pilot"
                    : s.plan_origin != s.departure_field
                        ? "it does not leave from here"
                        : "a clearance is in force");
  }
}

void stop() {
  if (s_reader.joinable())
    s_reader.join();
}

Offer offer() {
  if (!s_offered)
    return {};
  std::lock_guard<std::mutex> lk(s_mutex);
  return {s_plan.ofp.origin_icao, s_plan.ofp.destination_icao};
}

void accept() {
  Plan plan;
  {
    std::lock_guard<std::mutex> lk(s_mutex);
    plan = s_plan;
  }
  if (plan.ok)
    take(plan, "accepted by the pilot");
}

void dismiss() {
  s_dismissed = true;
  s_adopted.clear();
}

std::string in_use() {
  const auto ours = simbrief_ofp::get();
  const std::string now = ours.origin_icao + " - " + ours.destination_icao;
  return ours.valid && now == s_adopted ? s_adopted : std::string();
}

} // namespace opentbm_link
