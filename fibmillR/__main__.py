"""
Entry point for running fibmillR as a module: python -m fibmillR
"""
from .cli import main
import sys

if __name__ == "__main__":
    sys.exit(main())
