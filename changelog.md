# Changelog

All notable changes to CISCView will be documented in this file.

The format is based loosely on Keep a Changelog and follows Semantic Versioning where practical.

---

## [1.2.0] - 2026-10-13

### Changed
- Refactored orthogonal slice rendering to provide crisp 1:1 pixel display.
- Applied physical voxel scaling using item-level transforms instead of raster scaling.
- Disabled smooth image filtering to improve visual fidelity when inspecting MRI data.

---

## [1.1.0] - 2026-10-13

### Fixed
- Eliminated potential plugin attachment collisions when using Linux SysV shared memory.
- Plugins now attach to the exact shared memory segment using the SysV key passed through plugin metadata rather than searching for a segment with a matching size.

---


## [1.0.0] - 2026-09-29

### Changed
- Migrated the build system from qmake to CMake.
- Marked the first GitHub release, based on version 0.28.0; no MRI processing changes.

---

## [0.28.0] - 2026-05-21

### Added
- Plugin execution settings for memory allocation limits.
- Plugin timeout configuration.
- Experimental B0 correction workflow.
- B0 map generation tools.
- Spherical harmonic field fitting visualisation and preview.

---

## [0.27.1] - 2026-05-06

### Fixed
- Correct voxel dimension handling when exporting NIfTI files.

## [0.27.0] - 2026-05-03

### Added
- Plugins can modify k-space dimensions and image sizes.
- Plugins can request additional shared memory when expanding datasets.
- Extended plugin access to selected internal metadata fields.

### Improved
- More robust shared-memory handling following application crashes or forced termination.

---

## [0.26.2] - 2026-05-02

### Fixed
- NIfTI export compatibility issues caused by library version mismatches.

## [0.26.1] - 2026-05-01

### Fixed
- Regression causing oversampling to be displayed incorrectly after plugin execution.

## [0.26.0] - 2026-04-30

### Added
- Plugin write access for:
  - Temporal dimensions
  - Echo time metadata
  - Image bounds information

---

## [0.25.0] - 2026-04-22

### Added
- Interactive brightness and contrast controls.
- Support for brightness and contrast adjustment in:
  - Magnitude images
  - Phase images
  - K-space visualisation

---

## [0.24.0] - 2026-04-21

### Added
- Support for passing complex k-space data to plugins.

### Fixed
- NIfTI orientation metadata handling.
- Oversampling errors when sharing data with plugins.

---

## [0.23.0] - 2026-02-26

### Fixed
- Crash that could occur when smoothing datasets acquired with negative field-of-view parameters.

### Added
- Initial plugin development documentation.

### Improved
- Windows support for the plugin framework.

---

## [0.22.0] - 2026-02-25

### Added
- Full support for datasets acquired with negative field-of-view values.
- Correct display orientation and labelling for reversed encoding directions.

### Improved
- Plugin framework stability and Linux compatibility without Python development headers.

---

## [0.21.0] - 2026-02-07

### Added
- Initial plugin architecture.
- Cross-platform plugin execution framework.
- Shared-memory interface for communication between CISCView and external plugins.

### Improved
- Continuous integration and automated build workflows.

---

## [0.20.0] - 2026-01-30

### Added
- Gradient polarity flipping controls in the configuration menu.

---

## [0.19.0] - 2025-10-03

### Added
- Pixel value display under the cursor.
- Optional image crosshairs.

### Improved
- Windows build and deployment pipeline.

---

## [0.18.0] - 2025-05-13

### Added
- Magnitude, phase and k-space viewing modes.
- Display mode switching within a single viewer window.

### Fixed
- Display range issues when changing between magnitude and phase views.

---

## [0.17.0] - 2025-03-04

### Added
- Enhanced one-dimensional profile export.
- More intuitive axis handling and export labelling.

### Improved
- Documentation and user manual.

---

## [0.16.0] - 2025-03-03

### Added
- Drag-and-drop file loading.
- Shift-drag option to open datasets in a new window.
- Integrated user manual.
- Support for 2× oversampled image datasets.
- Trace labelling for extracted profiles.

### Improved
- Phase wrapping and smoothing workflows.

---

## [0.15.0] - 2025-02-24

### Added
- Visualisation of 2× oversampled image-domain data.

---

## [0.14.0] - 2025-01-27

### Changed
- Smoothing controls now use millimetres as the native unit.

---

## [0.13.0] - 2024-12-16

### Added
- Display of phase-wrap settings and wrapped phase-line count.

---

## [0.12.0] - 2024-12-10

### Added
- Optional three-dimensional spherical smoothing implementation.

---

## [0.11.0] - 2024-11-26

### Added
- Interactive image navigation using mouse dragging and clicking.
- Signal-based navigation framework for image viewers.

---

## [0.10.0] - 2024-11-21

### Added
- K-space profile visualisation.
- Colour-coded profile display.

---

## [0.9.0] - 2024-11-14

### Added
- Command-line image loading.

### Improved
- User feedback during long-running smoothing operations.

---

## [0.8.0] - 2024-11-12

### Added
- Click-to-select displayed slices.
- Improved smoothing behaviour for wrapped phase-encoding dimensions.

### Improved
- Internal code structure and maintainability.

---

## [0.7.0] - 2024-11-07

### Added
- Image smoothing functionality.

---

## [0.6.0] - 2024-11-05

### Added
- Phase-encoding wrap support for MultiWave datasets.

---

## [0.5.0] - 2024-11-04

### Added
- Spatial and temporal profile extraction from four-dimensional datasets.

---

## [0.4.0] - 2024-11-01

### Added
- Unified support for three-dimensional and four-dimensional Prospa datasets.
- NIfTI export for 3D and 4D data.

---

## [0.3.0] - 2024-10-24

### Added
- Export of MultiWave datasets to NIfTI format.

---

## [0.2.0] - 2024-10-18

### Added
- Multiple viewer windows.
- Version and build information dialog.

---

## [0.1.0] - 2024-02-27

### Added
- Initial version.
- NIfTI image loading and visualisation.
- Orthogonal three-plane viewing architecture.
- MultiWave data support foundations.
