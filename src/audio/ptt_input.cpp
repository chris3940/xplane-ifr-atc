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

#include "audio/ptt_input.hpp"
#include "atc/atc_session.hpp"

#include <XPLMUtilities.h>

namespace ptt_input {

// ── X-Plane Command ─────────────────────────────────────────────

static XPLMCommandRef ptt_cmd_ = nullptr;
// LEGACY ALIAS. The plugin was renamed from xp_wellys_atc to xplane_ifr_atc,
// and a push-to-talk binding lives in X-Plane's own preferences keyed by the
// COMMAND NAME -- no file of ours carries it, so renaming the command silently
// unbinds every user's yoke button. The old name is therefore still created and
// pointed at the same handler: existing bindings keep working, new installs
// bind the new name. Remove once nobody is on a pre-rename build.
// [C. P. Potter]
static XPLMCommandRef ptt_cmd_legacy_ = nullptr;

static int ptt_command_handler(XPLMCommandRef, XPLMCommandPhase phase, void *) {
  if (phase == xplm_CommandBegin) {
    atc_session::on_ptt_pressed();
  } else if (phase == xplm_CommandEnd) {
    atc_session::on_ptt_released();
  }
  return 0;
}

// ── Lifecycle ───────────────────────────────────────────────────

void init() {
  ptt_cmd_ =
      XPLMCreateCommand("xplane_ifr_atc/ptt", "IFR AI ATC: Push-to-Talk");
  XPLMRegisterCommandHandler(ptt_cmd_, ptt_command_handler, 1, nullptr);

  ptt_cmd_legacy_ = XPLMCreateCommand(
      "xp_wellys_atc/ptt", "IFR AI ATC: Push-to-Talk (legacy name)");
  XPLMRegisterCommandHandler(ptt_cmd_legacy_, ptt_command_handler, 1, nullptr);

  XPLMDebugString("[xplane_ifr_atc] PTT input initialized (X-Plane command "
                  "xplane_ifr_atc/ptt, legacy alias xp_wellys_atc/ptt)\n");
}

void stop() {
  if (ptt_cmd_) {
    XPLMUnregisterCommandHandler(ptt_cmd_, ptt_command_handler, 1, nullptr);
    ptt_cmd_ = nullptr;
  }
  if (ptt_cmd_legacy_) {
    XPLMUnregisterCommandHandler(ptt_cmd_legacy_, ptt_command_handler, 1,
                                 nullptr);
    ptt_cmd_legacy_ = nullptr;
  }
}

void update() {}

} // namespace ptt_input
