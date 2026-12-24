#!/usr/bin/env python3
"""Ownership checks for the shared AmiTelnet network runtime."""
from pathlib import Path

source = Path(__file__).resolve().parents[1].joinpath("main.c").read_text()
assert "an_open(&client.network)" in source
assert "an_connect_start(&client.network" in source
assert "an_read(&client.network" in source
assert "an_write(&client->network" in source
assert "an_close(&client.network)" in source
assert "OpenLibrary((CONST_STRPTR)\"bsdsocket.library\"" not in source
assert "Delay(1)" not in source
print("AmiTelnet shared-network ownership tests passed.")
