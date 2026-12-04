#!/usr/bin/env python3
import json, socket, sys, time

def qmp(cmd, args=None, sock="qmp.sock"):
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.settimeout(10)
    s.connect(sock)
    f = s.makefile("rw")
    json.loads(f.readline())  # greeting
    f.write(json.dumps({"execute": "qmp_capabilities"}) + "\n"); f.flush()
    json.loads(f.readline())
    f.write(json.dumps({"execute": cmd, "arguments": args or {}}) + "\n"); f.flush()
    while True:
        resp = json.loads(f.readline())
        if "return" in resp or "error" in resp:
            s.close()
            return resp
if __name__ == "__main__":
    cmd = sys.argv[1]
    args = {}
    if cmd == "pmemsave":
        args = {"val": int(sys.argv[2], 0), "size": int(sys.argv[3], 0), "filename": sys.argv[4]}
    elif cmd == "stop" or cmd == "cont" or cmd == "quit":
        args = {}
    print(qmp(cmd, args))
