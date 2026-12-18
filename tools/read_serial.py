import serial
import time

ser = serial.Serial('COM4', 115200, timeout=1.0)
ser.dtr = True
ser.rts = True
time.sleep(0.2)
ser.write(b"CMD:SYS_INFO\n")
ser.flush()
time.sleep(0.3)
lines = []
start = time.time()
while time.time() - start < 1.5:
    line = ser.readline().decode('utf-8', errors='ignore').strip()
    if line:
        lines.append(line)

for l in lines:
    print(l)

ser.close()
