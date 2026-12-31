/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#include "ui2/atc_window.hpp"

#include "core/logging.hpp"
#include "persistence/model_paths.hpp"
#include "ui2/flight_data.hpp"
#include "persistence/settings.hpp"
#include "ui2/plan_data.hpp"
#include "ui2/radio_data.hpp"
#include "ui2/settings_data.hpp"
#include "ui2/window_view.hpp"

#include <XPLMDataAccess.h>
#include <XPLMDisplay.h>
#include <XPLMGraphics.h>
#include <XPLMPlugin.h>
#include <XPLMProcessing.h>
#include <XPLMUtilities.h>

#if IBM
#include <windows.h>
#include <GL/gl.h>
#elif APL
#define GL_SILENCE_DEPRECATION 1
#include <OpenGL/gl.h>
#else
#include <GL/gl.h>
#endif

#include <algorithm>
#include <cmath>
#include <exception>
#include <memory>
#include <string>

namespace atc_window {

namespace {

constexpr int kWidth = 460;
constexpr int kHeight = 600;
constexpr int kCompactHeight = 64;
constexpr int kMinWidth = 430, kMaxWidth = 760, kMaxHeight = 1200;
constexpr double kPollSecs = 0.25;

XPLMWindowID s_window = nullptr;
std::unique_ptr<atc_ui2::WindowView> s_view;
bool s_failed = false;
bool s_compact = false;
std::string s_tab = "flight";
int s_full_height = kHeight; // the size the user gave the open window
bool s_resize = false;       // applied outside the click callback
float s_scale = 2.0f;
double s_next_poll = 0.0;
int s_logged_redraw = 0;
float s_worst_ms = 0.0f;

void fail(const std::string &why) {
  s_failed = true;
  logging::error("[window] %s -- the window stays empty, the other "
                 "windows are unaffected",
                 why.c_str());
}

void act(const std::string &action, const std::string &arg, bool french) {
  if (action == "fold") {
    s_compact = !s_compact;
    s_resize = true;
  } else if (action == "tab") {
    s_tab = arg;
  } else if (action == "plan" || action == "settings") {
    s_tab = action; // from a notice
  } else if (action == "standby") {
    atc_ui2::set_transfer_standby();
  } else if (!atc_ui2::radio_action(action, arg, french) &&
             !atc_ui2::plan_action(action, arg, french) &&
             !atc_ui2::settings_action(action, arg, french)) {
    logging::error("[window] unknown button '%s'", action.c_str());
  }
}

bool start_view() {
  const bool french = XPLMGetLanguage() == xplm_Language_French;
  atc_ui2::WindowView::Io io;
  io.fill = [french](atc_ui2::FlightModel &m) {
    m.compact = s_compact;
    m.tab = s_tab;
    m.version = std::string(XP_WELLYS_ATC_VERSION) + " - " __DATE__;
    atc_ui2::fill_flight_model(m, french);
  };
  io.fill_frequencies = [french](atc_ui2::RadioModel &m) {
    atc_ui2::fill_frequencies(m, french);
  };
  io.fill_radio = [french](atc_ui2::RadioModel &m) {
    atc_ui2::fill_radio_log(m, french);
  };
  io.fill_plan = [french](atc_ui2::PlanModel &m) {
    atc_ui2::fill_plan_model(m, french);
  };
  io.fill_settings = [french](atc_ui2::SettingsModel &m) {
    atc_ui2::fill_settings_model(m, french);
  };
  io.act = [french](const std::string &action, const std::string &arg) {
    act(action, arg, french);
  };
  io.commit = [](const std::string &field, const std::string &value,
                 bool enter) {
    atc_ui2::radio_commit(field, value, enter);
    atc_ui2::plan_commit(field, value, enter);
    atc_ui2::settings_commit(field, value, enter);
  };
  io.log = [](const std::string &text) {
    logging::info("[window] %s", text.c_str());
  };
  s_view = std::make_unique<atc_ui2::WindowView>();
  if (!s_view->start(model_paths::plugin_root() + "/Resources/ui", french,
                     io)) {
    fail("it does not start, see the line above");
    return false;
  }
  logging::info("[window] started, OpenGL %s",
                reinterpret_cast<const char *>(glGetString(GL_VERSION)));
  return true;
}

void apply_fold(int left, int top, int right, int bottom) {
  s_resize = false;
  if (s_compact)
    s_full_height = top - bottom;
  const int height = s_compact ? kCompactHeight : s_full_height;
  XPLMSetWindowResizingLimits(s_window, kMinWidth, kCompactHeight, kMaxWidth,
                              s_compact ? kCompactHeight : kMaxHeight);
  XPLMSetWindowGeometry(s_window, left, top, right, top - height);
}

void draw_view(XPLMWindowID window) {
  if (s_failed || (!s_view && !start_view()))
    return;
  int l = 0, t = 0, r = 0, b = 0;
  XPLMGetWindowGeometry(window, &l, &t, &r, &b);
  if (s_resize) {
    apply_fold(l, t, r, b);
    XPLMGetWindowGeometry(window, &l, &t, &r, &b);
  }
  if (s_view->wants_keyboard() && XPLMHasKeyboardFocus(window) == 0)
    s_view->leave_field(); // the pilot clicked elsewhere
  const double now = static_cast<double>(XPLMGetElapsedTime());
  if (now >= s_next_poll) {
    s_view->poll();
    s_next_poll = now + kPollSecs;
  }
  static XPLMDataRef s_ui_scale =
      XPLMFindDataRef("sim/graphics/misc/user_interface_scale");
  // Twice the screen's pixels: smooth rounded corners.
  s_scale = 2.0f * std::clamp(s_ui_scale ? XPLMGetDataf(s_ui_scale) : 1.0f,
                              1.0f, 2.0f);
  const auto px = [](int n) {
    return static_cast<int>(std::lround(static_cast<float>(n) * s_scale));
  };
  if (!s_view->draw(px(r - l), px(t - b), s_scale)) {
    fail(s_view->error());
    return;
  }
  if (s_view->redraws() != s_logged_redraw) {
    const bool first = s_logged_redraw == 0;
    s_logged_redraw = s_view->redraws();
    if (first || s_view->last_draw_ms() > s_worst_ms + 5.0f) {
      s_worst_ms = s_view->last_draw_ms();
      logging::info("[window] drawn in %.1f ms",
                    static_cast<double>(s_worst_ms));
    }
  }
  XPLMSetGraphicsState(0, 1, 0, 0, 1, 0, 0);
  XPLMBindTexture2d(static_cast<int>(s_view->texture()), 0);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); // the texture is premultiplied
  glColor4f(1, 1, 1, 1);
  glBegin(GL_QUADS);
  glTexCoord2f(0, 1);
  glVertex2i(l, t);
  glTexCoord2f(1, 1);
  glVertex2i(r, t);
  glTexCoord2f(1, 0);
  glVertex2i(r, b);
  glTexCoord2f(0, 0);
  glVertex2i(l, b);
  glEnd();
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

// X-Plane is C: nothing may be thrown through it.
template <class F> void guarded(F f) {
  if (s_failed)
    return;
  try {
    f();
  } catch (const std::exception &e) {
    fail(e.what());
  } catch (...) {
    fail("unknown exception");
  }
}

void on_draw(XPLMWindowID window, void *) {
  guarded([&] { draw_view(window); });
}

bool point_at(XPLMWindowID window, int x, int y) {
  if (!s_view || s_failed)
    return false;
  int l = 0, t = 0, r = 0, b = 0;
  XPLMGetWindowGeometry(window, &l, &t, &r, &b);
  s_view->mouse_move(
      static_cast<int>(static_cast<float>(x - l) * s_scale),
      static_cast<int>(static_cast<float>(t - y) * s_scale));
  return x >= l && x <= r && y >= b && y <= t;
}

int on_click(XPLMWindowID window, int x, int y, XPLMMouseStatus status,
             void *) {
  guarded([&] {
    point_at(window, x, y);
    if (s_view && status != xplm_MouseDrag)
      s_view->mouse_button(status == xplm_MouseDown);
    if (s_view && status == xplm_MouseDown)
      XPLMTakeKeyboardFocus(s_view->wants_keyboard() ? window : nullptr);
  });
  return 1;
}

int on_right_click(XPLMWindowID, int, int, XPLMMouseStatus, void *) {
  return 1;
}

int on_wheel(XPLMWindowID window, int x, int y, int axis, int clicks, void *) {
  guarded([&] {
    if (axis == 0 && point_at(window, x, y))
      s_view->wheel(static_cast<float>(-clicks));
  });
  return 1;
}

XPLMCursorStatus on_cursor(XPLMWindowID window, int x, int y, void *) {
  guarded([&] {
    if (!point_at(window, x, y) && s_view)
      s_view->mouse_leave();
  });
  return xplm_CursorDefault;
}

void press(char c, unsigned char vkey) {
  using atc_ui2::Key;
  switch (vkey) {
  case XPLM_VK_RETURN:
  case XPLM_VK_ENTER:
  case XPLM_VK_NUMPAD_ENT:
    s_view->key(Key::Enter);
    XPLMTakeKeyboardFocus(nullptr); // the keyboard flies the aircraft again
    return;
  case XPLM_VK_ESCAPE:
    s_view->key(Key::Escape);
    XPLMTakeKeyboardFocus(nullptr);
    return;
  case XPLM_VK_TAB:
    return s_view->key(Key::Tab);
  case XPLM_VK_BACK:
    return s_view->key(Key::Back);
  case XPLM_VK_DELETE:
    return s_view->key(Key::Delete);
  case XPLM_VK_LEFT:
    return s_view->key(Key::Left);
  case XPLM_VK_RIGHT:
    return s_view->key(Key::Right);
  case XPLM_VK_HOME:
    return s_view->key(Key::Home);
  case XPLM_VK_END:
    return s_view->key(Key::End);
  default:
    return s_view->type(static_cast<unsigned char>(c));
  }
}

void on_key(XPLMWindowID, char c, XPLMKeyFlags flags, char vkey, void *,
            int losing) {
  guarded([&] {
    if (!s_view)
      return;
    if (losing != 0)
      s_view->leave_field();
    else if ((flags & xplm_DownFlag) != 0)
      press(c, static_cast<unsigned char>(vkey));
  });
}

// Where the pilot left it, if that is still on a screen.
void place(XPLMCreateWindow_t &p, int l, int t, int r, int b) {
  p.left = l + 60;
  p.top = t - 100;
  p.right = p.left + kWidth;
  p.bottom = std::max(b + 40, p.top - kHeight);
  int kept[4] = {};
  if (!settings::view_rect(kept))
    return;
  const int width = kept[2] - kept[0], height = kept[1] - kept[3];
  const bool visible = kept[0] >= l - width / 2 && kept[2] <= r + width / 2 &&
                       kept[1] <= t && kept[1] >= b + 60;
  if (!visible || width < kMinWidth || width > kMaxWidth || height < 200 ||
      height > kMaxHeight)
    return;
  p.left = kept[0];
  p.top = kept[1];
  p.right = kept[2];
  p.bottom = kept[3];
}

void remember_place() {
  // Popped out, the rectangle is in other units.
  if (s_window == nullptr || XPLMWindowIsPoppedOut(s_window) != 0 ||
      XPLMWindowIsInVR(s_window) != 0)
    return;
  int l = 0, t = 0, r = 0, b = 0;
  XPLMGetWindowGeometry(s_window, &l, &t, &r, &b);
  if (s_compact)
    b = t - s_full_height;
  const int rect[4] = {l, t, r, b};
  settings::set_view_rect(rect);
  settings::save();
}

void create() {
  int l = 0, t = 0, r = 0, b = 0;
  XPLMGetScreenBoundsGlobal(&l, &t, &r, &b);
  XPLMCreateWindow_t p{};
  p.structSize = sizeof(p);
  place(p, l, t, r, b);
  p.visible = 1;
  p.drawWindowFunc = on_draw;
  p.handleMouseClickFunc = on_click;
  p.handleRightClickFunc = on_right_click;
  p.handleMouseWheelFunc = on_wheel;
  p.handleKeyFunc = on_key;
  p.handleCursorFunc = on_cursor;
  p.decorateAsFloatingWindow = xplm_WindowDecorationRoundRectangle;
  p.layer = xplm_WindowLayerFloatingWindows;
  s_window = XPLMCreateWindowEx(&p);
  XPLMSetWindowTitle(s_window, "IFR AI ATC");
  XPLMSetWindowPositioningMode(s_window, xplm_WindowPositionFree, -1);
  XPLMSetWindowResizingLimits(s_window, kMinWidth, kCompactHeight, kMaxWidth,
                              kMaxHeight);
}

} // namespace

void toggle() {
  if (s_window == nullptr) {
    create();
    return;
  }
  if (XPLMHasKeyboardFocus(s_window) != 0)
    XPLMTakeKeyboardFocus(nullptr);
  remember_place();
  XPLMSetWindowIsVisible(s_window, XPLMGetWindowIsVisible(s_window) ? 0 : 1);
}

void update() { atc_ui2::settings_tick(XPLMGetElapsedTime()); }

void stop() {
  if (s_window != nullptr) {
    remember_place();
    XPLMDestroyWindow(s_window);
    s_window = nullptr;
  }
  s_view.reset();
}

} // namespace atc_window
