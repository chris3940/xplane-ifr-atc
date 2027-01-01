# IFR AI ATC — Linux notes

Installing from an archive, building from source, and what is specific to Linux.
To use the plugin, read the [quick guide](docs/quick-guide/QUICK-GUIDE.md); for what
it does and does not do, the [README](README.md).

> **Status**: the platform the plugin is developed and flown on (Zorin OS 18,
> based on Ubuntu 24.04, x86_64).

---

## Supported platforms

| OS | state |
|---|---|
| Ubuntu 24.04 LTS and derivatives, x86_64 | supported, with Mistral |
| Other distributions with PipeWire or PulseAudio | likely to work, untested |

OpenAI and the offline mode (whisper.cpp, llama.cpp, Piper) are inherited from the
original plugin and no longer supported.

---

## Runtime requirements

| Item | Requirement |
|---|---|
| X-Plane | 12 (tested 12.1+) |
| Audio | PulseAudio or PipeWire with PulseAudio compatibility layer (default on Ubuntu 22.04+) |
| Clipboard paste | `wl-clipboard` (Wayland) or `xclip` (X11), needed for *Paste the key* in the settings |
| Network | an internet connection during the whole flight |
| Disk | about 100 MB. The offline mode, unsupported, downloads 2.1 GB more |

---

## Install (pre-built archive)

1. Quit X-Plane, then extract the archive and copy its `xplane_ifr_atc` folder into
   `X-Plane 12/Resources/plugins/`.

   The release archive holds the three systems. A Linux test package
   (`xplane_ifr_atc-linux-<version>-<commit>-<number>.tar.gz`) has that folder one
   level down:
   ```bash
   tar -xzf xplane_ifr_atc-linux-*.tar.gz --strip-components=1 \
       -C ~/X-Plane\ 12/Resources/plugins/
   ```

2. Layout:
   ```
   X-Plane 12/Resources/plugins/xplane_ifr_atc/
   ├── lin_x64/
   │   ├── xplane_ifr_atc.xpl
   │   └── libpiper.so, libonnxruntime*.so*   (test packages only)
   ├── Resources/
   │   ├── airport+.json, airspace+.txt       (hand-maintained data)
   │   ├── ui/                                (the window)
   │   ├── transcript.log                     (written during each session)
   │   └── espeak-ng-data/, models/           (offline mode, test packages only)
   ├── data/
   │   ├── settings.json                      (your settings)
   │   ├── models_catalog.json, atc_prompt_templates.json
   │   ├── vrps/
   │   └── atc_profiles/eu/ us/
   └── docs/                                  (quick guide)
   ```

3. Install a clipboard tool, for *Paste the key*:
   ```bash
   sudo apt install wl-clipboard   # Wayland
   sudo apt install xclip          # X11
   ```

4. Start X-Plane and follow the
   [quick guide](docs/quick-guide/QUICK-GUIDE.md), section 2.

---

## Build from source

### Dependencies

```bash
sudo apt install \
    build-essential cmake ninja-build ccache git \
    libpulse-dev \
    libssl-dev \
    libcurl4-openssl-dev \
    libgl-dev \
    pkg-config \
    patchelf
```

> `patchelf` is required — it rewrites `libpiper.so`'s RPATH to `$ORIGIN`
> as a post-build step so the plugin loads on machines other than the build host.

### Build

```bash
git clone --recurse-submodules https://github.com/chris3940/xplane-ifr-atc.git
cd xplane-ifr-atc

make setup    # X-Plane SDK, ImGui, nlohmann/json, Catch2, RmlUi, FreeType
make build    # CMake Release -> build/xplane_ifr_atc.xpl
make install  # copies to ~/X-Plane 12/Resources/plugins/xplane_ifr_atc/
make package  # test package in dist/
```

Override the X-Plane path if needed:
```bash
make install XPLANE_ROOT=/path/to/xplane
```

### Tests

```bash
make test       # Catch2 unit + scenario tests
make sanitize   # ASan + UBSan on SDK-free engine code
make repl       # headless CLI — no X-Plane, no audio, no models
```

---

## API key storage (Linux)

On macOS the plugin uses the system Keychain. On Linux, keys are stored as
permission-restricted files:

```
~/.config/xplane_ifr_atc/
├── com.xplane_ifr_atc.openai_default.key    (chmod 0600)
└── com.xplane_ifr_atc.mistral_default.key   (chmod 0600)
```

Keys are never written to `settings.json` or `Log.txt` (only the last 4
characters appear in logs for audit purposes).

---

## Known cosmetic issues (former window)

| Issue | Cause | Impact |
|---|---|---|
| Resize cursor appears as a down-arrow | ImGui X11 cursor mapping on XWayland/GNOME | Cosmetic only |
| UI font is basic bitmap | ImGui default embedded font (same on macOS) | Cosmetic only |

Neither issue affects functionality.

---

## Shared libraries — technical note

All shared libraries (`libpiper.so`, `libonnxruntime.so.1`) are resolved via
`$ORIGIN` RPATH — they must live in the same `lin_x64/` directory as
`xplane_ifr_atc.xpl`. Do not move the `.xpl` without the accompanying `.so`
files.

`XPLM_64.so` is provided by X-Plane itself and does not need to be bundled.
`libcurl`, `libpulse`, `libstdc++`, `libgomp` are expected to be present on
the system (`libcurl4`, `libpulse0`, `libstdc++6`, `libgomp1` on Ubuntu).
