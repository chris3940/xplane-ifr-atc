# IFR AI ATC

Talk to ATC on the radio and fly a complete IFR flight in Europe: clearance, departure, en-route sectors, arrival, approach, landing. You speak, a controller answers.

# Before the first flight

1. Get a Mistral API key at console.mistral.ai. Speech goes through Mistral: an internet connection is required, and Mistral bills its use.
2. In X-Plane, open Plugins > IFR AI ATC, then the Settings tab, and enter the key.
3. Bind the command xplane_ifr_atc/ptt to a button: it is the push-to-talk.
4. Load a flight plan, from SimBrief or from OpenTBM.
5. Tune the ground or delivery frequency and ask for your IFR clearance.

Up-to-date navigation data is strongly recommended. The data supplied with X-Plane works, but gets old.

# Documentation

- docs folder: the quick guide, in English and in French
- github.com/chris3940/xplane-ifr-atc: everything else

# Known limits

- Europe and IFR only
- ATC never climbs you above the cruise level you filed, even if the SID asks for more: file high enough
- Each pilot should check every clearance against the chart: ATC can be wrong, and terrain remains your responsibility
- Windows and macOS versions have not been tried in X-Plane yet

# Reporting a problem

Open an issue on GitHub with the route, the time of the problem and these two files, copied before you start X-Plane again:

- X-Plane 12/Log.txt
- Resources/transcript.log, in the folder of the plugin

Remove anything personal first, and never post your API key.

For simulation only. License: GPL-3.0-or-later.
