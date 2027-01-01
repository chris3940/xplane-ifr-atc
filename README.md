# xplane-ifr-atc (linux supported only)

**Talk to ATC on the radio and fly a complete IFR flight in X-Plane 12 —
clearance, departure, en-route sectors, arrival, approach, landing clearance.
You speak; a controller answers.**

![The plugin's status panel in X-Plane 12](images/main-status-screen.jpg)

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
- **Fields without a tower, handled properly.** At an AFIS aerodrome the
  information officer gives you the runway, the wind and the known traffic — and
  your IFR clearance comes from the area controller above, as it does in life.
- **Speech that keeps up with you.** What the controller has just said is fed
  back into the recogniser, so reading a clearance back is understood far more
  reliably than in a general-purpose voice tool.

## What you need

- **X-Plane 12** on **Linux** (x86_64), with PulseAudio or PipeWire.
- **A SimBrief flight plan** — the route comes from your OFP. With the OpenTBM
  aircraft, the plan imported there is taken over automatically.
- **A Mistral or OpenAI API key.** Every transmission is a cloud call and costs
  a fraction of a cent. No GPU is used; your graphics card stays with the
  simulator.
- **Navigation data** — the set shipped with X-Plane 12 is enough to fly. It is
  never updated, so an up-to-date set in `Custom Data` is recommended: the plugin
  uses it automatically, and shows its cycle and expiry date in the IFR tab.

## Install

1. Extract the release archive into `X-Plane 12/Resources/plugins/`.
2. Start X-Plane and open *Plugins → IFR AI ATC*.
3. In **Settings**, pick a backend and paste its API key, then **Save Key**.
   Use the `[Paste]` button — Ctrl+V is unreliable inside X-Plane.
4. Bind push-to-talk: *Settings → Keyboard*, search `xplane_ifr_atc/ptt`.

Load your flight plan, tune the clearance frequency, and ask for your clearance.

## What is supported, and what is not

This is developed and flown by one person, on one configuration, and described
honestly rather than optimistically.

**Supported:** IFR, on Linux, with Mistral cloud backend (cheaper) and its speech model is the better tuned for radio work. That is the only combination flown, tested and fixed here: every defect in the changelog was found in the recording of a real flight.

**As is:** the VFR flows inherited from the plugin this one is built on, and the
fully offline local-inference mode. Both compile; neither is exercised here.

**Unsupported:** Windows and macOS. The code is written and the Windows build is
green in CI, but nobody flies either, so no bug report on them can be answered.
The macOS build is frozen and currently fails to configure.

> **Windows and macOS are looking for a co-maintainer.** The hard part is done;
> what is missing is somebody who flies on that platform and can turn a report
> into a fix. Open an issue if that could be you.

The IFR flows have been flown in one part of Europe, and several behaviours
depend on hand-maintained data. Read
[the limitations](docs/ifr-reference.md#limitations) before your first flight;
they are specific, and they are the honest ones.

## Going further

|                                                    |                                                                                                                     |
| -------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------- |
| [Quick guide](docs/quick-guide/QUICK-GUIDE.md) ([French](docs/quick-guide/QUICK-GUIDE_fr.md)) | Install, first flight, what to say, the window, troubleshooting. Also in PDF, shipped with the plugin |
| [docs/ifr-reference.md](docs/ifr-reference.md)     | What is handled, procedure by procedure: tested configuration, data requirements, phraseology, what is out of scope |
| [README-LINUX.md](README-LINUX.md)                 | Build and platform notes                                                                                            |
| [docs/open-questions.md](docs/open-questions.md)   | Known defects and open design questions, each with the flight that measured it                                      |
| [CHANGELOG-IFR.md](CHANGELOG-IFR.md)               | What changed, release by release                                                                                    |
| [docs/README-upstream.md](docs/README-upstream.md) | The original plugin's manual — settings reference, model downloader, FAQ. Historical, describes v4.3.1              |

## Credits and licence

Derived work. The base is **Welly's ATC for macOS** by **thWelly** — an
AI-powered **VFR** ATC plugin for Apple Silicon, from which come the plugin
shell, the VFR state machine, the template engine and the local-inference
pipeline. That repository was archived on 2026-09-06 at v4.3.1; IFR development
continues here.

The IFR feature set and the Linux port were designed and built by **Christopher
P. Potter** ([@chris3940](https://github.com/chris3940)), and validated over
tens of hours of real instrument flights rather than synthetic scenarios.

GPL-3.0-or-later. Per-file copyright lines in `src/` record who wrote what;
bundled components and their licences are listed in
[THIRD_PARTY.md](THIRD_PARTY.md).
