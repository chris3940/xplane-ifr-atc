/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#include "atc/pilot_request.hpp"
#include "atc/phonetic.hpp"

#include <algorithm>
#include <cctype>
#include <unordered_map>

namespace pilot_request {
namespace {

// Lower-case words; a comma or point inside a number ("15,000") is dropped.
std::vector<std::string> words(const std::string &text) {
  std::vector<std::string> out;
  std::string w;
  auto flush = [&] {
    if (!w.empty())
      out.push_back(w);
    w.clear();
  };
  for (size_t i = 0; i < text.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(text[i]);
    if (std::isalnum(c)) {
      w += static_cast<char>(std::tolower(c));
    } else if (c == ',' && i > 0 && i + 1 < text.size() &&
               std::isdigit(static_cast<unsigned char>(text[i - 1])) &&
               std::isdigit(static_cast<unsigned char>(text[i + 1]))) {
      continue;
    } else {
      flush();
    }
  }
  flush();
  return out;
}

bool all_digits(const std::string &w) {
  return !w.empty() && std::all_of(w.begin(), w.end(), [](unsigned char c) {
    return std::isdigit(c) != 0;
  });
}

std::string as_digits(const std::string &w) {
  static const std::unordered_map<std::string, std::string> kDigit = {
      {"zero", "0"}, {"one", "1"},  {"two", "2"},   {"three", "3"},
      {"tree", "3"}, {"four", "4"}, {"five", "5"},  {"fife", "5"},
      {"six", "6"},  {"seven", "7"}, {"eight", "8"}, {"nine", "9"},
      {"niner", "9"}};
  if (all_digits(w))
    return w;
  const auto it = kDigit.find(w);
  return it == kDigit.end() ? std::string() : it->second;
}

// Digits starting at `i`, run together: "one niner zero" -> "190". `i` ends on
// the first word that is not a number.
std::string take_number(const std::vector<std::string> &w, size_t &i) {
  std::string n;
  while (i < w.size() && n.size() < 6) {
    const std::string d = as_digits(w[i]);
    if (d.empty())
      break;
    n += d;
    ++i;
  }
  return n;
}

size_t after_request(const std::vector<std::string> &w) {
  for (size_t i = 0; i < w.size(); ++i) {
    if (w[i] == "request" || w[i] == "requesting")
      return i + 1;
    if ((w[i] == "can" || w[i] == "could") && i + 1 < w.size() &&
        w[i + 1] == "we")
      return i + 2;
  }
  return w.size();
}

int edit_distance(const std::string &a, const std::string &b) {
  std::vector<int> row(b.size() + 1);
  for (size_t j = 0; j <= b.size(); ++j)
    row[j] = static_cast<int>(j);
  for (size_t i = 1; i <= a.size(); ++i) {
    int diag = row[0];
    row[0] = static_cast<int>(i);
    for (size_t j = 1; j <= b.size(); ++j) {
      const int up = row[j];
      row[j] = std::min({up + 1, row[j - 1] + 1,
                         diag + (a[i - 1] == b[j - 1] ? 0 : 1)});
      diag = up;
    }
  }
  return row[b.size()];
}

size_t common_prefix(const std::string &a, const std::string &b) {
  size_t n = 0;
  while (n < a.size() && n < b.size() && a[n] == b[n])
    ++n;
  return n;
}

size_t after_direct(const std::vector<std::string> &w) {
  size_t at = 0;
  while (at < w.size() && w[at] != "direct")
    ++at;
  return at + 1;
}

} // namespace

Level level(const std::string &transcript) {
  const auto w = words(transcript);
  for (size_t i = after_request(w); i < w.size(); ++i) {
    if (w[i] == "fl" || (w[i] == "flight" && i + 1 < w.size() &&
                         w[i + 1] == "level")) {
      i += w[i] == "fl" ? 1 : 2;
      const std::string n = take_number(w, i);
      if (n.size() == 2 || n.size() == 3)
        return {std::stoi(n) * 100, true};
      return {};
    }
    if (w[i].size() == 5 && w[i].compare(0, 2, "fl") == 0 &&
        all_digits(w[i].substr(2)))
      return {std::stoi(w[i].substr(2)) * 100, true};
    const std::string n = take_number(w, i);
    if (n.empty() || i >= w.size())
      continue;
    if (w[i] == "feet" || w[i] == "ft")
      return n.size() >= 4 ? Level{std::stoi(n), false} : Level{};
    if (w[i] == "thousand" && n.size() <= 2)
      return {std::stoi(n) * 1000, false};
  }
  return {};
}

bool ident_heard(const std::string &transcript) {
  const auto w = words(transcript);
  size_t i = after_direct(w);
  if (i < w.size() && w[i] == "to")
    ++i;
  if (i < w.size() && w[i].size() == 5 && !atc_phonetic::letter_of(w[i]))
    return true;
  size_t n = 0;
  while (i + n < w.size() && atc_phonetic::letter_of(w[i + n]))
    ++n;
  return n >= 5;
}

std::string direct_fix(const std::string &transcript,
                       const std::vector<std::string> &idents) {
  const auto w = words(atc_phonetic::join_spelled(transcript, idents));
  const size_t from = after_direct(w);
  std::string best;
  int best_d = 99;
  bool tie = false;
  for (size_t i = from; i < w.size() && i < from + 6; ++i) {
    for (const std::string &heard :
         {w[i], i + 1 < w.size() ? w[i] + w[i + 1] : std::string()}) {
      if (heard.empty())
        continue;
      for (const auto &id : idents) {
        std::string want = id;
        for (char &c : want)
          c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (want.size() < 2)
          continue;
        int d = edit_distance(heard, want);
        // "Pelater" for PELAD: four letters right, then a word-like ending.
        if (d > 2 && want.size() == 5 && heard.size() <= 8 &&
            common_prefix(heard, want) == 4)
          d = 2;
        // VOR idents are too short to guess at.
        const int allowed = want.size() >= 5 ? 2 : 0;
        if (d > allowed || heard[0] != want[0])
          continue;
        if (d < best_d) {
          best_d = d;
          best = id;
          tie = false;
        } else if (d == best_d && id != best) {
          tie = true;
        }
      }
    }
  }
  return tie ? std::string() : best;
}

bool asks_qnh(const std::string &transcript) {
  const auto w = words(transcript);
  const auto has = [&](const char *t) {
    return std::find(w.begin(), w.end(), t) != w.end();
  };
  // "QLH" is the recogniser's usual slip; "Q N H" comes back spelled.
  auto q = std::find_if(w.begin(), w.end(), [](const std::string &t) {
    return t == "qnh" || t == "qlh";
  });
  for (auto it = w.begin(); q == w.end() && it != w.end(); ++it) {
    const auto left = w.end() - it;
    if (left >= 3 && *it == "q" && (it[1] == "n" || it[1] == "l") &&
        it[2] == "h")
      q = it + 2;
    else if (left >= 2 && *it == "altimeter" && it[1] == "setting")
      q = it + 1;
  }
  if (q == w.end())
    return false;
  // A figure after it: the pilot is giving the QNH, not asking for it.
  static const char *kDigits[] = {"zero", "one", "niner", "nine"};
  if (q + 1 != w.end() &&
      (std::isdigit(static_cast<unsigned char>((q + 1)->front())) != 0 ||
       std::find(std::begin(kDigits), std::end(kDigits), *(q + 1)) !=
           std::end(kDigits)))
    return false;
  return has("request") || has("requesting") || has("give") || has("can") ||
         has("could") || has("what") || has("what's") || has("whats") ||
         has("say") || has("confirm") || has("need");
}

} // namespace pilot_request
