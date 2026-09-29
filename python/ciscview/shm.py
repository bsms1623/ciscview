"""
Cross-platform shared memory access for CiscView.

Handles both Windows (Win32 API) and Linux (SysV IPC) transparently.
"""

import ctypes
from ctypes import wintypes
import platform
import os
import logging

logger = logging.getLogger(__name__)


class Win32SharedMemory:
    """Windows shared memory using native Win32 API."""
    
    def __init__(self, mapping_name: str, size: int):
        self.mapping_name = mapping_name
        self.size = size
        self.buf = None
        self.hMapFile = None
        self.mutex_handle = None
        self._pBuf = None
        self._kernel32 = None

    def _ensure_win32_api(self):
        if self._kernel32:
            return

        kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)

        kernel32.OpenMutexW.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.LPCWSTR]
        kernel32.OpenMutexW.restype = wintypes.HANDLE

        kernel32.OpenFileMappingW.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.LPCWSTR]
        kernel32.OpenFileMappingW.restype = wintypes.HANDLE

        kernel32.MapViewOfFile.argtypes = [
            wintypes.HANDLE,
            wintypes.DWORD,
            wintypes.DWORD,
            wintypes.DWORD,
            ctypes.c_size_t,
        ]
        kernel32.MapViewOfFile.restype = wintypes.LPVOID

        kernel32.UnmapViewOfFile.argtypes = [wintypes.LPCVOID]
        kernel32.UnmapViewOfFile.restype = wintypes.BOOL

        kernel32.CloseHandle.argtypes = [wintypes.HANDLE]
        kernel32.CloseHandle.restype = wintypes.BOOL

        kernel32.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
        kernel32.WaitForSingleObject.restype = wintypes.DWORD

        kernel32.ReleaseMutex.argtypes = [wintypes.HANDLE]
        kernel32.ReleaseMutex.restype = wintypes.BOOL

        self._kernel32 = kernel32
        
    def attach(self) -> bool:
        """Attach to the Win32 named memory segment."""
        try:
            self._ensure_win32_api()
            kernel32 = self._kernel32
            
            # Open the mutex for synchronization
            mutex_name = f"{self.mapping_name}_mutex"
            self.mutex_handle = kernel32.OpenMutexW(0x00100000, False, mutex_name)  # SYNCHRONIZE
            if not self.mutex_handle:
                logger.error(f"Failed to open mutex: {mutex_name}")
                return False
            
            # Open the file mapping
            self.hMapFile = kernel32.OpenFileMappingW(
                0x0006,  # FILE_MAP_READ | FILE_MAP_WRITE
                False,
                self.mapping_name
            )
            
            if not self.hMapFile or self.hMapFile == -1:
                logger.error(f"Failed to open file mapping: {self.mapping_name}")
                return False
            
            # Map view of file
            self._pBuf = kernel32.MapViewOfFile(
                self.hMapFile,
                0x0006,  # FILE_MAP_READ | FILE_MAP_WRITE
                0, 0, self.size
            )
            
            if not self._pBuf:
                logger.error(f"Failed to map view of file")
                kernel32.CloseHandle(self.hMapFile)
                return False
            
            # Create a ctypes array for the buffer
            buf_addr = ctypes.c_void_p(self._pBuf).value
            if not buf_addr:
                logger.error("Failed to get mapped buffer address")
                kernel32.CloseHandle(self.hMapFile)
                return False

            self.buf = (ctypes.c_char * self.size).from_address(buf_addr)
            logger.info(f"Attached to Win32 shared memory: {self.mapping_name}, size={self.size} bytes")
            return True
            
        except Exception as e:
            logger.error(f"Error attaching to shared memory: {e}")
            return False
    
    def lock(self) -> bool:
        """Lock the mutex."""
        if not self.mutex_handle:
            return False
        self._ensure_win32_api()
        kernel32 = self._kernel32
        result = kernel32.WaitForSingleObject(self.mutex_handle, 0xFFFFFFFF)  # INFINITE
        return result == 0  # WAIT_OBJECT_0
    
    def unlock(self) -> bool:
        """Unlock the mutex."""
        if not self.mutex_handle:
            return False
        self._ensure_win32_api()
        kernel32 = self._kernel32
        return kernel32.ReleaseMutex(self.mutex_handle) != 0
    
    def detach(self):
        """Detach from the Win32 named memory segment."""
        try:
            self._ensure_win32_api()
            kernel32 = self._kernel32
            if self._pBuf:
                kernel32.UnmapViewOfFile(self._pBuf)
                self._pBuf = None
            if self.hMapFile:
                kernel32.CloseHandle(self.hMapFile)
                self.hMapFile = None
            if self.mutex_handle:
                kernel32.CloseHandle(self.mutex_handle)
                self.mutex_handle = None
            self.buf = None
            logger.info(f"Detached from Win32 named memory: {self.mapping_name}")
        except Exception as e:
            logger.warning(f"Error detaching from Win32 memory: {e}")


class SysVSharedMemory:
    """Linux shared memory using SysV IPC."""
    
    def __init__(self, size: int):
        self.size = size
        self.key = self._find_key_by_size(size)
        self.shm = None
        self.buf = None
        
    def _find_key_by_size(self, target_size: int) -> int:
        """Find a SysV shared memory segment with the target size."""
        try:
            if not os.path.exists('/proc/sysvipc/shm'):
                logger.error("/proc/sysvipc/shm not available")
                return -1
            
            with open('/proc/sysvipc/shm', 'r') as f:
                lines = f.readlines()
                for line in lines[1:]:  # Skip header
                    parts = line.strip().split()
                    if len(parts) < 4:
                        continue
                    
                    try:
                        key = int(parts[0])
                        size = int(parts[3])
                        
                        if size == target_size:
                            logger.info(f"Found matching segment: key={key}, size={size}")
                            return key
                    except (ValueError, IndexError):
                        continue
            
            logger.warning(f"No segment found with size {target_size}")
            return -1
        except Exception as e:
            logger.error(f"Error reading /proc/sysvipc/shm: {e}")
            return -1
    
    def attach(self) -> bool:
        """Attach to the SysV shared memory segment."""
        if self.key <= 0:
            logger.error(f"Invalid SysV key: {self.key}")
            return False
        
        try:
            import sysv_ipc
            self.shm = sysv_ipc.SharedMemory(key=self.key, flags=0)
            buffer_type = ctypes.c_char * self.shm.size
            self.buf = buffer_type.from_address(self.shm.address)
            logger.info(f"Attached to SysV shared memory: key={self.key}, size={self.shm.size} bytes")
            return True
        except Exception as e:
            logger.error(f"Error attaching to shared memory: {e}")
            return False
    
    def lock(self) -> bool:
        """Lock (no-op on Linux, Qt handles semaphores)."""
        return True
    
    def unlock(self) -> bool:
        """Unlock (no-op on Linux)."""
        return True
    
    def detach(self):
        """Detach from the shared memory segment."""
        self.buf = None
        self.shm = None
        logger.info(f"Detached from SysV shared memory: key={self.key}")


def create_shared_memory(metadata: dict):
    """
    Create the appropriate shared memory accessor based on platform.
    
    Args:
        metadata: Dictionary containing platform-specific connection info
        
    Returns:
        A shared memory accessor object (Win32SharedMemory or SysVSharedMemory)
    """
    size = metadata.get('size', 0)
    
    if platform.system() == 'Windows':
        mapping_name = metadata.get('mapping_name')
        if not mapping_name:
            raise ValueError("Windows requires 'mapping_name' in metadata")
        return Win32SharedMemory(mapping_name, size)
    
    elif platform.system() == 'Linux':
        return SysVSharedMemory(size)
    
    else:
        raise NotImplementedError(f"Platform {platform.system()} is not supported")
