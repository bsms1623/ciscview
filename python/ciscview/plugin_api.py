"""
Plugin API - Clean decorator for CiscView plugins.

This module provides the @plugin decorator that handles all the boilerplate:
- Command-line argument parsing
- Metadata loading
- Shared memory attachment
- Data deserialization
- Calling user code
- Data serialization
- Cleanup

Plugin authors only need to write the processing logic.
"""

import sys
import argparse
import json
import os
import logging
import tempfile
import traceback
from functools import wraps

from .shm import create_shared_memory
from .mwdata import MWData

# Setup logging
logging.basicConfig(level=logging.INFO, format='%(levelname)s: %(message)s')
logger = logging.getLogger(__name__)


def load_metadata(memory_handle: str) -> dict:
    """Load metadata from the file written by C++."""
    try:
        temp_dir = tempfile.gettempdir()
        metadata_path = os.path.join(temp_dir, f".ciscview_plugin_{memory_handle}.json")
        
        if os.path.exists(metadata_path):
            with open(metadata_path, 'r') as f:
                metadata = json.load(f)
                logger.info(f"Loaded metadata from: {metadata_path}")
                return metadata
        else:
            logger.error(f"Metadata file not found: {metadata_path}")
            return {}
    except Exception as e:
        logger.error(f"Failed to load metadata: {e}")
        return {}


def plugin(func):
    """
    Decorator that wraps a plugin function with all the necessary boilerplate.
    
    Usage:
        @plugin
        def run(data):
            # Your plugin code here
            data.image /= 2
            data.echo_time = 50
    
    The decorated function receives a MWData object with all fields accessible
    as attributes. After the function returns, the modified data is automatically
    written back to shared memory.
    
    The function should:
    - Take exactly one argument: the MWData object
    - Modify the data object in-place
    - Return nothing (or return True/False to indicate success/failure)
    """
    
    @wraps(func)
    def wrapper():
        """Main entry point that handles all the plugin infrastructure."""
        
        # Parse command-line arguments
        parser = argparse.ArgumentParser(
            description=f'CiscView Plugin: {func.__name__}',
            formatter_class=argparse.RawDescriptionHelpFormatter
        )
        parser.add_argument('--mem_handle', required=True,
                          help='Shared memory handle name from C++ application')
        
        try:
            args = parser.parse_args()
        except SystemExit:
            logger.error("Failed to parse command-line arguments")
            return 1
        
        memory_handle = args.mem_handle
        logger.info(f"Plugin started: {func.__name__}")
        logger.info(f"Memory handle: {memory_handle}")
        
        # Load metadata
        metadata = load_metadata(memory_handle)
        if not metadata:
            logger.error("Failed to load metadata")
            return 1
        
        # Create shared memory accessor
        try:
            shm = create_shared_memory(metadata)
        except Exception as e:
            logger.error(f"Failed to create shared memory accessor: {e}")
            return 1
        
        # Attach to shared memory
        if not shm.attach():
            logger.error("Failed to attach to shared memory")
            return 1
        
        try:
            # Read data from shared memory
            logger.info(f"Reading data from shared memory ({shm.size} bytes)...")
            buffer = bytes(shm.buf)
            
            try:
                data = MWData.from_buffer(buffer)
            except Exception as e:
                logger.error(f"Failed to deserialize data: {e}")
                logger.error(traceback.format_exc())
                return 1

            # Expose canonical image layout metadata to plugins.
            data._layout = metadata.get('layout', 'XYZT')
            
            logger.info("Data deserialized successfully")
            logger.info(f"Image shape: {data.image.shape if data.image is not None else 'None'}")
            logger.info(f"K-space shape: {data.kspace.shape if data.kspace is not None else 'None'}")
            
            # Call the user's plugin function
            logger.info(f"Calling plugin function: {func.__name__}")
            try:
                result = func(data)
                
                # If the function returns False, treat as failure
                if result is False:
                    logger.error("Plugin function returned False")
                    return 1
            
            except Exception as e:
                logger.error(f"Plugin function raised an exception: {e}")
                logger.error(traceback.format_exc())
                return 1
            
            logger.info("Plugin function completed successfully")
            
            # Serialize modified data
            try:
                buffer = data.to_buffer()
            except Exception as e:
                logger.error(f"Failed to serialize modified data: {e}")
                logger.error(traceback.format_exc())
                return 1
            
            # Write back to shared memory
            if len(buffer) > shm.size:
                logger.error(f"Serialized data too large: {len(buffer)} > {shm.size}")
                return 1
            
            logger.info(f"Writing {len(buffer)} bytes back to shared memory...")
            shm.buf[:len(buffer)] = buffer
            logger.info("Data written successfully")
            
            logger.info("Plugin execution completed successfully")
            return 0
        
        finally:
            # Cleanup
            shm.detach()
    
    # Return a callable that runs the wrapper
    # This allows the plugin to be executed when the module is run
    return wrapper


def main(plugin_func):
    """
    Run a plugin function as the main entry point.
    
    This is called automatically when you use @plugin decorator.
    """
    result = plugin_func()
    sys.exit(result if result is not None else 0)
