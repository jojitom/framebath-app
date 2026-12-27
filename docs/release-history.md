# Release history

## 1.3 Workspace redesign

The rendering, catalog format, edit history and export pipeline are unchanged; catalogs and presets from 1.2.1 open as before.

- **Tool tabs beside one panel** (Adjust, Color, Film, Crop, Proof, History), with the histogram or a scope always on top. Click the open tab to tuck the panel away; View can move the tools to the right.
- **One slider everywhere**: drag, click the track, type a value, or double-click to reset. The fill starts at neutral and changed settings turn white. Each tool shows a reset button only when it has something to reset.
- **Quick edit**: hold `Q` exposure, `W` contrast, `E` highlights, `R` shadows, `T` whites, `Y` blacks, `A` warmth, `S` tint or `D` saturation, then drag on the photo or scroll.
- **Crop on the photo** instead of in a dialog, with straighten and rotate updating live. **Split view** (`V`) compares before and after with a draggable divider.
- **Film looks** and saved looks are shown rendered on the current photo.
- **Filmstrip or grid** (`G`), rating with `0`–`5` for every selected photo, and drag and drop to import.
- **History** names each step by what changed; click a step to return to it.
- The interface is neutral grey throughout, so it does not influence how color is judged. View › Canvas color changes the photo surround.

Press `?` for all shortcuts. The interface font is Hanken Grotesk ([SIL Open Font License](../assets/fonts/OFL.txt)), bundled with the application.

## 1.2.1 Native film presets

Open the Film tab and click **Ilford HP5 −**, **Ilford HP5** (standard), or **Ilford HP5 +** to apply it to the selected photographs. Each uses native tone curves, a new six-sector B&W mixer and monochrome grain, with undo history and full-resolution export. These are approximations inspired by the public CaptureOne_FilmStyles styles, not pixel-identical conversions; see [translation and limitations](hp5-presets.md) and [source MIT notice](hp5-preset-MIT.txt). Old catalogs remain readable in 1.2.1; older releases cannot read the new nonzero six-sector color data.

# Earlier releases

The following sections describe earlier alpha releases; their limitations and validation statements are historical.

## New
Contrast, brightness, highlights, shadows, whites, blacks, black/white input levels and midpoint; master and individual RGB piecewise-linear curves with five fixed horizontal control positions; RGB preview histogram; red channel clipping and blue fully black pixel indicators; neutral ART before view; scrollable tool panel; non-destructive per-image tone persistence. Alpha 0.2 catalog, thumbnails, ratings, search, exposure and saturation are retained.

## Important architecture limitation
The new tone controls currently transform ART's 8-bit sRGB preview using lookup tables, not ART's high-precision RAW pipeline. They are experimental display adjustments, not RAW highlight recovery, and cannot yet be exported. The final implementation must migrate to validated ART parameters or a high-precision processing stage before color-managed exports. Histogram and clipping indicate rendered preview values, not sensor clipping. Curves are fixed-knot piecewise-linear, not arbitrary spline curves. Before shows neutral ART rendering, not embedded camera JPEG. No originals are intentionally written.

## Validation
Standalone tone math tested using `g++ -std=c++20 tone_test.cpp -o tone_test && ./tone_test`. Tests cover identity, levels endpoints, channel independence and contrast. Qt and ART unavailable in authoring environment; full application compilation, API compatibility, migrations and actual RAW rendering remain unverified. Test with copies and check original hashes. Existing thumbnail and large catalog limitations remain. Next: native high-precision parameter validation, color controls, then presets/grain/LUTs and ICC/export.

## Alpha 0.4 update
Adds luminance (Rec.709-weighted sRGB code values) waveform, RGB overlay and RGB parade, with horizontal image position and normalized 0–100 signal scale. Scopes follow the displayed before/after image, excluding clipping overlay. Waveform density is logarithmic and uses a downsampled preview. Adds relative warmth/tint, vibrance, six hue-range HSL controls, three-way grading hue/strength sliders and monochrome RGB mixer. Color parameters are saved per photo in an additive SQLite `color` column and reset with other adjustments. These are experimental preview-space controls, not physical Kelvin white balance or RAW processing. Grading sliders are used instead of wheels; neutral picker and native ART color parameter integration remain pending. No new export path. Performance, scopes and Qt UI remain unverified. Standalone math tests: `g++ -std=c++20 color_test.cpp -o /tmp/photo-color-test && /tmp/photo-color-test`. Prior tone test also passes. Back up catalogs before opening.

## Alpha 0.5 update
Adds selective JSON presets (exposure, saturation, tone, color, creative groups), shared default preset folder across catalogs, file-dialog save/open for portable presets, and transactional application to selected photos (Ctrl/Shift selection). Preset folders/renaming/duplication currently use ordinary file management, not a dedicated manager. No hover/live preset preview yet. Adds deterministic monochrome or RGB grain with amount, size and roughness controls and 3D .cube LUT loading (2–65 points per axis, red-fastest ordering, trilinear interpolation, DOMAIN_MIN/MAX, intensity blend). LUT text is stored in each photo's creative JSON and included in creative presets; large LUTs may inflate database size. LUTs must be designed for the current sRGB preview; no automatic LUT input/output profile conversion. Grain follows LUT in the preview pipeline; not yet resolution-independent or matched to export. The additive creative column preserves earlier catalog edits. Back up catalog before opening. Standalone math tests: g++ -std=c++20 creative_test.cpp -o /tmp/photo-creative-test && /tmp/photo-creative-test. Tests cover identity cube, incomplete cube rejection, disabled grain, repeatability and monochrome channel consistency. Full Qt compile and ART integration remain unverified. No full-resolution export yet.

## Alpha 0.6 update
Uses RGBX64 intermediate image storage and a 4097-point floating-point interpolated tone lookup per channel, avoiding previous 8-bit intermediate rounding. ART remote preview input remains 8-bit sRGB: this cannot restore lost precision or gamut and is not a high-precision RAW workflow. A 45 ms single-shot timer coalesces rapid tone/color/creative changes; database writes are still synchronous and image processing still runs on the UI thread. No performance benchmark or GPU acceleration claims. Adds a Cb/Cr vectorscope based on Rec.709-weighted sRGB signal, not a calibrated broadcast scope. Adds experimental manual monitor ICC selection via Qt QColorSpace, default sRGB, with display-copy conversion. Monitor profile is session-only; compositor double conversion and profile compatibility must be tested on Ubuntu. Adds an Adobe RGB conversion test saving a tagged PNG from the edited preview, not full-resolution export or genuine wide-gamut source processing. Profile embedding and Qt conversion have not been verified. No soft proofing, gamut warnings, rendering intent selection, Little CMS integration or other output profiles yet. Scopes measure the pre-display-conversion preview. Clipping warning is not a gamut warning. No changes to database schema. CTest registers standalone tone/color/creative/precision tests; all four passed independently using g++ -O2 -std=c++20 in the authoring environment. CMake configuration attempted and blocked by missing Qt6. ART integration remains untested. Back up catalogs before opening. Next priority: validate ART high-bit-depth output and integrate full-resolution shared preview/export pipeline before claiming professional color accuracy.

## Alpha 0.6.1 — high precision experiment
Install `libtiff-dev` in addition to the earlier dependencies. Qt >= 6.2 required. Enable the experimental path explicitly:

```sh
HALIDE_HIGH_PRECISION=1 ART_CLI=/absolute/path/to/ART-cli ./build/halide
```

This requests ART's `export OUTFILE --format tif --bits 32 --fast 1800` into a private temporary directory, reads actual RGB TIFF samples through LibTIFF, verifies the embedded profile is recognized by Qt, and stores the pixels in a 32-bit floating-point QImage. Both unsigned 16-bit and IEEE 32-bit float strip-based RGB TIFF ingestion are implemented; half-float, tiled, planar and non-top-left TIFF are explicitly unsupported. The desktop path requests 32-bit float only. Missing or unsupported ICC fails explicitly; no fallback to 8-bit in this mode. ART output profile depends on its current processing profile/preferences; wide-gamut output is not yet enforced. Existing tone/color/LUT/grain tools run on floating-point data, but their active operations may clamp to [0,1] and their math is not yet color-space-aware. Neutral edits preserve out-of-range samples. This is rendered RGB, not scene-linear sensor data. Scopes measure an sRGB display-referred conversion; final export, Little CMS, soft proofing, and verified wide-gamut processing are pending. The fast export may differ from normal export, and RAW exposure/saturation changes require another export; no speed claim. Qt desktop and real ART rendering not tested here. Previous preview mode remains default. Back up catalogs before use.

Standalone tests (no Qt or ART needed):
```sh
cmake -S . -B build-tests -DBUILD_DESKTOP=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-tests -j
ctest --test-dir build-tests --output-on-failure
```
All five suites passed in the authoring environment with LibTIFF 4.7.0. New tests generate actual TIFF fixtures, verify 16-bit neighboring samples, 32-bit fractional values and negative/above-one samples, ICC payload retention (synthetic bytes, not color accuracy), neutral edit identity, a non-neutral tone operation, and rejection of 8-bit TIFF. No real RAW fixture or ART binary available.

## Alpha 0.6.2 — extended-range floating-point editing
The opt-in HALIDE_HIGH_PRECISION path now uses ExtendedEditor instead of the bounded preview algorithms. Tone curves continue beyond their endpoints with unit slope; levels preserve under/over-range values and midpoint gamma is applied only inside the nominal range. Relative channel gains, monochrome mixing, grading and grain do not hard clamp output. HSL and vibrance use bounded proxy deltas; LUTs sample their declared domain and apply the difference to the original sample, retaining out-of-domain residuals. These are explicit experimental design policies, not a standardized HDR or scene-linear workflow. Negative and above-one values can still move inside the nominal range by deliberate editing; already clipped source detail cannot be recovered. The legacy 8-bit source path remains unchanged. Gains are precomputed; actual performance not benchmarked. All six standalone CTest suites pass, including active contrast, curve, warmth, vibrance, grain and identity LUT checks on extended-range samples. Desktop compilation and actual ART output remain unverified. Next: explicit working ICC space and Little CMS 2 transforms, then caching and export. No database changes.

## Alpha 0.6.3 — experimental ICC integration

Supersedes 0.6.2. New dependency: `sudo apt install liblcms2-dev pkg-config` (in addition to Qt 6 and LibTIFF dependencies). Rebuild from a fresh build directory. `HALIDE_HIGH_PRECISION=1` remains opt-in. The ART TIFF must contain a valid RGB ICC profile; the new Little CMS float transform converts the tagged rendered RGB to a generated ProPhoto-compatible D50 working profile before editing. This cannot recover gamut or headroom lost in ART's output. The working encoding is nonlinear, not scene-linear. The new profile factory also defines sRGB, Adobe RGB-compatible (not the official Adobe ICC file), Display P3, Rec.2020 and linear wide-gamut RGB; these additional spaces are not yet selectable full-resolution export targets. The existing display ICC selector still uses Qt. The soft-proof panel uses Little CMS and accepts a selected proof profile, a rendering intent and experimental gamut warning; proof and monitor accuracy are unverified. Scopes remain sRGB preview based. No automatic monitor detection, calibrated display verification or export is added in this build. Existing adjustment semantics and LUT domain behavior in the new working space require validation; sRGB LUTs need an explicit color-space conversion in a future iteration.

Validation: `cmake -S . -B build-tests -DBUILD_DESKTOP=OFF && cmake --build build-tests && ctest --test-dir build-tests --output-on-failure`. Six existing suites passed in the development container. The seventh ICC suite is only built when Little CMS development headers and pkg-config metadata are available; it was skipped here. The desktop and real ART rendering were not compiled or tested. No speed or color-accuracy claims are made. Gamut alarm behavior and generated profiles must be compared against trusted reference profiles before production use.

## Alpha 0.6.3.1 — automated build infrastructure
This is a CI setup revision, not a validated color science release. The GitHub Actions workflow `.github/workflows/ubuntu-ci.yml` installs Qt6, SQLite driver, LibTIFF and Little CMS on Ubuntu 24.04, builds the desktop and tests, requires the ICC test to be registered, and runs CTest. Successful runs retain an executable and test log. The executable is not a standalone installer and still needs runtime libraries and ART. ART integration, real RAW files and visual color accuracy are not tested by this workflow.

Create a dedicated private repository at https://github.com/new (do not reuse an unrelated project). Extract this archive, including hidden files, into an empty directory and run:

```sh
git init -b main
git add .
git commit -m "Alpha 0.6.3.1: Ubuntu CI"
git remote add origin https://github.com/YOUR-ACCOUNT/YOUR-REPOSITORY.git
git push -u origin main
```

Alternatively upload the source files and explicitly create `.github/workflows/ubuntu-ci.yml` in GitHub's web UI. Enable Actions if disabled. Open the Actions tab to inspect the first run. Never upload personal RAWs, catalogs, ICC profiles or credentials unless intentionally needed. This workflow has not yet been executed on GitHub.

## Alpha 0.6.4 — interactive editing
- Adjustment sliders ignore wheel input so the tool panel can scroll. Double-click the slider handle to restore its own factory default (including levels, mixer weights and grain settings); keyboard and drag input are unchanged.
- Single background preview job with latest-pending coalescing; drag preview uses up to 900 px, settling back to the original ART preview dimensions after idle. The exposure/saturation draft is approximate, explicitly labeled, and is replaced by ART's actual render. If viewing grain, its visible scale may change when the full preview returns.
- Catalog adjustments are batched after 250 ms of inactivity and flushed before photo selection, filtering, presets and closing. The catalog schema is unchanged.
- Scopes sample up to 600 px (waveform samples further), and cached display conversion is reused when resizing. Neutral first render is reused as the before image.
- CPU-based; GPU acceleration and measured real-world latency on the target PC are not yet verified. No changes to originals or to the existing experimental high-precision export limitations.
- Added offscreen slider interaction and preview math tests to Ubuntu CI.

## Alpha 0.6.5 — multicore preview and responsive display
- Local tone, color, LUT and grain processing divides independent pixel rows across CPU threads. Automatic mode uses half the available logical CPUs, capped at eight; tiny images use fewer threads. `HALIDE_PREVIEW_THREADS=1` selects serial execution; values up to 16 override the cap, subject to image size.
- Reuses the reduced drag preview for the same RAW source instead of resizing it repeatedly.
- ICC conversion, clipping overlays and scope-image preparation now run on a separate background display worker, which queues only the most recent request and rejects results from stale photo selections or display settings. The GUI still draws the pixmap and computes bounded scope histograms. Display pixels are converted to 8-bit RGB after color conversion; the editing buffers retain their current 16-bit/float precision.
- Optional terminal diagnostics: launch with `HALIDE_PREVIEW_TIMING=1 ART_CLI=/path/to/ART-cli ./halide` to print separate ART, draft, settled and display-processing times. These timings measure processing, not end-to-end UI latency.
- Tests verify parallel row coverage and exception propagation, bit-identical serial and parallel edits including grain and float data, draft cache invalidation, and display conversion/clipping separation. No new dependencies beyond the standard C++ thread support of the existing toolchain; no catalog schema changes.
- ART decoding and GPU acceleration remain outside this stage; performance measurements with actual RAW files on the target machine are still required.

## Alpha 0.6.6 — detail viewer and rendered-preview cache
- Zoom using the mouse wheel over the photograph; drag to pan. Fit and 100% buttons, plus double-click on the image to toggle them. 100% maps a rendered source pixel to a physical screen pixel; the toolbar shows actual rendered pixel dimensions. Pan and zoom stay stable when a lower-resolution drag draft appears.
- Normal editing retains the 1800px ART preview. Select **Full detail** to request ART at scale 1 (high-precision mode requests the original long edge using the existing experimental TIFF fast-render option). The app requests detail only for known dimensions up to 60 MP and falls back to normal preview if ART fails. Actual output dimensions are shown; this is not yet a full-resolution export or a validated demosaicing/color-accuracy path. Full detail may take longer to render and consume substantially more RAM.
- A session-only 384 MiB least-recently-used cache stores exact ART renders and neutral before images keyed by file path, file size, modification time, exposure, saturation, precision and detail mode. Tone/color/grain/LUT edits are applied after cache retrieval; originals are not modified. A replaced or changed file with a different size/mtime misses the cache. Over-budget entries are not retained, and currently displayed images are separate from the cache budget. No persistent disk cache or catalog schema changes.
- New Qt tests cover Fit/100%, zoom anchoring and pan, draft-size changes, file identity, cache keys, LRU eviction and memory limits. Real RAW detail rendering needs testing with ART on your machine.

## Alpha 0.7 — full-resolution export
- Select a photograph and press **Export…** above the viewer. Choose JPEG (8-bit, adjustable quality 1–100) or TIFF (RGB unsigned 16-bit, lossless ZIP compression), original resolution or a maximum width and height. Resizing preserves aspect ratio, never enlarges and uses area-weighted reduction after edits.
- A separate ART worker opens the original and renders a fresh 32-bit float TIFF using the documented full export command (no fast or preview path). Exposure and saturation are applied in ART; tone, color, curves, levels, LUT and grain from a snapshot of the editor settings are applied at full resolution. The standard preview path uses bounded sRGB editing math; the optional high-precision preview mode uses the extended ProPhoto-compatible working path for export too. All outputs are color-converted to sRGB with an embedded ICC profile. The camera's original EXIF/IPTC metadata is not copied in this alpha; Adobe RGB output selection is planned for 0.7.1.
- The output encoder writes to a temporary file in the destination directory and publishes only when encoding succeeds. Existing files are never overwritten, including original photographs. The selected image's source file identity is checked before and after the ART render.
- One background export at a time; the editor remains usable, but closing waits for the export to finish. ART cannot interrupt an in-progress export; allow up to 15 minutes. Known RAW dimensions up to 60 megapixels are supported. Actual rendering requires a compatible ART-cli version with remote export and an embedded RGB ICC profile. The preview and full-size output can differ (especially highlight recovery, grain scale and ART fast pipeline differences); export does not use a screenshot, preview, monitor ICC or clipping overlays.
- Automated tests check TIFF sample precision and ICC bytes, JPEG output decoding and embedded color space, resizing and edit application, and refusal to overwrite an existing output. Real RAW end-to-end rendering still needs validation with the installed ART on Ubuntu.

## Alpha 0.7.1 — selectable export color spaces
The export dialog supports tagged sRGB and a generated Adobe RGB (1998)-compatible ICC profile (D65, Adobe RGB primaries and 563/256 gamma; not the official Adobe-distributed ICC file). Select a rendering intent for working-to-output conversion; for matrix profiles some intents may produce the same result. Both JPEG and 16-bit TIFF embed the chosen profile. The standard bounded sRGB workflow cannot recover wider-gamut colors lost before conversion; opt-in high-precision ProPhoto-compatible editing retains more available headroom, subject to ART's input TIFF. Monitor/proof profiles and clipping overlays are excluded from export. Tests verify RGB conversion round-trip and distinct embedded profiles in JPEG and TIFF. Real RAW color accuracy still requires verification.

## Alpha 0.8 — non-destructive geometry
- New Geometry section: crop dialog with draggable rectangle, rule-of-thirds overlay, free crop and common landscape/portrait aspect ratios; 90° rotate left/right; straighten from −15° to +15° in 0.1° increments; independent reset. Rotation carries the normalized crop with the photograph. Straightening automatically insets the frame at the original aspect ratio to avoid empty corners; it sacrifices edge pixels rather than inventing them.
- Crop and angle are saved per photograph in one additive SQLite geometry column. Older catalogs get identity geometry. Existing color presets intentionally do not contain crop/rotation, and Reset adjustments resets geometry as well.
- Preview and export share the same inverse coordinate mapping and bilinear interpolation; exact right-angle rotations and rectangular crops retain integer pixel correspondence. Preview frames and scope images use geometry before monitor conversion; full export applies it in the working RGB space before conversion and any output resize, preserving float processing and 16-bit TIFF output. Before view uses the same geometry for color comparison.
- A draft frame may be lower resolution during adjustment; pixel rounding and ART fast-preview differences can cause minor preview/export boundary differences. Full-size straightening resampling and real RAW output require visual verification. No source file changes. Geometry tests cover exact rotation/crop, serialized settings, straightening and headroom retention; offscreen crop interaction and final TIFF dimensions are also tested.

## Alpha 0.8.1 — Halide branding
The product name, Qt application identity, executable (`halide`), CMake project and CI artifact are now Halide. No editing features or catalog schema have changed. On Ubuntu, existing default catalogs and presets under `$XDG_DATA_HOME/photo-editor` (normally `~/.local/share/photo-editor`) remain in place and are selected automatically if a new Halide catalog does not already exist. Fresh installations use `$XDG_DATA_HOME/halide`. Explicit catalog arguments still work. The previous `PHOTO_HIGH_PRECISION`, `PHOTO_PREVIEW_THREADS` and `PHOTO_PREVIEW_TIMING` settings remain accepted as compatibility aliases; new commands use `HALIDE_*`. ART_CLI still identifies the external ART engine.

## Alpha 0.9 — OpenCL GPU preview acceleration
- Optional OpenCL 1.2 compute for the regular bounded RGBX64 preview: tone, curves, levels, draft exposure/saturation, HSL, vibrance, monochrome mixing, grading, LUT and grain. The current source image stays in a device buffer across slider updates. The GPU returns 16-bit RGB pixels; the UI still uses background display and ICC conversion.
- GPU preview is enabled by default; toggle **GPU preview (OpenCL)** above the editing tools or launch with `HALIDE_GPU=0`. The status bar reports the backend used. CPU fallback handles missing drivers/loaders, unsupported float previews, small or neutral jobs, unusual LUTs and device errors. Full-resolution export, ART RAW demosaicing, float previews and ICC transforms remain CPU-based.
- OpenCL headers are optional for local builds (`sudo apt install ocl-icd-opencl-dev`); compile without them to use CPU only. The distributed Ubuntu build dynamically loads the OpenCL ICD (`libOpenCL.so.1`); on NVIDIA systems install the matching driver and OpenCL runtime/ICD, and optionally `clinfo` to verify the GPU is listed. No CUDA-specific dependency.
- CI runs kernel parity tests on PoCL's CPU OpenCL device; compares tonal/color/LUT/grain output, source-cache invalidation and float fallback. GPU and CPU results may differ by small rounding amounts. Actual RTX 4080 Super performance and vendor-driver compatibility still need measurement.

## Framebath 1.1 — workflow and delivery refinement
- Persistent per-photo undo/redo (last 50 committed adjustment groups) and history listing; edits within the autosave interval are grouped. A new adjustment after undo removes the redo branch. Applying a preset or copied adjustments is transactional and undoable on each affected photograph, independently; rating and import operations are not in edit history.
- Selective Copy/Paste Adjustments across selected photographs, with composition excluded by default. Existing portable presets continue to work. A common bounded tone/color decoder is shared by the UI and batch export.
- Batch JPEG/TIFF export snapshots each selected photograph's catalog adjustments, processes sequentially, reserves distinct filenames, refuses overwrite, continues after individual failures, and shows a summary. Remembers the last export configuration and folder; not a named recipe manager. Added Display P3 and ProPhoto-compatible ICC output and a print-resolution metadata tag (does not change pixel dimensions). Camera EXIF/IPTC metadata is still not copied.
- File/Edit/View/Help menus, shortcuts, catalog backup using SQLite VACUUM INTO, and About dialog showing the executable and catalog path. Catalog backup includes edits/history but not original images or external presets. Native Ubuntu .deb package includes application launcher and a provisional icon; ART-cli must be installed separately and discoverable in PATH or via ART_CLI. Existing catalogs and preset directories remain unchanged apart from additive history schema.
- The release is a candidate for user testing, not yet validated for production color-critical work. Real Nikon RAW export, GPU performance on actual hardware, preview/export consistency and full metadata handling require validation. UI redesign is intentionally deferred.

## Framebath 1.1.1 — visual editing controls
- Master and RGB curves: add, move (both axes) and right-click to remove interior points; endpoints stay at input 0/255 and have editable output. Up to 32 points per channel. New curves use shape-preserving cubic interpolation with bounded output. Legacy five-point curves remain linear until edited and retain their original rendering. Custom curves are saved in an optional appended JSON array, including through presets, history and export. Older builds cannot interpret custom points; use the current build to edit or export these photos.
- HSL: six selectable color swatches, one range's Hue/Saturation/Lightness controls visible at a time. This is the existing six-range HSL model, not an arbitrary color picker.
- Color grading: tabbed Shadows, Midtones and Highlights wheels with angular hue and radial strength, synchronized numerical sliders and independent resets. Grading math is unchanged; wheels are not a new luminance or balance engine.
- CPU, OpenCL lookup tables and extended-range export share the new curve math. New interaction, serialization and GPU parity tests. Real RAW color validation remains outstanding.
