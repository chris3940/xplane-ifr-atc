/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#ifndef UI2_WINDOW_VIEW_HPP
#define UI2_WINDOW_VIEW_HPP

#include "ui2/flight_model.hpp"
#include "ui2/plan_model.hpp"
#include "ui2/radio_model.hpp"
#include "ui2/settings_model.hpp"

#include <functional>
#include <memory>
#include <string>

// The plugin window: Resources/ui/window.rml laid out by RmlUi and drawn into a
// texture. No SDK, so the same code runs in the plugin (atc_window.cpp) and
// off-screen (tools/ui_check). [C. P. Potter]
namespace atc_ui2 {

enum class Key { Back, Delete, Left, Right, Home, End, Enter, Escape, Tab };

class WindowView {
public:
  struct Io {
    std::function<void(FlightModel &)> fill;
    // Called only while the tab that shows them is open.
    std::function<void(RadioModel &)> fill_frequencies, fill_radio;
    std::function<void(PlanModel &)> fill_plan;
    std::function<void(SettingsModel &)> fill_settings;
    std::function<void(const std::string &action, const std::string &arg)> act;
    // A text field was left, or validated with Enter.
    std::function<void(const std::string &field, const std::string &value,
                       bool enter)>
        commit;
    std::function<void(const std::string &)> log;
  };

  WindowView();
  ~WindowView();
  WindowView(const WindowView &) = delete;
  WindowView &operator=(const WindowView &) = delete;

  // Needs a current OpenGL context, like draw() and stop().
  bool start(const std::string &ui_dir, bool french, Io io);
  void stop();

  void poll(); // reads the data again
  // Redraws the texture if something changed. False on an OpenGL error.
  bool draw(int width_px, int height_px, float density);
  unsigned texture() const;
  int redraws() const;
  float last_draw_ms() const;
  int content_height() const; // in density-independent pixels, after draw()
  const char *error() const;

  // Texture pixels, y down.
  void mouse_move(int x, int y);
  void mouse_button(bool down);
  void mouse_leave();
  void wheel(float notches);
  bool wants_keyboard() const; // a text field has the focus
  void leave_field();
  void key(Key k);
  void type(unsigned char c); // Latin-1, as X-Plane gives it
  bool click(const std::string &selector); // checker: the element's centre

private:
  struct Impl;
  std::unique_ptr<Impl> p_;
};

} // namespace atc_ui2

#endif // UI2_WINDOW_VIEW_HPP
