#include <catch2/catch_amalgamated.hpp>

#include "data/navdata_source.hpp"

#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

namespace {

struct Install {
  fs::path root;
  Install() {
    root = fs::temp_directory_path() /
           ("ifr_atc_navdata_" + std::to_string(reinterpret_cast<std::uintptr_t>(this)));
    fs::remove_all(root);
    fs::create_directories(root);
  }
  ~Install() {
    std::error_code ec;
    fs::remove_all(root, ec);
  }
  Install(const Install &) = delete;
  Install &operator=(const Install &) = delete;
  void put(const std::string &rel, const std::string &text = "x\n") const {
    fs::create_directories((root / rel).parent_path());
    std::ofstream(root / rel) << text;
  }
  void set(const std::string &dir, const std::string &cycle) const {
    put(dir + "/earth_fix.dat", "I\n1200 Version - data cycle " + cycle + ", build 1\n");
    put(dir + "/earth_nav.dat");
    put(dir + "/CIFP/LFLP.dat");
  }
  std::string sys() const { return root.generic_string() + "/"; }
};

const char *kCustom = "Custom Data";
const char *kStock = "Resources/default data";

} // namespace

TEST_CASE("Custom Data wins when it is complete", "[navdata]") {
  Install x;
  x.set(kCustom, "2613");
  x.set(kStock, "2208");
  const auto s = navdata_source::resolve(x.sys(), false);
  CHECK_FALSE(s.from_xplane);
  CHECK(s.cifp_dir == x.sys() + "Custom Data/CIFP");
  CHECK(s.cycle == "2613");
}

TEST_CASE("X-Plane's own set is used without Custom Data", "[navdata]") {
  Install x;
  x.set(kStock, "2208");
  x.put("Resources/default data/airspaces/airspace.txt");
  x.put("Resources/default scenery/1200 atc data/Earth nav data/atc.dat");
  const auto s = navdata_source::resolve(x.sys(), false);
  CHECK(s.from_xplane);
  CHECK(s.cifp_dir == x.sys() + "Resources/default data/CIFP");
  CHECK(s.cycle == "2208");
  CHECK(s.airspace_file == x.sys() + "Resources/default data/airspaces/airspace.txt");
  CHECK(s.atc_file ==
        x.sys() + "Resources/default scenery/1200 atc data/Earth nav data/atc.dat");
}

TEST_CASE("an incomplete Custom Data never mixes two cycles", "[navdata]") {
  Install x;
  x.set(kStock, "2208");
  x.put("Custom Data/earth_fix.dat", "I\n1200 Version - data cycle 2613, build 1\n");
  x.put("Custom Data/CIFP/readme.txt"); // a folder, but no procedure in it
  x.put("Custom Data/airspaces/airspace.txt");
  const auto s = navdata_source::resolve(x.sys(), false);
  CHECK(s.from_xplane);
  CHECK(s.cycle == "2208");
  // Airspace references nothing in the set, so the newer file still serves.
  CHECK(s.airspace_file == x.sys() + "Custom Data/airspaces/airspace.txt");
}

TEST_CASE("X-Plane's own set can be forced", "[navdata]") {
  Install x;
  x.set(kCustom, "2613");
  x.set(kStock, "2208");
  x.put("Custom Data/airspaces/airspace.txt");
  x.put("Resources/default data/airspaces/airspace.txt");
  const auto s = navdata_source::resolve(x.sys(), true);
  CHECK(s.from_xplane);
  CHECK(s.airspace_file == x.sys() + "Resources/default data/airspaces/airspace.txt");
}

TEST_CASE("with no set at all the paths point at Custom Data", "[navdata]") {
  Install x;
  const auto s = navdata_source::resolve(x.sys(), true);
  CHECK_FALSE(s.from_xplane);
  CHECK(s.cifp_dir == x.sys() + "Custom Data/CIFP");
  CHECK(s.cycle.empty());
}

TEST_CASE("last day of an AIRAC cycle", "[navdata]") {
  CHECK(navdata_source::cycle_last_day("2601") == "2026-02-18");
  CHECK(navdata_source::cycle_last_day("2605") == "2026-06-10");
  CHECK(navdata_source::cycle_last_day("2613") == "2027-01-20");
  CHECK(navdata_source::cycle_last_day("2014") == "2021-01-27"); // a 14-cycle year
  CHECK(navdata_source::cycle_last_day("2501") == "2025-02-19");
  CHECK(navdata_source::cycle_last_day("").empty());
  CHECK(navdata_source::cycle_last_day("26x5").empty());
}
