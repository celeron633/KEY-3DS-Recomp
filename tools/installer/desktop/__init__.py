"""Platform-specific desktop integration for setup."""
import sys

if sys.platform == "win32":
    from .windows import shell
else:
    from .linux import shell
