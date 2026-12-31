/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#include "data/navdata_source.hpp"

#include "core/logging.hpp"

#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <regex>
#include <system_error>

namespace navdata_source {

namespace {

Sources s_current;

bool file_exists(const std::string &path) {
  std::error_code ec;
  return std::filesystem::is_regular_file(path, ec);
}

bool has_procedures(const std::string &dir) {
  std::error_code ec;
  for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end;
       it.increment(ec))
    if (it->path().extension() == ".dat")
      return true;
  return false;
}

// Enough of the set for the plugin to work from it alone.
bool complete(const std::string &root) {
  return file_exists(root + "earth_fix.dat") &&
         file_exists(root + "earth_nav.dat") && has_procedures(root + "CIFP");
}

// Second line of earth_fix.dat: "1200 Version - data cycle 2605, build ...".
std::string read_cycle(const std::string &root) {
  std::ifstream in(root + "earth_fix.dat");
  std::string line;
  static const std::regex kCycle(R"(cycle\s+(\d{4})\b)");
  for (int i = 0; i < 3 && std::getline(in, line); ++i) {
    std::smatch m;
    if (std::regex_search(line, m, kCycle))
      return m[1].str();
  }
  return {};
}

// Days since 1970-01-01 and back (proleptic Gregorian).
long days_from_civil(int y, int m, int d) {
  y -= m <= 2;
  const long era = (y >= 0 ? y : y - 399) / 400;
  const long yoe = y - era * 400;
  const long doy = (153L * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

std::string iso_date(long z) {
  z += 719468;
  const long era = (z >= 0 ? z : z - 146096) / 146097;
  const long doe = z - era * 146097;
  const long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const long mp = (5 * doy + 2) / 153;
  const long d = doy - (153 * mp + 2) / 5 + 1;
  const long m = mp < 10 ? mp + 3 : mp - 9;
  const long y = yoe + era * 400 + (m <= 2 ? 1 : 0);
  char buf[72];
  std::snprintf(buf, sizeof(buf), "%04ld-%02ld-%02ld", y, m, d);
  return buf;
}

} // namespace

std::string cycle_last_day(const std::string &cycle) {
  if (cycle.size() != 4)
    return {};
  for (const char c : cycle)
    if (!std::isdigit(static_cast<unsigned char>(c)))
      return {};
  const int year = 2000 + std::stoi(cycle.substr(0, 2));
  const int number = std::stoi(cycle.substr(2));
  if (number < 1 || number > 14)
    return {};
  // Cycles run 28 days without interruption; 2601 began on 2026-01-22. The
  // first of a year is the first start date falling in it.
  const long anchor = days_from_civil(2026, 1, 22);
  const long jan1 = days_from_civil(year, 1, 1);
  const long first = jan1 + (((anchor - jan1) % 28) + 28) % 28;
  return iso_date(first + 28L * number - 1);
}

Sources resolve(const std::string &system_path, bool force_xplane) {
  const std::string custom = system_path + "Custom Data/";
  const std::string stock = system_path + "Resources/default data/";

  Sources out;
  // When neither set is complete keep Custom Data: that is the folder the user
  // is told to look at.
  out.from_xplane = (force_xplane || !complete(custom)) && complete(stock);
  const std::string &root = out.from_xplane ? stock : custom;
  out.cifp_dir = root + "CIFP";
  out.cycle = read_cycle(root);

  const auto pick = [&](const std::string &custom_file,
                        const std::string &stock_file) {
    const bool use_custom = !force_xplane && file_exists(custom_file);
    return use_custom || !file_exists(stock_file) ? custom_file : stock_file;
  };
  out.msa_file = pick(custom + "earth_msa.dat", stock + "earth_msa.dat");
  out.mora_file = pick(custom + "earth_mora.dat", stock + "earth_mora.dat");
  out.airspace_file = pick(custom + "airspaces/airspace.txt",
                           stock + "airspaces/airspace.txt");
  const std::string atc = "1200 atc data/Earth nav data/atc.dat";
  out.atc_file =
      pick(custom + atc, system_path + "Resources/default scenery/" + atc);
  return out;
}

void init(const std::string &system_path, bool force_xplane) {
  s_current = resolve(system_path, force_xplane);
  const std::string last = cycle_last_day(s_current.cycle);
  logging::info("[navdata] procedures from %s (cycle %s%s%s)%s",
                s_current.cifp_dir.c_str(),
                s_current.cycle.empty() ? "unknown" : s_current.cycle.c_str(),
                last.empty() ? "" : ", in force until ", last.c_str(),
                force_xplane ? " -- X-Plane's own set forced in Settings" : "");
  logging::info("[navdata] airspace %s", s_current.airspace_file.c_str());
  logging::info("[navdata] atc.dat %s", s_current.atc_file.c_str());
  logging::info("[navdata] safety altitudes %s, %s", s_current.msa_file.c_str(),
                s_current.mora_file.c_str());
}

const Sources &current() { return s_current; }

} // namespace navdata_source
