# Contributing to Framebath

Suggestions, bug reports and code proposals are all welcome. Only the maintainer can change the app itself, so nothing you propose goes in until it has been reviewed and accepted.

## Report a problem or suggest an idea

[Open an issue](https://github.com/jojitom/framebath-app/issues/new/choose). For a problem, include your Ubuntu version, camera, graphics card and ART version. Please don't upload private photos: issues are visible to everyone.

## Propose a code change

1. For anything larger than a small fix, open an issue first so we can agree on the approach.
2. Fork the repository and create a branch.
3. Build it as described in the [README](README.md#build-from-source), then run the tests:

   ```sh
   ctest --test-dir build --output-on-failure
   ```

   The `gpu_preview` test needs an OpenCL driver, such as the `pocl-opencl-icd` package.
4. Open a pull request that says what changes for the person using the app. Add a screenshot if it looks different.

By proposing a change, you agree that it can be shared under Framebath's [license](LICENSE), GPL version 3.

Two rules protect people's work: never write to original photos, and keep existing catalogs readable.
