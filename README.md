# IFR AI ATC (xplane-ifr-atc)

**Talk to ATC on the radio and fly a complete European IFR flight in X-Plane 12 —
clearance, departure, en-route sectors, arrival, approach, landing clearance.
You speak; a controller answers.**

| On the ground: what to read back | In flight: the next controller |
|---|---|
| ![Flight tab on the ground](docs/quick-guide/images/ground-en.png) | ![Flight tab during a change of controller](docs/quick-guide/images/transfer-en.png) |

*The window of version 0.9, with sample data.*

Press push-to-talk, say what a pilot says, and the controller replies in ICAO
phraseology built from your actual flight plan and the real navigation data —
the SID for your runway, the STAR for your arrival, the sector that owns the
airspace you are about to enter, the approach the weather allows.

## A real flight

Valence to Annecy, 12 September 2026. Nothing below is scripted — these are
lines the plugin generated in flight, taken from the session transcript:

```
Valence Information   November One One One Romeo Charlie, for IFR clearance
                      contact Lyon Control on 125.155.

Lyon Control          November One One One Romeo Charlie, Lyon Control, cleared
                      to Annecy Meythet, omnidirectional departure runway 01,
                      then direct ROMAM, initial climb to 5000 feet,
                      squawk 6214, QNH 1016.

Lyon Control          November Romeo Charlie, readback correct, startup
                      approved, report airborne.

Lyon Control          November Romeo Charlie, radar contact, climb flight
                      level 110.

Lyon Control          November Romeo Charlie, cleared via ROMAM Three Papa
                      arrival, expect RNAV Zulu approach runway 04.

Lyon Approach         November Romeo Charlie, direct TOLNA, when able.

Chambery Approach     November One One One Romeo Charlie, cleared RNAV Zulu
                      approach runway 04, QNH 1017.

Chambery Approach     November One One One Romeo Charlie, contact Tower on
                      118.200, report established.

Annecy Tower          November One One One Romeo Charlie, runway 04, cleared to
                      land, wind 241 degrees 03 knots.

Annecy Ground         November Romeo Charlie, taxi to GA Ramp Start 22, report
                      on stand.

Annecy Tower          November One One One Romeo Charlie, IFR flight plan closed
                      at 2013, good day.
```

Start-up to shutdown, on the radio, without touching the keyboard.

## What you get

- **A clearance that matches your flight plan** — the SID for the runway in use,
  an initial climb, a squawk and the QNH, read back and verified. Get an item
  wrong and you are asked to read it back again.
- **Controllers that change as you fly.** Hand-offs follow the airspace you
  actually cross, not a timer: each new sector is the one that owns the volume
  you are entering, on its real frequency, and it acknowledges your check-in.
- **A descent that is flown, not announced.** Step-downs on the STAR, speed
  restrictions where they are published, and the approach clearance at the
  initial fix.
- **The approach the weather allows.** The runway comes from the destination's
  METAR wind; the approach from what is published for it and what the visibility
  and ceiling permit.
- **Requests of your own.** Ask for a direct, a level, the descent or the QNH; a
  request that terrain or the route rules out is refused, with the reason.
- **Published holds, now and then.** Some arrivals get a hold at a STAR fix, with
  a level and an expected further clearance time. It can be turned off.
- **One window for the whole flight**, in French or English: the last
  instruction, what is still to be read back, the values in force, frequencies,
  radio history, flight plan and settings.
- **Fields without a tower, handled properly.** At an AFIS aerodrome the
  information officer gives you the runway, the wind and the known traffic — and
  your IFR clearance comes from the area controller above, as it does in life.
- **Speech that keeps up with you.** What the controller has just said is fed
  back into the recogniser, so reading a clearance back is understood far more
  reliably than in a general-purpose voice tool.

## What you need

- **X-Plane 12.** Flown on Linux (x86_64, PulseAudio or PipeWire); see
  [the other platforms](#what-is-supported-and-what-is-not).
- **A Mistral API key**, from console.mistral.ai. Mistral bills your usage to your
  account, under its own terms. Your voice recordings are sent there to be
  transcribed.
- **A SimBrief account.** The route comes from your SimBrief flight plan. With the
  OpenTBM aircraft, a plan imported there is taken over or offered.
- **A microphone and an internet connection**, during the whole flight. No GPU is
  used; your graphics card stays with the simulator.
- **Navigation data.** A current set in `Custom Data` (Navigraph subscription) is
  strongly recommended: it is what the test flights use. Without it, the plugin
  reads the set shipped with X-Plane 12, which ages and has hardly been tested.

## Install

1. Quit X-Plane and copy the `xplane_ifr_atc` folder from the release archive into
   `X-Plane 12/Resources/plugins/`.
2. Start X-Plane and open *Plugins > IFR AI ATC > IFR AI ATC window*.
3. **Settings** tab: copy your Mistral key, then click *Paste the key*. Type your
   callsign.
4. In X-Plane's keyboard or joystick settings, search for "ptt" and assign
   *IFR AI ATC: Push-to-Talk*.
5. **Plan** tab: type your SimBrief pilot ID and click *Import*.

Then tune the ground frequency and ask for your clearance. The
[quick guide](docs/quick-guide/QUICK-GUIDE.md) goes on from there, call by call,
and explains how to update without losing your settings.

## What is supported, and what is not

This is developed and flown by one person, on one configuration, and described
honestly rather than optimistically.

| | state |
|---|---|
| IFR in Europe, with Mistral, on **Linux** | **supported**: the only combination flown and fixed here |
| The same on **Windows** | compiles; never tried in X-Plane yet, testers wanted |
| The same on **macOS** | compiles (Intel and Apple Silicon); never tried in X-Plane yet, testers wanted |
| IFR outside Europe | not supported: procedures and phraseology differ |
| VFR, OpenAI, offline mode | inherited from the original plugin, no longer supported. The code is still there |

> **Flying on Windows or macOS?** A 15-minute try on the ground is already useful.
> Open an issue with your system and what you saw.

The IFR flows have been flown in one part of Europe, and several behaviours
depend on hand-maintained data. Read
[the limitations](docs/ifr-reference.md#limitations) before your first flight;
they are specific, and they are the honest ones.

**For simulation only.** ATC can be wrong: terrain remains your responsibility.

## Reporting a problem

Open an issue with your route, the time of the problem and two files, copied before
you start X-Plane again: `X-Plane 12/Log.txt` and
`X-Plane 12/Resources/plugins/xplane_ifr_atc/Resources/transcript.log`. Remove
anything personal first, and never post your API key.

## Versions

Version 0.9 starts a new line: a new window, and a project devoted to IFR with
Mistral. Earlier 4.x versions followed the original plugin's numbering. The last one
with the former interface stays in the
[`legacy/4.4`](https://github.com/chris3940/xplane-ifr-atc/tree/legacy/4.4) branch and
is no longer maintained.

## Going further

|                                                    |                                                                                                                     |
| -------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------- |
| [Quick guide](docs/quick-guide/QUICK-GUIDE.md) ([French](docs/quick-guide/QUICK-GUIDE_fr.md)) | Install, first flight, what to say, the window, troubleshooting. Also in PDF, shipped with the plugin |
| [docs/ifr-reference.md](docs/ifr-reference.md)     | What is handled, procedure by procedure: tested configuration, data requirements, phraseology, what is out of scope |
| [README-LINUX.md](README-LINUX.md)                 | Build and platform notes for Linux; [Windows](README-WINDOWS.md) has its own |
| [docs/open-questions.md](docs/open-questions.md)   | Known defects and open design questions, each with the flight that measured it                                      |
| [CHANGELOG-IFR.md](CHANGELOG-IFR.md)               | What changed, release by release                                                                                    |
| [docs/README-upstream.md](docs/README-upstream.md) | The original plugin's manual — settings reference, model downloader, FAQ. Historical, describes v4.3.1              |

## Credits and licence

Derived work. The base is **Welly's ATC for macOS** by **thWelly** — an
AI-powered **VFR** ATC plugin for Apple Silicon, from which come the plugin
shell, the VFR state machine, the template engine, the local-inference pipeline
and the first Mistral integration. That repository was archived on 2026-09-06 at v4.3.1; IFR development
continues here.

The IFR feature set, the Linux port and the tuning of Mistral for IFR radio work were designed and built by **Christopher
P. Potter** ([@chris3940](https://github.com/chris3940)), and validated over
tens of hours of real instrument flights rather than synthetic scenarios.

The code is developed with the help of AI (Claude) and tested on real simulator
flights.

GPL-3.0-or-later. Per-file copyright lines in `src/` record who wrote what;
bundled components and their licences are listed in
[THIRD_PARTY.md](THIRD_PARTY.md).
