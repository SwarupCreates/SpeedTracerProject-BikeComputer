import serial
import time

s = serial.Serial('COM4', 115200, timeout=1.5)
time.sleep(0.5)
s.write(b"CMD:COMPASS_DEBUG\n")
time.sleep(0.5)
lines = []
while s.in_waiting:
    lines.append(s.readline().decode('utf-8', errors='ignore').strip())
s.close()
for l in lines:
    print(l)
