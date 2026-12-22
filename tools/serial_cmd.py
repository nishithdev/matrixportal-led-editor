#!/usr/bin/env python3
"""Send a line to the board's USB serial port and print what comes back.
Usage: serial_cmd.py PORT TEXT [SECONDS]   (TEXT may use \\r, \\n, \\x03)"""
import os, select, sys, termios, time, tty

port, text = sys.argv[1], sys.argv[2].encode().decode("unicode_escape").encode("latin-1")
seconds = float(sys.argv[3]) if len(sys.argv) > 3 else 2
fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
tty.setraw(fd)
attrs = termios.tcgetattr(fd)
attrs[4] = attrs[5] = termios.B115200
termios.tcsetattr(fd, termios.TCSANOW, attrs)
time.sleep(0.2)
os.write(fd, text)
end = time.time() + seconds
while time.time() < end:
    if select.select([fd], [], [], 0.1)[0]:
        try:
            sys.stdout.buffer.write(os.read(fd, 4096))
            sys.stdout.flush()
        except OSError:
            break
