from PIL import Image

screen = Image.open("tools/frame_7c7_screen.png")
# Scale down to 240x320 canvas to get exact 1:1 design coordinates!
screen_240 = screen.resize((240, 320), Image.Resampling.LANCZOS)
screen_240.save("tools/frame_17_240x320.png")
print("Saved tools/frame_17_240x320.png!")
