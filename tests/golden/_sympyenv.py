"""Shared helper: import the frozen SymPy checkout that lives at the repo root.

The C++ library never depends on Python; these scripts only freeze expectations
against the exact upstream commit this fork tracks.
"""
from __future__ import annotations

import sys
from pathlib import Path

sys.dont_write_bytecode = True  # keep __pycache__ out of the checkout

ROOT = Path(__file__).resolve().parents[2]


def ensure_version_stub():
    """Make a shallow checkout importable; returns the file to remove later."""
    version_file = ROOT / "sympy" / "_version.py"
    if version_file.exists():
        return None
    version_file.write_text(
        "__commit_id__ = None\n"
        "__version__ = '1.15.dev0+g0e98924aa6.uninstalled'\n",
        encoding="utf-8",
    )
    return version_file


def import_sympy(stub):
    """Import sympy and drop the temporary version stub again."""
    if str(ROOT) not in sys.path:
        sys.path.insert(0, str(ROOT))
    try:
        import sympy  # noqa: F401

        return sympy
    finally:
        if stub is not None and stub.exists():
            stub.unlink()
