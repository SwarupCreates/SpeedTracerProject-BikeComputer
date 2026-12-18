import re

def update_firmware_cpp(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        c = f.read()

    # 1. In drawDashScreen(): right-align MAX speed and MAX HR
    old_top_row = """  label(192, 38, "MAX", 1, mutedCol);
  label(180, 48, (ride.elapsedSec ? (runningMode ? paceText(ride.maxSpeedKmh) : String(ride.maxSpeedKmh, 1)) : String("--")), 2, fgCol);"""

    new_top_row = """  label(222 - textWidth("MAX", 1), 38, "MAX", 1, mutedCol);
  String maxSp = (ride.elapsedSec ? (runningMode ? paceText(ride.maxSpeedKmh) : String(ride.maxSpeedKmh, 1)) : String("--"));
  label(222 - textWidth(maxSp, 2), 48, maxSp, 2, fgCol);"""

    if old_top_row in c:
        c = c.replace(old_top_row, new_top_row)
    else:
        print(f"Warning: old_top_row not found in {filepath}")

    old_hr_max = """  label(192, 208, "MAX", 1, mutedCol);
  label(188, 222, (hrSamples ? String(hrMax) : String("--")), 2, fgCol);"""

    new_hr_max = """  label(222 - textWidth("MAX", 1), 208, "MAX", 1, mutedCol);
  String maxHrStr = (hrSamples ? String(hrMax) : String("--"));
  label(222 - textWidth(maxHrStr, 2), 222, maxHrStr, 2, fgCol);"""

    if old_hr_max in c:
        c = c.replace(old_hr_max, new_hr_max)
    else:
        print(f"Warning: old_hr_max not found in {filepath}")

    # 2. In drawMetricsScreen(): Center-align 0/1200 in Calories card
    old_cal_label = """  drawCustomIcon(display, 24, 117, ORANGE, CustomIcon::caloriesIcon, 24, 24);
  String calStr = String((int)calorieEstimate) + "/" + String(tgtCal);
  label(64, 119, calStr, 3, fgCol);
  label(222 - textWidth("KCAL", 1), 125, "KCAL", 1, mutedCol);"""

    new_cal_label = """  drawCustomIcon(display, 24, 117, ORANGE, CustomIcon::caloriesIcon, 24, 24);
  String calStr = String((int)calorieEstimate) + "/" + String(tgtCal);
  int calW = textWidth(calStr, 3);
  int calX = 8 + (224 - calW) / 2;
  label(calX, 119, calStr, 3, fgCol);
  label(220 - textWidth("KCAL", 1), 125, "KCAL", 1, mutedCol);"""

    if old_cal_label in c:
        c = c.replace(old_cal_label, new_cal_label)
    else:
        print(f"Warning: old_cal_label not found in {filepath}")

    # 3. In drawMetricsScreen(): bike icon in row 4
    old_m_bike = "drawCustomIcon(display, durStartX, 242, TEAL, runningMode ? CustomIcon::runIcon : CustomIcon::bikeIcon, 30, 30);"
    new_m_bike = "drawCustomIcon(display, durStartX, 242, TEAL, runningMode ? CustomIcon::runIconLarge : CustomIcon::bikeIconLarge, 30, 30);"
    if old_m_bike in c:
        c = c.replace(old_m_bike, new_m_bike)

    # 4. In drawAutoPauseScreen(): bike icon in Override button
    old_ap_bike = "drawCustomIcon(display, ovrStartX, 240, 0xFFFF, runningMode ? CustomIcon::runIcon : CustomIcon::bikeIcon, 30, 30);"
    new_ap_bike = "drawCustomIcon(display, ovrStartX, 240, 0xFFFF, runningMode ? CustomIcon::runIconLarge : CustomIcon::bikeIconLarge, 30, 30);"
    if old_ap_bike in c:
        c = c.replace(old_ap_bike, new_ap_bike)

    # 5. In drawControlScreen():
    # 5a. bike icon in Row 1
    old_c_bike1 = "drawCustomIcon(display, durStartX, 50, TEAL, runningMode ? CustomIcon::runIcon : CustomIcon::bikeIcon, 30, 30);"
    new_c_bike1 = "drawCustomIcon(display, durStartX, 50, TEAL, runningMode ? CustomIcon::runIconLarge : CustomIcon::bikeIconLarge, 30, 30);"
    if old_c_bike1 in c:
        c = c.replace(old_c_bike1, new_c_bike1)

    # 5b. Pause Ride text size 1 (matching Auto Pause Activity and Swipe to end)
    old_pause_text = 'label(24, 186, ridePaused ? "Resume Ride" : "Pause Ride", 2, amberText);'
    new_pause_text = 'label(24, 189, ridePaused ? "Resume Ride" : "Pause Ride", 1, amberText);'
    if old_pause_text in c:
        c = c.replace(old_pause_text, new_pause_text)

    # 5c. bike icon in Row 4 slider
    old_c_bike2 = "drawCustomIcon(display, pillX + 54, 242, 0xFFFF, runningMode ? CustomIcon::runIcon : CustomIcon::bikeIcon, 30, 30);"
    new_c_bike2 = "drawCustomIcon(display, pillX + 54, 242, 0xFFFF, runningMode ? CustomIcon::runIconLarge : CustomIcon::bikeIconLarge, 30, 30);"
    if old_c_bike2 in c:
        c = c.replace(old_c_bike2, new_c_bike2)

    # 6. Replace modal dialog with full-screen confirmation page
    full_screen_confirm_func = """static void drawEndConfirmScreen() {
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

static void drawControlScreen() {
  if (activityEndConfirm) {
    drawEndConfirmScreen();
    return;
  }
  statusBar();"""

    old_draw_control = """static void drawControlScreen() {
  statusBar();"""

    if old_draw_control in c:
        c = c.replace(old_draw_control, full_screen_confirm_func)
    else:
        print(f"Warning: old_draw_control not found in {filepath}")

    # Remove the old modal dialog inside drawControlScreen()
    old_modal = """  // Modal Dialog: End Activity Confirmation
  if (activityEndConfirm) {
    card(14, 76, 212, 148, uiCard());
    display.drawRoundRect(14, 76, 212, 148, 8, RED);
    display.drawRoundRect(15, 77, 210, 146, 7, RED);

    centeredLabel(14, 92, 212, "END ACTIVITY?", 2, RED);
    centeredLabel(14, 120, 212, "Save FIT & finish session?", 1, uiFg());

    card(26, 154, 90, 48, RED);
    centeredLabel(26, 169, 90, "CONFIRM", 2, 0xFFFF);

    card(124, 154, 90, 48, darkTheme ? 0x39E7 : 0xBDD7);
    centeredLabel(124, 169, 90, "CANCEL", 2, uiFg());
  }"""

    if old_modal in c:
        c = c.replace(old_modal, "")
    else:
        print(f"Warning: old_modal not found in {filepath}")

    with open(filepath, 'w', encoding='utf-8') as f:
        f.write(c)
    print(f"Updated {filepath}")

def update_quick_settings_h(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        c = f.read()

    # Update touch handling for activityEndConfirm full-screen big capsule buttons
    old_touch = """    if (currentScreen == SCR_CONTROLS) {
      if (activityEndConfirm) {
        if (y >= 150 && y <= 210) {
          if (x >= 24 && x <= 118) {
            activityEndConfirm = false;
            saveActivity();
            ridePaused = false;
            welcomeOpen = true;
            homePage = HOME_MAIN;
            currentScreen = SCR_DASH;
            uiRevision++;
            return;
          } else if (x >= 122 && x <= 216) {
            activityEndConfirm = false;
            uiRevision++;
            return;
          }
        }
        activityEndConfirm = false;
        uiRevision++;
        return;
      }"""

    new_touch = """    if (currentScreen == SCR_CONTROLS) {
      if (activityEndConfirm) {
        // Big Capsule Button 1: Save & Finish (y = 166..220)
        if (y >= 160 && y <= 224 && x >= 8 && x <= 232) {
          activityEndConfirm = false;
          saveActivity();
          ridePaused = false;
          welcomeOpen = true;
          homePage = HOME_MAIN;
          currentScreen = SCR_DASH;
          uiRevision++;
          return;
        }
        // Big Capsule Button 2: Resume Activity (y = 230..284)
        if (y >= 226 && y <= 288 && x >= 8 && x <= 232) {
          activityEndConfirm = false;
          uiRevision++;
          return;
        }
        // Tapping anywhere else also cancels confirmation safely
        activityEndConfirm = false;
        uiRevision++;
        return;
      }"""

    if old_touch in c:
        c = c.replace(old_touch, new_touch)
    else:
        print(f"Warning: old_touch not found in {filepath}")

    with open(filepath, 'w', encoding='utf-8') as f:
        f.write(c)
    print(f"Updated {filepath}")

if __name__ == '__main__':
    for prefix in ['firmware/src', 'schematikIO-Export/src']:
        update_firmware_cpp(f"{prefix}/firmware.cpp")
        update_quick_settings_h(f"{prefix}/quick_settings.h")
    print("All activity UI fixes applied successfully.")
