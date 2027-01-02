# Changelog — IFR

Release notes for the IFR feature set of this fork. Platform and build notes are
in [README-LINUX.md](README-LINUX.md) / [README-WINDOWS.md](README-WINDOWS.md);
what the IFR flows do and their known limits are in
[README.md](README.md).

Every entry below was diagnosed from a captured `Log.txt` / `transcript.log` pair
of a real flight, and says which one.

---

## 0.9.3 — in test (0.9.3-beta1, 2027-01-02)

From the flight LIMF -> LFLP of 2027-01-01, held at PINOT on the SALEV 3P.

Known defect, already in 0.9.2: LSGG RNAV 22 after the BELU3R ends without a landing
clearance (the ILS 22 is fine).

- **The cruise level comes at once when the SID has no ceiling left.** The rule of
  0.9.2 cleared only the next minimum: FL190 at 25:23, and FL220 five minutes later.
  A local hold of `airport+.json` still wins: Annecy westbound, FL110 under Geneva.
- **No crumbs in the climb**: a step that would leave 2000 ft or less goes to the
  cruise level (FL210, then FL220).
- **A hold never makes an arrival climb**: AMFOU starts at FL160, it was given to an
  aircraft at FL110. With several published bands, the nearest one at or below the
  cleared level is used.
- **Nothing contradicts the hold**: no vectors, approach clearance, step-down or speed
  until "cleared to leave the hold"; no route challenge during the turn back.
- **`make package` refuses a changed clearance** until it is accepted (`test-flights`).
- **A hold is given only where one is published.** The hold of a fix was looked up by
  its name alone: PINOT got the one of another PINOT, near Shanghai. The region is now
  checked. On this arrival the hold is at PIRUV.
- **The hold is decided before the approach clearance**, never after it, so the last
  fix of the STAR can have one.
- **The readback of a hold is understood**: it was answered "say again" six times.
- **"FL 220" is read like "flight level 220"**: a correct readback was answered "say
  again" when Mistral was out of quota.

---

## 0.9.2 — 2027-01-01

From the ground test of 2027-01-01 at Turin, runway 36 to KUKEV, cleared "via TOP
1 Alpha, initial climb to 2000 feet".

- **The SID choice is stable.** When several SIDs lead to the first filed fix, the
  one taken was the first found in memory. Since 30 July 2026 that could be a
  conventional SID whose transition ends at the fix: TOP1A, which flies 19 NM south
  first, instead of KUKE1Z. Now: the SID named after the fix, RNAV first. The new
  list `sid_last_choice` of `airport+.json` names the exceptions: at Nice, letter A
  is for jets and B for propellers.
- **A SID with an en-route transition is cleared with it**: "via TOP 1 Alpha, KUKEV
  8 Lima transition". Its other transitions no longer mix in.
- **The initial climb respects the SID**: 6000 ft at Turin, the highest minimum
  published below the transition altitude.
- **Every minimum of the SID is watched**, not only the first one: the climb is
  cleared before the aircraft levels off too low to reach the next one.
- **No more "confirm route" during the SID** when the next sector takes over early:
  ATC already expected the exit fix while the aircraft flew the turns.
- **SIDs published for both parallel runways** ("04B", Nice) are now followed fix by
  fix; they were not at all.
- **Changelog and readme** for the SkunkCrafts Updater tabs.

---

## 0.9.1 — 2027-01-01

- **Linux**: the plugin of the 0.9.0 download needed `libOpenGL.so.0`, which many
  machines do not have, and did not load there. It now needs only `libGL.so.1`,
  like X-Plane. Nothing else changes.

---

## 0.9.0 — 2027-01-01

A new numbering: 0.9 comes **after** the 4.x versions. The project is now devoted
to IFR in Europe with Mistral. VFR, OpenAI and the offline mode stay in the code
but are no longer supported.

- **One new window**, in English or French: flight, frequencies, radio, plan,
  settings, about. It shows what is still to be read back, what may be said, and
  what is in force from the departure clearance on.
- **New name**: IFR AI ATC, folder `xplane_ifr_atc`.
- **Works without a Navigraph subscription**, on the data shipped with X-Plane.
  Current data stays strongly recommended.
- **Requests**: direct to a fix, spelled if need be, higher or lower level, a given
  level, QNH.
- **Level watch**: ATC compares the true pressure altitude with the cleared level,
  300 ft, or 200 ft from FL290 to FL410, and asks to check the altimeter setting.
- **An instruction left unanswered is given again**, frequency changes included.
- **A climb is never cleared below the first published minimum of the SID**, even
  when the wind turns during the take-off.
- **Radar vectors corrected for the wind** when the aircraft comes from beyond the
  final approach fix.
- **OpenTBM**: a plan imported in the aircraft is taken over or offered.

Windows and macOS versions are built; neither has been tried in X-Plane yet.

---

## 4.4.0 — what changed since 4.3.1

The short version for someone upgrading: **4.3.1 flew an IFR arrival on a
published STAR and approach. 4.4 adds radar vectoring, a realistic stepped
descent, holds, AFIS fields, and an airspace layer that no longer needs a navdata
subscription to answer.** 183 commits, ~20 000 lines.

Everything below is off-by-default where it changes existing behaviour, and the
[What is supported, and what is not](README.md#what-is-supported-and-what-is-not) still applies: these flows have
been flown in a limited set of configurations.

### New — radar vectors to final

The headline feature. Tick **`FORCE APP VECTORING`** in the IFR tab and ATC
positions the aircraft onto the final approach course with headings instead of
sending it round the published procedure:

```
28 NM  turn left heading 026, reduce speed to 210 knots,
       descend flight level 60, vectoring for ILS approach runway 06
18 NM  descend 5000 feet, QNH 1024
12 NM  12 miles from KOLOT, descend 2500 feet, QNH 1024
       until established, cleared ILS approach runway 06
 9 NM  reduce speed to 160 knots
 6 NM  (silent — the aircraft is on the localiser and has the track)
```

The rule it is built around: **one heading closes with the final approach course,
the pilot makes the interception himself, and he is on the track at least 5 NM
before the FAF.** ICAO Doc 4444 8.9.4.1 puts it plainly — vectoring *terminates
at the time the aircraft leaves the last assigned heading to intercept the final
approach track* — so there is no routine second vector onto the course. A further
heading exists only as a **correction**, when the controller can see the
interception is not working.

The clearance is a package, not a line (6.7.3.2.7): **position relative to a fix
on the final approach track, the altitude to be maintained until established, and
the approach clearance** travel together — and that altitude is the **published
platform**, the FAF crossing altitude, so the aircraft meets the glide path from
below as 8.9.3.6 requires. On the simulated Dortmund arrival it crosses 5.9 NM
from the FAF at 2685 ft with the path at 4360: 1675 ft below it.

- **No circuit is flown.** IFR radar vectoring has no traffic pattern, no
  downwind and no base — only headings that deliver the aircraft to one place:
  the point the intercept starts from, abeam the final approach course and far
  enough out that the last turn is the nominal 30 degrees. The closing heading is
  simply the bearing to that point, so the ordinary arrival gets **one vector,
  then the intercept that carries the clearance**. The entry point moves further
  out when the descent needs the miles, which is how height is absorbed without a
  leg of its own. An outbound extension survives only as the declared exception —
  a procedure that prescribes one, or genuinely no room — and is announced as
  "extending for spacing". No single vector asks for more than 110 degrees of
  turn; a larger reversal is split. Measured on LSGG runway 22
  (`make replay-lsgg`) and on a real LFQA arrival.
- **Every leg level is floored by the sector MSA, then by grid MORA.** Where
  neither source answers, ATC refuses to vector and the panel says
  `DISABLED: NO MSA` rather than inventing a safe altitude.
- `FORCE APP VECTORING` (every arrival vectored, for practice) is the setting
  that works. `ALLOW VECTORING` -- ATC choosing to vector when it makes
  operational sense -- is **declared but NOT active in this build**: the
  per-arrival decision is still a placeholder, so the checkbox is greyed out and
  labelled "not yet active". Both default off; with them off nothing changes.
- Two modes are decided per arrival and logged — vectors to final, or vectors to
  the IAF where terrain or a curved final forbid the first. **The IAF mode is not
  implemented**; those arrivals keep the published procedure.
- Non-compliance is met with a re-issued vector or a confirmation, never a silent
  abandon. A re-cut that lands on the heading already assigned is not
  transmitted — below 3° there is nothing to fly.
- **The speed is released** once the FAF is behind -- "resume normal speed". An
  assigned speed stays in force until cancelled (ICAO 4.6.1.2) and the aircraft
  must be told when it no longer applies (4.6.1.7); ours never was. And an
  assigned speed is no longer restated as a maximum when a readback is
  challenged -- "160 knots" and "160 knots or less" are different instructions.
- **Speed is controlled**: 210 kt with the intercept heading for sequencing,
  160 kt separately about 9 NM from the FAF (EUROCONTROL's 160 kt from 8 NM),
  so the pilot is not handed a turn, a descent and a speed in one breath, and
  the last turn does not overshoot the axis.

New readers: `msa_db` (sector minimum altitudes) and `mora_db` (worldwide grid
MORA) were added as prerequisites and are used wherever a floor is needed.

### New — the descent is flown down, not dropped

- **Stepped descent.** A single "descend flight level 100" from FL280 is replaced
  by a ladder — FL100, the destination terminal ceiling, 6 000, then the
  platform — issued one rung at a time and never the next until the previous is
  flown. From a very high cruise the first step is capped so no clearance asks
  for 25 000 ft at once.
- **The top of descent is computed on the path actually flown**, leg by leg,
  including a STAR that loops back on itself, instead of a straight line.
- **When the STAR publishes no constraint**, the target becomes the first point
  of the *cleared approach*.
- **`DESCEND VIA` clearance** (ICAO Doc 4444 / SERA.14001), always carrying a
  level.
- **"Advise when ready to descend"** negotiation before the top of descent.
- **`EXPEDITE DESCENT` wording** when ATC is asking for a steep gradient, and a
  monitor for the other half — an aircraft not descending enough, now judged
  against the constraining *fix* rather than the airport.
- Every descent clearance writes one line to `Log.txt` saying which fix
  constrained it, what was transmitted, whether that level is a rung, and the
  arithmetic that fired it.

### Fixed — traffic called in feet and by its type code

Swiss Radar, 31 December 2026: "traffic, 11 o'clock, 8 miles, converging,
indicating 16300 feet, BE9L". From the transition level up, traffic is now given
as a flight level, and common aircraft by name: "indicating flight level 168,
King Air". A QNH request is also understood when the recogniser writes "QLH" or
"Q N H", or when the pilot says "altimeter setting".

### New — "request direct" and "request flight level"

Recognised without the language model, and always answered. In cruise:

- "Request direct PELAD (if possible)": granted for a fix still ahead on the
  route, which ATC then follows; also during the arrival, up to the last fix
  before the final approach. Refused under vectors, in a hold, below the grid
  MORA of the direct track, or for a point that is not on the route.
- "Request (climb / descent) flight level 190": the level asked for is the level
  given, above the filed one included. Refused when it is not a whole thousand,
  below terrain over the next 100 NM (ATC gives the minimum), or to climb when
  the descent is due. The filed step levels stay quiet while it holds.
- Traffic and airspace limits are not taken into account.
- Wording after ICAO Doc 4444, 16th edition: "proceed direct PELAD", "unable flight
  level 90 due terrain, alternative is flight level 170, advise", "expect descent
  at (UTC time)" instead of "in N minutes", "stand by" instead of "expect lower
  shortly".

### Fixed — a cruise nobody was watching

LFLP-LSZS, 2026-12-30: FL180 flown on an FL170 clearance, then headings of the
pilot's own, without a word from ATC, and "direct PELAD" refused twice although
PELAD is on the route.

- The cruise watch (level, track, direct, top of descent) stopped as soon as the
  tuned frequency was *classified* Approach. 119.175 is, since `airport+.json`
  names it as Samedan's approach unit. The frequency of the sector that holds the
  aircraft now always counts, so the watch also runs on Geneva Approach.
- A route point spelled in the phonetic alphabet ("Papa Echo Lima Alpha Delta") is
  put together in everything the pilot says: requests, readbacks and reports. A
  point garbled into a word ("Pelater") is recognised in a direct request. A point ATC did not catch draws "say again
  requested point"; only one heard in full is refused as not on the route.
- "Direct to PELAD" without the word "request" is answered in cruise when ATC has
  nothing to be read back.
- The next 12 route fixes, not 8, are given to the speech recognition.

### Fixed — held at FL140 for good on a low QNH

LFLP to LSZS filed at FL170, QNH 1000: cleared to FL140, never higher. The climb
compared the altitude on the QNH with the flight level, and level at FL140 the
aircraft was at 13 600 ft, never "close enough". Every rung of the climb is now judged
on the standard setting, and by the transition altitude of the departure, not by the
16 000 ft of Samedan. The level watch in cruise follows the same rule.

### Fixed — one limit between flight levels and feet: the transition level

At or above the transition level ATC now speaks and watches flight levels on the
standard setting, below it feet on the QNH: climb, cruise, descent, holds, vectors,
the speech recognition hints and the window. The level comes from the published
transition altitude and the QNH: the departure's until the descent, then the
destination's.

### Fixed — vectors to final given too late, and away from the field

LFLP-LSZS runway 21, 2026-12-31: arriving from the far side of the FAF, the vectors
were judged once, 23 NM out, refused for good as too long, and the reversal at the IAF
took over at RONAG: heading 007, away from the field.

- A leg too long for now is looked at again as the route shortens it. From the far
  side the first heading now comes a minute or so after "direct RONAG", straight to
  the turning point.
- The circuit is shorter: two more headings, on the axis 3 to 5 NM before the FAF.
- The reversal at the IAF is only flown where the final cannot be joined before the FAF
  (LOWI). Elsewhere: vectors to final, or the published procedure.
- Vectors are refused when high ground leaves more than 3500 ft to lose after the last
  turn (LSZS runway 03): the published procedure is flown.
- An approach cleared with the last vector is now handed to Tower or Information.

### Fixed — sent to Tower while still flying away from the runway

- On a published reversal that passes beside the FAF on its way out (EDLW ILS 06 from
  DOR), the aircraft was transferred to Tower and cleared to land on heading 244. The
  transfer now waits for the turn to final.
- Test bench: `replay-star` flies the approach in half-mile steps with real turns;
  `test-crossing` tells the engine which runways are paved, with a grass case added.

### Fixed — flight plan closed while taxiing in

- Where Tower gives the taxi itself, reading back "taxi to the apron, report on stand"
  closed the flight plan. It is now closed by the call from the stand.
- The seven IFR scenarios set aside are repaired and back in `make test`; new
  `replay-lfmn` (LFLP-LFMN, ABDI8R, ILS 04L).

### Fixed — a flight level turned into an altitude without QNH

- FL160 in force stayed the clearance, yet ATC asked "confirm your level, cleared
  16000 feet" once it applied Samedan's transition altitude. A flight level stays one
  until another level is given; an altitude always comes with the QNH the first time
  each controller gives one.
- "Can you give me the QNH?" is answered.

### Fixed — "direct SOPER" refused as already passed, 50 NM ahead

LFLP-LSZS, 2026-12-31. At the first call after a runway 22 take-off the aircraft
headed south-west and the whole route lay north-east: every fix was behind its
heading, so ATC believed the route finished. Directs were refused and the course was
no longer watched for the rest of the climb and cruise. The place on the route now
comes from the position of the aircraft, never from its heading, and "already passed"
is checked against that position before it is said.

In the Flight tab, *In force* shows the next fix cleared to or the assigned heading,
and `---` when there is neither: never the destination in its place.

### Fixed — "3000 feet" answered "say again"

After "report passing 3000 feet", a call as short as "3000 feet, Oscar Tango" is the
report. It used to draw "say again" seconds before the transfer.

### Changed — the phase never follows the kind of frequency

An approach unit also works aircraft in cruise. The flight is in the approach phase
when the approach phase has begun, whatever the frequency.

- In cruise, descent and arrival, calls on an approach frequency are handled exactly
  as on an area frequency; "radio check" is no longer answered "radar contact".
- The cruise watch is held back only on Tower, Ground, ATIS and the like.
- In the climb, a call on an area frequency is no longer ignored as a wrong one.
- The ENR button names the unit and frequency of the zone (Swiss Radar 128.050).

### New — Geneva and Zurich area sectors, and a mark on corrected frequencies

The same flight crossed ZURICH CTA on 119.175. The zone was recognised, but
nothing said who works it, so the national frequency was kept.

- `airspace+.txt` can now name the unit of an existing zone without redrawing it: a
  record with `AN`, `AG` (unit) and `AF` (frequency) and no geometry. The polygons of
  the navigation data stay in force.
- GENEVA CTA is worked by Swiss Radar on 124.225 and ZURICH CTA on 128.050, Samedan
  arrivals included. A small volume with no known unit (CORRIDOR A9.1) no longer
  takes the aircraft away from the zone around it.
- A frequency that comes from the plugin's own files is marked "corrected" in the
  Flight and Frequencies tabs: an AIRAC update does not refresh it.

### Fixed — vectored away for nine minutes, at a VFR level

LFLP-LSZS, 2026-12-30: fifteen seconds after "direct RONAG", a vector took the
aircraft the other way, "heading 073, descend 15500 feet", and nothing more was
said for almost nine minutes: the next turn was some 38 NM away from the field.

- A vector that needs more than 15 NM outbound is no longer given. The published
  procedure is flown instead, even with vectors forced on every arrival.
- Vectoring levels are whole thousands of feet; x500 is a VFR level.
- "No speed restrictions" no longer cancels a speed given seconds before.
- "No speed restrictions" and "report when ready to taxi" are recognised as
  readbacks without the language model.

### Fixed — no-STAR arrival sent direct to an approach fix

- "Direct RONAG" (LSZS runway 21): the route was rebuilt right after and ATC went
  on following the last filed fix, PELAD. An aircraft that obeyed never overflew
  PELAD and was never cleared for the approach. ATC now follows the fix it gave.

### New — a new window

- Plugins menu, *IFR AI ATC window* (or the command `xplane_ifr_atc/window`): one
  window, six tabs, French or English after X-Plane's language. It remembers its
  place and folds into two lines.
  - **Flight**: controller, frequency, airspace, last instruction, what is still to
    be read back and how to say it, values in force: level, the heading ATC
    assigned or else the next fix cleared to, speed, squawk.
  - **Frequencies**: controllers here, nearest airport, destination; a click puts a
    frequency in standby, *Swap* makes it active. Airspace the aircraft is in.
  - **Radio**: every exchange, newest first; optional text line.
  - **Plan**: SimBrief import, procedures given by ATC, the route ATC follows with
    its limits, resuming ATC at a phase.
  - **Settings**: Mistral key (pasted, never shown), navigation data, callsign,
    radio, microphone test, ATC behaviour, voices.
  - **About**.
- The former windows stay in the menu.
- The callsign typed in OpenTBM is taken over, once per change and never under a
  clearance. Nothing changes without OpenTBM.

### New — the plan imported in OpenTBM

- When OpenTBM has imported a SimBrief flight during the session, from the airport
  the aircraft is at, ATC uses it without a second import, and takes the SimBrief
  pilot ID too. An older plan, or one leaving from elsewhere, is offered in the IFR
  tab and never taken in silence; a route is never swapped under a clearance.

### New — X-Plane's own navigation data

- Without a complete set in `Custom Data`, procedures, fixes, airspace and safety
  altitudes are read from the data shipped with X-Plane 12. The IFR tab shows which
  set is in use, its cycle and whether it has expired, and can force X-Plane's own.
- Mistral is the default voice engine.

### Fixed — arrivals without a STAR into high terrain

- The first descent is no longer cleared below the IAF's published minimum, nor
  below sector MSA / grid MORA.
- Approaches coded without a named transition (about one in eighteen) are joined
  at the fix their final segment starts on, and are cleared like the others.
- A clearance request without an imported SimBrief plan is refused, with the reason.
- Levels are spoken in feet up to the airport's published transition altitude,
  read from the CIFP when the scenery does not carry it.
- A fix the aircraft is still flying to is no longer counted as passed where the
  procedure doubles back; the approach clearance is no longer withheld for
  vectors that were refused; an AFIS destination now gets its transfer.
- "Direct" to a SID exit fix is offered only when it cuts something.
- Reading a traffic advisory back is accepted as an answer to it.

### New — airspace that answers without a navdata subscription

- **`atc.dat` fallback.** Where the OpenAir airspace export is silent, the same
  query is retried against X-Plane's own `atc.dat`. Users without a navdata
  subscription can now fly the IFR flows at all.
- **Volumes are classified by their ICAO class letter**, not only by a keyword in
  the name. European exports put the class in one field and the type in the name,
  so anything without a type word used to be invisible. The index grows from
  8 100 to 10 239 volumes, and 74 restricted/danger areas that were being indexed
  by accident are now excluded.
- **Terminal stack walk** — for exports that omit the type word entirely.
  Germany names almost no volume `TMA` or `CTA` (17 % of its controlled volumes
  carry a type word, against 92–100 % in the eight other countries measured), so
  every German arrival had no terminal area at all: no descent rung, no
  descend-to-enter, no terminal handoff. The terminal shelf is now derived from
  the *shape* of the vertical stack instead. Off by default and enabled per
  destination (`ED`, `LI`). It also fixes **Turin**, whose terminal airspace is
  named `MILAN CTA ZONE 24 DON BOSCO` inside a country that is otherwise 99 %
  correctly named.
- The destination terminal query anchors on the **FAF**, not the field, where the
  walk is enabled — at Dortmund the terminal area covers the FAF but not the
  runway.
- **Blanket blocks are resolved to their controller.** The export strips names
  off some volumes, so what a controller calls *Langen* is recorded as
  `AIRSPACE CLASS C`; logs now print both.
- **Above the UIR floor, the regional centre is named** ("Reims"), not the
  country ("France"). France only; frequencies untouched.
- Cross-border **delegated airspace** is supported through an `airspace+.txt`
  overlay (Slovenia upper, LFFF→LSAS).

### New — arrival and approach

- **Published holds.** ATC may issue a hold at a STAR fix — "hold at FIX as
  published, maintain <level>, expect further clearance in N minutes" — read from
  `earth_hold.dat`, blocking other clearances until it expires.
- **Direct-to shortcuts on the STAR**, offered inside a window around the STAR
  entry, and **connector STAR chaining** when the filed STAR ends away from the
  approach.
- **Approach selection gates on the destination METAR** (visibility, ceiling),
  not on the weather at the aircraft.
- **`FORCE ILS IF AVAILABLE` setting** — assigns the ILS whenever the arrival
  runway publishes one, bypassing the per-airport filter and the RNAV-first
  ranking.
- **Non-RNAV approaches got their final segment back.** The CIFP reader had been
  treating the approach-type letter as the segment marker, so every ILS, VOR, LOC
  and NDB approach had no FAF and no missed-approach point.
- Per-airport overrides in `airport+.json`: runway configuration, approach list,
  controllers and frequencies, departure holds, SID initial climbs.

### New — departure

- **SID initial climb** read from the earliest constrained SID fix, with a
  climb ladder driven by the airspace above rather than hardcoded per field.
- **Lateral sector handoff during the SID climb**, probing the aircraft's own
  volume rather than the stack above it.
- **Omnidirectional departure phraseology** when no SID applies.
- **Departures are no longer cleared into a neighbour's TMA**: the climb probe
  now checks who owns the airspace ahead.

### New — AFIS fields

Fields with an information service and no control are modelled end to end: the
IFR clearance comes from the overlying ACC on the ground, there is no line-up or
takeoff clearance, self-announcements are acknowledged, and ATC never answers
"unable". Classification was corrected to use "no Ground **and** no Approach
frequency", which had been mislabelling Innsbruck.

### New — phraseology and radio

- **Full registration on first contact, abbreviated afterwards** — once per
  flight, not once per frequency. Operator callsigns are never abbreviated.
- **Multi-item clearances and cumulative readback**: several instructions in one
  transmission, tracked per field slot with latest-wins.
- **Speed control** — 250 kt below FL100 combined with the next fix's published
  cap, including during the SID climb.
- **SID/STAR designators are spoken properly**: `ABDI8R` → "ABDIL EIGHT ROMEO".
- **Airport names, never ICAO codes**, in spoken labels ("Reims Prunay").
- **Readback correction follows ICAO**: NEGATIVE, I SAY AGAIN, then the correct
  version.
- **Radio check** answers "reading you five".
- QNH is stated only when a level is assigned in feet, never with a flight level.

### New — ground

- **Runway crossing clearance** offered at the Tower check-in, with a report when
  vacated.
- **GA parking stands**: taxi to a size- and type-appropriate stand read from
  `apt.dat`, rather than an airline gate.
- Post-landing "holding short" on Ground leads to taxi-to-parking, and the IFR
  flight plan closes at the stand.

### New — simulator integration

- **Time acceleration is supported.** Every ATC timer used to run on a wall
  clock, so speeding the sim up made the aircraft cover far more track miles per
  timer second than intended. Timers now follow **sim time**, and `Log.txt`
  reports the factor: `Sim time: running at 2.0x wall clock`.

### Speech recognition

- **Phase-aware context bias** — the vocabulary sent to the recogniser is trimmed
  to the current flight phase, and fixes already behind the aircraft are dropped.
- Anchors for the phrases that were being mangled ("report airborne", "say
  again", landing calls), and SimBrief's pseudo-fixes excluded from the
  departure vocabulary.
- Note: the context-bias mechanism is **Voxtral-only**.

### Performance

- **The pre-top-of-descent chain was rebuilding every frame**, re-reading a 15 MB
  navdata file, and consumed 106 ms of a 106 ms flight loop. It is now cached on
  the route and approach identity. If you saw the simulator stutter in the
  descent on an earlier beta, this is it.

### Developer tooling

- A **closed-loop REPL pilot** that obeys ATC — retunes, checks in, flies the
  cleared levels — so an arrival can be replayed headless.
- **OFP replay**: load a real saved flight plan and replay it.
- Real-data test harnesses for AFIS, STAR tracking and the EDLW arrival.
- Algorithm specifications in `docs/`, each carrying its version, date and the
  build it was written against: `algorithm-descent.md`, `algorithm-airspace.md`,
  `force-app-vectoring.md`, and `open-questions.md` for what is still undecided.

### Not done, and known

- **Pilot level requests** (request to maintain / higher / lower, with ATC
  approving or refusing) — still owed before the public build.
- **Vectors to the IAF** are decided and logged but not flown.
- **Sector handoffs fire on crossing the boundary**, not a minute or two before
  it as real ATC does.
- **Departures are not covered by the terminal stack walk** — the German fix
  applies to arrivals only.
- Readback *verification* is deliberately not enforced, pending better speech
  recognition.
- Distances outside the descent planner are great-circle, not routed.
- Upper-airspace regional naming is corrected for France only.

---

## Unreleased — 4.4.0-beta

Three flights drove this batch: **LFLP → LFMN** (2026-08-14 morning) and two
attempts at **LFLP → EDLW** (2026-08-14 afternoon and evening) — the first long
cross-border legs into Germany, the second broken off when the descent went
wrong 200 NM out.

### Added

- **Time acceleration is now supported.** Every ATC countdown ran on a wall
  clock, so speeding the sim up made the aircraft cover far more track miles per
  timer second than intended — approach step-downs, sector handoffs and readback
  budgets all fired late in flight terms. Timers now follow **sim time**, and
  `Log.txt` reports the measured factor once per change:
  `Sim time: running at 2.0x wall clock`.
- **`FORCE ILS IF AVAILABLE` setting** (Settings tab, off by default). Assigns
  the ILS whenever the arrival runway has one published, bypassing both the
  weather-gated choice in `airport+.json` and the RNAV-first ranking. A runway
  with no ILS is unaffected. Added because the `approaches` list in
  `airport+.json` is a filter, not a preference, which can make a published ILS
  structurally unreachable.

### Fixed — approach and arrival

- **Non-RNAV approaches lost their entire final segment.** The CIFP reader treated
  route type `R` as "final approach body", but that letter is the *approach type*
  (`I` = ILS, `R` = RNAV, `D` = VOR/DME, `L` = LOC, `N` = NDB). Every ILS, VOR,
  LOC and NDB approach therefore had no FAF and no missed-approach point, and the
  Tower handoff — which triggers at the FAF — could never fire. On the EDLW ILS 06
  the procedure yielded 2 waypoints instead of 4. RNAV arrivals hid this because
  they were the only type the reader accepted.
- **No approach controller at a field served from elsewhere.** The handoff
  resolved a controller by polygon only, and at Dortmund there is none to find:
  `atc.dat` lists Dortmund as a Tower, not an approach unit, and no approach
  polygon covers the field. That is correct — the service is Langen Radar. The field's own published approach frequency is now the last
  resort, so ATC says "contact Langen Radar on 125.225" instead of going silent.
- **"Request descent" drew no answer once the descent had begun.** The handler
  only covered the cruise phase. Now answered in descent, arrival and approach:
  a restated clearance when the aircraft is above its level, otherwise
  "maintain …, expect lower shortly".
- **ATC asked the pilot to confirm a climb he had never been cleared for.** When
  the aircraft was *below* its assigned level the monitor said "confirm climbing
  flight level 180". Being below a cleared level is not a climb clearance; it now
  queries the level instead.
- **A "direct" was challenged seconds after being issued.** The 90-second settle
  that lets the pilot turn onto the new leg was armed on one direct-to path but
  not on the STAR direct-to-IAF shortcut, so "direct DOR" drew "confirm routing,
  you appear tracking heading 37, expected 319" seven seconds later.

### Fixed — airspace data

- **Controlled airspace whose name carries no type word was invisible.** The
  airspace index decided what a volume *was* from a keyword in its name (CTR /
  TMA / CTA / FIR), because European exports put the ICAO class letter in the
  class field and the type in the name. Anything without such a word — Free
  Route blocks, and plenty of terminal volumes — was never indexed, so the
  plugin saw nothing over them. That is the root cause of both the 200 NM
  descent above and the missing approach controller at Dortmund. The class
  letter is now read as well: A–D are controlled, E/F/G are not, and restricted,
  prohibited and danger areas stay out. On the reference data the index grows
  from 8 100 to 10 239 volumes. Measured over the flight corridor, the effect is
  additive at altitude and almost nil in terminal airspace — 87 % of sampled
  points at FL280 go from *nothing* to a resolved volume, against 6 % at
  3 000 ft — and no existing volume is displaced by a new one.
- **74 restricted and danger areas were being indexed by accident**, because a
  type word appears inside their name — `R-33 (MATMATA)`, `P-33 (FIRGROVE)`,
  `R-302 (REGIONAL PSYCHIATRIC CTR)`, `W-METTMANN`. They could be resolved as
  controlled airspace. They no longer are.

### Fixed — en route

- **Above FL195 in France, ATC announced itself as "France" instead of the
  regional centre.** In the UIR it is the area control centre that gives its
  name — over eastern France that is **Reims**. The navdata models French upper
  airspace as one country-wide controller with 64 frequencies attached, so every
  handoff above the UIR floor used the country name. The regional centre is now
  taken from the lower band at the same position. Germany was checked and needs
  nothing: its upper centres are already named regionally (Rhein for Karlsruhe
  UAC, Hannover). **Only the name changes — the frequency is untouched**, since
  the lower-band entry carries lower-band frequencies. This does not reproduce
  sector-to-sector handoffs *inside* a regional centre, which work several
  frequencies in reality.

- **The first ACC handoff after the terminal phase was swallowed.** The sector
  memory was initialised to the sector just resolved rather than the frequency
  the pilot was actually on, which records the transition as already done at the
  moment it is discovered. Swiss Radar was never announced after Geneva; the
  frequency appeared in standby and the controller label never moved.
- **ATC undid its own descent clearance.** A "climb to cruise" rescue, meant for
  a departure that never received its cruise clearance, fired whenever the
  cleared level sat below cruise — including right after a planned step down.
  Cleared FL230, then climbed back to FL280 six seconds later.

### Fixed — departure

- **Departures were cleared into a neighbour's airspace.** The climb probe read
  the ceiling of the airspace ahead without asking who owned it. Leaving Annecy
  eastbound it found the Geneva TMA and had Chambéry issue "climb flight level
  190" at 6467 ft — 11 000 ft inside Geneva's airspace. The probe now checks
  ownership: a foreign volume caps the climb at its floor, or at the SID's own
  published minimum where the procedure obliges entry, and the transfer follows.
  Six of the eight fields in the Alpine region have a foreign TMA within the
  probe range, so this was not local to Annecy.
- **Sector awareness no longer depends on the cleared level.** The airspace scan
  was skipped until the aircraft neared its first climb step, so a step set too
  high blinded the plugin completely — on that departure Geneva was invisible
  below 17 000 ft. Crossing a boundary is a fact about position; it is now
  observed always and only the handoff is gated.
- **The handoff was attributed to the wrong controller.** The departure handoff
  stored the new controller as the current one, so the reminder read "you are
  still with Chambery Approach, contact the next controller" while the pilot was
  still on Annecy Tower — both halves wrong. It also broke the detector that
  accepts a correct handoff readback silently.

### Fixed — readbacks and phraseology

- **A correct readback could cancel the next clearance.** Reading a handoff back
  on the old frequency was accepted silently for the pilot but left the clearance
  armed. The reminder then counted against a readback already given, and the
  third tick cancelled whatever clearance was current by then — on one arrival,
  "no response received, say again" ten seconds after "cleared to land", followed
  by a state reset at 1 NM on final.
- **A readback timeout no longer resets the state in flight.** `LANDING_CLEARED`,
  `RADAR_CONTACT`, `FREQ_HANDOFF` and `EN_ROUTE` were missing from the list of
  airborne states exempt from the reset.
- **Correcting a readback now follows ICAO.** The procedure is NEGATIVE, then
  I SAY AGAIN, then the correct version. ATC said "negative, 250 knots or less,
  readback"; it now says "negative, I say again, 250 knots or less".

### Still owed before the public build

- **`FORCE VECTORING`**, and radar vectors to final generalised beyond the
  large-turn reversal, so ATC can position the aircraft onto the FAF or the ILS
  intercept at any airfield rather than only where the approach reverses.
- **Pilot level requests** — request to maintain the present level, or request
  higher or lower, with ATC **approving or refusing**. A refusal has to carry a
  reason the pilot can act on, and an approval has to update the clearance ATC
  then holds him to.

### Known, not fixed in this batch

- The ground-side handoff readback still draws "you are still on Ground".
- The departure handoff can be spoken twice, once without a frequency.
- The wrong-frequency reminder says "you are still with me" when the outgoing
  controller has no label yet.
- The garble replies ("your transmission was garbled, say again") are plain
  language rather than standard phraseology; `SAY AGAIN` is standard and present.
- **Sector handoffs fire on crossing the boundary, not before it.** On the
  Annecy departure the transfer to Geneva came at 11 542 ft against a sector
  floor of 11 500 ft — 42 ft *after* entry. Detection is exact; the timing is
  reactive by design. That 42 ft is not representative: the aircraft had drifted
  out of the lower sector's footprint, and on the published SID track the
  boundary is crossed at **FL085** — with the procedure's own FL130 requirement
  sitting 4 500 ft inside the neighbouring TMA. Real ATC hands off while the aircraft is still a minute or
  two out, so the pilot is already on the new frequency when they cross.
  Related: on that same departure the FL130 clearance is issued by Chambéry for a
  level that lies inside Geneva's airspace. That is correct and deliberate — the
  SID publishes a minimum of FL130 at a fix 7 NM out, and Chambéry's own airspace
  tops at 9 500 ft, so no level it "owns" could satisfy the procedure. A published
  SID crossing into a neighbouring TMA implies coordination, which is what real
  ATC does.
- Upper-airspace naming is corrected for France only. Other countries whose
  navdata collapses the UIR into a single country-level entry will still be
  announced by that name, and no country reproduces handoffs between sectors of
  the same regional centre.
- `"readback please"` in the VFR templates is non-standard, but those templates
  belong to upstream and are left alone.
