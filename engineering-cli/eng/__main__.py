"""Allow ``python3 -m eng`` (useful before the package is installed)."""
import sys

from eng.cli import main

if __name__ == "__main__":
    sys.exit(main())
