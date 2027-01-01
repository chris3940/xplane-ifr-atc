#include <catch2/catch_amalgamated.hpp>

#include "atc/intent_parser.hpp"
#include "atc/phonetic.hpp"
#include "atc/pilot_request.hpp"
#include "core/xplane_context.hpp"

namespace pr = pilot_request;

TEST_CASE("the level asked for, not the level reported", "[pilotrequest]") {
  CHECK(pr::level("November Romeo Charlie, request flight level 190").feet == 19000);
  CHECK(pr::level("Request climb flight level one niner zero").feet == 19000);
  CHECK(pr::level("Swiss Radar, flight level 170, request flight level 190").feet == 19000);
  CHECK(pr::level("Swiss Radar, flight level 170, request higher").feet == 0);
  CHECK(pr::level("request FL210").feet == 21000);
  CHECK(pr::level("request descent to 9,000 feet").feet == 9000);
  CHECK(pr::level("could we climb flight level 230").is_fl);
  CHECK(pr::level("request descent").feet == 0);
}

TEST_CASE("the fix asked for among those of the route", "[pilotrequest]") {
  const std::vector<std::string> r = {"KELIP", "SOPER", "PELAD", "DJL"};
  CHECK(pr::direct_fix("request direct PELAD if possible", r) == "PELAD");
  CHECK(pr::direct_fix("request direct to Pellad", r) == "PELAD");
  CHECK(pr::direct_fix("request direct so per", r) == "SOPER");
  CHECK(pr::direct_fix("request direct DJL", r) == "DJL");
  CHECK(pr::direct_fix("request direct RONAG", r).empty());
  CHECK(pr::direct_fix("request direct if possible November Romeo Charlie", r).empty());
  CHECK(pr::direct_fix("request direct ABCDX", {"ABCDE", "ABCDF"}).empty()); // tie
}

TEST_CASE("the fix spelled, or garbled into a word", "[pilotrequest]") {
  const std::vector<std::string> r = {"KELIP", "SOPER", "PELAD", "DJL"};
  // Both calls refused on the LFLP -> LSZS flight of 2026-12-30.
  CHECK(pr::direct_fix("Foxtrot Oscar Tango, request direct to Pelater.", r) == "PELAD");
  CHECK(pr::direct_fix("Fox Oscar Tango, request direct to Papa Echo Lima Alpha Delta.", r) == "PELAD");
  CHECK(pr::direct_fix("request direct Papa, Echo, Lima, Alpha, Delta, Foxtrot Oscar Tango", r) == "PELAD");
  CHECK(pr::direct_fix("request direct Delta Juliett Lima", r) == "DJL");
  CHECK(pr::direct_fix("request direct Papa Echo Lima Alpha Mike", r).empty());
  // The full callsign behind the point is not a spelled point.
  CHECK(pr::direct_fix("request direct to Pelater, Foxtrot Charlie Papa Oscar Tango", r) == "PELAD");
  CHECK_FALSE(pr::ident_heard("request direct to Bellatrix, Foxtrot Charlie Papa Oscar Tango"));
  CHECK(pr::ident_heard("request direct to RONAG"));
  CHECK_FALSE(pr::ident_heard("request direct to Bellatrix"));
}

TEST_CASE("a spelled point is put together, a callsign is not", "[pilotrequest]") {
  const std::vector<std::string> r = {"PELAD", "VENAT", "DJL", "OXTAX"};
  auto j = [&](const char *t) { return atc_phonetic::join_spelled(t, r); };
  CHECK(j("Direct to Papa, Echo, Lima, Alpha, Delta.") == "Direct to PELAD.");
  CHECK(j("Oscar Tango, cleared via Victor Echo November Alpha Tango 2 Alpha") ==
        "Oscar Tango, cleared via VENAT 2 Alpha");
  CHECK(j("Foxtrot Oscar Tango Papa Echo Lima Alpha Delta Foxtrot Oscar Tango") ==
        "Foxtrot Oscar Tango PELAD Foxtrot Oscar Tango");
  CHECK(j("passing P E L A D") == "passing PELAD");
  CHECK(j("direct Oscar X-ray Tango Alfa X-ray") == "direct OXTAX");
  CHECK(j("direct Delta Juliett Lima") == "direct DJL");
  // The callsign of an aircraft that happens to hold a VOR ident.
  CHECK(j("Foxtrot Delta Juliet Lima, good day") == "Foxtrot Delta Juliet Lima, good day");
  CHECK(j("taxi to holding point Delta") == "taxi to holding point Delta");
}

TEST_CASE("pilot requests need no language model", "[pilotrequest][intent]") {
  using I = intent_parser::PilotIntent;
  xplane_context::XPlaneContext air{};
  air.on_ground = false;
  auto intent = [&](const char *t) {
    const auto m = intent_parser::parse(t, air);
    CHECK(m.confidence >= 0.7f);
    return m.intent;
  };
  CHECK(intent("November Romeo Charlie, request direct PELAD if possible.") == I::REQUEST_DIRECT);
  CHECK(intent("Geneva Approach, November Romeo Charlie, request direct to PELAD.") == I::REQUEST_DIRECT);
  CHECK(intent("November Romeo Charlie, request flight level 190.") == I::REQUEST_LEVEL);
  CHECK(intent("November Romeo Charlie, request climb flight level 190.") == I::REQUEST_LEVEL);
  CHECK(intent("November Romeo Charlie, request higher.") == I::REQUEST_HIGHER);
  CHECK(intent("November Romeo Charlie, request descent.") == I::REQUEST_DESCENT);
  // A VFR call that mentions an altitude is not a level request.
  CHECK(intent_parser::parse("NorCal Approach, November One Two Three, request flight following to Monterey at 5,500 feet.", air).intent != I::REQUEST_LEVEL);
  CHECK(intent("Direct PELAD, November Romeo Charlie.") == I::READBACK);
}

TEST_CASE("asking for the QNH is not reading it back", "[pilotrequest]") {
  using pilot_request::asks_qnh;
  CHECK(asks_qnh("16000 feet, can you give me the QNH, Oscar Tango?"));
  CHECK(asks_qnh("Oscar Tango, request QNH."));
  CHECK(asks_qnh("Say again the QNH, Oscar Tango."));
  CHECK(asks_qnh("Oscar Tango, request QLH."));
  CHECK(asks_qnh("Request Q N H, Oscar Tango."));
  CHECK(asks_qnh("Can you give me the Q-N-H?"));
  CHECK(asks_qnh("Request altimeter setting, Oscar Tango."));
  CHECK_FALSE(asks_qnh("Confirm QLH 1000, Oscar Tango."));
  CHECK_FALSE(asks_qnh("Confirm Q N H 1000, Oscar Tango."));
  CHECK_FALSE(asks_qnh("Descending 14000 feet, QNH 1000, Oscar Tango."));
  CHECK_FALSE(asks_qnh("Confirm QNH one zero zero zero, Oscar Tango."));
  CHECK_FALSE(asks_qnh("Request descent, Oscar Tango."));
}
