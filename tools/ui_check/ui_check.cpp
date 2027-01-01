// Runs the real Flight view off-screen (GLX pbuffer), checks its clicks and
// writes PPM pictures:  ui_check <ui dir> <out dir> [en]
#define GL_GLEXT_PROTOTYPES 1
#include <GL/gl.h>
#include <GL/glx.h>

#include "ui2/window_view.hpp"

#include <cstdio>
#include <string>
#include <vector>

using atc_ui2::FlightModel;
using atc_ui2::SettingsModel;
using atc_ui2::WindowView;

namespace {

constexpr float kScale = 2.0f;
int g_failures = 0;

void check(bool ok, const char *what) {
  std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
  g_failures += ok ? 0 : 1;
}

bool save(const WindowView &view, int w, int h, const std::string &path) {
  std::vector<unsigned char> px(static_cast<std::size_t>(w) * h * 4);
  glBindTexture(GL_TEXTURE_2D, view.texture());
  glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  std::FILE *f = std::fopen(path.c_str(), "wb");
  if (f == nullptr)
    return false;
  std::fprintf(f, "P6 %d %d 255\n", w, h);
  for (int y = h - 1; y >= 0; --y) // OpenGL starts at the bottom
    for (int x = 0; x < w; ++x)
      std::fwrite(&px[(static_cast<std::size_t>(y) * w + x) * 4], 1, 3, f);
  std::fclose(f);
  return true;
}

FlightModel base() {
  FlightModel m;
  m.talking = true;
  m.status = "Listening";
  m.status_tone = "idle";
  m.com = "COM1";
  m.squawk = "5763";
  m.speed = "free";
  return m;
}

SettingsModel base_settings() {
  SettingsModel s;
  s.key_saved = true;
  s.nav = "Custom Data, cycle 2605, jusqu'au 10/06/2026";
  s.nav_state = "Périmées";
  s.nav_rows = {{"", "Procédures LFLP", "trouvées", true, false},
                {"", "Procédures LSZS", "trouvées", true, false},
                {"", "Zones de contrôle", "trouvées", true, false},
                {"", "Altitudes de sécurité", "absentes", false, false}};
  s.callsign = "N111RC";
  s.callsign_opentbm = true;
  s.callsign_spoken = "November One One One Romeo Charlie";
  s.volume = "80%";
  s.atc = {{"vectors", "Vecteurs à chaque arrivée",
            "Entraînement : guidage radar jusqu'en finale", false, false},
           {"holds", "Attentes publiées",
            "Une attente peut être demandée à l'arrivée", true, false}};
  return s;
}

SettingsModel open_settings() {
  SettingsModel s = base_settings();
  s.open = true;
  s.advanced = {{"log", "Journal détaillé", "Pour signaler un problème", true,
                 false}};
  s.engines = {{"mistral", "Mistral", "", true, false},
               {"openai", "OpenAI", "", false, false}};
  s.models = {{"mistral-small-latest", "small", "", true, false},
              {"mistral-medium-latest", "medium", "", false, false}};
  s.profiles = {{"EU", "Europe", "", true, false},
                {"US", "USA", "", false, false}};
  s.voices = {{"atis", "ATIS", "EN-GB Oliver (neutral)", true, false},
              {"tower", "Tour, radar", "EN-US Paul (confident)", true, false},
              {"ground", "Sol", "EN-US Paul (neutral)", true, false}};
  return s;
}

atc_ui2::RadioModel frequencies() {
  atc_ui2::RadioModel r;
  r.here = {{"119530", "Transfert : Geneva Approach", "119.530", false, true},
            {"121205", "CHAMBERY Approach", "121.205", true, false},
            {"128050", "Swiss Radar", "128.050", false, false, true},
            {"136600", "SWITZERLAND", "136.600", false, false}};
  r.corrected = true;
  r.field_name = "LFLP - Annecy Meythet";
  r.field = {{"118200", "TOWER", "118.200", false, false},
             {"121730", "GROUND", "121.730", false, false}};
  r.destination_name = "LSZS - Samedan";
  r.destination = {{"135325", "Samedan Information", "135.325", false, false, true}};
  r.zones = {{"GENEVA TMA SECTOR 8", "", "9500 ft - FL195", "atc"},
             {"MARSEILLE FIR", "", "0 - FL195", "note"}};
  return r;
}

atc_ui2::RadioModel exchanges() {
  atc_ui2::RadioModel r;
  r.empty = false;
  r.typing = true;
  r.lines = {{"Vous", "24:12  121.205", "119.530, November Romeo Charlie.",
              "me"},
             {"Chambery Approach", "24:05  121.205",
              "November Romeo Charlie, contact Geneva Approach on 119.530.",
              "atc"},
             {"Info", "23:40  ", "Weather: RNAV preferred.", "note"}};
  return r;
}

atc_ui2::PlanModel plan() {
  atc_ui2::PlanModel p;
  p.pilot_id = "123456";
  p.plan = "LFLP - LSZS, FL190";
  p.ok = true;
  p.note = "Repris d'OpenTBM";
  p.aircraft = "N111RC (TBM9)";
  p.filed = "N0285F190 DCT VENAT DCT SOSAL Z55 PELAD DCT";
  p.sid = "VENAT2A";
  p.star = "-";
  p.approach = "RNAV 03";
  p.no_fix = false;
  p.fixes = {{"LP610", "FL130 +", "", false, true, false},
             {"VENAT", "", "", true, false, false},
             {"PELAD", "16000 ft +", "210 kt", false, false, true},
             {"ZS700", "13000 ft +", "", false, false, true}};
  p.phases = {{"predep", "DEP", "", false, true},
              {"enroute", "ENR", "", true, false},
              {"arrival", "ARR", "", false, false},
              {"approach", "APP", "", false, false}};
  p.phase_note = "Passez sur 119.175, puis appelez.";
  return p;
}

// The flight of 2026-12-29/30, one state per case the view must handle.
std::vector<std::pair<std::string, FlightModel>> cases() {
  std::vector<std::pair<std::string, FlightModel>> out;
  FlightModel m = base();
  m.squawk.clear();
  m.controller = "Annecy Ground";
  m.frequency = m.active = "121.730";
  m.standby = "118.200";
  m.zone = "ANNECY CTR";
  m.zone_limits = "0 - 4000 ft";
  m.notice = "FLIGHT PLAN";
  m.notice_text = "OpenTBM has a plan: LFLP - LSZS.";
  m.notice_button = "Use it";
  m.notice_act = "take_plan";
  m.suggestion = "Annecy Ground, November One One One Romeo Charlie, request "
                 "IFR clearance to Samedan.";
  out.emplace_back("1-plan", m);

  m = base();
  m.controller = "Annecy Ground";
  m.frequency = m.active = "121.730";
  m.standby = "118.200";
  m.zone = "ANNECY CTR";
  m.zone_limits = "0 - 4000 ft";
  m.instruction = "Taxi to holding point Delta, runway 22, verify squawk 5763 "
                  "mode Charlie.";
  m.to_read_back = true;
  m.items = {{"squawk 5763", true}, {"runway 22", false}};
  m.say = "Taxi to holding point Delta, runway 22, verify squawk 5763 mode "
          "Charlie, November Romeo Charlie.";
  m.level = "6500 ft";
  m.level_name = "QNH 1004";
  m.route = "VENAT 2A";
  m.fix = "LP610";
  m.fix_limit = "FL130 +";
  out.emplace_back("2-ground", m);

  m = base();
  m.controller = "Chambery Approach";
  m.frequency = m.active = "121.205";
  m.standby = "118.200";
  m.zone = "GENEVA TMA SECTOR 8";
  m.zone_limits = "9500 ft - FL195";
  m.zone_foreign = true;
  m.transfer = true;
  m.next_controller = "Geneva Approach";
  m.next_frequency = "119.530";
  m.next_corrected = true;
  m.instruction = "Contact Geneva Approach on 119.530.";
  m.read_back = true;
  m.level = "FL130";
  m.level_name = "Level";
  m.route = "VENAT 2A";
  m.fix = "VENAT";
  m.fix_distance = "9 NM";
  out.emplace_back("3-transfer", m);

  m = base();
  m.controller = "Swiss Radar";
  m.frequency = "128.050";
  m.corrected = true;
  m.active = "136.600";
  m.wrong_frequency = true;
  m.standby = "128.050";
  m.zone = "SWITZERLAND";
  m.zone_limits = "0 - FL195";
  m.status = "You are speaking";
  m.status_tone = "bad";
  m.instruction = "Descend 13000 feet, QNH 1024.";
  m.to_read_back = true;
  m.items = {{"13000 feet", false}};
  m.say = "Descend 13000 feet, QNH 1024, November Romeo Charlie.";
  m.level = "13000 ft";
  m.level_name = "QNH 1000";
  m.level_new = true;
  m.route = "RNAV 03";
  m.fix = "ZS700";
  m.fix_limit = "13000 ft +";
  m.fix_distance = "11 NM";
  out.emplace_back("4-arrival", m);

  FlightModel vector = m;
  vector.instruction = "Turn left heading 243, vectors for the approach.";
  vector.to_read_back = false;
  vector.heading = "243";
  vector.fix = vector.fix_limit = vector.fix_distance = "";
  out.emplace_back("4b-heading", vector);

  FlightModel about = m;
  about.tab = "about";
  about.version = "4.4.0-beta - Dec 30 2026";
  out.emplace_back("4b-about", about);
  about.tab = "freq";
  out.emplace_back("4e-freq", about);
  about.tab = "radio";
  out.emplace_back("4f-radio", about);
  about.tab = "plan";
  out.emplace_back("4g-plan", about);
  about.tab = "settings";
  out.emplace_back("4c-settings", about);
  out.emplace_back("4d-advanced", about);
  m.compact = true;
  m.wrong_frequency = false;
  out.emplace_back("5-compact", m);
  return out;
}

} // namespace

int main(int argc, char **argv) {
  if (argc < 3)
    return 2;
  Display *d = XOpenDisplay(nullptr);
  if (d == nullptr) {
    std::puts("no X display");
    return 2;
  }
  const int attributes[] = {GLX_DRAWABLE_TYPE, GLX_PBUFFER_BIT, GLX_RENDER_TYPE,
                            GLX_RGBA_BIT, GLX_RED_SIZE, 8, 0};
  int n = 0;
  GLXFBConfig *config =
      glXChooseFBConfig(d, DefaultScreen(d), attributes, &n);
  if (n == 0)
    return 2;
  const int size[] = {GLX_PBUFFER_WIDTH, 16, GLX_PBUFFER_HEIGHT, 16, 0};
  const GLXPbuffer buffer = glXCreatePbuffer(d, config[0], size);
  GLXContext gl =
      glXCreateNewContext(d, config[0], GLX_RGBA_TYPE, nullptr, True);
  glXMakeContextCurrent(d, buffer, buffer, gl);

  FlightModel shown;
  std::string last;
  int messages = 0;
  WindowView::Io io;
  io.fill = [&](FlightModel &m) { m = shown; };
  SettingsModel stored = base_settings();
  std::string last_arg, committed;
  atc_ui2::RadioModel log = exchanges();
  io.fill_frequencies = [&](atc_ui2::RadioModel &r) { r = frequencies(); };
  io.fill_radio = [&](atc_ui2::RadioModel &r) { r = log; };
  io.fill_plan = [&](atc_ui2::PlanModel &p) { p = plan(); };
  io.fill_settings = [&](SettingsModel &s) { s = stored; };
  io.commit = [&](const std::string &field, const std::string &value,
                  bool enter) {
    committed = field + "=" + value + (enter ? "!" : "");
    if (field == "s_callsign")
      stored.callsign = value;
  };
  io.act = [&](const std::string &a, const std::string &arg) {
    last = a;
    last_arg = arg;
    if (a == "standby")
      shown.transfer_set = true;
  };
  io.log = [&](const std::string &s) {
    std::printf("  log: %s\n", s.c_str());
    ++messages;
  };
  WindowView view;
  const auto all = cases();
  shown = all[0].second;
  if (!view.start(argv[1], argc < 4, io)) {
    std::puts("FAIL  the view does not start");
    return 1;
  }
  const std::string out = argv[2];
  for (const auto &[name, model] : all) {
    shown = model;
    if (argc < 4) { // French pictures: the two values the plugin translates
      if (shown.status == "Listening")
        shown.status = "\xc3\x80 l'\xc3\xa9" "coute";
      if (shown.speed == "free")
        shown.speed = "libre";
    }
    if (name == "4d-advanced") {
      const std::string callsign = stored.callsign;
      stored = open_settings();
      stored.callsign = callsign;
    }
    view.poll();
    const int w = static_cast<int>(460 * kScale);
    int h = static_cast<int>((model.compact ? 90 : name[1] >= 'c' && name[1] <= 'g' ? 1000 : 640) * kScale);
    check(view.draw(w, h, kScale), ("draws " + name).c_str());
    std::printf("      content %d dp, %.1f ms\n", view.content_height(),
                static_cast<double>(view.last_draw_ms()));
    save(view, w, h, out + "/" + name + ".ppm");
    if (name == "1-plan")
      check(view.click("#notice") && last == "take_plan", "the notice button acts");
    if (name == "3-transfer") {
      check(view.click("#standby") && last == "standby", "standby acts");
      view.draw(w, h, kScale);
      check(!view.click("#standby"), "then the button is gone");
    }
    if (name == "2-ground")
      check(view.click("#tab_about") && last_arg == "about", "the About tab acts");
    if (name == "4b-about")
      check(view.click("#tab_flight") && last_arg == "flight",
            "the Flight tab acts");
    if (name == "4e-freq") {
      check(view.click(".fq") && last == "freq" && last_arg == "119530",
            "a frequency passes its value");
      check(view.click("#flip") && last == "flip", "swap acts");
    }
    if (name == "4f-radio") {
      view.click("#r_text");
      for (const char *c = "Request taxi, REG"; *c != 0; ++c)
        view.type(static_cast<unsigned char>(*c));
      view.key(atc_ui2::Key::Enter);
      check(committed == "r_text=Request taxi, REG!", "a typed call is sent");
      check(view.click("#log_clear") && last == "log_clear", "clear acts");
      log = atc_ui2::RadioModel{}; // the list empties without a warning
      view.poll();
      view.draw(w, h, kScale);
    }
    if (name == "4g-plan") {
      committed.clear();
      view.click("#p_pilot_id");
      view.type('x');
      view.type('7');
      view.key(atc_ui2::Key::Escape);
      check(committed.empty(), "Escape keeps the old value");
      view.click("#p_pilot_id");
      view.key(atc_ui2::Key::End);
      view.type('7');
      check(view.click("#plan_clear") && committed == "p_pilot_id=1234567",
            "leaving the field keeps the number");
    }
    if (name == "4c-settings") {
      check(view.click("#test_mic") && last == "test_mic", "mic test acts");
      check(view.click("#key_paste") && last == "key_paste", "paste acts");
      check(view.click("#com2") && last == "com" && last_arg == "2",
            "a choice passes its value");
      check(view.click(".opt") && last == "switch" && last_arg == "vectors",
            "a switch passes its name");
      check(view.click("#s_callsign") && view.wants_keyboard(),
            "the callsign field takes the keyboard");
      view.key(atc_ui2::Key::End);
      for (int i = 0; i < 6; ++i)
        view.key(atc_ui2::Key::Back);
      for (const char *c = "f-g bc!d"; *c != 0; ++c)
        view.type(static_cast<unsigned char>(*c));
      view.poll(); // must not overwrite what is being typed
      view.key(atc_ui2::Key::Enter);
      std::printf("      %s\n", committed.c_str());
      check(committed == "s_callsign=F-GBCD!" && !view.wants_keyboard(),
            "Enter keeps the callsign and frees the keyboard");
    }
    if (name == "4d-advanced")
      check(view.click("#advanced") && last == "advanced", "advanced acts");
    if (name == "4-arrival")
      check(view.click("#fold") && last == "fold", "the fold button acts");
  }
  const int before = view.redraws();
  view.poll();
  view.mouse_leave();
  view.draw(static_cast<int>(460 * kScale), static_cast<int>(90 * kScale),
            kScale);
  const int settled = view.redraws();
  for (int i = 0; i < 50; ++i) {
    view.poll();
    view.draw(static_cast<int>(460 * kScale), static_cast<int>(90 * kScale),
              kScale);
  }
  check(view.redraws() == settled && settled - before <= 2,
        "nothing is redrawn while nothing changes");
  check(messages == 0, "no RmlUi warning");
  check(glGetError() == GL_NO_ERROR, "no OpenGL error");
  view.stop();
  view.stop();
  check(true, "stops twice without harm");
  return g_failures == 0 ? 0 : 1;
}
