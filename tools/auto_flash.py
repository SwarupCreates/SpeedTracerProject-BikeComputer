import sys
import time
import subprocess
import serial.tools.list_ports

print("Watching for ESP32 on COM4...")
start_time = time.time()
while time.time() - start_time < 120:  # Watch for up to 2 minutes
    ports = [p.device for p in serial.tools.list_ports.comports()]
    if "COM4" in ports:
        print(f"COM4 detected! Initiating upload at {time.ctime()}...")
        time.sleep(1.0)  # Brief pause for USB CDC enumeration stability
        cmd = [
            r"C:\Users\srpcr\.platformio\penv\Scripts\pio.exe",
            "run",
            "-d",
            "firmware",
            "-e",
            "esp32-s3-devkitc-1",
            "-t",
            "upload",
            "--upload-port",
            "COM4"
        ]
        ret = subprocess.run(cmd, capture_output=True, text=True)
        print("Upload exit code:", ret.returncode)
        print("STDOUT:\n", ret.stdout)
        if ret.stderr:
            print("STDERR:\n", ret.stderr)
        if ret.returncode == 0:
            print("FLASH_SUCCESSFUL!")
            sys.exit(0)
        else:
            print("Flash failed, will retry if port reconnects...")
    time.sleep(0.5)

print("Timeout waiting for COM4.")
sys.exit(1)
