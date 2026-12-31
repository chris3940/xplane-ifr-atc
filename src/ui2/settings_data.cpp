/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#include "ui2/settings_data.hpp"

#include "atc/atc_session.hpp"
#include "atc/atc_state_machine.hpp"
#include "atc/atc_templates.hpp"
#include "atc/flight_phase.hpp"
#include "atc/phraseology_hints.hpp"
#include "audio/audio_player.hpp"
#include "audio/audio_recorder.hpp"
#include "backends/loader.hpp"
#include "backends/opentbm_link.hpp"
#include "core/logging.hpp"
#include "core/xplane_context.hpp"
#include "data/airport_vrps.hpp"
#include "data/navdata_source.hpp"
#include "data/simbrief_ofp.hpp"
#include "persistence/models_catalog.hpp"
#include "persistence/settings.hpp"
#include "ui/clipboard.hpp"
#include "ui/ui_strings.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <system_error>

namespace atc_ui2 {

namespace {

// A pasted key is this long at least; shorter is a slip of the clipboard.
constexpr std::size_t kMinKeyLength = 20;

std::string s_key_note;
bool s_key_confirm = false;
bool s_open = false;

enum class MicTest { Idle, Recording, Playing };
MicTest s_test = MicTest::Idle;
bool s_test_heard = true;
double s_test_start = 0.0, s_wall = 0.0;
constexpr double kTestSecs = 3.0;

const char *pick(bool fr, const char *french, const char *english) {
  return fr ? french : english;
}

// A switch: where it is read and where it is written.
struct Switch {
  const char *id;
  bool (*get)();
  void (*set)(bool);
  const char *label_fr, *label_en, *note_fr, *note_en;
};

const Switch kAtc[] = {
    {"vectors", settings::force_app_vectoring, settings::set_force_app_vectoring,
     "Vecteurs à chaque arrivée", "Vectors on every arrival",
     "Entraînement : guidage radar jusqu'en finale",
     "Training: radar guidance onto final"},
    {"shortcuts", settings::shortcut_always, settings::set_shortcut_always,
     "Raccourcis dès que possible", "Shortcuts whenever possible",
     "Directs proposés quand ils font gagner de la route",
     "Directs offered when they save track miles"},
    {"holds", settings::hold_enabled, settings::set_hold_enabled,
     "Attentes publiées", "Published holds",
     "Une attente peut être demandée à l'arrivée",
     "A hold may be given on arrival"},
    {"ils", settings::force_ils, settings::set_force_ils, "ILS de préférence",
     "Prefer the ILS", "Quand la piste d'arrivée en a un",
     "When the arrival runway has one"},
    {"traffic", settings::traffic_features_enabled,
     settings::set_traffic_features_enabled, "Annonces de trafic",
     "Traffic advisories", "", ""},
    {"xpatc", settings::disable_default_atc, settings::set_disable_default_atc,
     "Couper l'ATC de X-Plane", "Silence X-Plane's own ATC",
     "Sa voix et son texte à l'écran", "Its voice and its on-screen text"},
};

const Switch kAdvanced[] = {
    {"typing", settings::debug_text_input, settings::set_debug_text_input,
     "Écrire au lieu de parler", "Write instead of speaking",
     "Ajoute une ligne de saisie dans l'onglet Radio",
     "Adds a text line to the Radio tab"},
    {"hints", settings::show_phraseology_hints,
     settings::set_show_phraseology_hints, "Proposer quoi dire",
     "Suggest what to say", "Dans l'onglet Vol", "In the Flight tab"},
    {"log", settings::debug_logging, settings::set_debug_logging,
     "Journal détaillé", "Detailed log", "Pour signaler un problème",
     "To report a problem"},
    {"power", settings::skip_radio_power_check,
     settings::set_skip_radio_power_check, "Ignorer l'alimentation radio",
     "Ignore radio power", "Si votre avion ne la signale pas à X-Plane",
     "If your aircraft does not report it to X-Plane"},
    {"navdata", settings::force_default_navdata,
     settings::set_force_default_navdata, "Données de navigation de X-Plane",
     "X-Plane's own navigation data",
     "Même si Custom Data est complet. Au prochain démarrage",
     "Even when Custom Data is complete. At the next start"},
};

template <std::size_t N>
std::vector<Option> switches(const Switch (&table)[N], bool fr) {
  std::vector<Option> out;
  for (const Switch &s : table)
    out.push_back({s.id, pick(fr, s.label_fr, s.label_en),
                   pick(fr, s.note_fr, s.note_en), s.get(), false});
  return out;
}

template <std::size_t N> bool flip(const Switch (&table)[N],
                                   const std::string &id) {
  for (const Switch &s : table)
    if (id == s.id) {
      s.set(!s.get());
      settings::save();
      logging::info("[window] setting %s = %d", s.id, s.get() ? 1 : 0);
      return true;
    }
  return false;
}

bool exists(const std::string &path) {
  std::error_code ec;
  return std::filesystem::exists(path, ec);
}

std::string today() {
  const std::time_t now = std::time(nullptr);
  char buf[16] = {};
  if (const std::tm *utc = std::gmtime(&now))
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", utc);
  return buf;
}

// "2026-06-10" -> "10/06/2026" in French; ISO otherwise.
std::string shown_date(const std::string &iso, bool fr) {
  return fr && iso.size() == 10
             ? iso.substr(8, 2) + "/" + iso.substr(5, 2) + "/" + iso.substr(0, 4)
             : iso;
}

void restart_voice() {
  backends::loader::stop();
  backends::loader::start();
}

void fill_navdata(SettingsModel &m, bool fr) {
  const auto &nav = navdata_source::current();
  const std::string last = navdata_source::cycle_last_day(nav.cycle);
  const bool expired = !last.empty() && last < today();
  m.nav = nav.from_xplane ? pick(fr, "Fournies avec X-Plane", "X-Plane's own")
                          : "Custom Data";
  if (nav.cycle.empty()) {
    m.nav_state = pick(fr, "Introuvables", "Not found");
  } else {
    m.nav += pick(fr, ", cycle ", ", cycle ") + nav.cycle;
    if (!last.empty())
      m.nav += pick(fr, ", jusqu'au ", ", until ") + shown_date(last, fr);
    m.nav_ok = !expired;
    m.nav_state = expired ? pick(fr, "Périmées", "Out of date")
                          : pick(fr, "À jour", "Current");
  }
  const auto row = [&](std::string label, bool ok) {
    m.nav_rows.push_back({"", std::move(label),
                          ok ? pick(fr, "trouvées", "found")
                             : pick(fr, "absentes", "missing"),
                          ok, false});
  };
  const auto ofp = simbrief_ofp::get();
  const std::string procedures = pick(fr, "Procédures ", "Procedures ");
  if (ofp.valid) {
    row(procedures + ofp.origin_icao,
        exists(nav.cifp_dir + "/" + ofp.origin_icao + ".dat"));
    row(procedures + ofp.destination_icao,
        exists(nav.cifp_dir + "/" + ofp.destination_icao + ".dat"));
  } else {
    row(pick(fr, "Procédures", "Procedures"), exists(nav.cifp_dir));
  }
  row(pick(fr, "Zones de contrôle", "Controlled airspace"),
      exists(nav.airspace_file));
  row(pick(fr, "Altitudes de sécurité", "Safety altitudes"),
      exists(nav.msa_file) || exists(nav.mora_file));
}

// The three voices, for the cloud services: each has its own list.
struct Voice {
  const char *role, *label_fr, *label_en;
  std::string (*mistral)();
  void (*set_mistral)(const std::string &);
  std::string (*openai)();
  void (*set_openai)(const std::string &);
};
const Voice kVoices[] = {
    {"atis", "ATIS", "ATIS", settings::mistral_tts_voice_atis,
     settings::set_mistral_tts_voice_atis, settings::openai_tts_voice_atis,
     settings::set_openai_tts_voice_atis},
    {"tower", "Tour, radar", "Tower, radar", settings::mistral_tts_voice_tower,
     settings::set_mistral_tts_voice_tower, settings::openai_tts_voice_tower,
     settings::set_openai_tts_voice_tower},
    {"ground", "Sol", "Ground", settings::mistral_tts_voice_ground,
     settings::set_mistral_tts_voice_ground, settings::openai_tts_voice_ground,
     settings::set_openai_tts_voice_ground},
};

void fill_voices(SettingsModel &m, bool fr) {
  const std::string mode = settings::backend_mode();
  if (mode != "mistral" && mode != "openai")
    return;
  const bool mistral = mode == "mistral";
  const auto &all = mistral ? models_catalog::mistral_voice_options()
                            : models_catalog::openai_voice_options();
  for (const Voice &v : kVoices) {
    const std::string id = mistral ? v.mistral() : v.openai();
    std::string name = id;
    for (const auto &o : all)
      if (o.id == id)
        name = o.label.substr(0, o.label.find(" - "));
    m.voices.push_back(
        {v.role, pick(fr, v.label_fr, v.label_en), name, true, false});
  }
}

void step_voice(const std::string &role, int by) {
  const bool mistral = settings::backend_mode() == "mistral";
  const auto &all = mistral ? models_catalog::mistral_voice_options()
                            : models_catalog::openai_voice_options();
  if (all.empty())
    return;
  for (const Voice &v : kVoices) {
    if (role != v.role)
      continue;
    const std::string id = mistral ? v.mistral() : v.openai();
    const int n = static_cast<int>(all.size());
    int at = 0;
    for (int i = 0; i < n; ++i)
      if (all[static_cast<std::size_t>(i)].id == id)
        at = i;
    const auto &to = all[static_cast<std::size_t>((at + by + n) % n)].id;
    (mistral ? v.set_mistral : v.set_openai)(to);
    settings::save();
  }
}

void set_profile(const std::string &profile) {
  if (profile == settings::atc_profile())
    return;
  settings::set_atc_profile(profile);
  settings::save();
  atc_templates::reload();
  flight_phase::reload();
  phraseology_hints::reload();
  ui_strings::reload();
  airport_vrps::reload();
  if (settings::backend_mode() == "local")
    restart_voice();
}

void fill_advanced(SettingsModel &m, bool fr) {
  m.advanced = switches(kAdvanced, fr);
  const std::string mode = settings::backend_mode();
  m.engines = {{"mistral", "Mistral", "", mode == "mistral", false},
               {"openai", "OpenAI", "", mode == "openai", false}};
#ifdef XPWELLYS_USE_LOCAL_INFERENCE
  m.engines.push_back({"local", "Local", "", mode == "local", false});
#endif
  m.unsupported = mode != "mistral";
  fill_voices(m, fr);
  const bool us = settings::atc_profile() == "US";
  m.profiles = {{"EU", "Europe", "", !us, false}, {"US", "USA", "", us, false}};
  if (mode == "mistral")
    for (const auto &o : models_catalog::mistral_lm_options()) {
      // "mistral-small-latest" -> "small"
      const auto a = o.id.find('-');
      const auto b = o.id.rfind('-');
      if (o.id.compare(0, 8, "mistral-") == 0 && a < b)
        m.models.push_back({o.id, o.id.substr(a + 1, b - a - 1), "",
                            o.id == settings::mistral_lm_model(), false});
    }

}

bool radio_free() {
  return atc_session::ptt_state() == atc_session::PTTState::IDLE;
}

void start_mic_test() {
  if (s_test != MicTest::Idle || !radio_free())
    return;
  s_test = MicTest::Recording;
  s_test_start = s_wall;
  audio_recorder::start_recording();
}

std::string test_note(bool fr) {
  if (s_test == MicTest::Recording)
    return pick(fr, "Parlez maintenant...", "Speak now...");
  if (s_test == MicTest::Playing)
    return pick(fr, "Voici ce qui a été entendu.", "This is what was heard.");
  return s_test_heard ? "" : pick(fr, "Rien n'a été enregistré.",
                                  "Nothing was recorded.");
}

void paste_key(bool fr) {
  std::string key = ui::clipboard::read_system_text();
  key.erase(std::remove_if(key.begin(), key.end(),
                           [](unsigned char c) { return std::isspace(c); }),
            key.end());
  const bool plausible =
      key.size() >= kMinKeyLength && key.size() < 256 &&
      std::all_of(key.begin(), key.end(),
                  [](unsigned char c) { return c > 32 && c < 127; });
  if (!plausible) {
    s_key_note = pick(fr, "Le presse-papiers ne contient pas une clé.",
                      "The clipboard does not hold a key.");
    return;
  }
  if (!settings::save_mistral_api_key(key)) {
    s_key_note = pick(fr, "La clé n'a pas pu être enregistrée.",
                      "The key could not be saved.");
    return;
  }
  s_key_note = pick(fr, "Clé enregistrée.", "Key saved.");
  restart_voice();
}

void step_volume(float by) {
  settings::set_volume(std::clamp(settings::volume() + by, 0.0f, 1.0f));
  settings::save();
}

} // namespace

void fill_settings_model(SettingsModel &m, bool fr) {
  m.key_saved = settings::mistral_api_key_saved();
  m.key_confirm = s_key_confirm;
  m.key_note = s_key_note;
  fill_navdata(m, fr);
  m.callsign = settings::pilot_callsign_raw();
  m.callsign_spoken = settings::pilot_callsign();
  m.com2 = settings::active_com() == 2;
  m.volume =
      std::to_string(std::lround(settings::volume() * 100.0f)) + "%";
  m.atc = switches(kAtc, fr);
  m.open = s_open;
  m.callsign_opentbm = !m.callsign.empty() &&
                       m.callsign == opentbm_link::registration();
  m.test_note = test_note(fr);
  if (s_open)
    fill_advanced(m, fr);
}

bool settings_action(const std::string &action, const std::string &arg,
                     bool fr) {
  const bool confirming = s_key_confirm;
  s_key_confirm = false; // any other button cancels
  s_key_note.clear();
  if (action == "key_paste") {
    paste_key(fr);
  } else if (action == "key_delete") {
    if (!confirming) {
      s_key_confirm = true;
      return true;
    }
    settings::delete_mistral_api_key();
    s_key_note = pick(fr, "Clé supprimée.", "Key removed.");
    restart_voice();
  } else if (action == "com") {
    settings::set_active_com(arg == "2" ? 2 : 1);
    settings::save();
  } else if (action == "volume") {
    step_volume(arg == "+" ? 0.1f : -0.1f);
  } else if (action == "switch") {
    return flip(kAtc, arg) || flip(kAdvanced, arg);
  } else if (action == "advanced") {
    s_open = !s_open;
  } else if (action == "engine") {
    settings::set_backend_mode(arg);
    settings::save();
    restart_voice();
    atc_session::reset_atis_cooldown();
  } else if (action == "model") {
    settings::set_mistral_lm_model(arg);
    settings::save();
    restart_voice();
  } else if (action == "profile") {
    set_profile(arg);
  } else if (action == "voice_next" || action == "voice_prev") {
    step_voice(arg, action == "voice_next" ? 1 : -1);
  } else if (action == "test_mic") {
    start_mic_test();
  } else if (action == "test_speaker") {
    audio_player::play_ptt_click();
  } else if (action == "disregard") {
    atc_state_machine::disregard(xplane_context::get(), flight_phase::get(),
                                 s_wall);
  } else {
    s_key_confirm = confirming;
    return false;
  }
  return true;
}

void settings_tick(double wall_secs) {
  s_wall = wall_secs;
  if (s_test == MicTest::Idle)
    return;
  if (!radio_free()) { // the pilot talks to ATC: the recorder is theirs
    s_test = MicTest::Idle;
    return;
  }
  if (s_test == MicTest::Playing) {
    if (!audio_player::is_playing())
      s_test = MicTest::Idle;
    return;
  }
  if (wall_secs - s_test_start < kTestSecs)
    return;
  audio_recorder::stop_recording();
  const auto wav = audio_recorder::encode_wav();
  s_test_heard = !wav.empty();
  s_test = s_test_heard ? MicTest::Playing : MicTest::Idle;
  if (s_test_heard)
    audio_player::play_wav(wav, settings::volume());
}

void settings_commit(const std::string &field, const std::string &value,
                     bool) {
  if (field == "s_callsign") {
    if (!value.empty() && value != settings::pilot_callsign_raw()) {
      settings::set_pilot_callsign_raw(value);
      settings::save();
      if (!atc_state_machine::ifr_clearance_given())
        atc_state_machine::set_session_callsign(settings::pilot_callsign());
    }
  }
}

} // namespace atc_ui2
