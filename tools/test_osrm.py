import urllib.request
import json

url = 'http://router.project-osrm.org/route/v1/bicycling/88.386665,22.493111;88.419998,22.580000?overview=full&geometries=polyline&steps=true'
req = urllib.request.Request(url, headers={'User-Agent': 'ESP32-CycleComputer/1.0'})
raw = urllib.request.urlopen(req).read().decode('utf-8')

# The full route geometry in OSRM appears right after "weight_name"
tag = '"weight_name":'
pos = raw.find(tag)
if pos >= 0:
    g_tag = '"geometry":"'
    g_pos = raw.find(g_tag, pos)
    if g_pos >= 0:
        g_end = raw.find('"', g_pos + len(g_tag))
        poly = raw[g_pos + len(g_tag):g_end]
        print(f"Direct route polyline extracted: len={len(poly)}, sample={poly[:30]}...")

# Also parse with json directly to verify
d = json.loads(raw)
route_geom = d['routes'][0]['geometry']
print(f"JSON routes[0]['geometry']: len={len(route_geom)}, matches direct={poly == route_geom}")
