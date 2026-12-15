import urllib.request, json

url = 'http://router.project-osrm.org/route/v1/bicycling/88.425800,22.572600;88.428000,22.575000?overview=full&geometries=polyline&steps=true'
req = urllib.request.Request(url, headers={'User-Agent': 'ESP32-CycleComputer/1.0'})
raw = urllib.request.urlopen(req).read().decode('utf-8')
data = json.loads(raw)
route_geom = data['routes'][0]['geometry']
print('Actual route geometry:', len(route_geom), route_geom[:30])

# Test rfind
g_tag = '"geometry":"'
idx = raw.rfind(g_tag)
end_idx = raw.find('"', idx + len(g_tag))
extracted = raw[idx + len(g_tag):end_idx]
print('rfind extracted:', len(extracted), extracted[:30], 'matches:', extracted == route_geom)

# Check all occurrences of "geometry":"
pos = 0
occ = []
while True:
    p = raw.find(g_tag, pos)
    if p < 0: break
    pe = raw.find('"', p + len(g_tag))
    occ.append((p, raw[p+len(g_tag):pe]))
    pos = pe + 1
print(f'Total occurrences of geometry: {len(occ)}')
for i, (p, g) in enumerate(occ):
    print(f'Occ {i}: len={len(g)}, is_route_geom={g == route_geom}')
