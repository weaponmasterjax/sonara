#!/usr/bin/env python3
"""Probe the SV3000ZE (WuQi) custom command channel over RFCOMM."""
import socket, sys, time
MAC = sys.argv[1] if len(sys.argv) > 1 else "90:15:64:6A:44:C3"
CHANS = [int(c) for c in sys.argv[2].split(",")] if len(sys.argv) > 2 else [1, 4, 5]
CMDS = {50:"serial", 65:"battery", 53:"noise", 51:"eq", 63:"touch", 55:"gaming", 57:"multipoint", 59:"lang", 61:"guidance"}
for ch in CHANS:
    s = socket.socket(socket.AF_BLUETOOTH, socket.SOCK_STREAM, socket.BTPROTO_RFCOMM)
    s.settimeout(4)
    try:
        s.connect((MAC, ch))
    except Exception as e:
        print(f"ch{ch}: connect failed: {e}"); continue
    print(f"ch{ch}: connected")
    seq = 0
    for cmd, name in CMDS.items():
        s.send(bytes([seq, cmd, 1, 1, 1, 0])); seq = (seq + 1) & 15
        time.sleep(0.25)
        try:
            d = s.recv(256); print(f"  {name:10s} -> {d.hex(' ')}")
        except Exception as e:
            print(f"  {name:10s} -> no reply ({e})")
    s.close()
