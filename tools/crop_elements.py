from PIL import Image

f0 = Image.open('tools/figma_frame_0.png')
f1 = Image.open('tools/figma_frame_1.png')
f2 = Image.open('tools/figma_frame_2.png')
f3 = Image.open('tools/figma_frame_3.png')

# Let's inspect Frame 0 Speed & HR card:
# Speed card is X [8..116], Y [182..255]
# Let's crop and inspect
speed_crop = f0.crop((8, 180, 116, 255))
speed_crop.save("tools/crop_speed_card.png")

# HR card is X [124..232], Y [182..255]
hr_crop = f0.crop((124, 180, 232, 255))
hr_crop.save("tools/crop_hr_card.png")

# Elevation & Calories in Frame 1
elev_crop = f1.crop((8, 100, 116, 174))
elev_crop.save("tools/crop_elev_card.png")

cal_crop = f1.crop((124, 100, 232, 174))
cal_crop.save("tools/crop_cal_card.png")

# Map card in Frame 0
map_crop = f0.crop((8, 70, 116, 176))
map_crop.save("tools/crop_map_card.png")

# Distance & Duration in Frame 0
dist_crop = f0.crop((124, 70, 232, 126))
dist_crop.save("tools/crop_dist_card.png")

dur_crop = f0.crop((124, 126, 232, 176))
dur_crop.save("tools/crop_dur_card.png")

# HR Graph in Frame 2
hr_graph_crop = f2.crop((8, 98, 232, 184))
hr_graph_crop.save("tools/crop_hr_graph.png")

# Speed Graph in Frame 2
spd_graph_crop = f2.crop((8, 188, 232, 274))
spd_graph_crop.save("tools/crop_spd_graph.png")

# Strava button in Frame 3
strava_crop = f3.crop((8, 218, 232, 282))
strava_crop.save("tools/crop_strava_btn.png")

print("All crops saved!")
