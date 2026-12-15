def fix_clean(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()

    # Find from 'void drawBrandLogo' to 'void showBrandLogo'
    import re
    p = r'void drawBrandLogo\(int x,int y,bool light=false[^\}]*showBrandLogo'
    # Let's replace the whole drawBrandLogo function
    old_func_pattern = re.compile(r'void drawBrandLogo\(int x,int y,bool light=false[^{]*\{.*?(?=\s*void showBrandLogo\(\))', re.DOTALL)
    
    clean_func = """void drawBrandLogo(int x,int y,bool light=false,int targetW=0,int targetH=0){
   logoLight=light;
   logoX=x;logoY=y;logoOverlay=true;
   logoW=(targetW>0)?targetW:BOOT_LOGO_WIDTH;
   logoH=(targetH>0)?targetH:BOOT_LOGO_HEIGHT;
   const uint16_t* data=light?HOME_LOGO_LIGHT_DATA:BOOT_LOGO_DATA;
   if(buffer){
     for(int r=0;r<logoH;r++){
       int py=y+r;
       if(py<0 || py>=DISP_H)continue;
       int srcY=(logoH==BOOT_LOGO_HEIGHT)?r:(r*BOOT_LOGO_HEIGHT/logoH);
       for(int c=0;c<logoW;c++){
         int px=x+c;
         if(px<0 || px>=DISP_W)continue;
         int srcX=(logoW==BOOT_LOGO_WIDTH)?c:(c*BOOT_LOGO_WIDTH/logoW);
         buffer[py*DISP_W+px]=pgm_read_word(&data[srcY*BOOT_LOGO_WIDTH+srcX]);
       }
     }
   }
 }"""
    new_content = old_func_pattern.sub(clean_func, content)
    with open(filepath, 'w', encoding='utf-8') as f:
        f.write(new_content)
    print(f"Cleaned {filepath}")

fix_clean('firmware/src/firmware.cpp')
fix_clean('schematikIO-Export/src/firmware.cpp')
