import serial, time

try:
    ser = serial.Serial('COM4', 115200, timeout=1)
    ser.dtr = True
    ser.rts = True
    time.sleep(1)
    lines = []
    start = time.time()
    while time.time() - start < 3:
        if ser.in_waiting:
            line = ser.readline().decode('utf-8', errors='ignore').strip()
            if line:
                lines.append(line)
    ser.close()
    print(f"Read {len(lines)} lines from COM4:")
    for l in lines[-10:]:
        print("  ", l)
except Exception as e:
    print("Serial read note:", e)
