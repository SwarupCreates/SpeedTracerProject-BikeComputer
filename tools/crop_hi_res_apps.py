from PIL import Image

screen = Image.open("tools/frame_7c7_screen.png")
w, h = screen.size
# screen is 674 x 911 (approx 2.8x scale of 240x320)
# Let's crop the top two circles:
# Maps circle: x in [80, 280], y in [180, 380]
# Compass circle: x in [390, 590], y in [180, 380]

c_maps = screen.crop((80, 180, 300, 400))
c_maps.save("tools/hi_res_maps.png")

c_compass = screen.crop((370, 180, 590, 400))
c_compass.save("tools/hi_res_compass.png")

# Activities & Routes (Row 2)
c_activities = screen.crop((80, 480, 300, 700))
c_activities.save("tools/hi_res_activities.png")

c_routes = screen.crop((370, 480, 590, 700))
c_routes.save("tools/hi_res_routes.png")

print("Saved high-res crops!")
