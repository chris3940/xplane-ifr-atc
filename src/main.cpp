/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 thWelly & Claude (Anthropic)
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#include <cstdio>
#include <cstdlib>
#include <ctime>

#include <XPLMDataAccess.h>
#include <XPLMDisplay.h>
#include <XPLMMenus.h>
#include <XPLMPlugin.h>
#include <XPLMProcessing.h>
#include <XPLMUtilities.h>

#include "atc/atc_session.hpp"
#include "atc/atc_state_machine.hpp"
#include "atc/atc_templates.hpp"
#include "atc/atis_generator.hpp"
#include "atc/flight_phase.hpp"
#include "atc/phraseology_hints.hpp"
#include "atc/traffic_dialog.hpp"
#include "audio/audio_player.hpp"
#include "audio/audio_recorder.hpp"
#include "audio/ptt_input.hpp"
#include "backends/downloader.hpp"
#include "backends/loader.hpp"
#include "backends/manager.hpp"
#include "backends/opentbm_link.hpp"
#include "backends/simbrief_client.hpp"
#include "core/logging.hpp"
#include "core/xplane_context.hpp"
#include "data/airport_overrides.hpp"
#include "data/airport_vrps.hpp"
#include "data/airspace_db.hpp"
#include "data/mora_db.hpp"
#include "data/msa_db.hpp"
#include "data/navdata_source.hpp"
#include "data/openair_db.hpp"
#include "data/traffic_context.hpp"
#include "persistence/model_paths.hpp"
#include "persistence/settings.hpp"
#include "ui/atc_ui.hpp"
#if ATC_HAS_UI2
#include "ui2/atc_window.hpp"
#endif
#include "ui/ui_strings.hpp"

static XPLMMenuID menu_id = nullptr;
static int menu_container_idx = -1;
static XPLMCommandRef cmd_atc_panel_ = nullptr;
// EVERY CALLBACK X-PLANE HOLDS MUST BE HANDED BACK BEFORE THE .xpl IS UNLOADED.
//
// The handle used to be a local in XPluginStart, so the flight loop could not be
// destroyed even in principle: X-Plane kept calling a function inside a library
// it was about to unmap, and the quit sequence crashed the moment our plugin was
// unloaded (user, 2026-12-12 -- "Unloading plugin IFR AI ATC" then "This
// application has crashed!", with no worker thread running and both background
// caches long finished). [C. P. Potter]
static XPLMFlightLoopID flight_loop_id_ = nullptr;

static void menu_handler(void *, void *item_ref) {
  intptr_t idx = reinterpret_cast<intptr_t>(item_ref);
  if (idx == 0)
    atc_ui::toggle();
  else if (idx == 1)
    atc_ui::toggle_atc_panel();
  else if (idx == 2)
    atc_ui::reset_window_position();
#if ATC_HAS_UI2
  else if (idx == 3)
    atc_window::toggle();
#endif
}

static int atc_panel_cmd_handler(XPLMCommandRef, XPLMCommandPhase phase,
                                 void *) {
  if (phase == xplm_CommandBegin)
    atc_ui::toggle_atc_panel();
  return 0;
}

#if ATC_HAS_UI2
static XPLMCommandRef cmd_window_ = nullptr;
static int window_cmd_handler(XPLMCommandRef, XPLMCommandPhase phase, void *) {
  if (phase == xplm_CommandBegin)
    atc_window::toggle();
  return 0;
}
#endif

static int atis_check_counter_ = 0;
static int traffic_check_counter_ = 0;
static double last_elapsed_ = 0.0; // sim seconds (xplane_context::now_secs)

static XPLMDataRef dr_atc_verbose_ = nullptr;
static XPLMDataRef dr_atc_show_hist_ = nullptr;

static float flight_loop_cb(float, float, int, void *) {
  // Catch all exceptions inside the flight loop — X-Plane is C and
  // any std::exception that propagates out is a guaranteed crash.
  // Drain-callback-queue, ImGui draw paths inside atc_session::update
  // and worker callbacks could all throw under unexpected error
  // conditions; we'd rather log + skip a frame than terminate.
  try {
    // dt is SIM seconds, not wall seconds. xplane_context::update() maintains a
    // monotonic clock accumulated from sim/time/zulu_time_sec (see the comment
    // there): it scales with time acceleration and stops while paused, so every
    // countdown downstream stays proportional to the distance actually flown.
    // XPLMGetElapsedTime() -- the old source -- is a wall timer and did neither.
    // update() must therefore run BEFORE dt is derived. [C. P. Potter]
    xplane_context::update();
    const double now = xplane_context::get().now_secs;
    float dt = (last_elapsed_ > 0.0)
                   ? static_cast<float>(now - last_elapsed_)
                   : (1.0f / 60.0f);
    last_elapsed_ = now;

    flight_phase::update(xplane_context::get(), dt);
    // Check ATIS for updates ~1/s (every 60 frames)
    if (++atis_check_counter_ % 60 == 0)
      atis_generator::check_for_update(xplane_context::get());
    // Refresh traffic snapshot at ~2 Hz (every 30 frames at 60 FPS).
    // Reading 8 TCAS arrays + computing distance/bearing for up to 63
    // slots is cheap, but doing it per-frame is wasted work — UI is
    // gated behind debug_traffic and the engine doesn't consume the
    // snapshot at frame rate.
    if (++traffic_check_counter_ % 30 == 0)
      traffic_context::update();
    if (traffic_check_counter_ % 120 == 0)
      opentbm_link::update();
    ptt_input::update();
    backends::drain_callback_queue();
    atc_session::update();
#if ATC_HAS_UI2
    atc_window::update();
#endif

    if (settings::disable_default_atc()) {
      if (dr_atc_verbose_ && XPLMGetDatai(dr_atc_verbose_) != 0)
        XPLMSetDatai(dr_atc_verbose_, 0);
      if (dr_atc_show_hist_ && XPLMGetDatai(dr_atc_show_hist_) != 0)
        XPLMSetDatai(dr_atc_show_hist_, 0);
    }
  } catch (const std::exception &e) {
    logging::error("flight_loop_cb threw: %s", e.what());
  } catch (...) {
    logging::error("flight_loop_cb threw an unknown exception");
  }

  return -1.0f; // called every frame
}

PLUGIN_API int XPluginStart(char *name, char *sig, char *desc) {
  // Required for X-Plane installs on external volumes — without it the SDK
  // returns HFS paths that lose the /Volumes/<name>/ mount prefix when
  // naively converted to POSIX, causing all file I/O to fail.
  XPLMEnableFeature("XPLM_USE_NATIVE_PATHS", 1);

#ifdef XP_WELLYS_ATC_VERSION
  std::snprintf(name, 256, "IFR AI ATC v%s", XP_WELLYS_ATC_VERSION);
#else
  std::snprintf(name, 256, "IFR AI ATC");
#endif
  std::snprintf(sig, 256, "ch.thWelly.wellys_atc");
  std::snprintf(desc, 256, "AI-powered ATC voice communication for VFR and IFR");

  logging::set_sink(&XPLMDebugString);
  // Build stamp so the running build is ALWAYS identifiable in Log.txt (the tester flies
  // on a separate PC -- recurring "which build did I deploy?" uncertainty). The Makefile
  // touches this TU before every build so __DATE__/__TIME__ refresh. [C. P. Potter]
  logging::info("Plugin started (built %s %s)", __DATE__, __TIME__);

  // Seed the PRNG used by probability-gated ATC choices (SID direct-to,
  // STAR direct-to, target-fix selection). Without seeding, std::rand()
  // uses the default seed 1 every launch, so std::rand()%5 returns the
  // same value on every process boot — the 20% "gate" then fires either
  // 100% or 0% of the time (deterministic per launch), never actually
  // randomising the flow. Seed from wall-clock time so successive
  // launches vary.
  std::srand(static_cast<unsigned>(std::time(nullptr)));

  settings::init();
  atc_templates::init();
  phraseology_hints::init();
  ui_strings::init();
  airport_vrps::init();
  // Resolve <plugin>/Resources/ paths early: the openair overlay
  // (airspace+.txt, below) is located relative to the plugin root, and the
  // loader/downloader read models_dir() from it later.
  model_paths::init();
  // Per-airport overrides (weather-gated preferred approach, runway config).
  airport_overrides::init(
      model_paths::plugin_root().empty()
          ? std::string()
          : model_paths::plugin_root() + "/Resources/airport+.json");
  {
    char raw[2048] = {};
    XPLMGetSystemPath(raw);
    std::string sys(raw);
#if defined(__APPLE__)
    if (sys.find(':') != std::string::npos &&
        sys.find('/') == std::string::npos) {
      auto colon = sys.find(':');
      std::string posix = sys.substr(colon + 1);
      for (char &c : posix)
        if (c == ':')
          c = '/';
      sys = "/" + posix;
    }
#endif
    // Ensure exactly one trailing separator. XPLMGetSystemPath returns a
    // trailing backslash on Windows (native paths), a slash on mac/Linux;
    // accept either so we don't produce a "\/" double separator.
    if (!sys.empty() && sys.back() != '/' && sys.back() != '\\')
      sys += '/';
    opentbm_link::init(sys);
    navdata_source::init(sys, settings::force_default_navdata());
    const navdata_source::Sources &nav = navdata_source::current();
    airspace_db::init(nav.atc_file);
    // Base vendor airspace + optional hand-maintained overlay shipped in the
    // plugin (sub-CTAs, cross-border delegation). Overlay wins on same name.
    const std::string overlay =
        model_paths::plugin_root().empty()
            ? std::string()
            : model_paths::plugin_root() + "/Resources/airspace+.txt";
    openair_db::init(nav.airspace_file, overlay);
    // Altitude protection under radar vectors, in order of precedence: the MSA
    // sectors published around a procedure, then grid MORA as the worldwide
    // fallback where no MSA sector covers the position. Both return 0 for "no
    // value available", never for "no minimum" -- see the headers.
    msa_db::init(nav.msa_file);
    mora_db::init(nav.mora_file);
  }
  xplane_context::init();
  traffic_context::init();
  flight_phase::init();
  atis_generator::init();
  audio_recorder::init();
  audio_player::init();
  backends::init();
  // model_paths::init() already ran above (moved before openair_db so the
  // airspace+.txt overlay path resolves). The loader (model SHA256 + backend
  // instantiation) and downloader (P5) read models_dir() from it.
  atc_state_machine::init();
  traffic_dialog::init();
  atc_ui::init();

  // DataRefs for silencing X-Plane's default ATC
  dr_atc_verbose_ = XPLMFindDataRef("sim/atc/atc_verbose");
  dr_atc_show_hist_ = XPLMFindDataRef("sim/atc/atc_show_hist");

  // Flight loop
  XPLMCreateFlightLoop_t loop_params{};
  loop_params.structSize = sizeof(loop_params);
  loop_params.phase = xplm_FlightLoop_Phase_AfterFlightModel;
  loop_params.callbackFunc = flight_loop_cb;
  flight_loop_id_ = XPLMCreateFlightLoop(&loop_params);
  XPLMScheduleFlightLoop(flight_loop_id_, -1.0f, true);

  // ATC Panel command (bindable via X-Plane keyboard/joystick settings)
  cmd_atc_panel_ =
      XPLMCreateCommand("xplane_ifr_atc/atc_panel", "Toggle ATC Commands Panel");
  XPLMRegisterCommandHandler(cmd_atc_panel_, atc_panel_cmd_handler, 1, nullptr);

  // Menu
  menu_container_idx =
      XPLMAppendMenuItem(XPLMFindPluginsMenu(), "IFR AI ATC", nullptr, 0);
  menu_id = XPLMCreateMenu("IFR AI ATC", XPLMFindPluginsMenu(),
                           menu_container_idx, menu_handler, nullptr);
  // NOLINTBEGIN(performance-no-int-to-ptr)
#if ATC_HAS_UI2
  cmd_window_ = XPLMCreateCommand("xplane_ifr_atc/window",
                                  "Open or close the IFR AI ATC window");
  XPLMRegisterCommandHandler(cmd_window_, window_cmd_handler, 1, nullptr);
  XPLMAppendMenuItem(menu_id, "IFR AI ATC window",
                     reinterpret_cast<void *>(uintptr_t{3}), 0);
  XPLMAppendMenuSeparator(menu_id);
  XPLMAppendMenuItem(menu_id, "Former window", nullptr, 0);
#else
  XPLMAppendMenuItem(menu_id, "Open / Close", nullptr, 0);
#endif
  XPLMAppendMenuItem(menu_id, "ATC Commands",
                     reinterpret_cast<void *>(uintptr_t{1}), 0);
  XPLMAppendMenuItem(menu_id, "Reset Window Position",
                     reinterpret_cast<void *>(uintptr_t{2}), 0);
  // NOLINTEND(performance-no-int-to-ptr)

  return 1;
}

PLUGIN_API void XPluginStop() {
  logging::info("Shutdown: XPluginStop entered");
  // FIRST, AND BEFORE ANY MODULE IS TORN DOWN. Everything below this point
  // destroys state the flight loop reads every frame; the loop has to be gone
  // before that starts, not after. The command handler is a raw function
  // pointer into this library -- left registered, it dangles the instant the
  // .xpl is unmapped. ptt_input already hands its two commands back in
  // XPluginDisable; this one was never handed back anywhere. [C. P. Potter]
  if (flight_loop_id_) {
    XPLMDestroyFlightLoop(flight_loop_id_);
    flight_loop_id_ = nullptr;
  }
#if ATC_HAS_UI2
  if (cmd_window_) {
    XPLMUnregisterCommandHandler(cmd_window_, window_cmd_handler, 1, nullptr);
    cmd_window_ = nullptr;
  }
#endif
  if (cmd_atc_panel_) {
    XPLMUnregisterCommandHandler(cmd_atc_panel_, atc_panel_cmd_handler, 1,
                                 nullptr);
    cmd_atc_panel_ = nullptr;
  }
  if (menu_id) {
    XPLMDestroyMenu(menu_id);
    menu_id = nullptr;
  }

  // A crash anywhere in the chain below used to leave Log.txt completely
  // silent between "Unloading plugin IFR AI ATC" and X-Plane's crash banner,
  // so there was no way to tell WHICH module faulted. Each step now names
  // itself first; the last line printed is the module that died.
  // [C. P. Potter]
  const auto step = [](const char *name) {
    logging::info("Shutdown: %s", name);
  };

#if ATC_HAS_UI2
  step("atc_window");
  atc_window::stop();
#endif
  step("atc_ui");
  atc_ui::stop();
  step("atc_state_machine");
  atc_state_machine::stop();
  step("traffic_dialog");
  traffic_dialog::stop();
  // backends::stop() joins worker threads + drops registered backends.
  // Must run before audio_player::stop() so an in-flight TTS callback
  // does not hand a buffer to a torn-down audio path.
  step("backends");
  backends::stop();
  step("audio_player");
  audio_player::stop();
  step("audio_recorder");
  audio_recorder::stop();
  step("atis_generator");
  atis_generator::stop();
  step("flight_phase");
  flight_phase::stop();
  step("traffic_context");
  traffic_context::stop();
  step("xplane_context");
  xplane_context::stop();
  step("airspace_db");
  airspace_db::stop();
  step("openair_db");
  openair_db::stop();
  step("msa_db");
  msa_db::stop();
  step("mora_db");
  mora_db::stop();
  step("airport_vrps");
  airport_vrps::stop();
  step("ui_strings");
  ui_strings::stop();
  step("phraseology_hints");
  phraseology_hints::stop();
  step("atc_templates");
  atc_templates::stop();
  step("settings");
  settings::stop();

  logging::info("Plugin stopped");
}

PLUGIN_API int XPluginEnable() {
  try {
    ptt_input::init();
    atc_session::init();
    // Kick off the verification + load worker. SHA256 of the 2 GB
    // llama model takes a few seconds on M1; running this in the
    // foreground would freeze the X-Plane main thread, so the loader
    // runs on its own std::thread and writes status into a struct the
    // UI snapshots each frame. PTT is gated by `Status::all_ready()`,
    // so the user sees a "models not loaded" message until the worker
    // succeeds.
    backends::loader::start();
    return 1;
  } catch (const std::exception &e) {
    logging::error("XPluginEnable threw: %s", e.what());
    return 0;
  } catch (...) {
    logging::error("XPluginEnable threw an unknown exception");
    return 0;
  }
}

PLUGIN_API void XPluginDisable() {
  ptt_input::stop();
  atc_session::stop();
  // Joins a SimBrief OFP fetch still in flight. Same rule as the loader
  // below: no worker of ours may be running when the .xpl is unmapped.
  simbrief_client::stop();
  opentbm_link::stop();
  // Stop downloader first — its worker may call loader::start()
  // when a download finishes; doing it the other way round risks
  // re-spawning the loader thread between loader::stop() and the
  // downloader's last enqueue.
  backends::downloader::stop();
  // Joins the verification / load worker before the .xpl unloads —
  // matches the no-threads-survive-XPluginDisable rule.
  backends::loader::stop();
}

PLUGIN_API void XPluginReceiveMessage(XPLMPluginID, int, void *) {}
