/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#ifndef ATC_PILOT_REQUEST_HPP
#define ATC_PILOT_REQUEST_HPP

#include <string>
#include <vector>

// What the pilot is asking for in "request flight level 190" and "request
// direct PELAD if possible". Pure text, SDK-free. [C. P. Potter]
namespace pilot_request {

struct Level {
  int feet = 0;      // 0 = no level stated ("request higher")
  bool is_fl = false;
};

// The level stated AFTER the word "request" (or "can we", "could we"): in
// "flight level 170, request flight level 190" the first one is a report.
Level level(const std::string &transcript);

// Which of `idents` was asked for after "direct". Tolerates one or two letters
// misheard, never a tie between two fixes. Empty = none of them.
std::string direct_fix(const std::string &transcript,
                       const std::vector<std::string> &idents);

// True when the point named was heard in full: spelled, or a five-letter word
// right after "direct". Only then can it be refused rather than asked again.
bool ident_heard(const std::string &transcript);

// "Request QNH", "can you give me the QNH?": asked for, not read back.
bool asks_qnh(const std::string &transcript);

} // namespace pilot_request

#endif
