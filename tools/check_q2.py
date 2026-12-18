import re, pymupdf

doc = pymupdf.open('tools/waveshare_schematic.pdf')
page = doc[0]
rects = page.search_for('Q2')
for r in rects:
    clip = pymupdf.Rect(r.x0 - 50, r.y0 - 50, r.x1 + 100, r.y1 + 100)
    print(page.get_text('text', clip=clip))
    pix = page.get_pixmap(clip=clip, dpi=300)
    pix.save('tools/q2.png')
