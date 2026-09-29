"""
MWdata structure serialization/deserialization.

Handles Qt's QDataStream binary format transparently.
"""

import struct
import io
import numpy as np
import logging

logger = logging.getLogger(__name__)

# Constants
MAGIC_NUMBER = 0xDEADBEEF
VERSION = 1
IMAGE_LAYOUT = "XYZT"


class MWData:
    """
    Pythonic wrapper around the MWdata structure.
    
    Provides clean attribute access to all fields:
    - Scalar parameters (amplitude90, echo_time, etc.)
    - Integer parameters (nr_pnts, n_phase1, etc.)
    - String parameters (experiment, plane, etc.)
    - 4D image array (image)
    
    All field names are converted from camelCase to snake_case for Python conventions.
    """
    
    # Field name mappings: Python (snake_case) -> C++ (camelCase)
    _SCALAR_FIELDS = [
        ('amplitude_90', 'amplitude90'),
        ('amplitude_180', 'amplitude180'),
        ('acq_time', 'acqTime'),
        ('b1_freq', 'b1Freq'),
        ('bandwidth', 'bandwidth'),
        ('dwell_time', 'dwellTime'),
        ('echo_time', 'echoTime'),
        ('fov_phase1', 'fovPhase1'),
        ('fov_phase2', 'fovPhase2'),
        ('fov_read', 'fovRead'),
        ('hf_factor', 'hfFactor'),
        ('pulse_length', 'pulseLength'),
        ('ramp_time', 'rampTime'),
        ('rep_time', 'repTime'),
        ('rx_gain', 'rxGain'),
        ('rx_phase', 'rxPhase'),
        ('image_min_value', 'imageMinValue'),
        ('image_max_value', 'imageMaxValue'),
        ('d_read', 'dRead'),
        ('d_phase1', 'dPhase1'),
        ('d_phase2', 'dPhase2'),
    ]
    
    _INTEGER_FIELDS = [
        ('et_length', 'etLength'),
        ('exp_nr', 'expNr'),
        ('n_dummies', 'nDummies'),
        ('n_phase1', 'nPhase1'),
        ('n_phase2', 'nPhase2'),
        ('nr_pnts', 'nrPnts'),
        ('nr_pnts_recon', 'nrPntsRecon'),
        ('nr_scans', 'nrScans'),
        ('t_dim', 'tDim'),
        ('over_sampling_factor', 'overSamplingFactor'),
        # Wrap/shift state for each PE dimension (added to shared memory)
        ('dim0shift', 'dim0shift'),
        ('dim1shift', 'dim1shift'),
        ('dim2shift', 'dim2shift'),
    ]
    
    _STRING_FIELDS = [
        ('accumulate', 'accumulate'),
        ('auto_phase', 'autoPhase'),
        ('circ_window', 'circWindow'),
        ('data_directory', 'dataDirectory'),
        ('experiment', 'experiment'),
        ('exp_name', 'expName'),
        ('filter', 'filter'),
        ('filter_type', 'filterType'),
        ('flat_filter', 'flatFilter'),
        ('half_fourier', 'halfFourier'),
        ('inc_exp_nr', 'incExpNr'),
        ('k_traject', 'kTraject'),
        ('over_sampling', 'overSampling'),
        ('plane', 'plane'),
        ('read_180_amp', 'read180Amp'),
        ('save_data', 'saveData'),
        ('time_mag', 'timeMag'),
        ('use_phase_cycle', 'usePhaseCycle'),
        ('window_size', 'windowSize'),
    ]
    
    def __init__(self):
        """Initialize with default values."""
        self._data = {}
        
        # Initialize all fields
        for py_name, _ in self._SCALAR_FIELDS:
            self._data[py_name] = 0.0
        
        for py_name, _ in self._INTEGER_FIELDS:
            self._data[py_name] = 0
        
        for py_name, _ in self._STRING_FIELDS:
            self._data[py_name] = ""
        
        self._data['image'] = None
        self._data['kspace'] = None
    
    def __getattr__(self, name):
        """Allow attribute-style access: data.echo_time"""
        if name.startswith('_'):
            return object.__getattribute__(self, name)
        if name in self._data:
            return self._data[name]
        raise AttributeError(f"MWData has no attribute '{name}'")
    
    def __setattr__(self, name, value):
        """Allow attribute-style setting: data.echo_time = 50"""
        if name.startswith('_'):
            object.__setattr__(self, name, value)
        else:
            if name in ('image', 'kspace') or any(py == name for py, _ in 
                                      self._SCALAR_FIELDS + self._INTEGER_FIELDS + self._STRING_FIELDS):
                self._data[name] = value
            else:
                raise AttributeError(f"MWData has no attribute '{name}'")
    
    def __repr__(self):
        """String representation."""
        return f"MWData(plane={self.plane!r}, image_shape={self.image.shape if self.image is not None else None})"
    
    @classmethod
    def from_buffer(cls, buffer: bytes):
        """
        Deserialize MWdata from binary buffer.
        
        Args:
            buffer: Raw bytes from shared memory
            
        Returns:
            MWData object with all fields populated
        """
        data = cls()
        stream = io.BytesIO(buffer)
        
        def read_bytes(n):
            chunk = stream.read(n)
            if len(chunk) < n:
                raise ValueError(f"Not enough data: expected {n}, got {len(chunk)}")
            return chunk
        
        def read_struct(fmt):
            size = struct.calcsize(fmt)
            return struct.unpack(fmt, read_bytes(size))[0]

        def read_qstring():
            """
            Read a QString serialized by QDataStream.

            Format:
            - quint32 0xFFFFFFFF => null string
            - quint32 0          => empty string
            - otherwise byte length of UTF-16 data, followed by bytes
            """
            byte_len = read_struct('<I')
            if byte_len == 0xFFFFFFFF:
                return ""
            if byte_len == 0:
                return ""

            raw = read_bytes(byte_len)
            try:
                return raw.decode('utf-16le')
            except UnicodeDecodeError:
                logger.warning("Failed UTF-16LE decode for QString; falling back to UTF-8")
                return raw.decode('utf-8', errors='replace')
        
        # Read header
        magic = read_struct('<I')
        version = read_struct('<I')
        data_size = read_struct('<I')
        
        if magic != MAGIC_NUMBER:
            raise ValueError(f"Invalid magic number: {hex(magic)}")
        
        if version != VERSION:
            raise ValueError(f"Unsupported version: {version}")
        
        # Read scalar doubles (21 values)
        for py_name, _ in cls._SCALAR_FIELDS:
            data._data[py_name] = read_struct('<d')
        
        # Read integers (10 values)
        for py_name, _ in cls._INTEGER_FIELDS:
            data._data[py_name] = read_struct('<i')
        
        # Read QString fields (19 of them)
        for py_name, _ in cls._STRING_FIELDS:
            data._data[py_name] = read_qstring()
        
        # Read 4D image dimensions from wire format.
        # Canonical Python layout is always (X, Y, Z, T).
        dimX = read_struct('<I')
        dimY = read_struct('<I')
        dimZ = read_struct('<I')
        dimT = read_struct('<I')
        
        # Read image data
        image_size_bytes = read_struct('<I')
        
        # QDataStream may encode null QByteArray as 0xFFFFFFFF.
        if image_size_bytes == 0xFFFFFFFF:
            data._data['image'] = None
        elif image_size_bytes > 0:
            image_data = read_bytes(image_size_bytes)
            num_elements = dimT * dimZ * dimY * dimX
            if image_size_bytes == num_elements * 8:  # 8 bytes per double
                data._data['image'] = np.frombuffer(
                    image_data,
                    dtype=np.float64,
                ).reshape((dimX, dimY, dimZ, dimT)).copy()
            else:
                logger.warning(f"Image data size mismatch: expected {num_elements * 8}, got {image_size_bytes}")
                data._data['image'] = None
        else:
            data._data['image'] = None
        
        # Read 4D k-space dimensions (complex data)
        # Graceful: if not enough bytes remain, old C++ build without k-space support.
        try:
            kspace_dimX = read_struct('<I')
            kspace_dimY = read_struct('<I')
            kspace_dimZ = read_struct('<I')
            kspace_dimT = read_struct('<I')
            
            # Read k-space data
            kspace_size_bytes = read_struct('<I')
        except ValueError:
            logger.info("No k-space data in buffer (old C++ build or NIfTI source)")
            data._data['kspace'] = None
            logger.info(f"Deserialized MWData: {data}")
            return data
        
        if kspace_size_bytes == 0xFFFFFFFF:
            data._data['kspace'] = None
        elif kspace_size_bytes > 0:
            try:
                kspace_raw = read_bytes(kspace_size_bytes)
            except ValueError:
                logger.warning("K-space size field present but not enough bytes; skipping k-space")
                data._data['kspace'] = None
                logger.info(f"Deserialized MWData: {data}")
                return data
            num_elements = kspace_dimT * kspace_dimZ * kspace_dimY * kspace_dimX
            if kspace_size_bytes == num_elements * 16:  # 16 bytes per complex<double>
                data._data['kspace'] = np.frombuffer(
                    kspace_raw,
                    dtype=np.complex128,
                ).reshape((kspace_dimX, kspace_dimY, kspace_dimZ, kspace_dimT)).copy()
            else:
                logger.warning(f"K-space data size mismatch: expected {num_elements * 16}, got {kspace_size_bytes}")
                data._data['kspace'] = None
        else:
            data._data['kspace'] = None
        
        logger.info(f"Deserialized MWData: {data}")
        return data

    def _canonicalize_image_for_wire(self, img_data: np.ndarray):
        """
        Normalize image data to canonical (X, Y, Z, T) before serialization.

        Accepts legacy plugin layouts for compatibility and converts them when
        dimensions match acquisition metadata. Also handles oversampled data
        (when nr_pnts > nr_pnts_recon and oversampling='yes').
        """
        if img_data.ndim == 3:
            return img_data[..., np.newaxis]

        if img_data.ndim != 4:
            raise ValueError(f"Unsupported image ndim={img_data.ndim}; expected 3D or 4D")

        expected_x = int(self._data.get('nr_pnts_recon', 0)) or int(self._data.get('nr_pnts', 0))
        expected_y = int(self._data.get('n_phase1', 0))
        expected_z = int(self._data.get('n_phase2', 0))

        # Canonical layout already: (X, Y, Z, T)
        if img_data.shape[0:3] == (expected_x, expected_y, expected_z):
            return img_data

        # Oversampled canonical layout: when oversampling='yes', X may be doubled
        oversampling = str(self._data.get('over_sampling', self._data.get('oversampling', ''))).lower()
        nr_pnts = int(self._data.get('nr_pnts', 0))
        if oversampling == 'yes' and nr_pnts > 0 and img_data.shape[0:3] == (nr_pnts, expected_y, expected_z):
            logger.info(f"Accepting oversampled image with X dimension {nr_pnts} (expected_x={expected_x})")
            return img_data

        # Legacy layout used by older examples/docs: (T, Z, Y, X)
        if img_data.shape[1:] == (expected_z, expected_y, expected_x):
            logger.warning("Converting legacy image layout (T,Z,Y,X) to canonical (X,Y,Z,T)")
            return img_data.transpose(3, 2, 1, 0)

        # If metadata is unavailable/zero, preserve shape as-is.
        if expected_x == 0 and expected_y == 0 and expected_z == 0:
            return img_data

        raise ValueError(
            f"Unsupported 4D image shape {img_data.shape}. Expected canonical (X,Y,Z,T) with "
            f"XYZ=({expected_x},{expected_y},{expected_z}) or legacy (T,Z,Y,X)."
        )
    
    def to_buffer(self) -> bytes:
        """
        Serialize MWdata to binary buffer.
        
        Returns:
            Binary buffer ready to write to shared memory
        """
        buffer = io.BytesIO()
        
        # Write header
        buffer.write(struct.pack('<I', MAGIC_NUMBER))
        buffer.write(struct.pack('<I', VERSION))
        
        # Placeholder for data size
        data_size_offset = buffer.tell()
        buffer.write(struct.pack('<I', 0))
        
        # Write scalar doubles (21 values)
        for py_name, _ in self._SCALAR_FIELDS:
            buffer.write(struct.pack('<d', self._data[py_name]))
        
        # Write integers (8 values)
        for py_name, _ in self._INTEGER_FIELDS:
            buffer.write(struct.pack('<i', self._data[py_name]))
        
        # Write QString fields (17 of them)
        def write_qstring(value):
            """
            Write a QString in QDataStream-compatible format.
            """
            if value is None:
                buffer.write(struct.pack('<I', 0xFFFFFFFF))
                return

            if not isinstance(value, str):
                value = str(value)

            if value == "":
                buffer.write(struct.pack('<I', 0))
                return

            raw = value.encode('utf-16le')
            buffer.write(struct.pack('<I', len(raw)))
            buffer.write(raw)

        for py_name, _ in self._STRING_FIELDS:
            write_qstring(self._data[py_name])
        
        # Write 4D image data
        img_data = self._data['image']
        if img_data is not None and isinstance(img_data, np.ndarray):
            original_shape = img_data.shape
            try:
                img_data = self._canonicalize_image_for_wire(img_data)
            except ValueError as e:
                logger.warning(f"{e}; treating as no image")
                img_data = None

            if img_data is not None:
                dimX, dimY, dimZ, dimT = img_data.shape
            else:
                logger.warning(f"Unexpected image shape: {original_shape}, treating as no image")
                dimT = dimZ = dimY = dimX = 0
            
            # Wire format dimensions are serialized as (X, Y, Z, T).
            buffer.write(struct.pack('<4I', dimX, dimY, dimZ, dimT))
            
            if img_data is not None:
                img_bytes = img_data.astype(np.float64).tobytes()
                buffer.write(struct.pack('<I', len(img_bytes)))
                buffer.write(img_bytes)
            else:
                buffer.write(struct.pack('<I', 0))
        else:
            # No image data
            buffer.write(struct.pack('<4I', 0, 0, 0, 0))
            buffer.write(struct.pack('<I', 0))
        
        # Write 4D k-space data (complex)
        kspace_data = self._data['kspace']
        if kspace_data is not None and isinstance(kspace_data, np.ndarray):
            if kspace_data.ndim == 4:
                dimX, dimY, dimZ, dimT = kspace_data.shape
            else:
                logger.warning(f"Unexpected k-space shape: {kspace_data.shape}, treating as no k-space")
                dimT = dimZ = dimY = dimX = 0
                kspace_data = None
            
            # Wire format dimensions are serialized as (X, Y, Z, T).
            buffer.write(struct.pack('<4I', dimX, dimY, dimZ, dimT))
            
            if kspace_data is not None:
                kspace_bytes = kspace_data.astype(np.complex128).tobytes()
                buffer.write(struct.pack('<I', len(kspace_bytes)))
                buffer.write(kspace_bytes)
            else:
                buffer.write(struct.pack('<I', 0))
        else:
            # No k-space data
            buffer.write(struct.pack('<4I', 0, 0, 0, 0))
            buffer.write(struct.pack('<I', 0))
        
        # Update data size field
        final_size = buffer.tell()
        data_size = final_size - data_size_offset - 4
        
        buffer.seek(data_size_offset)
        buffer.write(struct.pack('<I', data_size))
        
        result = buffer.getvalue()
        logger.info(f"Serialized {len(result)} bytes of MWData")
        return result
