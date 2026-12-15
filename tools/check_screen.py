import serial
import time

ser = serial.Serial('COM4', 115200, timeout=0.2)
time.sleep(0.5)

# Send a command or check if there is continuous serial output
# Let's add a quick diagnostic by checking if the web server / status is showing screen changes
ser.write(b"CMD:PING\n")
ser.flush()
print("PING response:", ser.readline().decode('utf-8', errors='ignore').strip())

ser.close()
