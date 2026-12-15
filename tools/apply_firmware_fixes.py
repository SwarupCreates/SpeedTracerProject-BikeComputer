import re

def update_firmware(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read().replace('\r\n', '\n')

    # 1. PSRAM allocation for track in setup()
    old_psram = """  // 2. Initialize PSRAM FIRST so 8MB external RAM is active for framebuffer
  psramInit();"""
    new_psram = """  // 2. Initialize PSRAM FIRST so 8MB external RAM is active for framebuffer
  psramInit();
  if (psramFound()) {
    track = (TrackPoint*)ps_malloc(MAX_TRACK * sizeof(TrackPoint));
    if (track) memset(track, 0, MAX_TRACK * sizeof(TrackPoint));
  } else {
    track = (TrackPoint*)malloc(1024 * sizeof(TrackPoint));
  }"""
    if old_psram in content and 'track = (TrackPoint*)ps_malloc' not in content:
        content = content.replace(old_psram, new_psram)
        print(f'Added track allocation to {filepath}')

    # 2. Reset elevation & track accumulators in saveActivity()
    old_save = """  resetMaxSpeedTracker();
  resetFusedHeading();
  uiRevision++;"""
    new_save = """  resetMaxSpeedTracker();
  resetFusedHeading();
  trackLen = 0;
  distAccum = 0;
  ride.distanceKm = 0;
  ride.elevationGainM = 0;
  ride.elapsedSec = 0;
  uiRevision++;"""
    if old_save in content and 'ride.elevationGainM = 0;' not in content[:content.find('static void heartCard')]:
        content = content.replace(old_save, new_save)
        print(f'Added saveActivity resets to {filepath}')

    # 3. Reset elevation in toggleRide()
    # (toggleRide is in quick_settings.h, we will update it too)

    # 4. Elevation gain filtering (lines 2344-2368)
    old_elev_block = re.search(r'  // 2\.5m climb hysteresis filter on ride\.altM.*?\n  \}\n  \}', content, re.DOTALL)
    if old_elev_block:
        new_elev_block = """  // Filtered climb hysteresis filter on ride.altM (1Hz sample, horizontal movement required)
  static uint32_t s_lastElevCheckMs = 0;
  static float s_elevMin = 0.0f, s_elevMax = 0.0f;
  static bool s_elevInit = false;
  if (!rideStarted) {
    s_elevInit = false;
  } else if (!ridePaused && !autoPaused && isfinite(ride.altM) && ride.altM > -100.0f && (millis() - s_lastElevCheckMs >= 1000)) {
    s_lastElevCheckMs = millis();
    bool movingHorizontally = (ride.speedKmh >= 1.0f);
    if (!s_elevInit) {
      s_elevMin = s_elevMax = ride.altM;
      s_elevInit = true;
    } else if (movingHorizontally) {
      float threshold = bmpOk ? 2.5f : 5.0f; // Barometer vs GPS vertical hysteresis
      if (ride.altM < s_elevMin) {
        s_elevMin = ride.altM;
        s_elevMax = ride.altM;
      } else if (ride.altM > s_elevMax) {
        if (ride.altM - s_elevMin >= threshold) {
          ride.elevationGainM += (ride.altM - s_elevMin);
          s_elevMin = ride.altM;
          s_elevMax = ride.altM;
        } else {
          s_elevMax = ride.altM;
        }
      } else if (s_elevMax - ride.altM >= (threshold * 0.75f)) {
        s_elevMin = ride.altM;
        s_elevMax = ride.altM;
      }
    }
  }"""
        content = content[:old_elev_block.start()] + new_elev_block + content[old_elev_block.end():]
        print(f'Replaced elevation hysteresis in {filepath}')

    # 5. Auto-pause walking thresholds (lines 2216-2226)
    old_pause_thresh = "float pauseSpeedThreshold = runningMode ? 0.7f : 1.2f;"
    new_pause_thresh = "float pauseSpeedThreshold = runningMode ? 0.4f : 1.0f;"
    old_resume_thresh = "float resumeSpeedThreshold = runningMode ? 1.2f : 2.0f;"
    new_resume_thresh = "float resumeSpeedThreshold = runningMode ? 0.7f : 1.4f;"

    if old_pause_thresh in content:
        content = content.replace(old_pause_thresh, new_pause_thresh)
    if old_resume_thresh in content:
        content = content.replace(old_resume_thresh, new_resume_thresh)

    # Auto-resume on coordinate displacement when autoPaused
    old_displace_check = """          bool highSpeedConfirm = (curSpd >= highSpeedThreshold && moveDuration >= 800);
          bool normalConfirm = (moveDuration >= 1200 && displacementOk);"""
    new_displace_check = """          bool highSpeedConfirm = (curSpd >= highSpeedThreshold && moveDuration >= 800);
          bool normalConfirm = (moveDuration >= 1000 && displacementOk);
          bool walkingDisplaceConfirm = (dispMeters >= 2.5f);
          if (walkingDisplaceConfirm) normalConfirm = true;"""
    if old_displace_check in content:
        content = content.replace(old_displace_check, new_displace_check)
        print(f'Updated auto-resume in {filepath}')

    # Write back with CRLF
    with open(filepath, 'w', encoding='utf-8', newline='\r\n') as out:
        out.write(content)
    print(f'Saved {filepath}')

update_firmware('firmware/src/firmware.cpp')
update_firmware('schematikIO-Export/src/firmware.cpp')

def update_qs_resets(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read().replace('\r\n', '\n')
    
    old_tgl = "distAccum=0; trackLen=0; ride.distanceKm=0;ride.elapsedSec=0;"
    new_tgl = "distAccum=0; trackLen=0; ride.distanceKm=0;ride.elevationGainM=0;ride.elapsedSec=0;"
    if old_tgl in content:
        content = content.replace(old_tgl, new_tgl)
        with open(filepath, 'w', encoding='utf-8', newline='\r\n') as out:
            out.write(content)
        print(f'Updated toggleRide in {filepath}')

update_qs_resets('firmware/src/quick_settings.h')
update_qs_resets('schematikIO-Export/src/quick_settings.h')
