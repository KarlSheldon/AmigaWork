"""AmigaOS smoke tests; run: python PROGDIR:smoke_test.py"""
import binascii
import cmath
import decimal
import fcntl
import hashlib
import locale
import math
import os
import pickle
import platform
import shutil
import socket
import sys
import xml.parsers.expat

print("Python:", sys.version)
print("Platform:", sys.platform, platform.machine())
print("Prefix:", sys.prefix)
print("Byte order:", sys.byteorder)

assert 2**100 == 1267650600228229401496703205376
assert 7 // 2 == 3 and 7 % 2 == 1
assert math.isclose(math.sqrt(2.0) ** 2, 2.0, rel_tol=1e-14)
assert math.isclose(math.sin(math.pi / 6.0), 0.5, rel_tol=1e-14)
assert math.isinf(float("inf")) and math.isnan(float("nan"))
assert cmath.isclose(cmath.exp(1j * math.pi), -1 + 0j, abs_tol=1e-12)
print("Arithmetic and hardware-FPU math: OK")

text = "Amiga sm\u00f6rg\u00e5s \u03a9"
assert text.encode("utf-8").decode("utf-8") == text
assert text.upper().lower() == text.lower()
assert locale.nl_langinfo(locale.CODESET) == "ISO-8859-1"
print("Unicode and locale support: OK")

assert decimal.Decimal("1.1") + decimal.Decimal("2.2") == decimal.Decimal("3.3")
value = {"amiga": [68040, "FPU", text], "answer": 42}
assert pickle.loads(pickle.dumps(value, protocol=4)) == value
assert binascii.crc32(b"Amiga") == 0x3DF2F53B
assert hashlib.md5(b"abc").hexdigest() == "900150983cd24fb0d6963f7d28e17f72"
assert hashlib.sha1(b"abc").hexdigest() == "a9993e364706816aba3e25717850c26c9cd0d89d"
assert hashlib.sha256(b"abc").hexdigest() == (
    "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
)
assert len(hashlib.sha3_256(b"Amiga").digest()) == 32
assert len(hashlib.blake2b(b"Amiga").digest()) == 64
print("Decimal, pickle, binascii and built-in hashes: OK")

seen = []
parser = xml.parsers.expat.ParserCreate()
parser.StartElementHandler = lambda name, attrs: seen.append((name, attrs))
parser.Parse(b'<amiga cpu="68040"><fpu/></amiga>', True)
assert seen == [("amiga", {"cpu": "68040"}), ("fpu", {})]
assert socket.AF_INET == 2
print("Expat and socket module imports: OK")

root = "PROGDIR:python-smoke-tmp"
if os.path.exists(root):
    shutil.rmtree(root)
os.mkdir(root)
try:
    path = os.path.join(root, "data.txt")
    assert os.path.isabs("PROGDIR:smoke_test.py")
    with open(path, "w", encoding="utf-8") as stream:
        stream.write(text + "\n")
    with open(path, "r", encoding="utf-8") as stream:
        assert stream.read() == text + "\n"
    assert os.path.isfile(path) and os.path.getsize(path) > 0
    assert "data.txt" in os.listdir(root)
    os.rename(path, path + ".renamed")
    fd = os.open(path + ".renamed", os.O_RDWR)
    try:
        try:
            fcntl.lockf(fd, fcntl.LOCK_EX)
        except NotImplementedError:
            pass
        else:
            raise AssertionError("ixemul record locking should report NotImplementedError")
    finally:
        os.close(fd)
    print("Amiga paths, file I/O and safe lockf failure: OK")
finally:
    shutil.rmtree(root)

print("ALL AMIGA SMOKE TESTS PASSED")
