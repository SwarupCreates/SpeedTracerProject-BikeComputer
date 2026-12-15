def insert_end_confirm(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        c = f.read()

    target = 'static void drawActivityControlsScreen() {\n  statusBar();'
    replacement = '''static void drawEndConfirmScreen() {
  statusBar();
  uint16_t fgCol = uiFg();
  uint16_t cardBg = darkTheme ? 0x18C3 : 0xEF5D;

  // Prominent Red Stop / Warning Badge Disc
  display.fillCircle(120, 64, 24, 0xF800);
  display.fillRect(118, 50, 4, 18, 0xFFFF);
  display.fillCircle(120, 74, 2, 0xFFFF);

  // Large Bold Title
  centeredLabel(8, 98, 224, runningMode ? "END RUN?" : "END RIDE?", 3, fgCol);

  // Activity Summary Metrics Subtitle
  String summaryStr = durationText() + "  |  " + (rideStarted || activityPoints ? String(ride.distanceKm, 2) + " KM" : "0.00 KM");
  centeredLabel(8, 130, 224, summaryStr, 1, TEAL);

  // Big Capsule Button 1: Save & Finish (Solid Red, 224x54, R=27)
  display.fillRoundRect(8, 166, 224, 54, 27, 0xF800);
  centeredLabel(8, 184, 224, "Save & Finish", 2, 0xFFFF);

  // Big Capsule Button 2: Resume Activity (Card Bg, 224x54, R=27)
  display.fillRoundRect(8, 230, 224, 54, 27, cardBg);
  centeredLabel(8, 248, 224, "Resume Activity", 2, fgCol);
}

static void drawActivityControlsScreen() {
  if (activityEndConfirm) {
    drawEndConfirmScreen();
    return;
  }
  statusBar();'''

    if target in c:
        c = c.replace(target, replacement)
    else:
        target_crlf = 'static void drawActivityControlsScreen() {\r\n  statusBar();'
        if target_crlf in c:
            replacement_crlf = replacement.replace('\n', '\r\n')
            c = c.replace(target_crlf, replacement_crlf)
        else:
            print('Could not find target in', filepath)
            return

    with open(filepath, 'w', encoding='utf-8') as f:
        f.write(c)
    print('Updated', filepath)

if __name__ == '__main__':
    insert_end_confirm('firmware/src/firmware.cpp')
    insert_end_confirm('schematikIO-Export/src/firmware.cpp')
