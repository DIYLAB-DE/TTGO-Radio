#!/usr/bin/env python3
"""Malicious test server for tools/streamtest: sends broken responses to check the stream client and the decoder for memory errors. Usage: fuzz_server.py PORT SAMPLE.mp3. The path selects the scenario /0 to /10, plus a seed, for example /3?seed=17."""
import random
import socket
import sys
import threading

port = int(sys.argv[1])
sample = open(sys.argv[2], "rb").read()


def mutate(data, rng, rate):
    b = bytearray(data)
    for _ in range(int(len(b) * rate)):
        b[rng.randrange(len(b))] = rng.randrange(256)
    return bytes(b)


def icy(data, rng, metaint, evil):
    out = bytearray()
    i = 0
    while i < len(data):
        out += data[i:i + metaint]
        i += metaint
        if evil:
            n = rng.choice([0, 1, 3, 16, 255])
            meta = bytes(rng.randrange(256) for _ in range(n * 16))
            if rng.random() < 0.5 and n:
                meta = (b"StreamTitle='" + bytes(rng.randrange(32, 256) for _ in range(n * 16)))[:n * 16]
        else:
            t = b"StreamTitle='K\xfcnstler - It's a 'Test';StreamUrl='';"
            n = (len(t) + 15) // 16
            meta = t.ljust(n * 16, b"\0")
        out += bytes([n]) + meta
    return bytes(out)


def chunked(data, rng, evil):
    out = bytearray()
    i = 0
    while i < len(data):
        n = rng.randrange(1, 3000)
        part = data[i:i + n]
        i += n
        if evil and rng.random() < 0.1:
            out += rng.choice([b"FFFFFFFFFFFF\r\n", b"-5\r\n", b"zz\r\n", b"10;ext=" + b"a" * 3000 + b"\r\n", b"\r\n\r\n"])
        out += b"%x\r\n" % len(part) + part + (b"\r\n" if not (evil and rng.random() < 0.05) else b"")
    out += b"0\r\n\r\n"
    return bytes(out)


def respond(path):
    scen = int(path.strip("/").split("?")[0] or 0)
    seed = int(path.split("seed=")[1]) if "seed=" in path else 1
    rng = random.Random(seed * 100 + scen)
    ok = b"HTTP/1.1 200 OK\r\nContent-Type: audio/mpeg\r\n"
    if scen == 0:      # healthy, with titles
        return ok + b"icy-metaint: 4096\r\nicy-name: Test\r\n\r\n" + icy(sample, rng, 4096, False)
    if scen == 1:      # randomly corrupted MP3 data
        return ok + b"\r\n" + mutate(sample, rng, rng.choice([0.0005, 0.005, 0.05]))
    if scen == 2:      # purely random
        return ok + b"\r\n" + bytes(rng.randrange(256) for _ in range(120000))
    if scen == 3:      # broken title blocks, tiny distance
        return ok + b"icy-metaint: %d\r\n\r\n" % rng.choice([1, 7, 100, 1000]) + icy(mutate(sample[:60000], rng, 0.001), rng, rng.choice([1, 7, 100, 1000]), True)
    if scen == 4:      # chunked, broken
        return ok + b"Transfer-Encoding: chunked\r\nicy-metaint: 500\r\n\r\n" + chunked(icy(sample[:80000], rng, 500, True), rng, True)
    if scen == 5:      # huge headers
        return (b"HTTP/1.1 200 OK\r\n" + b"X-Lang: " + b"a" * 20000 + b"\r\nicy-name: " + b"N" * 5000 +
                b"\r\nContent-Type: " + b"audio/mpeg" * 100 + b"\r\nicy-metaint: 99999999999999999999\r\n\r\n" + sample[:30000])
    if scen == 6:      # headers without an end
        return b"HTTP/1.1 200 OK\r\n" + b"A: b\r\n" * 20000
    if scen == 7:      # endless redirect, overlong address
        return b"HTTP/1.1 302 Found\r\nLocation: " + rng.choice([b"/7?seed=%d" % (seed + 1), b"http://127.0.0.1:%d/" % port + b"x" * 2000, b"relativ/ohne/slash", b""]) + b"\r\n\r\n"
    if scen == 8:      # garbage instead of HTTP
        return bytes(rng.randrange(256) for _ in range(5000))
    if scen == 10:     # header without a bitrate in front of intact frames, everything after it must still play
        return ok + b"\r\n\xff\xfb\x00\x00" + bytes(60) + sample
    # 9: truncated frames: nothing but frame starts without content
    return ok + b"\r\n" + b"".join(sample[k:k + rng.randrange(1, 60)] for k in range(0, 60000, 418))


def handle(c):
    try:
        req = c.recv(4096).decode("latin-1")
        path = req.split(" ")[1] if " " in req else "/0"
        c.sendall(respond(path))
    except Exception:
        pass
    finally:
        c.close()


s = socket.socket()
s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s.bind(("127.0.0.1", port))
s.listen(16)
while True:
    c, _ = s.accept()
    threading.Thread(target=handle, args=(c,), daemon=True).start()
