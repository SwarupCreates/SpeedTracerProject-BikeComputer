def fix_lines(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        lines = f.readlines()
    
    # find 'void drawBrandLogo'
    idx = -1
    for i, line in enumerate(lines):
        if 'void drawBrandLogo' in line:
            idx = i
            break
    if idx != -1:
        # replace from 'if(buffer){' to matching '}'
        start = idx + 5
        end = idx + 15
        new_block = [
            '   if(buffer){\n',
            '     for(int r=0;r<logoH;r++){\n',
            '       int py=y+r;\n',
            '       if(py<0 || py>=DISP_H)continue;\n',
            '       int srcY=(logoH==BOOT_LOGO_HEIGHT)?r:(r*BOOT_LOGO_HEIGHT/logoH);\n',
            '       for(int c=0;c<logoW;c++){\n',
            '         int px=x+c;\n',
            '         if(px<0 || px>=DISP_W)continue;\n',
            '         int srcX=(logoW==BOOT_LOGO_WIDTH)?c:(c*BOOT_LOGO_WIDTH/logoW);\n',
            '         buffer[py*DISP_W+px]=pgm_read_word(&data[srcY*BOOT_LOGO_WIDTH+srcX]);\n',
            '       }\n',
            '     }\n',
            '   }\n',
        ]
        lines[start:end] = new_block
        with open(filepath, 'w', encoding='utf-8') as f:
            f.writelines(lines)
        print(f"Updated {filepath}")

fix_lines('firmware/src/firmware.cpp')
fix_lines('schematikIO-Export/src/firmware.cpp')
