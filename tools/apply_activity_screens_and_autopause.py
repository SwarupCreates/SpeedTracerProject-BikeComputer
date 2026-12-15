import os

def apply_updates():
    for base in ['firmware/src', 'schematikIO-Export/src']:
        # 1. Update quick_settings.h
        qs_path = os.path.join(base, 'quick_settings.h')
        with open(qs_path, 'r', encoding='utf-8') as f:
            qs_content = f.read()

        # Add externs near top
        old_qs_top = 'bool touchReady = false, quickOpen = false, ridePaused = false;\nuint32_t pauseStart = 0;'
        new_qs_top = '''bool touchReady = false, quickOpen = false, ridePaused = false;
extern bool autoPauseEnabled, autoPaused;
extern uint32_t autoPauseStartMs, nearZeroSpeedStartMs, autoPauseOverrideGraceMs;
extern int controlSliderOffset;
extern bool controlSliderDragging;
extern int controlSliderStartX;
uint32_t pauseStart = 0;'''
        if old_qs_top in qs_content:
            qs_content = qs_content.replace(old_qs_top, new_qs_top, 1)
            print(f'Updated top of {qs_path}')
        else:
            print(f'Warning: old_qs_top not found in {qs_path}')

        # Update touch handling in quickTap
        old_tap_controls = '''      if (y >= 106 && y < 165 && x >= 6 && x < 234) {
        if (!rideStarted) requestRideStart();
        else toggleRide();
        uiRevision++;
        return;
      }

      if (y >= 170 && y < 228 && x >= 6 && x < 234) {
        if (rideStarted) {
          activityEndConfirm = true;
          uiRevision++;
        }
        return;
      }

      if (y >= 234 && y < 285 && x >= 6 && x < 234) {
        runningMode = !runningMode;
        saveActivityConfig();
        uiRevision++;
        return;
      }
      return;'''

        new_tap_controls = '''      // Row 2: Auto Pause Activity toggle (y = 102..156)
      if (y >= 102 && y < 156 && x >= 8 && x < 232) {
        autoPauseEnabled = !autoPauseEnabled;
        Preferences p;
        if (p.begin("cyclo", false)) {
          p.putBool("autoPause", autoPauseEnabled);
          p.end();
        }
        if (!autoPauseEnabled && autoPaused) {
          autoPaused = false;
          if (autoPauseStartMs > 0) {
            rideStartMs += (millis() - autoPauseStartMs);
            autoPauseStartMs = 0;
          }
        }
        uiRevision++;
        return;
      }

      // Row 3: Pause / Resume Ride (y = 166..220)
      if (y >= 166 && y < 220 && x >= 8 && x < 232) {
        if (!rideStarted) requestRideStart();
        else toggleRide();
        uiRevision++;
        return;
      }
      return;'''

        if old_tap_controls in qs_content:
            qs_content = qs_content.replace(old_tap_controls, new_tap_controls, 1)
            print(f'Updated tap controls in {qs_path}')
        else:
            print(f'Warning: old_tap_controls not found in {qs_path}')

        # Add Auto Pause override handling in quickTap
        old_tap_prefix = '  if (!quickOpen) {\n    if (currentScreen == SCR_CONTROLS) {'
        new_tap_prefix = '''  if (!quickOpen) {
    if (autoPaused && rideStarted) {
      // Tap on Override pill (y = 220..286)
      if (y >= 220 && y <= 286 && x >= 8 && x <= 232) {
        autoPaused = false;
        if (autoPauseStartMs > 0) {
          rideStartMs += (millis() - autoPauseStartMs);
          autoPauseStartMs = 0;
        }
        autoPauseOverrideGraceMs = millis() + 15000;
        nearZeroSpeedStartMs = 0;
        distAnchorLat = distAnchorLon = 0.0f;
        fitEvent(0);
        uiRevision++;
        return;
      }
      return;
    }
    if (currentScreen == SCR_CONTROLS) {'''
        if old_tap_prefix in qs_content:
            qs_content = qs_content.replace(old_tap_prefix, new_tap_prefix, 1)
            print(f'Updated auto-pause tap in {qs_path}')
        else:
            print(f'Warning: old_tap_prefix not found in {qs_path}')

        # Add controlSliderDragging in release()
        old_release_home_slider = '''    if (homeSliderDragging) {
      if (homeSliderOffset >= 85) {
        if (rideStarted) {
          welcomeOpen = false;
          currentScreen = (nav.hasDestination && routeLen > 1) ? SCR_MAP : SCR_DASH;
        } else {
          requestRideStart();
        }
      }
      homeSliderOffset = 0;
      homeSliderDragging = false;
      uiRevision++;
      rootGesture = false; sliderGesture = false; mapPanGesture = false; held = false; candidateX = -1;
      return;
    }'''

        new_release_home_slider = '''    if (homeSliderDragging) {
      if (homeSliderOffset >= 85) {
        if (rideStarted) {
          welcomeOpen = false;
          currentScreen = (nav.hasDestination && routeLen > 1) ? SCR_MAP : SCR_DASH;
        } else {
          requestRideStart();
        }
      }
      homeSliderOffset = 0;
      homeSliderDragging = false;
      uiRevision++;
      rootGesture = false; sliderGesture = false; mapPanGesture = false; held = false; candidateX = -1;
      return;
    }
    if (controlSliderDragging) {
      if (controlSliderOffset <= -85) {
        activityEndConfirm = true;
      }
      controlSliderOffset = 0;
      controlSliderDragging = false;
      uiRevision++;
      rootGesture = false; sliderGesture = false; mapPanGesture = false; held = false; candidateX = -1;
      return;
    }'''

        if old_release_home_slider in qs_content:
            qs_content = qs_content.replace(old_release_home_slider, new_release_home_slider, 1)
            print(f'Updated release slider in {qs_path}')
        else:
            print(f'Warning: old_release_home_slider not found in {qs_path}')

        # Add controlSliderDragging move handling
        old_move_slider = '''    if(sliderGesture)setBrightnessFromTouch(x);
    else if(homeSliderDragging){
      homeSliderOffset = constrain(x - homeSliderStartX, 0, 116);
      uiRevision++;
    }'''

        new_move_slider = '''    if(sliderGesture)setBrightnessFromTouch(x);
    else if(homeSliderDragging){
      homeSliderOffset = constrain(x - homeSliderStartX, 0, 116);
      uiRevision++;
    } else if(controlSliderDragging){
      controlSliderOffset = constrain(x - controlSliderStartX, -116, 0);
      uiRevision++;
    }'''

        if old_move_slider in qs_content:
            qs_content = qs_content.replace(old_move_slider, new_move_slider, 1)
            print(f'Updated move slider in {qs_path}')
        else:
            print(f'Warning: old_move_slider not found in {qs_path}')

        # Add controlSliderDragging start handling
        old_start_slider = '''      if (y >= 186 && y < 248 && x >= 4 && x <= 8 + homeSliderOffset + 116) {
        homeSliderDragging = true;
        homeSliderStartX = x;
        homeSliderOffset = 0;
      }
    } else quickTap(x, y);'''

        new_start_slider = '''      if (y >= 186 && y < 248 && x >= 4 && x <= 8 + homeSliderOffset + 116) {
        homeSliderDragging = true;
        homeSliderStartX = x;
        homeSliderOffset = 0;
      }
    } else if(!welcomeOpen && !quickOpen && currentScreen == SCR_CONTROLS && y >= 226 && y < 288 && x >= 110) {
      rootGesture = true; moved = false; startX = endX = x; startY = endY = y;
      sliderGesture = false;
      controlSliderDragging = true;
      controlSliderStartX = x;
      controlSliderOffset = 0;
    } else quickTap(x, y);'''

        if old_start_slider in qs_content:
            qs_content = qs_content.replace(old_start_slider, new_start_slider, 1)
            print(f'Updated start slider in {qs_path}')
        else:
            print(f'Warning: old_start_slider not found in {qs_path}')

        # Normalize line endings to LF
        qs_content = qs_content.replace('\r\n', '\n')
        with open(qs_path, 'w', encoding='utf-8', newline='\n') as f:
            f.write(qs_content)
        print(f'Saved {qs_path}')

apply_updates()
