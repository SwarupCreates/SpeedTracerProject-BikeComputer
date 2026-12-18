import serial
import time

s = serial.Serial('COM4', 115200, timeout=1.0)
time.sleep(0.5)

print("Reading 5 samples from COM4...")
for i in range(5):
    s.write(b"CMD:COMPASS_DEBUG\n")
    time.sleep(0.2)
    resp = []
    while s.in_waiting:
        resp.append(s.readline().decode('utf-8', errors='ignore').strip())
    for line in resp:
        if "COMPASS_" in line:
            print(f"[{i}] {line}")
    time.sleep(0.3)

s.close()
