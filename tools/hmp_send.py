#!/usr/bin/env python3
"""Minimal QEMU HMP (human monitor) TCP client for scripted camera keys."""
import socket
import sys
import time


class Hmp:
    def __init__(self, port, host="127.0.0.1", timeout=30.0):
        self.sock = socket.create_connection((host, port), timeout=timeout)
        self.sock.settimeout(timeout)
        self.buf = b""

    def _read_until_prompt(self, timeout=30.0):
        deadline = time.time() + timeout
        while time.time() < deadline:
            if b"(qemu)" in self.buf:
                out = self.buf
                self.buf = b""
                return out.decode(errors="replace")
            try:
                chunk = self.sock.recv(4096)
            except socket.timeout:
                continue
            if not chunk:
                break
            self.buf += chunk
        out = self.buf
        self.buf = b""
        return out.decode(errors="replace")

    def cmd(self, command, timeout=30.0):
        self.sock.sendall(command.encode() + b"\n")
        return self._read_until_prompt(timeout)

    def close(self):
        try:
            self.sock.close()
        except OSError:
            pass


def main():
    if len(sys.argv) < 3:
        print("usage: hmp_send.py PORT COMMAND [args...]", file=sys.stderr)
        return 2
    port = int(sys.argv[1])
    command = " ".join(sys.argv[2:])
    hmp = Hmp(port)
    hmp._read_until_prompt()
    print(hmp.cmd(command))
    hmp.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
