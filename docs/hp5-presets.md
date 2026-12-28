# Built-in HP5-inspired monochrome presets

Framebath 1.2.1 includes three native interpretations: Ilford HP5 −, Ilford HP5 (standard), and Ilford HP5 +. Click one under Film > Film looks to apply it to the selected photographs. Looks are never applied automatically to imports. Application is recorded as one undoable adjustment per photograph and replaces tone, color, grain and LUT; exposure, saturation, geometry and ratings are unchanged.

## Source and the translation

Source: https://github.com/lolochristen/CaptureOne_FilmStyles/tree/master/styles/Ilford (MIT, see hp5-preset-MIT.txt). The source declares Capture One processing engine 900. Its own README explains that the styles originated in Lightroom and differ across engines. These presets are not affiliated with ILFORD or Capture One, and do not claim measured film emulation or identical rendering.

| Source parameter | Native Framebath interpretation |
|---|---|
| B&W enabled; six red/yellow/green/cyan/blue/magenta adjustments +2.5/−2.5/−20/−10/+30/+35 | Monochrome enabled; new six-range mixer +3/−3/−20/−10/+30/+35 (rounded for integer controls). Blended by hue and weighted by chroma, neutral gray unaffected, using the existing default RGB luminance coefficients. |
| Master curve −: neutral; standard: 3.9% black lift; +: 13.3% black lift plus two intermediate points and ~98.4% peak | Source master curve quantized to native 0–255 knots (shape-preserving interpolation); combined with approximations of the common luminance and grading controls. |
| Shared luminance curve, near identity; target white ≈99.17% | Approximate by sampling the shared luminance curve and scaling the white endpoint into the composite curve. |
| Shared shadow, midtone and highlight neutral gains 0.875, 1.111111, 0.9375 | Gentle hue-independent tonal response using triangular zone weights, tapered to preserve endpoints; not the unknown Capture One algorithm. |
| Shadow recovery 8, highlight recovery 2.5 | Native shadow +8, highlights −3, approximate scales/sign. |
| Grain amount − 40, standard 45, + 50; granularity 50, type 1, density 0 | Deliberately finer and lighter than the source: native monochrome grain amounts 10/12/14, size 0, roughness 20, chosen by eye. Versions up to 1.3.1 used 40/45/50 at size 50, roughness 50; photos edited with those keep their grain until the look is applied again. Not equivalent particle size, distribution, or density. Grain varies by resolution in the current engine. |
| Proprietary targeted color correction, very small midtone value, sharpening amount/radius | Not transferred: no known equivalent; no invented numerical mapping. |

The six new B&W hue brightness controls also work with custom presets. They are applied only in monochrome mode, stored after legacy color fields, and are supported by bounded CPU/OpenCL previews, float editing and full-resolution export. Catalogs and presets with the older 31-element color data remain supported; nonzero hue-range adjustments are serialized as 37 elements and older Framebath releases cannot interpret them. Use a catalog backup before downgrading.

## Verification

Automated tests cover distinct curve endpoints and grain settings, monotonic response, neutral grayscale, color codecs, full-resolution synthetic export, transactional history and OpenCL parity. This tests the implementation, not perceptual agreement with Capture One. A proper match still requires the same RAW files processed in Capture One with reference TIFF exports spanning skin, foliage, sky, shadows and highlight detail, and separately comparing grain at common output sizes.
