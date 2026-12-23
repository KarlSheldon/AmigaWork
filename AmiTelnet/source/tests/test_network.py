import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

if len(sys.argv) != 4:
    raise SystemExit("usage: test_network.py VOLAMOS AMITELNET RUN_REDIRECTED")
volamos, program, runner = sys.argv[1:]
IAC, WILL, DO, SB, SE = 255, 251, 253, 250, 240
ECHO, SGA, TTYPE, NAWS = 1, 3, 24, 31
listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
listener.bind(("127.0.0.1", 0))
listener.listen(1)
listener.settimeout(15)
port = listener.getsockname()[1]
received = bytearray()
errors = []
expected = [
    bytes([IAC, DO, ECHO]),
    bytes([IAC, DO, SGA]),
    bytes([IAC, WILL, TTYPE]),
    bytes([IAC, WILL, NAWS]),
    bytes([IAC, SB, NAWS, 0, 80, 0, 24, IAC, SE]),
    bytes([IAC, SB, TTYPE, 0]) + b"ANSI" + bytes([IAC, SE]),
]

def server():
    try:
        connection, _ = listener.accept()
        with connection:
            connection.settimeout(15)
            negotiation = bytes([
                IAC, WILL, ECHO, IAC, WILL, SGA, IAC, DO, TTYPE, IAC, DO, NAWS,
                IAC, SB, TTYPE, 1, IAC, SE,
            ])
            for byte in negotiation:
                connection.sendall(bytes([byte]))
            connection.sendall(b"WELCOME-AMITELNET\r\n")
            deadline = time.monotonic() + 15
            while ((b"PING\r\n" not in received or
                    not all(message in received for message in expected)) and
                   time.monotonic() < deadline):
                chunk = connection.recv(4096)
                if not chunk:
                    break
                received.extend(chunk)
            assert b"PING\r\n" in received, bytes(received)
            connection.sendall(b"PONG-AMITELNET\r\n")
            time.sleep(0.25)
    except Exception as error:
        errors.append(error)
    finally:
        listener.close()

thread = threading.Thread(target=server, daemon=True)
thread.start()
with tempfile.TemporaryDirectory(prefix="amitelnet-test-") as directory:
    volume = Path(directory).resolve()
    shutil.copy2(program, volume / "AmiTelnet.exe")
    (volume / "amitelnet-input.txt").write_bytes(b"PING\n")
    result = subprocess.run(
        [volamos, "--cpu", "68040", "--sanitize", "--net=loopback",
         "-V", f"TEST:{volume}", runner,
         f"TEST:AmiTelnet.exe -p {port} localhost"],
        text=True, capture_output=True, timeout=25)
    thread.join(timeout=20)
    output_file = volume / "amitelnet-output.txt"
    output = output_file.read_text() if output_file.exists() else ""
    output += result.stdout + result.stderr
assert not errors, (errors, result.returncode, output, bytes(received))
assert result.returncode == 0, (result.returncode, output)
assert "WELCOME-AMITELNET" in output, output
assert "PONG-AMITELNET" in output, output
for message in expected:
    assert message in received, (message, bytes(received))
print("AmiTelnet loopback TCP, negotiation, NAWS, TTYPE, input, and receive tests passed.")
