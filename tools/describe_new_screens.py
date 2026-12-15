import os
from PIL import Image

def analyze_all_frames():
    # We will describe the layout of Frame 27, Frame 29, Frame 30, Frame 31, Frame 32
    frames = ['f27', 'f29', 'f30', 'f31', 'f32']
    for f in frames:
        img = Image.open(f'tools/{f}_240x320.png').convert('RGB')
        w, h = img.size
        print(f'=== Analyzing {f} ===')
        # Sample colors across various regions
        # Status bar is y ~ 0..24
        # Bottom nav is y ~ 290..320
        # Main content is y ~ 26..290

analyze_all_frames()
