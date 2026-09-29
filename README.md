# CISCView

CISCView is a Qt desktop application for viewing and analysing 3D and 4D MRI data, developed for ultra-low-field MultiWave scanner. It reads Prospa and NIfTI datasets and provides image and k-space visualisation, analysis tools, and an external Python plugin interface.

> CISCView is an image viewer and analysis tool; check the documented data limitations below before relying on a particular operation or export.

## Features

- Load 2D, 3D, and 4D NIfTI images (`.nii`, `.nii.gz`) and 3D/4D Prospa datasets (`.3d`, `.4d`).
- Inspect orthogonal image planes and navigate through spatial and temporal dimensions.
- View magnitude, phase, and k-space data where the source dataset provides them.
- Extract spatial and temporal profiles, adjust display range, smooth images, and wrap phase-encoding lines.
- Export Prospa image data to NIfTI.
- Run external Python plugins through CISCView's Python plugin API, provided by the bundled `ciscview` helper package, with shared-memory data transfer.

## Data notes

NIfTI files do not contain CISCView's original Prospa k-space and acquisition information. As a result, phase and k-space views are unavailable for NIfTI input, and some operations are limited. For example, phase-encoding direction may need to be inferred when wrapping lines. Prospa datasets provide more acquisition context; required companion files should remain with the dataset.

See the application's built-in manual for details about supported data and tool behaviour.

## Build

### Requirements

- CMake 3.16 or newer
- A C++17 compiler
- Qt 6 with Core, Gui, Widgets, and Charts
- GSL
- NIfTI development libraries (`niftiio`, `nifticdf`, and `znz`)
- zlib

CMake must be able to find the Qt 6 and native-library development packages. If Qt is installed in a non-standard location, configure with the appropriate `CMAKE_PREFIX_PATH` or use a Qt Creator kit that provides the Qt installation.

### Command line

From the repository root:

```sh
cmake -S . -B build
cmake --build build --parallel
```

Run the resulting `ciscview` executable from the build directory.

### Qt Creator

Open the repository's `CMakeLists.txt` in Qt Creator, select a Qt 6 kit and configure the project. The project has been built with Qt 6.8.3.

## Windows downloads

Download the latest Windows executable from the [CISCView Releases](https://github.com/bsms1623/ciscview/releases) page.

## Python plugins

Plugins run as separate Python processes. CISCView's plugin API is provided by the bundled `ciscview` helper package, which is extracted automatically. Plugin-specific Python dependencies must be installed in the interpreter environment selected in the application. On Linux, the plugin environment also needs `sysv_ipc` for shared-memory access.

- [Python plugin guide](python/README.md)
- [Plugin data fields](html/mwdata_fields.html)
- [Plugin developer guide](html/plugin_dev_guide.html)
- [CISCView plugin development repository](https://github.com/Sussex-ULF-Group/ciscview_plugins)

## Development history

See [changelog.md](changelog.md) for the release-by-release development history. These entries document work done while the project was hosted privately; they are not a GitHub commit history.

## Acknowledgements

The `icons/document-export.png` and `icons/preferences.png` icons include attribution metadata crediting Sam Hewitt and the [Creative Commons Attribution-ShareAlike 4.0 International license](https://creativecommons.org/licenses/by-sa/4.0/).

## License

This repository does not currently include a `LICENSE` file. Until a license is added, reuse and redistribution terms for CISCView's own code have not been declared; do not assume permission to reuse it.
