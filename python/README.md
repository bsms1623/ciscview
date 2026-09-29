# CiscView Python Plugin System

## Overview

CiscView's plugin system allows you to write Python scripts that process MRI data using a clean, simple API. All the complexity of shared memory, serialization, and cross-platform IPC is handled automatically by the bundled `ciscview` Python library.

## Quick Start

### 1. Minimal Plugin Example

```python
import sys
from ciscview import plugin

@plugin
def run(data):
    # Divide all pixel values by 2
    data.image /= 2
    data.image_max_value = 100

if __name__ == '__main__':
    sys.exit(run())
```

That's it! No imports, no boilerplate, no IPC code.

The `sys.exit(run())` line is important because it preserves non-zero exit codes when the plugin fails.

### 2. Run Your Plugin

1. Save your script (e.g., `my_plugin.py`)
2. In CiscView: **Tools → Run Plugin**
3. Select your Python interpreter and script
4. Click OK

### 3. View Output

The plugin output window shows:
- Your print() statements
- Progress messages
- Any errors or exceptions

## How It Works

### Architecture

```
┌─────────────┐
│  CiscView   │  (C++/Qt)
│  Main App   │
└─────┬───────┘
      │
      ├─ Creates shared memory
      ├─ Serializes MWdata
      ├─ Extracts Python library to:
      │   Windows: %LOCALAPPDATA%\ciscview\python\
      │   Linux:   ~/.local/share/ciscview/python/
      │
      ├─ Launches: python script.py --mem_handle <handle>
      │   with PYTHONPATH set to include library
      │
      └─ Reads modified data back

┌─────────────┐
│ Your Plugin │  (Python)
│   Script    │
└─────┬───────┘
      │
      ├─ import ciscview
      ├─ @plugin decorator handles:
      │   • CLI argument parsing
      │   • Metadata file reading
      │   • Shared memory attachment
      │   • Data deserialization
      │   • Calling your function
      │   • Data serialization
      │   • Writing back to memory
      │   • Cleanup
      │
      └─ Your run() function:
           • Receives MWData object
           • Modifies it in-place
           • Returns (or raises exception)
```

### The ciscview Library

Bundled inside CiscView and automatically extracted on first run:

- **`ciscview/__init__.py`** - Main API exports
- **`ciscview/plugin_api.py`** - @plugin decorator
- **`ciscview/shm.py`** - Cross-platform shared memory (Win32 + SysV)
- **`ciscview/mwdata.py`** - MWData serialization/deserialization

No installation needed - it's embedded in the executable and extracted to app data.

## Plugin Development

### Basic Structure

Every plugin follows this pattern:

```python
import sys
from ciscview import plugin

@plugin
def run(data):
    """Your processing logic."""
    # Access data fields as attributes
    print(f"Echo time: {data.echo_time}")
    
    # Modify image
    if data.image is not None:
        data.image = process_image(data.image)
    
    # Modify parameters
    data.image_max_value = float(data.image.max())
    
    # Optional: return False to indicate failure
    # Optional: raise exception for errors

if __name__ == '__main__':
    sys.exit(run())
```

If the plugin returns `False` or raises an exception, the decorator converts that to a non-zero exit code. CISCVIEW relies on that exit code to determine whether the plugin succeeded.

### Available Data Fields

The `data` object has these attributes (all use Python naming conventions):

**Scalar parameters (float):**
```python
data.amplitude_90, data.amplitude_180
data.acq_time, data.b1_freq, data.bandwidth
data.dwell_time, data.echo_time
data.fov_phase1, data.fov_phase2, data.fov_read
data.pulse_length, data.ramp_time, data.rep_time
data.rx_gain, data.rx_phase
data.image_min_value, data.image_max_value
data.d_read, data.d_phase1, data.d_phase2
```

**Integer parameters (int):**
```python
data.et_length, data.exp_nr, data.n_dummies
data.n_phase1, data.n_phase2
data.nr_pnts, data.nr_pnts_recon, data.nr_scans
```

**String parameters (str):**
```python
data.plane, data.experiment, data.exp_name
data.filter, data.filter_type
data.accumulate, data.auto_phase
data.over_sampling, data.k_traject
# ... and more (see template)
```

**Image data (numpy array):**
```python
data.image  # Canonical shape: (X, Y, Z, T)
            # X: frequency encoding (readout)
            # Y: phase encoding 1
            # Z: phase encoding 2 / slice
            # T: time/echo points

# Optional helper from plugin metadata:
data._layout == "XYZT"
```

### Example Plugins

**Gaussian Smoothing:**
```python
from ciscview import plugin
from scipy.ndimage import gaussian_filter

@plugin
def run(data):
    data.image = gaussian_filter(data.image, sigma=1.5)
```

**Edge Detection:**
```python
from ciscview import plugin
from scipy.ndimage import sobel
import numpy as np

@plugin
def run(data):
    edges = np.zeros_like(data.image)
    for t in range(data.image.shape[3]):
        for z in range(data.image.shape[2]):
            slice_2d = data.image[:, :, z, t]
            edges[:, :, z, t] = sobel(slice_2d)
    data.image = edges
    data.image_max_value = float(np.max(edges))
```

**ROI Statistics:**
```python
from ciscview import plugin
import numpy as np

@plugin
def run(data):
    if data.image is None:
        return False
    
    # Get center ROI (64x64 pixels)
    nx, ny, _, _ = data.image.shape
    x1, x2 = nx//2 - 32, nx//2 + 32
    y1, y2 = ny//2 - 32, ny//2 + 32
    roi = data.image[x1:x2, y1:y2, :, :]
    
    print(f"ROI mean: {np.mean(roi):.2f}")
    print(f"ROI std:  {np.std(roi):.2f}")
    print(f"ROI max:  {np.max(roi):.2f}")
```

## Dependencies

The `ciscview` helper package is bundled by CISCVIEW, but third-party Python dependencies are not. Plugin authors are expected to create and maintain their own Python environment and point CISCVIEW at that interpreter.

### Required in the selected Python environment
- `numpy` - Used internally by the `ciscview` helper library

### Platform-Specific
- Linux: `sysv_ipc` (install with `pip install sysv_ipc`)
- Windows: No additional dependencies (uses ctypes with Win32 API)

### Optional (for your plugins)
Install any libraries you need:
```bash
pip install scipy scikit-image matplotlib pandas antspyx
```

Optional GUI dependencies for plugin-owned dialogs:
```bash
pip install PyQt5
```

Or use a Python build that already includes `tkinter`.

### Recommended Virtual Environment Setup

```bash
python3 -m venv .venv
source .venv/bin/activate
pip install numpy sysv_ipc
```

Add plugin-specific packages such as `antspyx` or GUI libraries as needed.

## Troubleshooting

### "ModuleNotFoundError: No module named 'ciscview'"

**Cause:** The library wasn't extracted properly.

**Solution:**
1. Check that the app has write permissions to:
   - Windows: `%LOCALAPPDATA%\ciscview\`
   - Linux: `~/.local/share/ciscview/`
2. Look in plugin output for "Python library available at: ..."
3. Verify the files exist in that directory

### "Failed to attach to shared memory"

**Cause:** Platform-specific IPC issue.

**Solution:**
- **Linux:** Install sysv_ipc: `pip install sysv_ipc`
- **Windows:** Check that no antivirus is blocking memory access
- Check plugin output for detailed error messages

### Plugin raises exception

**Cause:** Error in your plugin code.

**Solution:**
- Check the plugin output window for the full traceback
- Add `print()` statements to debug
- Test your processing code standalone first:
  ```python
  # Test without @plugin decorator
  import numpy as np
  from ciscview.mwdata import MWData
  
  # Create test data
  data = MWData()
  data.image = np.random.rand(1, 10, 64, 64)
  
  # Test your logic
  data.image /= 2
  print(data.image.shape)
  ```

## Advanced Topics

### Direct Library Usage (Without @plugin)

If you need more control, you can use the library directly:

```python
import sys
import argparse
from ciscview.shm import create_shared_memory
from ciscview.mwdata import MWData
from ciscview.plugin_api import load_metadata

# Parse arguments
parser = argparse.ArgumentParser()
parser.add_argument('--mem_handle', required=True)
args = parser.parse_args()

# Load metadata
metadata = load_metadata(args.mem_handle)

# Attach to shared memory
shm = create_shared_memory(metadata)
shm.attach()

# Read data
data = MWData.from_buffer(bytes(shm.buf))

# Process
data.image /= 2

# Write back
buffer = data.to_buffer()
shm.buf[:len(buffer)] = buffer

# Cleanup
shm.detach()
```

### Custom Error Handling

```python
@plugin
def run(data):
    try:
        # Your processing
        data.image = risky_operation(data.image)
    except ValueError as e:
        print(f"ERROR: Invalid data - {e}")
        return False  # Signal failure
    except Exception as e:
        print(f"UNEXPECTED ERROR: {e}")
        raise  # Let decorator handle it
```

### Long-Running Operations

```python
@plugin
def run(data):
    total = data.image.shape[0]
    
    for i in range(total):
        # Process slice
        data.image[i] = process_slice(data.image[i])
        
        # Print progress (visible in output window)
        print(f"Progress: {i+1}/{total} ({100*(i+1)//total}%)")
```

## Migration from Old Template

### Old (plugin_template_v2.py):
```python
# 580 lines of boilerplate
import ctypes, struct, platform, json, os, tempfile
# ... Win32SharedMemory class (120 lines)
# ... SysVSharedMemory class (80 lines)  
# ... MWdataSharedMemory class (300 lines)
# ... serialize/deserialize methods
# ... manual attachment, cleanup

def process_data(mwdata):
    # Your code
    pass

if __name__ == '__main__':
    # Manual argument parsing
    # Manual attachment
    # Call process_data
    # Manual cleanup
```

### New (with ciscview library):
```python
from ciscview import plugin

@plugin
def run(data):
    # Your code
    pass
```

**Result:** ~580 lines → ~10 lines. The boilerplate is now bundled and maintained centrally.

## Files

- **Templates:**
  - `plugin_template_simple.py` - Minimal template with examples
  - `divide_by_2_simple.py` - Working example plugin
  
- **Library (auto-extracted):**
  - `python/ciscview/__init__.py`
  - `python/ciscview/plugin_api.py`
  - `python/ciscview/shm.py`
  - `python/ciscview/mwdata.py`

- **Legacy (still functional but verbose):**
  - `plugin_template_v2.py` - Full 580-line standalone template
  - `divide_by_2.py` - Example using old template

## Benefits

✅ **10x less boilerplate** - 580 lines → 10 lines
✅ **Automatic cross-platform** - Same code on Windows and Linux  
✅ **Zero Qt dependency** - Pure Python, works with any interpreter
✅ **Centralized maintenance** - Library updates benefit all plugins
✅ **Better error messages** - Decorator provides helpful logging
✅ **Easier testing** - Less code = fewer bugs
✅ **Cleaner plugins** - Focus on algorithm, not infrastructure

## Support

For questions or issues:
1. Check the plugin output window for detailed error messages
2. Review this README and template examples
3. Test with the simple `divide_by_2_simple.py` example first
4. Check that all required dependencies are installed
