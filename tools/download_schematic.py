import urllib.request

url = "https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-2.8/ESP32-S3-Touch-LCD-2.8.pdf"
req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
with urllib.request.urlopen(req) as resp, open("tools/waveshare_schematic.pdf", "wb") as f:
    f.write(resp.read())
print("Downloaded tools/waveshare_schematic.pdf successfully")
