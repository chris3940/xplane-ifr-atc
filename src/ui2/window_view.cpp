/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#include "ui2/window_view.hpp"

#include "ui2/gl2_renderer.hpp"

#include <RmlUi/Core.h>

#include <cctype>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iterator>

namespace atc_ui2 {

namespace {

using Clock = std::chrono::steady_clock;

// RmlUi warns when a list shrinks under its rows: it never does, and the
// document hides the rows without a label.
template <class T>
void keep_length(std::vector<T> &now, const std::vector<T> &before) {
  if (now.size() < before.size())
    now.resize(before.size());
}
template <class T> void keep_length(T &, const T &) {}

template <class M> void never_shrink(M &now, const M &before) {
  M::each([&](const char *, auto member) {
    keep_length(now.*member, before.*member);
  });
}

template <class T> void register_list(Rml::DataModelConstructor &c) {
  if (auto type = c.RegisterStruct<T>())
    T::each([&](const char *name, auto member) {
      type.RegisterMember(name, member);
    });
  c.RegisterArray<std::vector<T>>();
}

template <class M> bool bind_all(Rml::DataModelConstructor &c, M &model) {
  bool ok = true;
  M::each([&](const char *name, auto member) {
    ok = c.Bind(name, &(model.*member)) && ok;
  });
  return ok;
}

std::string slurp(const std::string &path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// Keeps one side of every [[French||English]]. False on a malformed pair.
bool translate(std::string &rml, bool french) {
  for (std::size_t i; (i = rml.find("[[")) != std::string::npos;) {
    const std::size_t bar = rml.find("||", i);
    const std::size_t end = rml.find("]]", i);
    if (end == std::string::npos || bar == std::string::npos || bar > end)
      return false;
    rml.replace(i, end + 2 - i,
                french ? rml.substr(i + 2, bar - i - 2)
                       : rml.substr(bar + 2, end - bar - 2));
  }
  return true;
}

struct System : Rml::SystemInterface {
  std::function<void(const std::string &)> log;
  Clock::time_point t0 = Clock::now();
  double GetElapsedTime() override {
    return std::chrono::duration<double>(Clock::now() - t0).count();
  }
  bool LogMessage(Rml::Log::Type type, const Rml::String &message) override {
    if (type <= Rml::Log::LT_WARNING && log)
      log(message);
    return true;
  }
};

} // namespace

struct WindowView::Impl {
  Gl2Renderer gl;
  System sys;
  Io io;
  Rml::Context *ctx = nullptr;
  Rml::ElementDocument *doc = nullptr;
  Rml::DataModelHandle handle;
  FlightModel model;
  RadioModel radio;
  PlanModel plan;
  SettingsModel settings;
  std::string edited; // text field that will be committed when left
  bool up = false, dirty = true, inside = false;
  int redraws = 0;
  float ms = 0.0f, density = 1.0f;

  bool bind() {
    Rml::DataModelConstructor c = ctx->CreateDataModel("flight");
    if (!c)
      return false;
    register_list<Chip>(c);
    register_list<Option>(c);
    register_list<Freq>(c);
    register_list<Line>(c);
    register_list<Fix>(c);
    const bool ok = bind_all(c, model) && bind_all(c, radio) &&
                    bind_all(c, plan) && bind_all(c, settings);
    c.BindEventCallback("act", [this](Rml::DataModelHandle, Rml::Event &,
                                      const Rml::VariantList &args) {
      if (args.empty())
        return;
      io.act(args[0].Get<Rml::String>(),
             args.size() > 1 ? args[1].Get<Rml::String>() : Rml::String());
      refresh(true);
    });
    handle = c.GetModelHandle();
    return ok;
  }

  void refresh(bool force) {
    FlightModel now;
    io.fill(now);
    never_shrink(now, model);
    RadioModel r = radio;
    PlanModel p = plan;
    SettingsModel set = settings;
    if (now.tab == "freq")
      reread(r, radio, io.fill_frequencies);
    else if (now.tab == "radio")
      reread(r, radio, io.fill_radio);
    else if (now.tab == "plan")
      reread(p, plan, io.fill_plan);
    else if (now.tab == "settings")
      reread(set, settings, io.fill_settings);
    // Never under the pilot's fingers.
    if (edited == "r_text")
      r.text = radio.text;
    else if (edited == "p_pilot_id")
      p.pilot_id = plan.pilot_id;
    else if (edited == "s_callsign")
      set.callsign = settings.callsign;
    if (!force && now == model && r == radio && p == plan && set == settings)
      return;
    model = std::move(now);
    radio = std::move(r);
    plan = std::move(p);
    settings = std::move(set);
    if (handle)
      handle.DirtyAllVariables();
    dirty = true;
  }

  template <class M>
  static void reread(M &now, const M &before,
                     const std::function<void(M &)> &fill) {
    now = M{};
    fill(now);
    never_shrink(now, before);
  }

  Rml::Element *field() const {
    Rml::Element *e = ctx != nullptr ? ctx->GetFocusElement() : nullptr;
    return e != nullptr && e->GetTagName() == "input" ? e : nullptr;
  }

  void commit(const std::string &name, bool enter) {
    io.commit(name,
              name == "r_text"       ? radio.text
              : name == "p_pilot_id" ? plan.pilot_id
                                     : settings.callsign,
              enter);
  }

  // The focus may have moved: the field that was left is committed.
  void settle() {
    const Rml::Element *e = field();
    const std::string now = e != nullptr ? e->GetId() : std::string();
    if (now == edited)
      return;
    const std::string left = edited;
    if (!left.empty())
      commit(left, false);
    edited = now;
    refresh(true);
  }
};

WindowView::WindowView() : p_(new Impl) {}
WindowView::~WindowView() { stop(); }

bool WindowView::start(const std::string &ui_dir, bool french, Io io) {
  Impl &m = *p_;
  m.io = std::move(io);
  m.sys.log = m.io.log;
  std::string rml = slurp(ui_dir + "/window.rml");
  if (rml.empty()) {
    m.io.log("missing file: " + ui_dir + "/window.rml");
    return false;
  }
  if (!translate(rml, french)) {
    m.io.log("untranslated text in window.rml");
    return false;
  }
  Rml::SetSystemInterface(&m.sys);
  Rml::SetRenderInterface(&m.gl);
  if (!Rml::Initialise()) {
    m.io.log("RmlUi does not start");
    return false;
  }
  m.up = true;
  using Style = Rml::Style::FontStyle;
  using Weight = Rml::Style::FontWeight;
  if (!Rml::LoadFontFace(ui_dir + "/B612-Regular.ttf", "B612", Style::Normal,
                         Weight::Normal, true) ||
      !Rml::LoadFontFace(ui_dir + "/B612-Bold.ttf", "B612", Style::Normal,
                         Weight::Bold)) {
    m.io.log("font B612 missing in " + ui_dir);
    return false;
  }
  m.refresh(true);
  m.ctx = Rml::CreateContext("ifr_atc_window", {460, 640});
  if (m.ctx == nullptr || !m.bind()) {
    m.io.log("data model refused");
    return false;
  }
  m.doc = m.ctx->LoadDocumentFromMemory(rml, ui_dir + "/window.rml");
  if (m.doc == nullptr) {
    m.io.log("document refused");
    return false;
  }
  m.doc->Show();
  return true;
}

void WindowView::stop() {
  if (!p_->up)
    return;
  p_->up = false;
  Rml::Shutdown();
  p_->gl.destroy();
  p_->ctx = nullptr;
  p_->doc = nullptr;
  p_->handle = {};
}

void WindowView::poll() {
  if (p_->ctx != nullptr)
    p_->refresh(false);
}

bool WindowView::draw(int width_px, int height_px, float density) {
  Impl &m = *p_;
  if (m.ctx == nullptr)
    return false;
  if (m.ctx->GetDimensions() != Rml::Vector2i(width_px, height_px) ||
      std::fabs(density - m.density) > 0.001f) {
    m.density = density;
    m.ctx->SetDensityIndependentPixelRatio(density);
    m.ctx->SetDimensions({width_px, height_px});
    m.dirty = true;
  }
  if (!m.dirty)
    return true;
  const auto t0 = Clock::now();
  m.ctx->Update();
  if (!m.gl.begin(width_px, height_px))
    return false;
  m.ctx->Render();
  m.gl.end();
  m.dirty = m.ctx->GetNextUpdateDelay() <= 0.0; // an animation is running
  ++m.redraws;
  m.ms = std::chrono::duration<float, std::milli>(Clock::now() - t0).count();
  return true;
}

unsigned WindowView::texture() const { return p_->gl.texture(); }
int WindowView::redraws() const { return p_->redraws; }
float WindowView::last_draw_ms() const { return p_->ms; }
const char *WindowView::error() const { return p_->gl.error(); }

int WindowView::content_height() const {
  if (p_->doc == nullptr)
    return 0;
  Rml::Element *e = p_->doc->GetElementById("content");
  return e == nullptr ? 0
                      : static_cast<int>(std::ceil(
                            e->GetBox().GetSize(Rml::BoxArea::Margin).y /
                            p_->density));
}

void WindowView::mouse_move(int x, int y) {
  if (p_->ctx == nullptr)
    return;
  const Rml::Element *before = p_->ctx->GetHoverElement();
  p_->ctx->ProcessMouseMove(x, y, 0);
  if (p_->ctx->GetHoverElement() != before)
    p_->dirty = true; // hover colours
  p_->inside = true;
}

void WindowView::mouse_button(bool down) {
  if (p_->ctx == nullptr)
    return;
  if (down)
    p_->ctx->ProcessMouseButtonDown(0, 0);
  else
    p_->ctx->ProcessMouseButtonUp(0, 0);
  p_->settle();
  p_->dirty = true;
}

bool WindowView::wants_keyboard() const { return p_->field() != nullptr; }

void WindowView::leave_field() {
  if (Rml::Element *e = p_->field()) {
    e->Blur();
    p_->settle();
    p_->dirty = true;
  }
}

void WindowView::key(Key k) {
  Rml::Element *e = p_->field();
  if (e == nullptr)
    return;
  if (k == Key::Enter || k == Key::Escape) {
    p_->ctx->Update(); // the text typed reaches the model
    const std::string id = e->GetId();
    if (k == Key::Enter)
      p_->commit(id, true);
    p_->edited.clear(); // Escape: the stored value comes back
    e->Blur();
    p_->refresh(true);
    return;
  }
  using namespace Rml::Input;
  static const KeyIdentifier kIds[] = {KI_BACK, KI_DELETE, KI_LEFT, KI_RIGHT,
                                       KI_HOME, KI_END,    KI_RETURN,
                                       KI_ESCAPE, KI_TAB};
  const KeyIdentifier id = kIds[static_cast<int>(k)];
  p_->ctx->ProcessKeyDown(id, 0);
  p_->ctx->ProcessKeyUp(id, 0);
  p_->settle();
  p_->dirty = true;
}

void WindowView::type(unsigned char c) {
  const Rml::Element *e = p_->field();
  if (e == nullptr || c >= 128)
    return;
  const std::string id = e->GetId();
  if (id == "r_text") {
    if (c >= 32 && c < 127) {
      p_->ctx->ProcessTextInput(static_cast<Rml::Character>(c));
      p_->dirty = true;
    }
    return;
  }
  if (id == "p_pilot_id" ? std::isdigit(c) == 0
                         : std::isalnum(c) == 0 && c != '-')
    return;
  p_->ctx->ProcessTextInput(static_cast<Rml::Character>(std::toupper(c)));
  p_->dirty = true;
}

void WindowView::mouse_leave() {
  if (p_->ctx == nullptr || !p_->inside)
    return;
  p_->ctx->ProcessMouseLeave();
  p_->inside = false;
  p_->dirty = true;
}

void WindowView::wheel(float notches) {
  if (p_->ctx == nullptr)
    return;
  p_->ctx->ProcessMouseWheel(Rml::Vector2f(0, notches), 0);
  p_->dirty = true;
}

bool WindowView::click(const std::string &selector) {
  p_->ctx->Update();
  Rml::Element *e = p_->doc->QuerySelector(selector);
  if (e == nullptr || !e->IsVisible(true))
    return false;
  e->ScrollIntoView(
      Rml::ScrollIntoViewOptions(Rml::ScrollAlignment::Nearest));
  p_->ctx->Update();
  const Rml::Vector2f at = e->GetAbsoluteOffset(Rml::BoxArea::Border) +
                           e->GetBox().GetSize(Rml::BoxArea::Border) * 0.5f;
  mouse_move(static_cast<int>(at.x), static_cast<int>(at.y));
  mouse_button(true);
  mouse_button(false);
  return true;
}

} // namespace atc_ui2
