import json, socket, time, sys
s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM); s.settimeout(20); s.connect('qmp.sock')
f = s.makefile('rw')
json.loads(f.readline())
f.write(json.dumps({"execute": "qmp_capabilities"}) + "\n"); f.flush(); json.loads(f.readline())
f.write(json.dumps({"execute": "stop"}) + "\n"); f.flush(); time.sleep(0.5); json.loads(f.readline())
f.write(json.dumps({"execute": "human-monitor-command", "arguments": {"command-line": "info registers"}}) + "\n"); f.flush()
time.sleep(2)
while True:
    line = f.readline()
    if not line:
        break
    try:
        r = json.loads(line)
    except Exception:
        continue
    if isinstance(r, dict) and "return" in r:
        ret = r["return"]
        if isinstance(ret, str):
            print(ret)
        break
f.write(json.dumps({"execute": "quit"}) + "\n"); f.flush()
