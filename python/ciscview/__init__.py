"""
CiscView Python Plugin Library
===============================

A clean, simple API for writing CiscView plugins.

Example usage:

    from ciscview import plugin
    
    @plugin
    def run(data):
        # Divide all pixel values by 2
        data.image /= 2
        
        # Modify parameters
        data.echo_time += 10
        data.image_max_value = 100

The decorator handles all the shared memory, serialization, and cleanup.
"""

from .plugin_api import plugin

__version__ = "1.0.0"
__all__ = ["plugin"]
