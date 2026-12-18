from PIL import Image, ImageDraw
import xml.etree.ElementTree as ET

# We can parse the SVG path or render with a headless browser or QPainter/matplotlib/cairosvg if installed,
# or we can write an HTML file and capture it with a tool, or render via python script.
# Let's check what python graphics libraries are installed.

try:
    import cairosvg
    print("cairosvg available")
except ImportError:
    print("cairosvg NOT available")

try:
    import matplotlib
    print("matplotlib available")
except ImportError:
    print("matplotlib NOT available")
