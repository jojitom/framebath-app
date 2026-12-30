<div align="center">

<h1>
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/logo-dark.svg">
  <img src="docs/logo-light.svg" width="440" alt="Framebath">
</picture>
</h1>

**A modern, non-destructive RAW photo editor for Linux.**

<a href="https://github.com/jojitom/framebath-app/releases/latest/download/framebath_amd64.deb"><img src="docs/download.svg" height="54" alt="Download for Ubuntu (.deb)"></a>

Ubuntu 24.04 or newer, 64-bit Intel/AMD · [All releases](https://github.com/jojitom/framebath-app/releases) · [Report a problem](https://github.com/jojitom/framebath-app/issues/new/choose)

</div>

![Framebath editing a mountain landscape](docs/screenshots/adjust.jpg)

> [!NOTE]
> Framebath is an early release, open for testing. RAW rendering and color accuracy still need wider real-world testing. It never changes your original photos, but please back up your catalog (File › Back up catalog) before updating.

## What it does

- **Work on the photo, not the panels.** Hold `Q` and drag on the photo to change exposure, `E` for highlights, `R` for shadows. Crop and straighten in place.
- **Complete tone and color tools.** Curves, levels, white balance, a six-range color editor, shadow/midtone/highlight wheels and a black & white mixer.
- **Film looks on your own photo.** HP5-inspired black & white looks, your saved looks, film grain and `.cube` LUTs.
- **Nothing is permanent.** Every step is in the history, and one click takes you back to it.
- **Built for sorting too.** Filmstrip, full grid, star ratings, search, and copy and paste of adjustments across photos.
- **Color-managed export.** JPEG or 16-bit TIFF in sRGB, Adobe RGB-compatible, Display P3 or ProPhoto-compatible color, one photo or many.
- **A neutral grey interface,** so the only color on screen is your photo.

| Before and after | Film looks |
| --- | --- |
| ![Split view of a photo before and after editing](docs/screenshots/split-view.jpg) | ![Film looks previewed on a kingfisher photo](docs/screenshots/film-looks.jpg) |

![The photo grid](docs/screenshots/grid.jpg)

## Install

**1. Framebath.** [Download the .deb](https://github.com/jojitom/framebath-app/releases/latest/download/framebath_amd64.deb), then:

```sh
cd ~/Downloads
sudo apt install ./framebath_amd64.deb
```

**2. ART, the engine that renders your photos.** Framebath needs [ART](https://artraweditor.github.io/) **1.26.12 or newer**, which is a separate free download. Without it, Framebath opens but can't show photos.

Get the Linux archive for 64-bit PCs (`ART-…-linux64.tar.xz`) from [ART's downloads](https://artraweditor.github.io/Downloads.html) and extract it somewhere permanent. Then tell Framebath where the `ART-cli` program inside it is, using your own path:

```sh
mkdir -p ~/.local/bin
printf '#!/bin/sh\nexec "%s" "$@"\n' "/path/to/ART/ART-cli" > ~/.local/bin/ART-cli
chmod +x ~/.local/bin/ART-cli
```

Log out and back in if `~/.local/bin` didn't exist before, then open **Framebath** from your apps.

To remove it: `sudo apt remove framebath`. Your catalog stays in `~/.local/share/framebath`.

## First steps

1. Drop photos or a folder onto the window. Framebath reads NEF, ARW, RAF, DNG, CR2, CR3, RW2, JPEG, PNG and TIFF, as far as ART supports your camera.
2. Edit with the tools on the left. Double-click any slider to reset it.
3. Press `?` for all shortcuts, `G` for the grid and `V` to compare before and after.
4. Choose **Export** when you're done.

## Help improve it

Testing on real cameras and computers is the most useful thing you can do. [Report a problem or suggest an idea](https://github.com/jojitom/framebath-app/issues/new/choose), or read [how to contribute](CONTRIBUTING.md).

## Build from source

```sh
sudo apt install build-essential cmake pkg-config qt6-base-dev libqt6sql6-sqlite libtiff-dev liblcms2-dev ocl-icd-opencl-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ART_CLI=/absolute/path/to/ART-cli ./build/framebath
```

<details>
<summary>Settings for advanced use</summary>

- An optional first argument opens a specific SQLite catalog.
- `ART_CLI` sets the path to ART-cli.
- `FRAMEBATH_GPU=0` turns off the OpenCL preview.
- `FRAMEBATH_HIGH_PRECISION=1` uses the experimental 32-bit pipeline.
- `FRAMEBATH_PREVIEW_THREADS` and `FRAMEBATH_PREVIEW_TIMING` control and report preview performance.
- Catalogs and presets from the earlier Halide and photo-editor names are still found automatically.

</details>

## Credits

Built with [Qt 6](https://www.qt.io/), [ART](https://artraweditor.github.io/), Little CMS and LibTIFF. The interface font is Hanken Grotesk ([SIL Open Font License](assets/fonts/OFL.txt)). The film looks are independent interpretations of [published styles](docs/hp5-presets.md) and are not affiliated with or endorsed by Ilford or Capture One. [Photo credits](docs/screenshots/CREDITS.md) · [Release history](docs/release-history.md)

## License

Framebath is free software under the [GNU General Public License, version 3](LICENSE). You can use, study, share and change it, and if you share a changed version, you must share its source code under the same license.

The interface font, the published styles behind the film looks and the photos in the screenshots keep their own licenses, linked under Credits.
