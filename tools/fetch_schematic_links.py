import urllib.request
import re

url = "https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-2.8"
req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
try:
    with urllib.request.urlopen(req, timeout=10) as resp:
        html = resp.read().decode("utf-8", errors="ignore")
    links = re.findall(r'href="([^"]+)"', html)
    for link in links:
        low = link.lower()
        if "schematic" in low or ".pdf" in low or "upload" in low:
            print(link)
except Exception as e:
    print(e)
