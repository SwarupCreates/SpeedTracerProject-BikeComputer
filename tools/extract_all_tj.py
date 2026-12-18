import re, zlib

with open('tools/waveshare_schematic.pdf', 'rb') as f:
    raw = f.read().decode('latin1', errors='ignore')

streams = re.findall(r'stream[\r\n]+(.*?)[\r\n]+endstream', raw, re.DOTALL)
for i, s in enumerate(streams):
    try:
        decomp = zlib.decompress(s.encode('latin1'))
        txt = decomp.decode('latin1', errors='ignore')
        strs = re.findall(r'\((.*?)\)\s*Tj', txt)
        for val in strs:
            if any(k in val.upper() for k in ['BAT', 'J1', 'ETA', 'RTC', 'SPEAKER', 'MX', 'PH', '1.25', '2.0', '+', '-']):
                print(f"Stream {i}: {val}")
    except Exception as e:
        pass
