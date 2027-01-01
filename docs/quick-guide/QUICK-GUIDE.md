# IFR AI ATC 0.9 — quick guide

For simulation only. A voice air traffic controller for IFR flights in Europe, in X-Plane 12: you speak on the radio, it answers, follows your flight and hands you from one controller to the next, from the clearance to the stand.

## 1. What you need

| | |
|---|---|
| X-Plane 12 | tested in flight on Linux; the Windows and Mac versions are new and need testers |
| Mistral API key | from console.mistral.ai. It is used to understand you and to speak. Mistral bills your usage to your account, under its own terms |
| SimBrief account | free. ATC works from your SimBrief flight plan |
| Microphone and internet | during the whole flight |
| Navigation data | a current subscription (Navigraph) in `Custom Data` is strongly recommended. Without it, the plugin uses the data shipped with X-Plane, which ages; that has hardly been tested |

Your voice recordings are sent to Mistral to be transcribed. Without internet there is no ATC.

## 2. Installing

1. Quit X-Plane. Unzip the archive and copy the `xplane_ifr_atc` folder into `X-Plane 12/Resources/plugins/`. To update, first save a copy of its `data/settings.json`, copy the new folder over the old one, then put that file back: it holds your settings. Your Mistral key is stored elsewhere and stays.
2. Start X-Plane and open **Plugins > IFR AI ATC > IFR AI ATC window**.
3. **Settings** tab: copy your Mistral key, then click *Paste the key*. The label turns to "Key saved". The key is never shown.
4. In X-Plane's keyboard or joystick settings, search for "ptt" and assign **IFR AI ATC: Push-to-Talk**.
5. Still in **Settings**: type your callsign, choose COM1 or COM2, then click *Microphone (3 s)*, speak, and listen to what was recorded.
6. To hear only one controller, turn on *Silence X-Plane's own ATC*.

## 3. Before each flight

1. Plan the flight on SimBrief. Use the callsign you typed in the settings.
2. In the **Plan** tab, type your SimBrief pilot ID (a number, in your SimBrief account settings), then click *Import*. The ID is remembered.
3. Load the same route in your aircraft's FMS. The plugin does not do it for you.
4. Leave the SID and STAR for later: **ATC chooses them**, from the wind and the navigation data. They may differ from SimBrief's. Set them in the FMS once ATC has given them.

With the OpenTBM aircraft, a plan already imported there is taken over or offered: no second import.

## 4. A flight, call by call

Hold the push-to-talk button, speak in English, release it. ATC answers after a few seconds. These are examples; the **Flight** tab shows what to say at the time.

| when | you say |
|---|---|
| At the stand, on Ground | "Annecy Ground, November One One One Romeo Charlie, **request IFR clearance to Nice**" |
| Clearance received | read back the SID, the initial climb, the squawk and the QNH |
| Engine running | "November Romeo Charlie, **ready to taxi**" |
| At the holding point | "November Romeo Charlie, holding point Delta, runway 22, **ready for departure**" |
| Each new controller | "Chambery Approach, November One One One Romeo Charlie, **passing 5000 feet, climbing to 6500 feet**" |
| Ready to go down | "November Romeo Charlie, **request descent**" |
| With Tower, on final | "Nice Tower, November One One One Romeo Charlie, **established runway 04 Left**" |
| After landing | "November Romeo Charlie, **runway 04 Left vacated**", then "**at the stand**" to end the flight |

![Ground: the last instruction and what to read back](images/ground-en.png)
![Change of controller](images/transfer-en.png)

**Three habits that make everything work:**

- **Read back the figures**: runway, level, heading, speed, QNH, squawk, frequency. Those still missing stay amber under *Last instruction*. If one is wrong, ATC says it again, twice at most. An instruction you do not answer is repeated too, three times at most.
- **After a transfer, change frequency and call.** The new controller waits for your call before giving anything else. *Set standby* prepares the frequency, *Swap* in the Frequencies tab makes it active.
- **Fly what is cleared, no more.** *In force* shows the level, or the altitude and its QNH, the next fix you are cleared to or your radar heading, the speed and the squawk. ATC sees your real level: if it asks you to *check altimeter setting*, check STD or the QNH.

## 5. What you can ask for

| you say | the answer |
|---|---|
| "Request direct PELAD" | granted if the fix is ahead on your route and terrain allows it. Spelling it also works: "Papa Echo Lima Alpha Delta" |
| "Request flight level 190" | granted or refused, by terrain and distance to the descent. Whole thousands only |
| "Request higher" or "request descent" | a new level if one is possible |
| "Request QNH" | the QNH in use |
| "Say again" | the last instruction once more |
| "Radio check" | tells you whether you are heard |

## 6. The window

It follows X-Plane's language: French, or English for all the others. What ATC says stays in English. The "-" button folds it into two lines.

| tab | what it is for |
|---|---|
| **Flight** | controller, last instruction, what to read back or say, values in force |
| **Frequencies** | controllers where you are, at the nearest airport and at the destination. A click puts one in standby |
| **Radio** | everything said since the start, newest first |
| **Plan** | SimBrief import, procedures given by ATC, the route it follows, flight phase |
| **Settings** | key, navigation data, callsign, radio, ATC behaviour, voices |
| **About** | version, author, licences |

A purple "corrected" label means that the frequency was added to the plugin by hand, because the navigation data lacks it or has it wrong.

**ATC behaviour, in Settings:**

| setting | as delivered | what it changes |
|---|---|---|
| Vectors on every arrival | off | radar headings onto final, for practice. Refused when no safety altitude is known |
| Shortcuts whenever possible | off | directs offered when they save distance |
| Published holds | on | about one arrival in three may get a hold of 3 to 7 minutes, where the charts publish one |
| Prefer the ILS | off | the ILS when the arrival runway has one |
| Traffic advisories | on | nearby aircraft called out, for information only |

## 7. If something goes wrong

| what you see | what to do |
|---|---|
| macOS blocks the plugin | It is not signed by Apple. Quit X-Plane, open Terminal in the folder that contains `X-Plane 12`, then type `xattr -dr com.apple.quarantine "X-Plane 12/Resources/plugins/xplane_ifr_atc"` |
| ATC does not answer | Check that the window names a controller on your frequency, and that the radio has power. If it does, *Settings > Advanced > Ignore radio power* |
| "The Mistral key is missing" | Paste it again in *Settings* |
| "The voice service does not answer" | Mistral is busy or the connection is down. Wait a little, then repeat your call |
| You are badly understood | Use the microphone test. Wait a moment after pressing the button, speak steadily, and release it after the last word |
| The exchange goes round in circles | *Settings > Advanced > Start it again* |
| You are on the wrong frequency | The Flight tab says so. *Frequencies* shows the right one |
| You started in the air, or ATC lost the thread | *Plan > Flight phase*: ENR, ARR or APP resumes ATC there. The aircraft does not move |
| You cannot speak aloud | *Settings > Advanced > Write instead of speaking*, then type in the **Radio** tab |

**To report a problem**, send these two files, copied before you start X-Plane again, with the time and what you expected:

- `X-Plane 12/Log.txt`
- `X-Plane 12/Resources/plugins/xplane_ifr_atc/Resources/transcript.log`

Look through them first for anything personal. Never send your Mistral key. Reports go to github.com/chris3940/xplane-ifr-atc, *Issues*.

## 8. Limits to know

- **Europe and English only.** Most flights so far were in France, the Alps, northern Italy and Switzerland, with a few to Germany. American procedures are not handled.
- **RNAV approaches have been flown most**; ILS approaches much less.
- ATC does not separate you from other aircraft, and its answers to level requests ignore traffic.
- It can be wrong. **You remain responsible for terrain**: check every level against your chart.
- VFR, OpenAI and the offline mode come from the original plugin. They are no longer supported.

---

© 2026 Christopher P. Potter. Based on "Welly's ATC" by thWelly. Free software, GPL-3.0-or-later. Independent project, not affiliated with Laminar Research, Mistral AI, SimBrief or Navigraph.
