#!/usr/bin/env python3
"""QEMU monitor helper: screendump / quit / sendkey via unix socket."""
import socket, sys, time, os

def mon(cmd, sock="mon.sock", wait=0.6):
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.settimeout(3)
    s.connect(sock)
    time.sleep(0.2)
    try:
        s.recv(65536)
    except socket.timeout:
        pass
    s.sendall((cmd + "\n").encode())
    time.sleep(wait)
    out = b""
    try:
        while True:
            b = s.recv(65536)
            if not b:
                break
            out += b
            if len(out) > 200000:
                break
    except socket.timeout:
        pass
    s.close()
    return out.decode(errors="replace")

if __name__ == "__main__":
    cmd = sys.argv[1]
    arg = sys.argv[2] if len(sys.argv) > 2 else ""
    if cmd == "screendump":
        print(mon("screendump " + arg, wait=1.0))
    elif cmd == "quit":
        print(mon("quit", wait=0.3))
    elif cmd == "sendkey":
        print(mon("sendkey " + arg, wait=0.1))
    else:
        print(mon(cmd))
