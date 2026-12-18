with open('firmware/src/quick_settings.h', 'r', encoding='utf-8') as f:
    text = f.read()

# Fix quickTap
old_tap = '''  if(gpsWaiting || gpsRadarInspector){
    return;
  }
  if(gpsWaiting && !gpsRadarInspector){gpsWaiting=false;uiRevision++;return;}
  if(countdownStart || countdownGoStart){countdownStart=0;countdownGoStart=0;uiRevision++;return;}'''

new_tap = '''  if(gpsWaiting){
    gpsWaiting = false;
    uiRevision++;
    return;
  }
  if(gpsRadarInspector){
    return;
  }
  if(countdownStart || countdownGoStart){
    countdownStart = 0;
    countdownGoStart = 0;
    uiRevision++;
    return;
  }'''

old_tap_c = old_tap.replace('\r\n', '\n')
text_c = text.replace('\r\n', '\n')
assert old_tap_c in text_c, 'old_tap not found'
text_c = text_c.replace(old_tap_c, new_tap.replace('\r\n', '\n'))

# Fix global nav functions
text_c = text_c.replace('if(quickOpen || shutdownDialog || countdownStart)return false;', 'if(quickOpen || shutdownDialog || countdownStart || countdownGoStart)return false;')
text_c = text_c.replace('if(shutdownDialog || gpsWaiting || gpsRadarInspector || countdownStart || quickOpen) return true;', 'if(shutdownDialog || gpsWaiting || gpsRadarInspector || countdownStart || countdownGoStart || quickOpen) return true;')
text_c = text_c.replace('shutdownDialog=false;gpsWaiting=false;gpsRadarInspector=false;countdownStart=0;', 'shutdownDialog=false;gpsWaiting=false;gpsRadarInspector=false;countdownStart=0;countdownGoStart=0;')
text_c = text_c.replace('else if(gpsWaiting || countdownStart){gpsWaiting=false;countdownStart=0;}', 'else if(gpsWaiting || countdownStart || countdownGoStart){gpsWaiting=false;countdownStart=0;countdownGoStart=0;}')

# Center GO
text_c = text_c.replace('centeredLabel(0, cy - 14, DISP_W, "GO!", 3, uiFg());', 'centeredLabel(0, cy - 10, DISP_W, "GO", 3, 0xFFFF);')
text_c = text_c.replace('int textW = textWidth("Go!", 3);', 'int textW = textWidth("GO", 3);')
text_c = text_c.replace('label(startX + iconW + gap, yBottom + 1, "Go!", 3, uiFg());', 'label(startX + iconW + gap, yBottom + 1, "GO", 3, uiFg());')

if '\r\n' in text:
    text_c = text_c.replace('\n', '\r\n')

with open('firmware/src/quick_settings.h', 'w', encoding='utf-8') as f:
    f.write(text_c)

print('Updated quick_settings.h successfully!')
