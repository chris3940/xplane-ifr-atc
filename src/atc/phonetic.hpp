// SPDX-License-Identifier: GPL-3.0-or-later
// IFR ground phraseology helper. Copyright (C) 2026 Christopher P. Potter.
#pragma once

#include <cctype>
#include <cstddef>
#include <string>
#include <vector>

namespace atc_phonetic {

// Expand a taxiway / holding-point identifier to its SPOKEN ICAO form: each LETTER
// -> NATO word, each DIGIT -> digit word, joined by spaces.
//   "D"  -> "Delta"            (small fields)
//   "C1" -> "Charlie One"      (big airports, user 2026-07-28 -- LFMN uses C1/A3/W3)
//   "A3" -> "Alpha Three"      "EB" -> "Echo Bravo"
// Separators (slash etc.) are dropped from the spoken form. Falls back to the raw
// identifier if nothing expandable. Shared by the ATC SPOKEN output (ground_operations
// {holding_point}, engine runway-change) AND the STT context bias (atc_session) so the
// biased phrase matches what the controller says and what the pilot reads back.
inline std::string spell_holding_point(const std::string &hp) {
  static const char *kNato[] = {
      "Alpha",   "Bravo",  "Charlie", "Delta",   "Echo",    "Foxtrot", "Golf",
      "Hotel",   "India",  "Juliet",  "Kilo",    "Lima",    "Mike",    "November",
      "Oscar",   "Papa",   "Quebec",  "Romeo",   "Sierra",  "Tango",   "Uniform",
      "Victor",  "Whiskey","X-ray",   "Yankee",  "Zulu"};
  static const char *kDigit[] = {"Zero", "One", "Two",   "Three", "Four",
                                 "Five", "Six", "Seven", "Eight", "Nine"};
  std::string out;
  for (char c : hp) {
    const unsigned char uc = static_cast<unsigned char>(c);
    std::string tok;
    if (std::isalpha(uc))
      tok = kNato[std::toupper(uc) - 'A'];
    else if (std::isdigit(uc))
      tok = kDigit[uc - '0'];
    else
      continue; // drop separators from the spoken form
    if (!out.empty())
      out += ' ';
    out += tok;
  }
  return out.empty() ? hp : out;
}

// The VARIABLE content of an ATC transmission, for the STT context bias.
//
// A fixed phrase list can anchor "cleared to land" or "report established". It
// cannot anchor the part that changes every time -- the fix in "direct ELMEM",
// the procedure in "expect RNAV Zulu approach runway 08" -- and that is exactly
// what the pilot has to read back. Measured on the LOWI arrival of 2026-08-29:
// "direct ELMEM" came back as "LMEM", "RNAV Zulu approach" as "Arnazul
// approaching". ELMEM had been in the bias earlier in the flight and had dropped
// out of the set in force when it was spoken; "RNAV Zulu" was in none of that
// flight's five bias sets at all.
//
// Mining the transmission itself is the only construction that cannot drift out
// of step with what was just said. Returns entries in the ORIGINAL casing.
// See [[coding_bias_covers_readback]]. [C. P. Potter]
inline std::vector<std::string> readback_anchors(const std::string &atc_text) {
  std::vector<std::string> out;
  auto push = [&out](std::string v) {
    while (!v.empty() && (v.back() == ' ' || v.back() == ',' || v.back() == '.'))
      v.pop_back();
    if (v.empty())
      return;
    for (const auto &e : out)
      if (e == v)
        return;
    out.push_back(std::move(v));
  };
  std::string lc = atc_text;
  for (char &c : lc)
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

  // "direct <FIX>" -- the phrase and the bare ident.
  for (std::size_t p = lc.find("direct "); p != std::string::npos;
       p = lc.find("direct ", p + 1)) {
    std::size_t b = p + 7, e = b;
    while (e < lc.size() && std::isalnum(static_cast<unsigned char>(lc[e])))
      ++e;
    if (e > b) {
      const std::string fix = atc_text.substr(b, e - b);
      push("direct " + fix);
      push(fix);
    }
  }

  // "hold at <FIX> as published" and the clock time that ends the hold.
  if (const std::size_t p = lc.find("hold at "); p != std::string::npos) {
    const std::size_t e = lc.find(" as published", p);
    if (e != std::string::npos) {
      push(atc_text.substr(p, e + 13 - p));
      push(atc_text.substr(p + 8, e - p - 8));
    }
  }
  if (const std::size_t p = lc.find("expect further clearance at ");
      p != std::string::npos) {
    push(atc_text.substr(p, lc.find('.', p) - p));
    push(atc_text.substr(p + 28, lc.find('.', p) - p - 28));
  }

  // "<type> [letter] approach" -- "RNAV Zulu approach", "ILS approach".
  // The 24-character window keeps the type and the word "approach" in the same
  // clause, so "RNAV Zulu approach" matches and "... ILS ... contact approach"
  // does not.
  static const char *kTypes[] = {"rnav", "ils",       "rnp",   "vor",
                                 "ndb",  "localizer", "visual", nullptr};
  for (const char **t = kTypes; *t; ++t) {
    const std::size_t q = lc.find(*t);
    if (q == std::string::npos)
      continue;
    const std::size_t a = lc.find("approach", q);
    if (a == std::string::npos || a <= q || a - q > 24)
      continue;
    push(atc_text.substr(q, a - q + 8)); // "RNAV Zulu approach"
    push(atc_text.substr(q, a - q));     // "RNAV Zulu"
  }
  return out;
}


// Spell a run of digits the way ATC says them: "730" -> "seven three zero".
// Non-digits are skipped. Shared by the TTS expanders and the STT bias so the
// spoken form and the biased form are the same string. See
// coding_atc_number_spelling.
inline std::string spell_digits(const std::string &num) {
  static const char *kDigit[] = {"zero", "one", "two",   "three", "four",
                                 "five", "six", "seven", "eight", "nine"};
  std::string out;
  for (char c : num) {
    if (!std::isdigit(static_cast<unsigned char>(c)))
      continue;
    if (!out.empty())
      out += ' ';
    out += kDigit[c - '0'];
  }
  return out;
}

// Spell a VHF frequency digit-by-digit with "decimal" for the dot (ICAO/EU):
// "120.230" -> "one two zero decimal two three zero".
inline std::string spell_frequency(const std::string &mhz) {
  const auto dot = mhz.find('.');
  if (dot == std::string::npos)
    return spell_digits(mhz);
  const std::string whole = spell_digits(mhz.substr(0, dot));
  const std::string frac = spell_digits(mhz.substr(dot + 1));
  if (whole.empty() && frac.empty())
    return {};
  std::string s = whole;
  s += (s.empty() ? "" : " ") + std::string("decimal");
  if (!frac.empty())
    s += " " + frac;
  return s;
}

// Spell a runway designator into its spoken word form for the STT bias:
// "22L" -> "two two left", "04L" -> "zero four left", "09" -> "zero nine".
// Pilots SAY the words, and Voxtral mishears the number words ("two two") as
// the function word "to" ("to to left"); biasing the spoken form anchors the
// correct homophone. Used ALONGSIDE the digit form ("runway 22L") -- Voxtral
// still outputs digits, but the word bias fixes the "to to left" slip (LFMN
// 22L 2026-07-12).
inline std::string spell_runway(const std::string &rwy) {
  static const char *digit[] = {"zero", "one", "two",   "three", "four",
                                "five", "six", "seven", "eight", "nine"};
  std::string out;
  auto add = [&](const char *w) {
    if (!out.empty()) out += ' ';
    out += w;
  };
  for (char c : rwy) {
    if (c >= '0' && c <= '9') add(digit[c - '0']);
    else if (c == 'L' || c == 'l') add("left");
    else if (c == 'R' || c == 'r') add("right");
    else if (c == 'C' || c == 'c') add("center");
  }
  return out;
}

// A RUNWAY IS SPOKEN DIGIT BY DIGIT, AND THE FIRST DIGIT IS "ZERO".
//
// This expander only ever touched the L/R/C suffix and handed "runway 04" to
// the voice as bare numerals -- which Voxtral reads "runway OH four" (user,
// real flight 2026-09-21). ICAO Annex 10 is explicit: the runway designator is
// spoken digit by digit and the figure 0 is "ZERO", never the letter O. The
// pilot then reads back what he heard, so the wrong form propagates into the
// read-back and into the STT bias comparison.
//
// spell_runway() already produces exactly this form for the bias; the spoken
// text now uses the same function, so the two can no longer disagree.
// Scoped to text following "runway " so waypoint idents (ABDI8R, FN04A) and
// the CIFP role fixes are never touched. The transcript keeps the compact
// "runway 04" -- this rewrite is for the voice only. [C. P. Potter]
inline std::string speak_runways(std::string s) {
  const std::string kw = "runway ";
  std::string out;
  out.reserve(s.size() + 32);
  size_t pos = 0;
  while (true) {
    const size_t hit = s.find(kw, pos);
    if (hit == std::string::npos) {
      out += s.substr(pos);
      break;
    }
    size_t j = hit + kw.size();
    const size_t d0 = j;
    while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j])))
      ++j;
    // A side letter counts only when it ends the token: "04L," yes, "04LX" no.
    size_t end = j;
    if (j > d0 && j < s.size()) {
      const char c = static_cast<char>(
          std::toupper(static_cast<unsigned char>(s[j])));
      const bool word_end = (j + 1 >= s.size()) ||
                            !std::isalnum(static_cast<unsigned char>(s[j + 1]));
      if (word_end && (c == 'L' || c == 'R' || c == 'C'))
        end = j + 1;
    }
    out += s.substr(pos, hit - pos + kw.size());
    if (j == d0) { // "runway" not followed by a designator -- leave it alone
      pos = hit + kw.size();
      continue;
    }
    out += spell_runway(s.substr(d0, end - d0));
    pos = end;
  }
  return out;
}

// A FREQUENCY IS NEVER A CARDINAL NUMBER.
//
// The TTS chain already expands squawk, flight levels, runways and navigation
// fixes, but frequencies were handed to the voice as bare numerals -- and a
// neural voice reads "121.730" however it feels like on the day: sometimes
// "one twenty one point seven thirty", sometimes the outright wrong "one
// hundred twenty one decimal seven hundred thirty" the user heard on
// 2026-09-10. The pilot then reads back what he heard, and the read-back
// verifier rejects it. ICAO Doc 4444 is unambiguous: frequencies are spoken
// digit by digit, with "decimal".
//
// Only a plausible VHF aviation frequency is rewritten -- three digits in the
// 108-137 MHz band, a dot, then two or three digits. That shape does not occur
// anywhere else in ATC speech: QNH and squawk carry no dot, altitudes and
// speeds are cardinals without one, and a distance in that band with two
// decimals is not something a controller says. [C. P. Potter]
inline std::string speak_frequencies(const std::string &text) {
  std::string out;
  out.reserve(text.size() + 32);
  size_t i = 0;
  while (i < text.size()) {
    const bool left_ok =
        (i == 0) || (!std::isalnum(static_cast<unsigned char>(text[i - 1])) &&
                     text[i - 1] != '.');
    size_t e = i;
    while (e < text.size() && std::isdigit(static_cast<unsigned char>(text[e])))
      ++e;
    const size_t whole_len = e - i;
    bool matched = false;
    if (left_ok && whole_len == 3 && e < text.size() && text[e] == '.') {
      size_t f = e + 1;
      while (f < text.size() && std::isdigit(static_cast<unsigned char>(text[f])))
        ++f;
      const size_t frac_len = f - (e + 1);
      const bool right_ok =
          f >= text.size() || !std::isalnum(static_cast<unsigned char>(text[f]));
      const int mhz = (text[i] - '0') * 100 + (text[i + 1] - '0') * 10 +
                      (text[i + 2] - '0');
      if ((frac_len == 2 || frac_len == 3) && right_ok && mhz >= 108 &&
          mhz <= 137) {
        out += spell_frequency(text.substr(i, f - i));
        i = f;
        matched = true;
      }
    }
    if (!matched) {
      out += text[i];
      ++i;
    }
  }
  return out;
}

// The letter a word of the phonetic alphabet stands for, upper case; a letter
// said alone is itself. 0 for any other word.
inline char letter_of(std::string w) {
  for (char &c : w)
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  if (w == "xray" || w == "x-ray")
    return 'X';
  if (w.size() == 1 && std::isalpha(static_cast<unsigned char>(w[0])))
    return static_cast<char>(std::toupper(static_cast<unsigned char>(w[0])));
  static const char *kWords[] = {
      "alpha",  "alfa",    "bravo",   "charlie",  "delta",  "echo",
      "foxtrot", "golf",   "hotel",   "india",    "juliet", "juliett",
      "kilo",   "lima",    "mike",    "november", "oscar",  "papa",
      "quebec", "romeo",   "sierra",  "tango",    "uniform", "victor",
      "whiskey", "whisky", "yankee",  "zulu"};
  for (const char *k : kWords)
    if (w == k)
      return static_cast<char>(std::toupper(static_cast<unsigned char>(k[0])));
  return '\0';
}

// "direct Papa, Echo, Lima, Alpha, Delta" -> "direct PELAD".
//
// Applied once to everything the pilot says, so no request, readback or report
// has to know that a point can be spelled. Only the idents given are ever put
// together: a callsign is spelled the same way and must stay as it is. A VOR
// ident (under five letters) is too short to be told from a callsign, so it also
// needs a word that announces a point. [C. P. Potter]
inline std::string join_spelled(const std::string &text,
                                const std::vector<std::string> &idents) {
  struct Tok {
    size_t b, e;
    char letter;
  };
  std::vector<Tok> t;
  for (size_t i = 0; i < text.size();) {
    if (!std::isalnum(static_cast<unsigned char>(text[i]))) {
      ++i;
      continue;
    }
    size_t e = i;
    while (e < text.size() &&
           (std::isalnum(static_cast<unsigned char>(text[e])) ||
            (text[e] == '-' && e == i + 1 && (text[i] == 'x' || text[i] == 'X') &&
             e + 1 < text.size() && (text[e + 1] == 'r' || text[e + 1] == 'R'))))
      ++e;
    t.push_back({i, e, letter_of(text.substr(i, e - i))});
    i = e;
  }
  auto announces = [&](size_t k) {
    if (k == 0)
      return false;
    std::string w = text.substr(t[k - 1].b, t[k - 1].e - t[k - 1].b);
    for (char &c : w)
      c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return w == "direct" || w == "to" || w == "via" || w == "over" ||
           w == "overhead" || w == "passing";
  };
  std::string out;
  size_t copied = 0;
  for (size_t i = 0; i < t.size();) {
    const std::string *hit = nullptr;
    for (const auto &id : idents) {
      if (id.size() < 2 || i + id.size() > t.size() ||
          (hit && id.size() <= hit->size()))
        continue;
      size_t n = 0;
      while (n < id.size() && t[i + n].letter == id[n])
        ++n;
      if (n == id.size() && (id.size() >= 5 || announces(i)))
        hit = &id;
    }
    if (!hit) {
      ++i;
      continue;
    }
    out += text.substr(copied, t[i].b - copied) + *hit;
    i += hit->size();
    copied = t[i - 1].e;
  }
  return out + text.substr(copied);
}

} // namespace atc_phonetic
