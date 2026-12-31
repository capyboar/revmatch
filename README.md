# RevMatch

RevMatch is a standalone, offline-capable **GPS rev-match / downshift tachometer HUD**
web app for manual-transmission drivers. It shows the engine RPM each lower gear
would need at your current road speed, so you can match revs before a downshift.

It is a static site. The HUD logic, physics, sound scheduling and dial SVG are written
in C and compiled to WebAssembly; a small JavaScript glue layer connects that core to
browser APIs. There is no backend, and no network calls other than loading its own
files. Setup data stays in your browser's local storage.

**Live site:** https://www.capybaralover.com/revmatch/

## Features

- **ANALOG** and **DIGITAL** gauge styles for the target-gear tachometers
- **Setup / Drivetrain**: custom gear ratios, final drive, tire size, idle, redline and shift-light RPM
- **LIVE GPS** mode: road speed from the device's GPS
- **SIM** mode: interactive throttle and brake pedals to try the HUD without driving (also available with `?sim=1`)
- **Web Audio** engine and shift sound synthesis, with a mute toggle
- MPH / KM/H unit toggle
- Installable as a home-screen web app (web manifest) and works offline after the first visit (service worker)

## Run locally

Service workers and GPS need a secure context, so serve the folder over HTTP
(`localhost` counts as secure) instead of opening `index.html` directly:

```sh
python3 -m http.server 8000
# then open http://localhost:8000/
```

Any static file server works.


## Build from C

The sources are in `src/`:

- `revmatch.c` and `part2.inc` … `part11.inc`: application logic
- `dials.inc`: analog and digital dial SVG
- `glue.js`: Emscripten JavaScript library for DOM, storage, geolocation, audio and wake lock
- `media_strings.inc`: embedded silent-audio and wake-lock video data URLs
- `build.sh`: concatenates the C parts and compiles them with Emscripten

Install [Emscripten](https://emscripten.org/docs/getting_started/downloads.html), then:

```sh
src/build.sh
```

This writes `revmatch.js` and `revmatch.wasm` into the repository root, next to `index.html`.
`index.html` loads `revmatch.js`, which loads `revmatch.wasm`.

## Deploy

The committed `revmatch.js` and `revmatch.wasm` are the built output, so you can upload
the repository contents as-is. Rebuild them from `src/` only if you change the C code.

**Cloudflare Pages**

1. Create a Pages project and connect this repository (or use direct upload).
2. Framework preset: *None*. Build command: leave empty. Build output directory: `/` (the repository root).

**GitHub Pages**

1. In the repository, open *Settings → Pages*.
2. Source: *Deploy from a branch*, branch `main`, folder `/ (root)`.

### Root vs. subfolder hosting

All asset links, the web manifest (`start_url`, `scope`, icons) and the service
worker use **relative paths**, and the service worker derives its scope from the
folder it is served from. The same files therefore work unchanged:

- at a site root, e.g. `https://example.com/`
- under a subfolder, e.g. `https://<user>.github.io/<repo>/`

Always open the app with a trailing slash on the folder URL (for example
`/hud/` rather than `/hud`). Without it, relative paths resolve one
level up; most static hosts redirect to the trailing-slash form automatically.

To host it under a different subfolder name, just put the files in that folder.

## Search engines

`index.html` contains `<meta name="robots" content="noindex, nofollow">`, so
search engines are asked not to index the page. Remove that line if you want
the deployment to be indexed.

## Safety

RevMatch is a practice and enthusiast display. Do not interact with it while
driving, and always follow traffic laws.

## License

The application code and assets are released under the [MIT License](LICENSE).

The bundled fonts (D-DIN, Orbitron, Rajdhani) are licensed separately under the
SIL Open Font License 1.1. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)
and [licenses/OFL-1.1.txt](licenses/OFL-1.1.txt).
