#!/usr/bin/env python3
"""Build the ETHER 1.8 firmware from the included generated headers."""
import os
from pathlib import Path
import sys

root = Path(__file__).resolve().parent
sys.path.insert(0, str(root / "tools"))
import build

os.environ["NVOICE"] = "14"
os.environ["FELUCCA_LOGO_TEXT"] = "1"
build.PRODUCT = "FM-1_911"
build.VERSION = "ETHER 1.8"
build.generate = lambda: None
build.main()
