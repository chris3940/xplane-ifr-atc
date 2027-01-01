# IFR reference

What the plugin actually does, procedure by procedure, and what it does not.
The front page is [README.md](../README.md); this is the detail behind it.

---

## Limitations

Everything below is a known, accepted boundary of the current release — not a bug
report. Read it before filing an issue.

### Tested configuration

The IFR flows have only ever been flown in one configuration. Anything else may
work, but nobody has checked.

| Item | Tested | Not tested |
|---|---|---|
| Inference backend | **Mistral Cloud** — `voxtral-mini-transcribe-2507` (STT), a Mistral chat model (intent; *small* as delivered), `voxtral-mini-tts-2603` (TTS) | Local (whisper/llama/Piper) and OpenAI Cloud — no longer supported, see below |
| Navigation data | **Navigraph**, current cycle | the data shipped with X-Plane; expect missing or stale procedures |
| Region | France, Alps, northern Italy, Switzerland, with a few flights to Austria and Germany | everywhere else |
| Approach type | **RNAV / RNP** most; **ILS** flown to landing at Dortmund 06 and Geneva 22 | VOR, LOC and NDB finals: readable since 2026-08-14, never flown |
| Platform | Linux | Windows and macOS compile, but have never been tried in X-Plane |

**Speech recognition is tuned for Voxtral specifically, and that tuning does not
carry over.** IFR radio work is dense with callsigns, fix names, flight levels,
QNH and squawk codes, and getting it transcribed reliably relies on a
`context_bias` list built per situation — the aerodrome and controller in use,
the aircraft callsign, the procedure fixes ahead, numbers spelled digit by digit.
Only the Voxtral backend consumes that list; `whisper_stt` and `openai_stt`
discard the parameter by design and fall back to a freeform prompt, which is a
materially weaker mechanism. So Local and OpenAI mode are not merely unflown for
IFR — they are missing the biasing the IFR phraseology was tuned around, and
should be expected to mis-transcribe more.

Representative test routes:

| Route | What it exercises |
|---|---|
| LFLP ↔ LFMN | the reference flight, and the one leaning hardest on `airport+.json` at both ends: mountain departure held at an intermediate level under the Geneva TMA shelves on the SIDs that need it, Alpine sector handoffs, STAR arrival whose approach is chosen against the destination weather — RNP 04L Alpha above 10 km visibility and a 2500 ft ceiling, ILS 04L Zulu below |
| LFMN → LOWI | cross-border, and a curved RNP final into a valley |
| LIMF → LFLP | cross-border from Italy, high-altitude stepped descent |
| LFLU → LFLP | **departure from an AFIS field** ("Information", no Tower), and a sector missing from the airspace export, supplied by the `airspace+.txt` overlay |
| LFLP → LFQA | **arrival at an AFIS field**, no published STAR |
| LFLP → EDLW | the long leg: four ACC sectors across four countries, a filed step-climb profile, and an **ILS** arrival at a field whose terminal airspace belongs to a neighbouring unit (Duesseldorf) and is not named as such in the airspace export |

The phraseology, the airspace assumptions and the tuning all reflect those
flights.

### Data dependencies

- **No subscription is required, current data is recommended.** Procedures, fixes
  and airspace are read from `Custom Data` when a complete set is there, otherwise
  from the set X-Plane 12 ships in `Resources/default data`. That one is never
  updated, so its procedures age. Procedures, fixes and navaids always come from a
  single set; airspace, safety altitudes and `atc.dat` fall back one by one.
- **Sector handoffs are only as good as the OpenAir coverage.** Where a country's
  export omits a volume — upper airspace is the usual gap — no controller
  resolves and the handoff does not happen. Gaps are patched by hand in
  `Resources/airspace+.txt`; several already are. Note the export carries no
  class E, so a country that builds its approach layer in class E leaves a
  vertical hole above its low terminal volumes; the plugin then falls back to the
  destination field's own published approach frequency so the arrival still gets
  a controller.
- **Some exports omit the airspace TYPE altogether.** Germany names almost no
  volume `TMA` or `CTA` — 17 % of its controlled volumes carry a type word,
  against 92-100 % in the eight other countries measured — so a German arrival
  had no terminal area at all. The terminal shelf is now derived from the shape of
  the vertical stack instead of from the name. It is **enabled per destination**
  (`terminal_stack_walk_icao_prefixes` in the IFR `flight_rules.json`, currently
  `ED` and `LI`), applies to **arrivals only**, and the same gap exists at Turin
  inside an otherwise correctly-named Italy.
- **Some data is hand-maintained, per airport, in `Resources/airport+.json`** —
  runway pairings, weather-gated approach selection, controllers missing from
  `atc.dat`, departure holds, published initial-climb altitudes. Airports without
  an entry fall back to generic behaviour.

### Procedures

- **SIDs and STARs are chosen by the plugin from the CIFP**, not read from your
  flight plan. The filed route's first and last fixes select them.
  When several SIDs lead to the first fix, the one named after it wins, RNAV first.
  `sid_last_choice` in `airport+.json` lists the exceptions: SIDs kept for jets or
  for propellers, or simply the longer way. A SID that reaches the fix through an
  en-route transition is cleared with that transition.
- **The initial climb** is the chart value when `airport+.json` has one. Otherwise
  it is the CIFP value, raised to the highest minimum the SID publishes in feet,
  up to the transition altitude.
- **Runway in use is derived from wind and `apt.dat`**, not from the published
  AIP preferential-runway rules or a real ATIS. `airport+.json` can override the
  pairing per airport; most airports have no entry.
- **Where an airport lists approaches in `airport+.json`, that list is a filter,
  not a preference.** Any approach missing from it is never selected for that
  runway, even if the navdata has it, and the first rule whose weather gates hold
  wins outright. So each runway offers exactly one approach per weather band,
  never a choice between equivalent ones — at LFMN 04L, RNAV Alpha above 10 km /
  2500 ft and the ILS below, with the RNP Zulu unreachable. Airports with no
  entry fall back to picking from the navdata and are unaffected. The
  ***Prefer the ILS*** setting is the escape hatch: it takes the ILS
  whenever the arrival runway has one published, ignoring both the filter and the
  RNAV-first ranking.
- **Curved (RF) RNP finals work — LOWI is flight-tested — but only where the
  handoff point has been entered by hand.** The last runway-aligned fix is set
  per approach in `airport+.json` (`tower_handoff_fixes`); it is **not** computed.
  Without an entry the code falls back to the FAF, which on a curved final can be
  far out and badly placed.
- **Every altitude minimum of the SID is watched**, fix by fix. Before the aircraft
  levels off, ATC clears the level a later fix requires when the distance left is
  too short to wait (250 ft per NM, plus 3 NM). It never goes above the filed
  cruise: a cruise filed below a minimum of the SID stays below it.
- **Radar vectors to final are incomplete.** *Vectors on every arrival*, off as
  delivered, asks for them each time, for practice. Without it, ATC vectors only
  where the published arrival itself ends in vectors, or to turn the aircraft onto
  an approach that starts in the opposite direction. Known boundaries:
  - **A sector MSA or grid MORA must resolve**, otherwise ATC refuses to vector.
    No leg level is ever invented.
  - **Vectors to the IAF are decided and logged but not flown.** Where terrain or
    a curved final rule out vectors to final, the arrival keeps the published
    procedure.
  - Vectoring does not hand off to Tower by itself, and the localiser
    re-intercept path has never been exercised in flight.
- **No vertical-profile check.** The plugin verifies lateral alignment on the
  approach and compliance with the last cleared level, but never that the
  aircraft is on the published glide/descent path.
- **Top-of-descent distances follow the routed path** — leg by leg along the
  route, the STAR in published order (loops included), then the approach — but
  **every other distance is great-circle**, so triggers outside the descent
  planner stay approximate on a route with significant dog-legs.
- **The routed path is the wrong measure once the aircraft is vectored**, and it
  errs in both directions: before the vectors start it includes procedure legs the
  vectors will delete (at Dortmund the ILS 06 transition runs overhead the field
  and back out to the FAF), and once on a downwind leg it collapses to the
  straight line. Both distances and the resulting gradients are printed at every
  descent clearance in `Log.txt` so the effect is visible; neither is corrected
  yet.

### Phraseology and speech

- **ICAO / European phraseology only.** US IFR procedures and phraseology are not
  modelled; the *USA* choice in the advanced settings is the original plugin's VFR
  profile.
- **English only.**
- **Readback verification covers the numeric items only** — runway, altitude,
  flight level, frequency, speed and squawk. Get one wrong and ATC answers
  "negative, <item>, readback". Anything outside that set (route, procedure
  names, conditional instructions) is acknowledged without being checked.
- **A wrong readback is accepted after two attempts.** Speech recognition
  garbles numbers in ways no biasing recovers, so looping "negative, readback"
  forever would be worse than letting it through. The clearance ATC believes it
  issued therefore may not be the one you read back.

### Out of scope

- VFR, OpenAI and the offline mode are inherited from the original plugin. The
  code is still there, but they are no longer supported.
- **Traffic is information only.** Aircraft present in the simulator are called
  out between 2 and 8 NM and within 1500 ft ("traffic, 11 o'clock, 8 miles,
  converging, indicating flight level 168, King Air"). No heading, level or speed
  is ever given to avoid them. Inherited from the original plugin, as are the
  taxi, landing-sequence and go-around calls, which are untested in IFR.

---

