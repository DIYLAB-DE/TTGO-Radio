#!/usr/bin/env python3
"""Serial capture for the radio that does not restart the board when opening the port.

  tools/mon.py 5                 read for 5 seconds
  tools/mon.py 8 --reset         restart the board and read for 8 seconds
  tools/mon.py 4 s "play 3" s    send commands (1 s apart), then read for 4 seconds
Needs pyserial.
"""
import glob
import os
import sys
import time
import serial


def find_port():
    """Port from RADIO_PORT, otherwise the only CH9102 converter (this is how the T-Display identifies itself)."""
    if os.environ.get("RADIO_PORT"):
        return os.environ["RADIO_PORT"]
    found = sorted(glob.glob("/dev/serial/by-id/usb-1a86_USB_Single_Serial_*"))
    if not found:
        sys.exit("Kein Board gefunden - Port in der Umgebungsvariable RADIO_PORT angeben.")
    # Other boards use the same converter, a command must not reach the wrong one
    if len(found) > 1:
        sys.exit("Mehrere Boards gefunden - Port in der Umgebungsvariable RADIO_PORT angeben:\n" + "\n".join(found))
    return found[0]


def main():
    args = sys.argv[1:]
    secs = float(args[0]) if args else 5
    reset = "--reset" in args
    cmds = [a for a in args[1:] if a != "--reset"]
    s = serial.Serial()
    s.port, s.baudrate, s.timeout = find_port(), 115200, 0.1
    # DTR and RTS both stay active (the default): in this state the reset circuit of the board leaves the ESP32 alone. Releasing only DTR triggers a reset.
    s.open()
    if reset:
        s.dtr = False
        time.sleep(0.15)
        s.dtr = True
    out = bytearray()

    def pump(t):
        end = time.time() + t
        while time.time() < end:
            out.extend(s.read(4096))

    if cmds:
        pump(0.3)
        for c in cmds:
            s.write((c + "\n").encode())
            pump(1.0)
    pump(secs)
    s.close()
    sys.stdout.write(out.decode("utf-8", "replace"))


if __name__ == "__main__":
    main()
