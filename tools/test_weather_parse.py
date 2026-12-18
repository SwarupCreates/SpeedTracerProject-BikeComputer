import urllib.request, json

url = 'http://api.open-meteo.com/v1/forecast?latitude=22.5726&longitude=88.4258&current=temperature_2m,relative_humidity_2m,apparent_temperature,precipitation,weather_code,wind_speed_10m,wind_direction_10m,surface_pressure&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,precipitation_sum,uv_index_max&timezone=auto&forecast_days=6'
req = urllib.request.Request(url, headers={'User-Agent': 'ESP32-CycleComputer-Weather/1.0'})
with urllib.request.urlopen(req) as resp:
    data = json.loads(resp.read().decode())

cur = data['current']
print('Current Temp:', cur['temperature_2m'])
print('Feels Like:', cur['apparent_temperature'])
print('Weather Code:', cur['weather_code'])
print('Precip:', cur['precipitation'])
print('Wind:', cur['wind_speed_10m'], 'km/h, dir:', cur['wind_direction_10m'])
d = data['daily']
print('Daily forecast days:', len(d['time']))
for i in range(len(d['time'])):
    print(f"Day {i}: {d['time'][i]} code={d['weather_code'][i]} min={d['temperature_2m_min'][i]} max={d['temperature_2m_max'][i]} rainProb={d['precipitation_probability_max'][i]}%")
