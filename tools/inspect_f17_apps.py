from PIL import Image

f17 = Image.open("tools/frame_17_240x320.png")

# Let's inspect each row of circles:
# In Frame 17:
# Col 0 is around x = 60..70
# Col 1 is around x = 160..180
# Let's find centers of circles and their radii in f17
for col, x in enumerate([68, 172]):
    for y in range(40, 300):
        p = f17.getpixel((x, y))[:3]
        # circle colors are bright: Blue, Red, Orange, Green, Purple, Amber, Teal
        if sum(p) > 120 and (p[0] != p[1] or p[1] != p[2]): # colored pixel
            # check top of circle
            pass

# Let's crop the app tiles:
# App 0: Maps (top-left)
# App 1: Compass (top-right)
# App 2: My Activities (middle-left)
# App 3: Past Routes (middle-right)
# App 4: Settings (bottom-left)
# App 5: Activity Settings (bottom-right)

app0 = f17.crop((20, 60, 116, 170))
app0.save("tools/app_maps.png")

app1 = f17.crop((124, 60, 220, 170))
app1.save("tools/app_compass.png")

app2 = f17.crop((20, 160, 116, 270))
app2.save("tools/app_activities.png")

app3 = f17.crop((124, 160, 220, 270))
app3.save("tools/app_routes.png")

print("Saved app crops!")
