// A stand-in for X-Plane: loads the real .xpl, runs its flight loop, clicks in
// its window and saves what it draws. Off-screen, no sound, no radio traffic.
//   sim_stub <plugin.xpl> <X-Plane root/> <out dir> [flight plan json]
// Linux only; build and run with `make sim-check`. [C. P. Potter]
#define XPLM_API extern "C" __attribute__((visibility("default")))
#include <GL/gl.h>
#include <GL/glx.h>
#include <XPLMDataAccess.h>
#include <XPLMDisplay.h>
#include <XPLMGraphics.h>
#include <XPLMMenus.h>
#include <XPLMNavigation.h>
#include <XPLMPlugin.h>
#include <XPLMProcessing.h>
#include <XPLMSound.h>
#include <XPLMUtilities.h>
#include <XPLMWeather.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

namespace {
struct Ref {
  std::vector<double> v = std::vector<double>(64, 0.0);
  std::string s;
};
std::map<std::string, Ref> g_refs;
std::map<std::string, int> g_commands; // name -> times sent
std::string g_plugin, g_root;
double g_wall = 0.0;
XPLMFlightLoop_f g_loop = nullptr;
XPLMMenuHandler_f g_menu = nullptr;
XPLMCreateWindow_t g_win{};
bool g_has_win = false, g_shown = false, g_focus = false;
int g_errors = 0, g_failures = 0, g_menu_item = -1;
std::string g_log;

double &ref(const char *name) { return g_refs[name].v[0]; }
void check(bool ok, const std::string &what) {
  std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what.c_str());
  g_failures += ok ? 0 : 1;
}
} // namespace

// ── the SDK ──────────────────────────────────────────────────────────────
XPLM_API void XPLMDebugString(const char *t) {
  g_log += t;
  if (std::strstr(t, "[ERROR]") != nullptr) {
    ++g_errors;
    std::printf("  log %s", t);
  }
}
XPLM_API XPLMDataRef XPLMFindDataRef(const char *n) {
  const auto it = g_refs.find(n);
  if (it != g_refs.end())
    return &it->second;
  return std::strncmp(n, "sim/", 4) == 0 ? &g_refs[n] : nullptr;
}
static Ref *R(XPLMDataRef r) { return static_cast<Ref *>(r); }
XPLM_API int XPLMGetDatai(XPLMDataRef r) { return static_cast<int>(R(r)->v[0]); }
XPLM_API void XPLMSetDatai(XPLMDataRef r, int v) { R(r)->v[0] = v; }
XPLM_API float XPLMGetDataf(XPLMDataRef r) { return static_cast<float>(R(r)->v[0]); }
XPLM_API double XPLMGetDatad(XPLMDataRef r) { return R(r)->v[0]; }
XPLM_API XPLMDataTypeID XPLMGetDataRefTypes(XPLMDataRef r) {
  // A double in X-Plane: read as a float it would give 0.
  const auto it = g_refs.find("sim/flightmodel2/position/pressure_altitude");
  return it != g_refs.end() && R(r) == &it->second ? xplmType_Double
                                                   : xplmType_Float;
}
template <class T> static int many(XPLMDataRef r, T *out, int at, int n) {
  const int size = static_cast<int>(R(r)->v.size());
  if (out == nullptr)
    return size;
  int i = 0;
  for (; i < n && at + i < size; ++i)
    out[i] = static_cast<T>(R(r)->v[static_cast<std::size_t>(at + i)]);
  return i;
}
XPLM_API int XPLMGetDatavf(XPLMDataRef r, float *o, int a, int n) { return many(r, o, a, n); }
XPLM_API int XPLMGetDatavi(XPLMDataRef r, int *o, int a, int n) { return many(r, o, a, n); }
XPLM_API int XPLMGetDatab(XPLMDataRef r, void *o, int a, int n) {
  const std::string &s = R(r)->s;
  if (o == nullptr)
    return static_cast<int>(s.size());
  const int left = std::max(0, std::min(n, static_cast<int>(s.size()) - a));
  std::memcpy(o, s.data() + a, static_cast<std::size_t>(left));
  return left;
}
XPLM_API void XPLMGetSystemPath(char *o) { std::strcpy(o, g_root.c_str()); }
XPLM_API XPLMPluginID XPLMGetMyID(void) { return 1; }
XPLM_API void XPLMGetPluginInfo(XPLMPluginID, char *n, char *p, char *s, char *d) {
  for (char *x : {n, s, d})
    if (x != nullptr)
      *x = 0;
  if (p != nullptr)
    std::strcpy(p, g_plugin.c_str());
}
XPLM_API void XPLMEnableFeature(const char *, int) {}
XPLM_API void XPLMGetVersions(int *a, int *b, XPLMHostApplicationID *c) {
  *a = 12300;
  *b = 430;
  *c = xplm_Host_XPlane;
}
XPLM_API XPLMLanguageCode XPLMGetLanguage(void) { return xplm_Language_French; }
XPLM_API float XPLMGetElapsedTime(void) { return static_cast<float>(g_wall); }
XPLM_API XPLMFlightLoopID XPLMCreateFlightLoop(XPLMCreateFlightLoop_t *p) {
  g_loop = p->callbackFunc;
  return &g_loop;
}
XPLM_API void XPLMDestroyFlightLoop(XPLMFlightLoopID) { g_loop = nullptr; }
XPLM_API void XPLMScheduleFlightLoop(XPLMFlightLoopID, float, int) {}
XPLM_API XPLMCommandRef XPLMFindCommand(const char *n) {
  return const_cast<char *>(g_commands.emplace(n, 0).first->first.c_str());
}
XPLM_API XPLMCommandRef XPLMCreateCommand(const char *n, const char *) { return XPLMFindCommand(n); }
XPLM_API void XPLMCommandOnce(XPLMCommandRef c) { ++g_commands[static_cast<char *>(c)]; }
XPLM_API void XPLMRegisterCommandHandler(XPLMCommandRef, XPLMCommandCallback_f, int, void *) {}
XPLM_API void XPLMUnregisterCommandHandler(XPLMCommandRef, XPLMCommandCallback_f, int, void *) {}
XPLM_API XPLMMenuID XPLMFindPluginsMenu(void) { return &g_menu; }
XPLM_API XPLMMenuID XPLMCreateMenu(const char *, XPLMMenuID, int, XPLMMenuHandler_f h, void *) {
  g_menu = h;
  return &g_menu_item;
}
XPLM_API void XPLMDestroyMenu(XPLMMenuID) { g_menu = nullptr; }
XPLM_API int XPLMAppendMenuItem(XPLMMenuID, const char *name, void *item, int) {
  if (std::strcmp(name, "IFR AI ATC window") == 0)
    g_menu_item = static_cast<int>(reinterpret_cast<intptr_t>(item));
  return 0;
}
XPLM_API void XPLMAppendMenuSeparator(XPLMMenuID) {}
XPLM_API XPLMWindowID XPLMCreateWindowEx(XPLMCreateWindow_t *p) {
  g_win = *p;
  g_has_win = g_shown = true;
  return &g_win;
}
XPLM_API void XPLMDestroyWindow(XPLMWindowID) { g_has_win = false; }
XPLM_API void XPLMGetWindowGeometry(XPLMWindowID, int *l, int *t, int *r, int *b) {
  *l = g_win.left, *t = g_win.top, *r = g_win.right, *b = g_win.bottom;
}
XPLM_API void XPLMSetWindowGeometry(XPLMWindowID, int l, int t, int r, int b) {
  g_win.left = l, g_win.top = t, g_win.right = r, g_win.bottom = b;
}
XPLM_API int XPLMGetWindowIsVisible(XPLMWindowID) { return g_shown ? 1 : 0; }
XPLM_API void XPLMSetWindowIsVisible(XPLMWindowID, int v) { g_shown = v != 0; }
XPLM_API void XPLMSetWindowTitle(XPLMWindowID, const char *) {}
XPLM_API void XPLMSetWindowPositioningMode(XPLMWindowID, XPLMWindowPositioningMode, int) {}
XPLM_API void XPLMSetWindowResizingLimits(XPLMWindowID, int, int, int, int) {}
XPLM_API void XPLMBringWindowToFront(XPLMWindowID) {}
XPLM_API int XPLMWindowIsPoppedOut(XPLMWindowID) { return 0; }
XPLM_API int XPLMWindowIsInVR(XPLMWindowID) { return 0; }
XPLM_API int XPLMHasKeyboardFocus(XPLMWindowID) { return g_focus ? 1 : 0; }
XPLM_API void XPLMTakeKeyboardFocus(XPLMWindowID w) { g_focus = w != nullptr; }
XPLM_API void XPLMGetScreenBoundsGlobal(int *l, int *t, int *r, int *b) {
  *l = 0, *t = 1080, *r = 1920, *b = 0;
}
XPLM_API void XPLMGetMouseLocationGlobal(int *x, int *y) { *x = *y = 0; }
XPLM_API int XPLMRegisterDrawCallback(XPLMDrawCallback_f, XPLMDrawingPhase, int, void *) { return 1; }
XPLM_API int XPLMUnregisterDrawCallback(XPLMDrawCallback_f, XPLMDrawingPhase, int, void *) { return 1; }
XPLM_API void XPLMSetGraphicsState(int, int tex, int, int, int blend, int, int) {
  (tex != 0 ? glEnable : glDisable)(GL_TEXTURE_2D);
  (blend != 0 ? glEnable : glDisable)(GL_BLEND);
}
XPLM_API void XPLMBindTexture2d(int t, int) { glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(t)); }
XPLM_API void XPLMLocalToWorld(double, double, double, double *a, double *b, double *c) {
  *a = ref("sim/flightmodel/position/latitude");
  *b = ref("sim/flightmodel/position/longitude");
  *c = 0;
}
XPLM_API XPLMNavRef XPLMFindNavAid(const char *, const char *, float *, float *, int *, XPLMNavType) { return 1; }
XPLM_API void XPLMGetNavAidInfo(XPLMNavRef, XPLMNavType *, float *la, float *lo, float *, int *, float *, char *id, char *name, char *) {
  if (la != nullptr) *la = 45.9308f;
  if (lo != nullptr) *lo = 6.1064f;
  if (id != nullptr) std::strcpy(id, "LFLP");
  if (name != nullptr) std::strcpy(name, "Annecy Meythet");
}
XPLM_API int XPLMCountFMSEntries(void) { return 0; }
XPLM_API int XPLMGetDestinationFMSEntry(void) { return 0; }
XPLM_API void XPLMGetFMSEntryInfo(int, XPLMNavType *, char *, XPLMNavRef *, int *, float *, float *) {}
XPLM_API void XPLMGetMETARForAirport(const char *, XPLMFixedString150_t *o) { std::memset(o, 0, sizeof(*o)); }
XPLM_API FMOD_CHANNEL *XPLMPlayPCMOnBus(void *, uint32_t, FMOD_SOUND_FORMAT, int, int, int, XPLMAudioBus, XPLMPCMComplete_f, void *) { return nullptr; }
XPLM_API FMOD_RESULT XPLMStopAudio(FMOD_CHANNEL *) { return FMOD_OK; }
XPLM_API FMOD_RESULT XPLMSetAudioVolume(FMOD_CHANNEL *, float) { return FMOD_OK; }

// ── the session ──────────────────────────────────────────────────────────
namespace {
constexpr int kW = 460, kH = 600;
std::string g_out;
float g_worst_ms = 0.0f;

void frames(int n) {
  for (int i = 0; i < n; ++i) {
    g_wall += 1.0 / 30.0;
    ref("sim/time/zulu_time_sec") += 1.0 / 30.0;
    if (g_loop != nullptr)
      g_loop(0.03f, 0.03f, i, nullptr);
    if (g_has_win && g_shown) {
      glViewport(0, 0, kW, kH);
      glMatrixMode(GL_PROJECTION);
      glLoadIdentity();
      glOrtho(g_win.left, g_win.left + kW, g_win.top - kH, g_win.top, -1, 1);
      glMatrixMode(GL_MODELVIEW);
      glLoadIdentity();
      const auto t0 = std::chrono::steady_clock::now();
      g_win.drawWindowFunc(&g_win, nullptr);
      const std::chrono::duration<float, std::milli> ms =
          std::chrono::steady_clock::now() - t0;
      g_worst_ms = std::max(g_worst_ms, ms.count());
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(3));
  }
}
void click(int x, int y) { // from the window's top left
  g_win.handleMouseClickFunc(&g_win, g_win.left + x, g_win.top - y, xplm_MouseDown, nullptr);
  g_win.handleMouseClickFunc(&g_win, g_win.left + x, g_win.top - y, xplm_MouseUp, nullptr);
  frames(12);
}
std::vector<unsigned char> picture(const std::string &name) {
  glClearColor(0.24f, 0.24f, 0.24f, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  frames(12);
  std::vector<unsigned char> px(kW * kH * 3);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, kW, kH, GL_RGB, GL_UNSIGNED_BYTE, px.data());
  if (std::FILE *f = std::fopen((g_out + "/" + name + ".ppm").c_str(), "wb")) {
    std::fprintf(f, "P6 %d %d 255\n", kW, kH);
    for (int y = kH - 1; y >= 0; --y)
      std::fwrite(&px[static_cast<std::size_t>(y * kW * 3)], 1, kW * 3, f);
    std::fclose(f);
  }
  return px;
}
struct Tab { const char *name; int x; };
constexpr Tab kTabs[] = {{"1-vol", 34}, {"2-freq", 108}, {"3-radio", 190},
                         {"4-plan", 252}, {"5-reglages", 325}, {"6-apropos", 407}};
void tour(const std::string &step) {
  std::vector<unsigned char> before;
  bool changes = true;
  for (const Tab &t : kTabs) {
    click(t.x, 16);
    auto now = picture(step + "-" + t.name);
    changes = changes && now != before;
    before = std::move(now);
  }
  check(changes, step + ": the six tabs draw six pages");
}
void position(double lat, double lon, double feet, bool ground, double kt) {
  ref("sim/flightmodel/position/latitude") = lat;
  ref("sim/flightmodel/position/longitude") = lon;
  ref("sim/flightmodel/position/elevation") = feet * 0.3048;
  // QNH 1002: the pressure altitude is 310 ft above, the altimeter is on the QNH.
  ref("sim/flightmodel2/position/pressure_altitude") = feet + 310;
  ref("sim/weather/aircraft/barometer_current_pas") =
      101325.0 * std::pow(1.0 - (feet + 310) / 145366.45, 5.2553);
  ref("sim/cockpit2/gauges/indicators/altitude_ft_pilot") = feet;
  ref("sim/flightmodel/position/y_agl") = ground ? 0 : feet * 0.3048 * 0.7;
  ref("sim/flightmodel/failures/onground_any") = ground ? 1 : 0;
  ref("sim/flightmodel/position/groundspeed") = kt * 0.5144;
}
bool gl_context() {
  Display *d = XOpenDisplay(nullptr);
  if (d == nullptr)
    return false;
  const int attributes[] = {GLX_DRAWABLE_TYPE, GLX_PBUFFER_BIT, GLX_RENDER_TYPE,
                            GLX_RGBA_BIT, GLX_RED_SIZE, 8, GLX_GREEN_SIZE, 8,
                            GLX_BLUE_SIZE, 8, 0};
  int n = 0;
  GLXFBConfig *c = glXChooseFBConfig(d, DefaultScreen(d), attributes, &n);
  if (n == 0)
    return false;
  // Exactly 8 bits: the deepest formats come first and read back wrong here.
  int best = 0;
  for (int i = n - 1; i >= 0; --i) {
    int red = 0, bits = 0;
    glXGetFBConfigAttrib(d, c[i], GLX_RED_SIZE, &red);
    glXGetFBConfigAttrib(d, c[i], GLX_BUFFER_SIZE, &bits);
    if (red == 8 && (bits == 32 || bits == 24))
      best = i;
  }
  const int size[] = {GLX_PBUFFER_WIDTH, kW, GLX_PBUFFER_HEIGHT, kH, 0};
  const GLXPbuffer b = glXCreatePbuffer(d, c[best], size);
  return glXMakeContextCurrent(d, b, b, glXCreateNewContext(d, c[best], GLX_RGBA_TYPE, nullptr, True)) != 0;
}
bool logged(const char *text) { return g_log.find(text) != std::string::npos; }
} // namespace

int main(int argc, char **argv) {
  if (argc < 4 || !gl_context())
    return 2;
  g_plugin = argv[1];
  g_root = argv[2];
  g_out = argv[3];
  std::setvbuf(stdout, nullptr, _IOLBF, 0);
  ref("sim/graphics/misc/user_interface_scale") = 1;
  ref("sim/cockpit/electrical/avionics_on") = 1;
  ref("sim/cockpit2/radios/actuators/com1_power") = 1;
  ref("sim/cockpit2/electrical/bus_volts") = 28;
  ref("sim/cockpit2/radios/actuators/audio_com_selection") = 6;
  ref("sim/cockpit2/radios/actuators/com1_frequency_hz_833") = 121730;
  ref("sim/cockpit2/radios/actuators/com1_standby_frequency_hz_833") = 118200;
  g_refs["sim/aircraft/view/acf_ICAO"].s = "TBM9";
  position(45.9308, 6.1064, 1520, true, 0);

  void *lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
  if (lib == nullptr) {
    std::printf("FAIL  the plugin does not load: %s\n", dlerror());
    return 1;
  }
  const auto start = reinterpret_cast<int (*)(char *, char *, char *)>(dlsym(lib, "XPluginStart"));
  const auto enable = reinterpret_cast<int (*)()>(dlsym(lib, "XPluginEnable"));
  const auto disable = reinterpret_cast<void (*)()>(dlsym(lib, "XPluginDisable"));
  const auto stop = reinterpret_cast<void (*)()>(dlsym(lib, "XPluginStop"));
  char a[256], b[256], c[256];
  check(start(a, b, c) == 1 && enable() == 1, "the plugin starts");
  frames(1500); // airport and airspace files are read by threads

  // 1. No OpenTBM anywhere, no plan.
  check(g_menu_item == 3, "the menu offers the window");
  g_menu(nullptr, reinterpret_cast<void *>(static_cast<intptr_t>(g_menu_item)));
  frames(20);
  check(g_has_win && logged("[window] started"), "the window opens");
  tour("sol");
  check(!logged("[opentbm]"), "nothing happens without OpenTBM");
  click(108, 16);
  click(310, 62);
  check(g_commands["sim/radios/com1_standy_flip"] == 1, "Swap reaches X-Plane");

  // 2. OpenTBM: a registration, then a plan.
  auto &glyphs = g_refs["opentbm/registration/glyph"].v;
  glyphs.assign(16, 0.0);
  const double text[] = {6, 37, 8, 1, 2, 3}; // F-HABC
  std::copy(std::begin(text), std::end(text), glyphs.begin() + 8);
  frames(150);
  check(logged("callsign F-HABC taken from OpenTBM"), "the registration is taken over");
  if (argc > 4) {
    fs::create_directories(g_root + "Output");
    fs::copy_file(argv[4], g_root + "Output/OpenTBM_simbrief_last.json",
                  fs::copy_options::overwrite_existing);
    fs::last_write_time(g_root + "Output/OpenTBM_simbrief_last.json",
                        fs::file_time_type::clock::now());
    frames(600);
    check(logged("found but not taken"), "a plan from elsewhere is only offered");
    click(252, 16);
    click(415, 142); // "Use it"
    check(logged("accepted by the pilot"), "the button takes it");
    tour("plan");
  }

  // 3. In flight: ENR then ARR from the Plan tab.
  position(45.60, 6.95, 22000, false, 280);
  ref("sim/cockpit2/radios/actuators/com1_frequency_hz_833") = 124325;
  frames(200);
  click(252, 16);
  picture("vol-4-plan-avant");
  std::printf("window %d x %d, slowest draw %.1f ms\n", g_win.right - g_win.left,
              g_win.top - g_win.bottom, static_cast<double>(g_worst_ms));
  const char *jumps[] = {"DEP", "ENR", "ARR", "APP"};
  for (int i = 1; i < 4; ++i) { // the row moves with the page: find it
    click(252, 16);
    for (int n = 0; n < 40; ++n) // the row is at the bottom of the page
      g_win.handleMouseWheelFunc(&g_win, g_win.left + 200, g_win.top - 300, 0, -1, nullptr);
    frames(12);
    const auto lit = [&] { // the button of the phase in force is blue
      const auto px = picture("recherche");
      const auto blue = [&](int button, int y) {
        const auto *p = &px[static_cast<std::size_t>((y * kW + 40 + button * 105) * 3)];
        return std::abs(p[0] - 0x2b) < 4 && std::abs(p[1] - 0x62) < 4 && std::abs(p[2] - 0x8f) < 4;
      };
      for (int y = 0; y < 560; ++y) // the next fix is a blue row, all along
        if (blue(i, y) && !blue(i % 3 + 1, y))
          return true;
      return false;
    };
    const bool before = lit();
    for (int y = 595; y > 300 && !lit(); y -= 8)
      click(75 + i * 105, y);
    check(!before && lit(), std::string("the button resumes ATC: ") + jumps[i]);
    frames(60);
    tour(jumps[i]);
  }

  g_menu(nullptr, reinterpret_cast<void *>(static_cast<intptr_t>(g_menu_item)));
  check(!g_shown, "the menu closes the window");
  disable();
  stop();
  check(!g_has_win && g_loop == nullptr, "everything is handed back to X-Plane");
  check(glGetError() == GL_NO_ERROR, "no OpenGL error");
  check(g_log.find("[altimeter] pressure altitude 1830 ft, from the air "
                   "pressure 1830 ft -> agree") != std::string::npos,
        "the pressure altitude is read, not the pilot's altimeter");
  check(dlclose(lib) == 0, "the plugin unloads");
  if (std::FILE *f = std::fopen((g_out + "/Log.txt").c_str(), "w")) {
    std::fputs(g_log.c_str(), f);
    std::fclose(f);
  }
  std::printf("%d error lines in the log\n", g_errors);
  return g_failures == 0 ? 0 : 1;
}
