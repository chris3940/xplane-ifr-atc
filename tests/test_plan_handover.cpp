#include <catch2/catch_amalgamated.hpp>

#include "data/plan_handover.hpp"

using plan_handover::Action;
using plan_handover::decide;
using plan_handover::Situation;

namespace {
// Annecy, 2026-12-30: plan imported in OpenTBM, none in the ATC plugin.
Situation annecy() {
  Situation s;
  s.plan_origin = "LFLP";
  s.plan_destination = "LSZS";
  s.written_this_session = true;
  s.departure_field = "LFLP";
  return s;
}
Situation with_our_plan(const char *from, const char *to) {
  Situation s = annecy();
  s.have_plan = true;
  s.our_origin = from;
  s.our_destination = to;
  return s;
}
} // namespace

TEST_CASE("a plan imported in OpenTBM this session is taken", "[handover]") {
  CHECK(decide(annecy()) == Action::Adopt);
}

TEST_CASE("an old plan is never taken in silence", "[handover]") {
  Situation s = annecy();
  s.written_this_session = false;
  CHECK(decide(s) == Action::Offer);
  s.departure_field = "LSZS"; // nor even offered from another airport
  CHECK(decide(s) == Action::None);
}

TEST_CASE("a plan leaving from elsewhere is only offered", "[handover]") {
  Situation s = annecy();
  s.departure_field = "LSZS";
  CHECK(decide(s) == Action::Offer);
}

TEST_CASE("a plan the pilot cleared does not come back by itself",
          "[handover]") {
  Situation s = annecy();
  s.dismissed = true;
  CHECK(decide(s) == Action::Offer);
}

TEST_CASE("our own import wins unless OpenTBM's is newer", "[handover]") {
  Situation s = with_our_plan("LFLP", "LFQA");
  CHECK(decide(s) == Action::None);
  s.newer_than_ours = true;
  CHECK(decide(s) == Action::Adopt);
}

TEST_CASE("the route is never swapped under a clearance", "[handover]") {
  Situation s = with_our_plan("LFLP", "LFQA");
  s.newer_than_ours = true;
  s.clearance_given = true;
  CHECK(decide(s) == Action::Offer);
  s.our_destination = "LSZS"; // same flight: nothing to ask
  CHECK(decide(s) == Action::None);
}

TEST_CASE("without a plan a clearance does not block the takeover",
          "[handover]") {
  Situation s = annecy();
  s.clearance_given = true;
  CHECK(decide(s) == Action::Adopt);
}

TEST_CASE("an empty plan is ignored", "[handover]") {
  Situation s = annecy();
  s.plan_destination.clear();
  CHECK(decide(s) == Action::None);
}

TEST_CASE("the SimBrief ID is read from OpenTBM's preferences", "[handover]") {
  using plan_handover::pilot_id_from_prefs;
  CHECK(pilot_id_from_prefs("levers 1\nsimbrief 1234567\nheadset 0\n") ==
        1234567);
  CHECK(pilot_id_from_prefs("simbrief -\n") == 0);
  CHECK(pilot_id_from_prefs("simbrief someone\n") == 0);
  CHECK(pilot_id_from_prefs("simbrief 12345678901234\n") == 0);
  CHECK(pilot_id_from_prefs("") == 0);
}

TEST_CASE("the registration painted by OpenTBM is read back", "[planhandover]") {
  using plan_handover::registration_from_glyphs;
  float codes[plan_handover::kGlyphs] = {};
  CHECK(registration_from_glyphs(codes).empty());
  // F-HABC: right side first letter first, left side shifted aft.
  const float text[] = {6, 37, 8, 1, 2, 3};
  for (int i = 0; i < 6; ++i)
    codes[2 + i] = codes[8 + i] = text[i];
  CHECK(registration_from_glyphs(codes) == "F-HABC");
  const float digits[] = {14, 28, 28, 28, 18, 3}; // N111RC
  for (int i = 0; i < 6; ++i)
    codes[8 + i] = digits[i];
  CHECK(registration_from_glyphs(codes) == "N111RC");
}
