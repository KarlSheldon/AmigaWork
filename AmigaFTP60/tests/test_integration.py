#!/usr/bin/env python3
"""End-to-end tests for the host build of the same AmigaFTP60 sources."""

import argparse
import ftplib
import os
import pathlib
import random
import shutil
import signal
import socket
import subprocess
import tempfile
import time


def run(command, **kwargs):
    kwargs.setdefault("timeout", 45)
    kwargs.setdefault("text", True)
    kwargs.setdefault("capture_output", True)
    result = subprocess.run(command, **kwargs)
    if result.returncode != 0:
        raise AssertionError(
            f"Command failed ({result.returncode}): {' '.join(map(str, command))}\n"
            f"stdout:\n{result.stdout}\nstderr:\n{result.stderr}"
        )
    return result


def free_port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def wait_for_server(port, process):
    deadline = time.time() + 10
    while time.time() < deadline:
        if process.poll() is not None:
            out, err = process.communicate()
            raise AssertionError(f"Server exited early:\n{out}\n{err}")
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=0.3) as sock:
                sock.settimeout(2)
                greeting = sock.recv(256)
                if greeting.startswith(b"220"):
                    return
        except OSError:
            time.sleep(0.1)
    raise AssertionError("Server did not become ready")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", help="host-built AmigaFTP60 executable")
    args = parser.parse_args()
    binary = os.path.abspath(args.binary)
    workspace = pathlib.Path(tempfile.mkdtemp(prefix="amigaftp60-test-"))
    server = None
    try:
        root = workspace / "root"
        root.mkdir()
        payload = bytes(range(256)) * 257 + b"\x00\xffAmigaFTP60\n"
        local = workspace / "payload.bin"
        local.write_bytes(payload)
        control_port = free_port()
        while True:
            pasv_min = random.randint(20000, 59000)
            pasv_max = pasv_min + 20
            if pasv_max > 65535 or control_port in range(pasv_min, pasv_max + 1):
                continue
            break
        command = [
            binary,
            "server",
            f"ROOT={root}",
            "USER=test",
            "PASS=secret",
            f"PORT={control_port}",
            "BIND=127.0.0.1",
            f"PASVMIN={pasv_min}",
            f"PASVMAX={pasv_max}",
        ]
        log = open(workspace / "server.log", "w+")
        server = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT, text=True)
        wait_for_server(control_port, server)

        # Passive binary upload and download.
        run([binary, "put", "127.0.0.1", "test", "secret", str(local),
             "passive.bin", str(control_port), "passive"])
        assert (root / "passive.bin").read_bytes() == payload
        downloaded = workspace / "downloaded-passive.bin"
        run([binary, "get", "127.0.0.1", "test", "secret", "passive.bin",
             str(downloaded), str(control_port), "passive"])
        assert downloaded.read_bytes() == payload

        # Active binary upload and download.
        run([binary, "put", "127.0.0.1", "test", "secret", str(local),
             "active.bin", str(control_port), "active"])
        assert (root / "active.bin").read_bytes() == payload
        downloaded_active = workspace / "downloaded-active.bin"
        run([binary, "get", "127.0.0.1", "test", "secret", "active.bin",
             str(downloaded_active), str(control_port), "active"])
        assert downloaded_active.read_bytes() == payload

        # Interactive commands, APPE, ASCII conversion, listing and metadata.
        ascii_source = workspace / "ascii.txt"
        ascii_source.write_bytes(b"one\ntwo\r\nthree\rfour\n")
        append_source = workspace / "append.txt"
        append_source.write_bytes(b"five\n")
        ascii_download = workspace / "ascii-download.txt"
        script = "\n".join([
            f"login 127.0.0.1 test secret {control_port}",
            "ascii",
            f"put {ascii_source} ascii.txt",
            f"append {append_source} ascii.txt",
            f"get ascii.txt {ascii_download}",
            "mkdir docs",
            "cd docs",
            "pwd",
            "cdup",
            "size /ascii.txt",
            "quote MDTM /ascii.txt",
            "rename /ascii.txt /renamed.txt",
            "nlist /",
            "delete /renamed.txt",
            "rmdir docs",
            "quote NOOP",
            "status",
            "quit",
            "",
        ])
        interactive = run([binary, "client"], input=script)
        assert "Error:" not in interactive.stdout, interactive.stdout
        assert ascii_download.read_bytes() == b"one\ntwo\nthree\nfour\nfive\n"
        assert not (root / "ascii.txt").exists()
        assert not (root / "renamed.txt").exists()
        assert not (root / "docs").exists()

        # Verify that virtual paths cannot escape ROOT and PORT cannot bounce.
        outside = workspace / "outside-secret.txt"
        outside.write_bytes(b"must remain untouched")
        ftp = ftplib.FTP()
        ftp.connect("127.0.0.1", control_port, timeout=10)
        ftp.login("test", "secret")
        ftp.cwd("/../../..")
        assert ftp.pwd() == "/"
        try:
            ftp.delete("../outside-secret.txt")
        except ftplib.error_perm:
            pass
        else:
            raise AssertionError("Deleting a nonexistent jailed path unexpectedly succeeded")
        assert outside.read_bytes() == b"must remain untouched"
        try:
            ftp.sendcmd("PORT 127,0,0,2,195,80")
        except ftplib.error_perm as exc:
            assert exc.args[0].startswith("501")
        else:
            raise AssertionError("Cross-host PORT was accepted")
        assert "SIZE" in ftp.sendcmd("FEAT")
        names = ftp.nlst()
        assert "passive.bin" in names and "active.bin" in names
        ftp.quit()

        print("Passive binary PUT/GET: PASS")
        print("Active binary PUT/GET: PASS")
        print("ASCII upload/APPE/download: PASS")
        print("Interactive directory/metadata commands: PASS")
        print("Root confinement and active PORT peer check: PASS")
        print("All integration tests passed.")
        return 0
    finally:
        if server is not None and server.poll() is None:
            server.send_signal(signal.SIGTERM)
            try:
                server.wait(timeout=10)
            except subprocess.TimeoutExpired:
                server.kill()
                server.wait(timeout=5)
        if server is not None:
            log.close()
        # Keep logs only when the test failed; successful temp data is disposable.
        if os.environ.get("AMIGAFTP60_KEEP_TEST"):
            print(f"Test workspace: {workspace}")
        else:
            shutil.rmtree(workspace, ignore_errors=True)


if __name__ == "__main__":
    raise SystemExit(main())
