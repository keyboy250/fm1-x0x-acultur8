# Corresponding source for 0.2.62-drumlevelv01

See [GPL-3.0-only](source/LICENSE), [licensing and lineage](source/LICENSING.md), and [third-party notices](licenses/).

On Linux with the separate JieLi toolchain archive and AC79 SDK checkout, run `python3 native/build.py /path/to/dependencies native-output`. The directory must contain `jieli-linux-toolchains-20260730.1.tar.xz` and `ac79-sdk`. Use the SDK and compiler for the 0.2.46 build profile. The script verifies the compiler archive checksum.

For the browser core with Emscripten 4.0.23, run `python browser/build_browser.py /path/to/emsdk source browser/profile.json /path/to/new-output`. The build uses the included generated font and sample tables.

[Windows installer guide](INSTALL.md) · [Drum Level tutorial and FAQ](FEATURE-GUIDE.md) · [GitHub release](https://github.com/keyboy250/fm1-x0x-acultur8/releases/tag/v0.2.62-drumlevelv01)
