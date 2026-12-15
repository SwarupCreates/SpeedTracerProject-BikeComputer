import re

def update_firmware(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()

    # 1. Update logo members
    p1 = r'(bool logoLight=false;\s*int logoX=0,logoY=0;)'
    r1 = r'\1\n int logoW=BOOT_LOGO_WIDTH,logoH=BOOT_LOGO_HEIGHT;'
    if 'int logoW=BOOT_LOGO_WIDTH' not in content:
        content = re.sub(p1, r1, content)

    # 2. Update pixelAt
    p2 = r'if\(x>=0 && x<BOOT_LOGO_WIDTH && y>=0 && y<BOOT_LOGO_HEIGHT\)\s*return pgm_read_word\(&\(logoLight\?HOME_LOGO_LIGHT_DATA:BOOT_LOGO_DATA\)\[y\*BOOT_LOGO_WIDTH\+x\]\);'
    r2 = """if(x>=0 && x<logoW && y>=0 && y<logoH){\n        int srcX=(logoW==BOOT_LOGO_WIDTH)?x:(x*BOOT_LOGO_WIDTH/logoW);\n        int srcY=(logoH==BOOT_LOGO_HEIGHT)?y:(y*BOOT_LOGO_HEIGHT/logoH);\n        return pgm_read_word(&(logoLight?HOME_LOGO_LIGHT_DATA:BOOT_LOGO_DATA)[srcY*BOOT_LOGO_WIDTH+srcX]);\n      }"""
    if 'srcX=(logoW==BOOT_LOGO_WIDTH)' not in content:
        content = re.sub(p2, r2, content)

    # 3. Update drawBrandLogo
    p3 = r'void drawBrandLogo\(int x,int y,bool light=false\)\{'
    r3 = 'void drawBrandLogo(int x,int y,bool light=false,int targetW=0,int targetH=0){'
    if 'int targetW=0' not in content:
        content = re.sub(p3, r3, content)

    p4 = r'logoX=x;logoY=y;logoOverlay=true;\s*const uint16_t\* data=light\?HOME_LOGO_LIGHT_DATA:BOOT_LOGO_DATA;\s*if\(buffer\)\{'
    r4 = """logoX=x;logoY=y;logoOverlay=true;\n   logoW=(targetW>0)?targetW:BOOT_LOGO_WIDTH;\n   logoH=(targetH>0)?targetH:BOOT_LOGO_HEIGHT;\n   const uint16_t* data=light?HOME_LOGO_LIGHT_DATA:BOOT_LOGO_DATA;\n   if(buffer){"""
    if 'logoW=(targetW>0)' not in content:
        content = re.sub(p4, r4, content)

    p5 = r'for\(int r=0;r<BOOT_LOGO_HEIGHT;r\)\{\s*int py=y\+r;\s*if\(py<0 \|\| py>=DISP_H\)continue;\s*for\(int c=0;c<BOOT_LOGO_WIDTH;c\+\+\)\{\s*int px=x\+c;\s*if\(px<0 \|\| px>=DISP_W\)continue;\s*buffer\[py\*DISP_W\+px\]=pgm_read_word\(&data\[r\*BOOT_LOGO_WIDTH\+c\]\);\s*\}\s*\}'
    r5 = """for(int r=0;r<logoH;r++){\n       int py=y+r;\n       if(py<0 || py>=DISP_H)continue;\n       int srcY=(logoH==BOOT_LOGO_HEIGHT)?r:(r*BOOT_LOGO_HEIGHT/logoH);\n       for(int c=0;c<logoW;c++){\n         int px=x+c;\n         if(px<0 || px>=DISP_W)continue;\n         int srcX=(logoW==BOOT_LOGO_WIDTH)?c:(c*BOOT_LOGO_WIDTH/logoW);\n         buffer[py*DISP_W+px]=pgm_read_word(&data[srcY*BOOT_LOGO_WIDTH+srcX]);\n       }\n     }"""
    if 'srcY=(logoH==BOOT_LOGO_HEIGHT)' not in content:
        content = re.sub(p5, r5, content)

    with open(filepath, 'w', encoding='utf-8') as f:
        f.write(content)
    print(f"Updated {filepath}")

update_firmware('firmware/src/firmware.cpp')
update_firmware('schematikIO-Export/src/firmware.cpp')
