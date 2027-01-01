# IFR AI ATC — Windows notes

Installing, building, and what is specific to Windows. To use the plugin, read the
[quick guide](docs/quick-guide/QUICK-GUIDE.md); for what it does and does not do, the
[README](README.md).

> **Status**: compiles on GitHub (`windows-latest`, MSVC), **never tried in X-Plane
> yet. Testers wanted**: open an issue with what you saw.

---

## Supported platforms

Windows 10 and 11, 64-bit (`win_x64`), with Mistral. OpenAI is inherited from the
original plugin and no longer supported. The offline mode is not compiled for Windows.

---

## Runtime requirements

| Item | Requirement |
|---|---|
| X-Plane | 12 |
| Network | Internet connection — all inference is cloud-based |
| API key | your own Mistral key |
| Microphone | Any capture device; Windows mic privacy must allow desktop apps (see below) |
| Extra DLLs | **None** — libcurl is linked statically (Schannel TLS) |
| Disk | ~a few MB — no local models are downloaded in cloud mode |

---

## Install (pre-built archive)

1. Get the release archive, which holds the three systems, or the test build: on
   GitHub, **Actions**, open a successful run and download `xplane_ifr_atc-win`
   (GitHub account needed, kept 7 days).
2. Quit X-Plane and copy the `xplane_ifr_atc` folder into
   `X-Plane 12\Resources\plugins\`. In the test build, the archive holds that
   folder.
3. Layout:
   ```
   X-Plane 12\Resources\plugins\xplane_ifr_atc\
   ├── win_x64\xplane_ifr_atc.xpl       (self-contained, no extra DLL)
   ├── Resources\
   │   ├── airport+.json, airspace+.txt (hand-maintained data)
   │   ├── ui\                          (the window)
   │   └── transcript.log               (written during each session)
   └── data\
       ├── settings.json                (your settings)
       ├── models_catalog.json, atc_prompt_templates.json
       ├── vrps\
       └── atc_profiles\eu\ us\
   ```
4. Start X-Plane and follow the
   [quick guide](docs/quick-guide/QUICK-GUIDE.md), section 2.

---

## Build from source

### Recommended: GitHub Actions

No local Windows toolchain is needed: the `windows-latest` runner has MSVC, the
Windows SDK and vcpkg. In your fork, open **Actions**, choose the build workflow,
click *Run workflow*, then download `xplane_ifr_atc-win`.

The CI configures with local inference off:
```
cmake -B build-win -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake \
  -DVCPKG_TARGET_TRIPLET=x64-windows-static \
  -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded \
  -DXPWELLYS_USE_LOCAL_INFERENCE=OFF \
  -DBUILD_TESTS=OFF
cmake --build build-win --config Release --target xplane_ifr_atc
```

### Native build on a Windows dev machine

If you have Visual Studio 2022 (MSVC), CMake, Ninja and vcpkg installed:

```powershell
# 1. Dependencies (from the repo root)
#    - X-Plane SDK headers + Libraries\Win\*.lib -> sdk\
#    - Dear ImGui                                 -> vendor\imgui\
#    - nlohmann/json                              -> vendor\json.hpp
#    - RmlUi and FreeType                         -> vendor\ui\
#    (see the "Set up dependencies" step in .github\workflows\build.yml
#     for the exact download commands)

# 2. Static libcurl with Schannel TLS
vcpkg install curl:x64-windows-static

# 3. Configure + build (from a "x64 Native Tools" prompt or after msvc-dev-cmd)
cmake -B build-win -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_INSTALLATION_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows-static `
  -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded `
  -DXPWELLYS_USE_LOCAL_INFERENCE=OFF `
  -DBUILD_TESTS=OFF
cmake --build build-win --config Release --target xplane_ifr_atc
```

The result is `build-win\xplane_ifr_atc.xpl`. Copy it into
`…\plugins\xplane_ifr_atc\win_x64\`, next to copies of the repo's `data\` folder
and of `airport+.json`, `airspace+.txt` and `ui\` in `Resources\`.

> The X-Plane SDK's Windows import libs (`XPLM_64.lib`, `XPWidgets_64.lib`)
> are downloaded by `make setup` on macOS/Linux and by the CI's setup
> step on Windows.

---

## API key storage (Windows)

On macOS the plugin uses the system Keychain; on Linux, permission-restricted
files. On Windows, keys are stored in the **Windows Credential Manager**
(generic credentials, encrypted per-user via DPAPI):

```
Control Panel → Credential Manager → Windows Credentials
├── com.xplane_ifr_atc.openai/default
└── com.xplane_ifr_atc.mistral/default
```

The two backends use separate entries, so switching modes never requires
re-pasting. Keys are never written to `settings.json` or `Log.txt` (only
the last 4 characters appear in logs for audit purposes). Use *Paste the key* and
*Remove* in the **Settings** tab: the plugin reads the clipboard itself, no extra tool
is needed.

---

## Known issues

| Issue | Cause | Fix |
|---|---|---|
| Recording stays silent / no transcript | Windows mic privacy blocks the app | Settings → Privacy & security → Microphone → allow desktop apps to access the microphone |
| `Ctrl+V` does nothing in the API-key field | X-Plane grabs `Ctrl+V` as a command binding | Use *Paste the key* in the **Settings** tab |

Windows 10+ has no in-process microphone permission prompt (unlike macOS);
a blocked device simply yields an empty capture stream.

---

## Technical notes

- **Zero extra DLLs.** libcurl is linked statically (vcpkg
  `curl:x64-windows-static`, TLS via **Schannel**), so the `.xpl` is
  self-contained. `XPLM_64.lib` / `XPWidgets_64.lib` are link-time only —
  X-Plane provides XPLM at runtime.
- **Microphone capture** uses **WASAPI** shared-mode event-driven capture
  (`audio_input_wasapi.cpp`). The device mix format (typically 32-bit
  float, 44.1/48 kHz, stereo) is downmixed to mono and streaming-resampled
  to 16 kHz 16-bit PCM in-process — the same format the macOS (CoreAudio)
  and Linux (PulseAudio) backends produce.
- **SHA256** (model-manifest verification, dormant in cloud mode) uses
  Windows **CNG / BCrypt**.
- The `.xpl` is a renamed MSVC MODULE (DLL); X-Plane 12 loads
  `win_x64\<pluginname>.xpl`.
