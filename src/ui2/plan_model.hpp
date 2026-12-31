/*
 * xplane_ifr_atc - AI-powered ATC voice communication for X-Plane 12
 * Copyright (C) 2026 Christopher P. Potter (Linux port + IFR extensions)
 *
 * Licensed under the GNU GPL-3.0-or-later. See LICENSE.
 */

#ifndef UI2_PLAN_MODEL_HPP
#define UI2_PLAN_MODEL_HPP

#include "ui2/settings_model.hpp"

// The Plan tab: SimBrief, and the route ATC is working with. Same rules as
// flight_model.hpp; names start with "p_". [C. P. Potter]
namespace atc_ui2 {

struct Fix {
  std::string label, limit, speed;
  bool next = false, passed = false, approach = false;

  template <class F> static void each(F f) {
    f("label", &Fix::label);
    f("limit", &Fix::limit);
    f("speed", &Fix::speed);
    f("next", &Fix::next);
    f("passed", &Fix::passed);
    f("approach", &Fix::approach);
  }
  bool operator==(const Fix &o) const {
    return label == o.label && limit == o.limit && speed == o.speed &&
           next == o.next && passed == o.passed && approach == o.approach;
  }
};

struct PlanModel {
  std::string pilot_id; // text field "p_pilot_id"
  std::string plan, note, aircraft, filed;
  bool ok = false, busy = false, offer = false;

  std::string sid, star, approach;
  std::vector<Fix> fixes;
  bool no_fix = true;

  std::vector<Option> phases;
  std::string phase_note; // the frequency to tune after a jump

  template <class F> static void each(F f) {
    using M = PlanModel;
    f("p_pilot_id", &M::pilot_id);
    f("p_plan", &M::plan);
    f("p_note", &M::note);
    f("p_aircraft", &M::aircraft);
    f("p_filed", &M::filed);
    f("p_ok", &M::ok);
    f("p_busy", &M::busy);
    f("p_offer", &M::offer);
    f("p_sid", &M::sid);
    f("p_star", &M::star);
    f("p_approach", &M::approach);
    f("p_fixes", &M::fixes);
    f("p_no_fix", &M::no_fix);
    f("p_phases", &M::phases);
    f("p_phase_note", &M::phase_note);
  }
  bool operator==(const PlanModel &o) const {
    bool same = true;
    each([&](const char *, auto member) {
      same = same && this->*member == o.*member;
    });
    return same;
  }
};

} // namespace atc_ui2

#endif // UI2_PLAN_MODEL_HPP
