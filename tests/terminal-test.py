#!/usr/bin/env python3
from __future__ import annotations

import base64
import hashlib
import os
from pathlib import Path
import pwd
import re
import socket
import struct
import subprocess
import sys
import tempfile
import time


def masked_frame(payload: bytes) -> bytes:
    mask = b"test"
    length = len(payload)
    if length < 126:
        header = bytes((0x82, 0x80 | length))
    else:
        header = bytes((0x82, 0x80 | 126)) + struct.pack("!H", length)
    encoded = bytes(value ^ mask[index % 4] for index, value in enumerate(payload))
    return header + mask + encoded


def read_exact(connection: socket.socket, length: int) -> bytes:
    chunks = bytearray()
    while len(chunks) < length:
        chunk = connection.recv(length - len(chunks))
        if not chunk:
            raise EOFError("websocket closed")
        chunks.extend(chunk)
    return bytes(chunks)


def read_frame(connection: socket.socket) -> tuple[int, bytes]:
    first, second = read_exact(connection, 2)
    length = second & 0x7F
    if length == 126:
        length = struct.unpack("!H", read_exact(connection, 2))[0]
    elif length == 127:
        length = struct.unpack("!Q", read_exact(connection, 8))[0]
    return first & 0x0F, read_exact(connection, length)


def main() -> int:
    binary = Path(sys.argv[1]).resolve()
    root_session = len(sys.argv) == 3 and sys.argv[2] == "--root"
    if len(sys.argv) not in (2, 3) or (len(sys.argv) == 3 and not root_session):
        raise SystemExit(f"usage: {sys.argv[0]} BINARY [--root]")
    if root_session and os.geteuid() != 0:
        raise RuntimeError("the root login-session test must run as root")
    expected_uid = 0 if root_session else os.geteuid()
    if not root_session and os.geteuid() == 0:
        expected_uid = pwd.getpwnam("onekvm-extension").pw_uid
    with tempfile.TemporaryDirectory(prefix="onekvm-terminal-") as temporary:
        root = Path(temporary)
        sockets = root / "sockets"
        data = root / "data"
        sockets.mkdir()
        data.mkdir()
        environment = os.environ.copy()
        environment.update(
            {
                "ONEKVM_EXTENSION_SOCKET": str(sockets),
                "ONEKVM_EXTENSION_DATA": str(data),
                "ONEKVM_TERMINAL_RUN_AS_ROOT": "1" if root_session else "0",
            }
        )
        server = subprocess.Popen(
            [str(binary), "--serve"],
            env=environment,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        socket_path = sockets / "terminal.sock"
        try:
            deadline = time.monotonic() + 5
            while not socket_path.exists() and time.monotonic() < deadline:
                if server.poll() is not None:
                    raise RuntimeError(server.stderr.read())
                time.sleep(0.02)
            if not socket_path.exists():
                raise RuntimeError("terminal socket was not created")

            subprocess.run([str(binary), "--health"], env=environment, check=True)

            connection = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            connection.settimeout(5)
            connection.connect(str(socket_path))
            key = base64.b64encode(b"0123456789abcdef").decode()
            request = (
                "GET /terminal?cols=90&rows=28 HTTP/1.1\r\n"
                "Host: localhost\r\n"
                "Upgrade: websocket\r\n"
                "Connection: Upgrade\r\n"
                f"Sec-WebSocket-Key: {key}\r\n"
                "Sec-WebSocket-Version: 13\r\n\r\n"
            )
            connection.sendall(request.encode())
            response = bytearray()
            while b"\r\n\r\n" not in response:
                response.extend(connection.recv(1024))
            expected_accept = base64.b64encode(
                hashlib.sha1(
                    (key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").encode()
                ).digest()
            )
            assert b"101 Switching Protocols" in response
            assert b"Sec-WebSocket-Accept: " + expected_accept in response

            command = (
                b"printf '__ONEKVM_%s__:%s:%s:%s\\n' TERM \"$(id -u)\" \"$0\" \"$-\"; exit\n"
            )
            connection.sendall(masked_frame(command))
            output = bytearray()
            match = None
            deadline = time.monotonic() + 5
            while match is None and time.monotonic() < deadline:
                opcode, payload = read_frame(connection)
                if opcode in (1, 2):
                    output.extend(payload)
                    match = re.search(
                        br"__ONEKVM_TERM__:(\d+):(-sh):([A-Za-z]+)\r?\n",
                        output,
                    )
                elif opcode == 8:
                    break
            assert match is not None, output.decode(errors="replace")
            assert int(match.group(1)) == expected_uid, output.decode(errors="replace")
            assert b"i" in match.group(3), output.decode(errors="replace")
            if root_session:
                normalized_output = output.replace(b"\r", b"")
                assert b"This shell has root access." in normalized_output
                assert b"System information\n" in normalized_output
            connection.close()
        finally:
            server.terminate()
            try:
                server.wait(timeout=5)
            except subprocess.TimeoutExpired:
                server.kill()
                server.wait(timeout=5)
        if server.returncode not in (0, -15):
            raise RuntimeError(server.stderr.read())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
