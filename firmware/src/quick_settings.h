#include "explore_nearby_mask.h"
#pragma once
#include "smooth_digits48.h"
#include "ant_sensors.h"
#include <src/libs/qrcode/qrcodegen.h>
// CST3530 protocol follows Waveshare's esp_lcd_touch_cst3530 driver.
// https://github.com/waveshareteam/Waveshare-ESP32-components
TwoWire touchBus(1);
bool touchReady = false, quickOpen = false, ridePaused = false;
extern bool autoPauseEnabled, autoPaused;
extern uint32_t autoPauseStartMs, nearZeroSpeedStartMs, autoPauseOverrideGraceMs, autoResumeMovementStartMs;
extern float autoPauseAnchorLat, autoPauseAnchorLon;
extern int controlSliderOffset;
extern bool controlSliderDragging;
extern int controlSliderStartX;
uint32_t pauseStart = 0;
int quickDetail = 0;
int quickScroll=0;
extern int brightnessPercent;
static void setBrightnessFromTouch(int x){
  int nextB = constrain(5+(x-56)*95/146,5,100);
  if (nextB != brightnessPercent) {
    brightnessPercent = nextB;
    s_brightnessDirtyMs = millis();
    if (s_brightnessDirtyMs == 0) s_brightnessDirtyMs = 1;
  }
  // GPIO5 is the board's active-high backlight; PWM keeps power controls untouched.
  analogWrite(5,(brightnessPercent*255+50)/100);
  uiRevision++;
}
bool welcomeOpen=true, shutdownDialog=false, shutdownPending=false;
uint32_t countdownStart=0;
uint32_t countdownGoStart=0;
uint32_t gpsWaitStartMs=0;
bool gpsWaiting=false;
bool gpsRadarInspector=false;
int gpsScroll=0;
int settingsScroll=0;
// Home subpages stay independent of dashboard navigation and touch calibration.
enum HomePage { HOME_MAIN, HOME_APPS, HOME_FILES, HOME_ACTIVITY, HOME_RIDES, HOME_ROUTES, HOME_SETTINGS, HOME_ACTIVITY_SETTINGS, HOME_COMPASS, HOME_MAPS, HOME_MAP_SEARCH, HOME_SENSORS, HOME_WEATHER, HOME_GPS_ASSIST, HOME_STRAVSYNC, HOME_HEARTRATE, HOME_STITCHER };
HomePage homePage=HOME_MAIN;
bool homeHeroClock = false;
static int homeSliderOffset = 0;
static bool homeSliderDragging = false;
static int homeSliderStartX = 0;
static int sensorSliderOffset = 0;
static bool sensorSliderDragging = false;
static int sensorSliderStartX = 0;
static String sensPairingName = "";

static inline uint16_t hrZoneBgColor(int hrBpm) {
  int z = calcHrZone(hrBpm);
  const HrZoneColors &zc = HR_ZONE_PALETTES[z - 1];
  return darkTheme ? zc.bgDark : zc.bgLight;
}

static inline uint16_t hrZoneFgColor(int hrBpm) {
  int z = calcHrZone(hrBpm);
  const HrZoneColors &zc = HR_ZONE_PALETTES[z - 1];
  return darkTheme ? zc.textDark : zc.textLight;
}
bool activityMapNorthUp = false;
extern bool appsListView;
extern uint8_t appsLayoutMode;
extern float distAnchorLat, distAnchorLon;
int appsScroll = 0;
const int MAX_APPS_SCROLL = 200;
int weatherScroll = 0;
int weatherSubpage = 0;
const int WEATHER_MAX_SCROLL = 245;
enum AssistUiView { ASSIST_VIEW_FORM = 0, ASSIST_VIEW_KEYBOARD, ASSIST_VIEW_GUIDE };
static AssistUiView assistView = ASSIST_VIEW_FORM;
static int assistFieldIndex = 0; // 0 = ZTP Token, 1 = Chipcode
static String assistEditBuf = "";
static int assistScroll = 0;
static int assistGuideScroll = 0;
const int ASSIST_FORM_MAX_SCROLL = 270;
const int ASSIST_GUIDE_MAX_SCROLL = 260;

static inline int getAppsMaxScroll() {
  if (appsLayoutMode == 1) return 584;       // List (13 apps)
  if (appsLayoutMode == 2) return 162;       // Honeycomb (13 apps)
  return 224;                                // 3-col Grid (13 apps, 5 rows)
}
static constexpr int16_t kHoneyPos[13][2] = {
  {  84,  94 }, // Row 0 (2): Maps
  { 156,  94 }, //            Sensors
  {  48, 156 }, // Row 1 (3): Compass
  { 120, 156 }, //            Weather
  { 192, 156 }, //            My Activities
  {  84, 218 }, // Row 2 (2): Past Routes
  { 156, 218 }, //            Settings
  {  48, 280 }, // Row 3 (3): Activity Settings
  { 120, 280 }, //            My Files
  { 192, 280 }, //            GPS Assist
  {  84, 342 }, // Row 4 (2): StravaSync
  { 156, 342 }, //            HeartRate
  { 120, 404 }  // Row 5 (1): Stitcher
};
static int appsPage = 0;
static double mapViewerLat = 0.0;
static double mapViewerLon = 0.0;
static int mapViewerZoom = 2; // 1..4
static bool mapAutoFollow = true; // Stays locked to user center until user explicitly pans away
static String mapSearchLat = "";
static String mapSearchLon = "";
static int mapSearchField = 0; // 0 for LAT, 1 for LON
static bool mapHasDest = false;
static double mapDestLat = 0.0;
static double mapDestLon = 0.0;
static bool mapSelfLocOpen = false;
static bool mapOptionsOpen = false;
static bool mapSavePlaceKbOpen = false;
static String mapSavePlaceName = "";
static double mapSaveLat = 0.0;
static double mapSaveLon = 0.0;
static String mapSaveToastMsg = "";
static uint32_t mapSaveToastMs = 0;
static bool mapSaveToastErr = false;
static bool mapSaveReturnToOptions = true;

static inline int activeCadenceRpmForAnim() {
  if (bleCadReady && bleCad > 0) return (int)bleCad;
  if (sensors.cadencePhysical && (millis() - externalSensorMs < 5000UL) && ride.cadenceRpm > 0) return (int)ride.cadenceRpm;
  return 0;
}

static inline bool cadenceAnimPhase() {
  int rpm = activeCadenceRpmForAnim();
  if (rpm <= 0) return false;
  uint32_t halfPeriodMs = constrain(15000UL / (uint32_t)rpm, 110UL, 450UL);
  return ((millis() / halfPeriodMs) & 1UL) != 0;
}

static inline void drawMaybeAnimatedSensorIcon(int x, int y, uint16_t color, CustomIcon ico, int w, int h) {
  bool flipH = (ico == CustomIcon::cadenceCrankIcon) && cadenceAnimPhase();
  drawCustomIcon(display, x, y, color, ico, w, h, false, flipH);
}
struct SavedPlaceItem {
  char name[36];
  double lat;
  double lon;
  long savedEpoch;
};
static const int MAX_SAVED_PLACES = 32;
static SavedPlaceItem s_savedPlaces[MAX_SAVED_PLACES];
static int s_savedPlacesCount = 0;
static bool s_savedPlacesLoaded = false;
static int mapSavedView = 0; // 0=Map, 1=Saved Places List, 2=Confirm Navigate, 3=No Network Warning, 4=Wi-Fi Manual
static int mapSavedScroll = 0;
static int mapSavedSelectedIdx = -1;
static bool mapNavWaitingNet = false;
static bool savePlaceToSd(const String& rawName, double lat, double lon, String& outSavedName);
static int mapDetailsTarget = 0; // 0 = Self Loc Details, 1 = Dropped Pin Details
String browserPath="/", browserError, selectedFile;
String browserNames[4];
bool browserDirs[4];
uint64_t browserSizes[4];
int browserDirCounts[4];
int browserPage=0, browserCount=0;
bool browserMore=false;

// File Detail page state in MY FILES
bool fileDetailOpen = false;
String fileDetailName = "";
String fileDetailPath = "";
uint64_t fileDetailSize = 0;
String fileDetailDate = "";
bool fileDetailIsFit = false;
bool fileDetailIsGpx = false;
bool fileDeleteConfirm = false;
static void drawStitchIcon(int x, int y, int sz, uint16_t col);
static void getAppLoadingMeta(HomePage page, CustomIcon &icon, uint16_t &color) {
  switch (page) {
    case HOME_MAPS:
    case HOME_MAP_SEARCH:
      icon = CustomIcon::mapAppIconLarge; color = 0x33FB; break;
    case HOME_COMPASS:
      icon = CustomIcon::compassIconLarge; color = 0xE800; break;
    case HOME_WEATHER:
      icon = CustomIcon::weatherIconLarge; color = 0x04FF; break;
    case HOME_SENSORS:
      icon = CustomIcon::msDiagnosticsIcon; color = 0x051F; break;
    case HOME_ACTIVITY:
    case HOME_RIDES:
      icon = CustomIcon::activitiesIconLarge; color = 0xFA61; break;
    case HOME_ROUTES:
      icon = CustomIcon::routeMapIconLarge; color = 0x5444; break;
    case HOME_SETTINGS:
      icon = CustomIcon::systemIconLarge; color = 0x79F7; break;
    case HOME_ACTIVITY_SETTINGS:
      icon = CustomIcon::configureIconLarge; color = 0xDBC0; break;
    case HOME_FILES:
      icon = CustomIcon::folderIconLarge; color = 0x0CA1; break;
    case HOME_GPS_ASSIST:
      icon = CustomIcon::satelliteIconLarge; color = 0x05EB; break;
    case HOME_STRAVSYNC:
      icon = CustomIcon::stravaIcon; color = 0xFA80; break;
    case HOME_HEARTRATE:
      icon = CustomIcon::msHeartIcon; color = 0xE800; break;
    case HOME_STITCHER:
      icon = CustomIcon::stitchIcon; color = 0xE320; break;
    default:
      icon = CustomIcon::activitiesIconLarge; color = 0xFA61; break;
  }
}

static void drawLoadingScreen(const char* title = "Loading asset ...", const char* subtitle = "Please wait!", HomePage targetPage = HOME_MAIN) {
  statusBar(true, true);
  display.fillRect(0, 28, 240, 292, uiBg());

  CustomIcon appIcon;
  uint16_t appColor;
  HomePage p = (targetPage != HOME_MAIN) ? targetPage : homePage;
  getAppLoadingMeta(p, appIcon, appColor);

  const int cx = 120, cy = 135;
  const int circleR = 34;

  // Circular container of that app color in the screen center
  display.fillCircle(cx, cy, circleR, appColor);

  // White app icon in the center of the circular container
  if (p == HOME_STITCHER) {
    drawStitchIcon(cx - 18, cy - 18, 36, 0xFFFF);
  } else if (appIcon == CustomIcon::stravaIcon) {
    drawCustomIcon(display, cx - 13, cy - 19, 0xFFFF, appIcon, 26, 38);
  } else {
    drawCustomIcon(display, cx - 18, cy - 18, 0xFFFF, appIcon, 36, 36);
  }

  // Display specific app loading title (font size 2 = 18pt smooth font)
  centeredLabel(10, 186, 220, (title && strlen(title) > 0) ? title : "Loading ...", 2, uiFg());
  if (subtitle && strlen(subtitle) > 0) {
    centeredLabel(10, 212, 220, subtitle, 1, uiMuted());
  }

  display.refresh();
}
static void drawScreenHeader(const char* title, CustomIcon icon, bool showBack = true) {
  if (showBack) {
    drawCustomIcon(display, 8, 33, uiFg(), CustomIcon::GoBackIcon, 20, 20);
  }
  int titleW = textWidth(title, 0);
  int iconW = 16;
  int gap = 6;
  int totalW = iconW + gap + titleW;
  int startX = (DISP_W - totalW) / 2;
  int iconY = 35;
  int textY = 37;
  drawCustomIcon(display, startX, iconY, uiFg(), icon, 16, 16);
  label(startX + iconW + gap, textY, title, 0, uiFg());
}

#include "settings_app.h"
static uint32_t s_screenBlankStartMs = 0;
static uint8_t  s_sleepTapStage = 0; // 0 = idle, 1 = tap1 down, 2 = waiting tap2
static uint32_t s_sleepTap1Ms = 0;
static uint32_t s_sleepTap1UpMs = 0;
static int      s_sleepTap1X = -1, s_sleepTap1Y = -1;
static uint32_t s_sleepIntLowSinceMs = 0;
static void resetSleepTapState() {
  s_sleepTapStage = 0;
  s_sleepTap1Ms = 0;
  s_sleepTap1UpMs = 0;
  s_sleepTap1X = -1;
  s_sleepTap1Y = -1;
  s_sleepIntLowSinceMs = 0;
}
static void wakeScreenFromSleep(const char* reason = "touch") {
  if (!screenBlanked) return;
  screenBlanked = false;
  s_screenBlankStartMs = 0;
  resetSleepTapState();
  setCpuFrequencyMhz(240);
  brightnessPercent = constrain(brightnessPercent, 5, 100);
  analogWrite(5, (brightnessPercent * 255 + 50) / 100);
  lastTouchActivityMs = millis();
  if (screenLockEnabled && !screenLocked) {
    screenLocked = true;
    lockScreenMode = LOCK_HERO;
    pinInput = "";
    pinError = false;
  }
  uiRevision++;
  Serial.printf("[WAKE] via %s (locked=%d)\n", reason ? reason : "unknown", (int)screenLocked);
}

static String storageSize(uint64_t n){
  if(n>=1073741824ULL)return String((double)n/1073741824.0,1)+"GB";
  if(n>=1048576)return String((double)n/1048576.0,1)+"MB";
  if(n>=1024)return String((unsigned long)(n/1024))+"KB";
  return String((unsigned long)n)+"B";
}

static int countFilesInDir(const String& path) {
  if (!sdOk) return 0;
  File dir = SD_MMC.open(path, FILE_READ);
  if (!dir || !dir.isDirectory()) { if (dir) dir.close(); return 0; }
  int count = 0;
  while (true) {
    File entry = dir.openNextFile();
    if (!entry) break;
    if (!entry.isDirectory()) {
      count++;
    }
    entry.close();
  }
  dir.close();
  return count;
}
static String fitBrowserText(String text,int width){
  while(text.length() && textWidth(text,1)>width)text.remove(text.length()-1);
  return text;
}
static String fitEllipsisText(String text, int size, int maxW) {
  if (textWidth(text, size) <= maxW) return text;
  while (text.length() > 1 && textWidth(text + "...", size) > maxW) {
    text.remove(text.length() - 1);
  }
  text.trim();
  return text + "...";
}
static String truncateHeading(String text, int maxChars = 16) {
  if (text.length() > maxChars) {
    if (maxChars > 3) {
      String sub = text.substring(0, maxChars - 3);
      sub.trim();
      return sub + "...";
    }
    return text.substring(0, maxChars);
  }
  return text;
}
static void loadBrowser(){
  browserCount=0;browserMore=false;browserError="";selectedFile="";
  for(int i=0;i<4;i++) browserDirCounts[i]=0;
  if(!sdOk){browserError="SD card unavailable";return;}
  File dir=SD_MMC.open(browserPath,FILE_READ);
  if(!dir || !dir.isDirectory()){browserError="Folder unavailable";if(dir)dir.close();return;}
  bool isRoot = (browserPath == "/");
  int perPage = isRoot ? 4 : 3;
  int skip = browserPage * perPage;
  int index = 0;
  while(true){
    File entry=dir.openNextFile();if(!entry)break;
    if(index++<skip){entry.close();continue;}
    if(browserCount==perPage){browserMore=true;entry.close();break;}
    String name=entry.name();int slash=name.lastIndexOf('/');if(slash>=0)name=name.substring(slash+1);
    browserNames[browserCount]=name;browserDirs[browserCount]=entry.isDirectory();
    browserSizes[browserCount]=entry.size();browserCount++;entry.close();
  }
  dir.close();
  // Cache subdirectory file counts once after closing parent handle (no SD I/O during draw).
  for(int i=0;i<browserCount;i++){
    if(browserDirs[i]){
      String dirPath = (browserPath == "/" ? String("") : browserPath) + "/" + browserNames[i];
      browserDirCounts[i] = countFilesInDir(dirPath);
    }
  }
}
static void openBrowser(String path){homePage=HOME_FILES;drawLoadingScreen("Loading Files...", "Please wait!", HOME_FILES);browserPath=path;browserPage=0;fileDetailOpen=false;fileDeleteConfirm=false;loadBrowser();uiRevision++;}

static void openFileDetail(int row){
  if(row<0 || row>=browserCount) return;
  fileDetailOpen = true;
  fileDeleteConfirm = false;
  fileDetailName = browserNames[row];
  fileDetailPath = (browserPath == "/" ? String("") : browserPath) + "/" + browserNames[row];
  fileDetailSize = browserSizes[row];

  String low = fileDetailName;
  low.toLowerCase();
  fileDetailIsFit = low.endsWith(".fit");
  fileDetailIsGpx = low.endsWith(".gpx");

  fileDetailDate = "";
  File f = SD_MMC.open(fileDetailPath, FILE_READ);
  if(f){
    time_t lw = f.getLastWrite();
    if(lw > 100000){
      struct tm *tmInfo = localtime(&lw);
      if(tmInfo && tmInfo->tm_year > 80){
        char buf[32];
        snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d",
                 tmInfo->tm_year + 1900, tmInfo->tm_mon + 1, tmInfo->tm_mday,
                 tmInfo->tm_hour, tmInfo->tm_min);
        fileDetailDate = String(buf);
      }
    }
    if(fileDetailDate.isEmpty() && fileDetailIsGpx){
      char buf[513];
      int n = f.read((uint8_t*)buf, 512);
      if(n > 0){
        buf[n] = 0;
        char *t1 = strstr(buf, "<time>");
        if(t1){
          char *t2 = strstr(t1, "</time>");
          if(t2){
            *t2 = 0;
            String tStr = String(t1 + 6);
            tStr.replace("T", " ");
            tStr.replace("Z", "");
            if(tStr.length() > 16) tStr = tStr.substring(0, 16);
            fileDetailDate = tStr;
          }
        }
      }
    }
    f.close();
  }
  if(fileDetailDate.isEmpty()){
    fileDetailDate = "Unknown / SD Default";
  }
  uiRevision++;
}

static void drawFileDetail(){
  statusBar();

  // Icon & Type Header
  display.fillRoundRect(8, 36, 224, 46, 14, uiCard());
  if(fileDetailIsFit){
    drawCustomIcon(display, 20, 45, TEAL, CustomIcon::runIconLarge, 28, 28);
  } else if(fileDetailIsGpx){
    drawCustomIcon(display, 20, 45, 0x3DF7, CustomIcon::routeMapIconLarge, 28, 28);
  } else {
    drawCustomIcon(display, 20, 45, uiFg(), CustomIcon::sdCardIcon, 28, 28);
  }

  label(58, 42, fileDetailIsFit ? "FIT ACTIVITY" : fileDetailIsGpx ? "GPX ROUTE" : "SD FILE", 2, uiFg());
  label(58, 62, fileDetailIsFit ? "Recorded Activity Data" : fileDetailIsGpx ? "GPS Route Trackpoints" : "Storage File", 0, uiMuted());

  // Full file name card (multi-line wrapped)
  display.fillRoundRect(8, 88, 224, 50, 14, uiCard());
  label(16, 94, "FILE NAME", 0, TEAL);
  if(fileDetailName.length() <= 32){
    label(16, 112, fileDetailName, 1, uiFg());
  } else {
    int splitPos = 28;
    for(int i = 28; i >= 16; i--){
      if(fileDetailName[i] == '_' || fileDetailName[i] == ' ' || fileDetailName[i] == '-'){
        splitPos = i + 1;
        break;
      }
    }
    String line1 = fileDetailName.substring(0, splitPos);
    String line2 = fileDetailName.substring(splitPos);
    label(16, 108, line1, 1, uiFg());
    label(16, 122, fitBrowserText(line2, 208), 1, uiFg());
  }

  // Metadata Card: Date and Size
  display.fillRoundRect(8, 144, 224, 54, 14, uiCard());
  label(16, 150, "DATE:", 0, uiMuted());
  label(58, 150, fileDetailDate, 0, uiFg());

  label(16, 164, "SIZE:", 0, uiMuted());
  label(58, 164, storageSize(fileDetailSize) + " (" + String((unsigned long)fileDetailSize) + " B)", 0, uiFg());

  label(16, 178, "PATH:", 0, uiMuted());
  label(58, 178, fitBrowserText(fileDetailPath, 160), 0, uiMuted());

  // Action Buttons
  if (fileDetailIsGpx) {
    // 1. Primary Action: LOAD INTO MAP (y=204..242, h=38, r=19)
    display.fillRoundRect(8, 204, 224, 38, 19, 0x335F);
    display.drawRoundRect(8, 204, 224, 38, 19, 0x5C1F);
    int totalW = 16 + 8 + textWidth("LOAD INTO MAP", 2);
    int startX = 8 + (224 - totalW) / 2;
    drawCustomIcon(display, startX, 215, 0xFFFF, CustomIcon::directionIcon);
    label(startX + 24, 216, "LOAD INTO MAP", 2, 0xFFFF);

    // 2. Secondary Action: DELETE FILE (y=246..284, h=38, r=19)
    if (!fileDeleteConfirm) {
      display.fillRoundRect(8, 246, 224, 38, 19, darkTheme ? 0x2840 : uiCard());
      display.drawRoundRect(8, 246, 224, 38, 19, darkTheme ? 0x6182 : 0xF9A4);
      centeredLabel(8, 258, 224, "DELETE FILE", 2, 0xF9A4);
    } else {
      display.fillRoundRect(8, 246, 108, 38, 19, 0x4208);
      centeredLabel(8, 258, 108, "CANCEL", 1, WHITE);

      display.fillRoundRect(124, 246, 108, 38, 19, 0xF800);
      centeredLabel(124, 258, 108, "CONFIRM", 1, WHITE);
    }
  } else {
    // Non-GPX file
    if(!fileDeleteConfirm){
      display.fillRoundRect(8, 216, 224, 44, 22, 0xF800);
      centeredLabel(8, 230, 224, "DELETE FILE", 2, WHITE);
    } else {
      display.fillRoundRect(8, 216, 108, 44, 22, 0x4208);
      centeredLabel(8, 230, 108, "CANCEL", 1, WHITE);

      display.fillRoundRect(124, 216, 108, 44, 22, 0xF800);
      centeredLabel(124, 230, 108, "CONFIRM", 1, WHITE);

      centeredLabel(8, 268, 224, "Delete permanently from SD?", 0, 0xFA08);
    }
  }
}

static void requestRideStart();
static void drawGlobalNav();
#include "route_archive.h"
#include "weather_service.h"
int archiveScroll=0;
bool archiveShareOpen=false;
uint8_t archiveShareMode=0; // 0 = select mode, 1 = Hotspot QR, 2 = Home Wi-Fi QR, 3 = Direct form, 5 = FIT picker, 6 = Upload loading/result

struct StravaFitEntry {
  String path;
  String title;
  String meta;
  uint8_t sport;
  uint32_t epoch;
};
static const int MAX_STRAVA_FIT_ENTRIES = 32;
static StravaFitEntry s_stravaFits[MAX_STRAVA_FIT_ENTRIES];
static int s_stravaFitCount = 0;
static int stravaFilesScroll = 0;
static int stravaFilesMaxScroll = 0;

static void drawVirtualKeyboard(const String& headerText, const String& inputVal, const char* placeholderText = "", bool masked = false);
static bool handleVirtualKeyboardTouch(int x, int y, String& inputVal);
static void drawColoredArc(int cx, int cy, int r, float startDeg, float spanDeg, int thickness, uint16_t color);
static uint8_t detectActivitySport(const String& name, const JsonDocument* summary);
static uint32_t extractActivitySortEpoch(const String& fullPath, const String& fileName, time_t fatWrite);

static void loadStravaFitList() {
  s_stravaFitCount = 0;
  stravaFilesScroll = 0;
  if (!sdOk) { stravaFilesMaxScroll = 0; return; }
  File dir = SD_MMC.open("/activities", FILE_READ);
  if (dir && dir.isDirectory()) {
    while (true) {
      File f = dir.openNextFile();
      if (!f) break;
      if (!f.isDirectory()) {
        String n = f.name();
        int sl = n.lastIndexOf('/'); if (sl >= 0) n = n.substring(sl + 1);
        String low = n; low.toLowerCase();
        uint64_t fsize = f.size();
        if (low.endsWith(".fit") && fsize >= 1024 && s_stravaFitCount < MAX_STRAVA_FIT_ENTRIES) {
          String fullPath = "/activities/" + n;
          if (!low.endsWith("-recovered.fit")) {
            String recPath = fullPath.substring(0, fullPath.length() - 4) + "-recovered.fit";
            if (SD_MMC.exists(recPath)) { f.close(); continue; }
          }
          String base = n.substring(0, n.length() - 4);
          String sumPath = "/activities/" + base + ".summary.json";
          String titleStr = "";
          String distStr = "";
          uint8_t sp = detectActivitySport(base, nullptr);
          uint32_t epoch = extractActivitySortEpoch(fullPath, n, f.getLastWrite());
          File sf = SD_MMC.open(sumPath, FILE_READ);
          if (sf) {
            JsonDocument doc;
            if (!deserializeJson(doc, sf)) {
              sp = detectActivitySport(base, &doc);
              if (doc["title"].is<const char*>() && strlen(doc["title"].as<const char*>()) > 0) {
                titleStr = String(doc["title"].as<const char*>());
              }
              float dkm = doc["distanceKm"] | 0.0f;
              if (dkm > 0.001f) distStr = String(dkm, 2) + "km";
            }
            sf.close();
          }
          String cleanBase = base;
          cleanBase.replace("-recovered", "");
          if (titleStr.length() == 0) {
            String lowB = cleanBase; lowB.toLowerCase();
            if ((lowB.startsWith("ride-") || lowB.startsWith("walk-") || lowB.startsWith("run-") || lowB.startsWith("activity-")) && epoch > 946684800) {
              time_t ep = (time_t)epoch;
              struct tm lt;
              localtime_r(&ep, &lt);
              int h = lt.tm_hour;
              String tod = (h >= 5 && h < 12) ? "Morning" : ((h >= 12 && h < 17) ? "Afternoon" : ((h >= 17 && h < 21) ? "Evening" : "Night"));
              titleStr = tod + (sp == SPORT_WALK ? " Walk" : (sp == SPORT_RUN ? " Run" : " Ride"));
            } else {
              titleStr = cleanBase;
              titleStr.replace("_", " ");
            }
          }
          String metaStr = "";
          if (epoch > 946684800) {
            time_t ep = (time_t)epoch;
            struct tm lt;
            localtime_r(&ep, &lt);
            char db[20];
            strftime(db, sizeof(db), "%d %b %I:%M%p", &lt);
            if (db[7] == '0') memmove(db + 7, db + 8, strlen(db + 8) + 1);
            metaStr = String(db);
          }
          if (distStr.length() > 0) {
            if (metaStr.length() > 0) metaStr += " ";
            metaStr += distStr;
          } else {
            String szStr = (fsize >= 1024) ? (String((unsigned long)(fsize / 1024)) + "KB") : (String((unsigned long)fsize) + "B");
            if (metaStr.length() > 0) metaStr += " ";
            metaStr += szStr;
          }
          s_stravaFits[s_stravaFitCount].path = fullPath;
          s_stravaFits[s_stravaFitCount].title = titleStr;
          s_stravaFits[s_stravaFitCount].meta = metaStr;
          s_stravaFits[s_stravaFitCount].sport = sp;
          s_stravaFits[s_stravaFitCount].epoch = epoch;
          s_stravaFitCount++;
        }
      }
      f.close();
    }
    dir.close();
  }
  for (int i = 0; i < s_stravaFitCount - 1; i++) {
    for (int j = i + 1; j < s_stravaFitCount; j++) {
      bool takeJ = (s_stravaFits[j].epoch != s_stravaFits[i].epoch)
                 ? (s_stravaFits[j].epoch > s_stravaFits[i].epoch)
                 : (s_stravaFits[j].path > s_stravaFits[i].path);
      if (takeJ) {
        StravaFitEntry tmp = s_stravaFits[i];
        s_stravaFits[i] = s_stravaFits[j];
        s_stravaFits[j] = tmp;
      }
    }
  }
  stravaFilesMaxScroll = max(0, s_stravaFitCount * 62 - 210);
}
const int ARCHIVE_MAX_SCROLL=370;
static int activitySettingsScroll = 0;
static const int ACT_SET_MAX_SCROLL = 328;
static int getArchiveMaxScroll();
// Dedicated activity/route library, independent of the general file browser.
String libraryNames[4],libraryPaths[4],librarySelection,libraryMessage;
static HomePage prevActivityPage = HOME_APPS;
static String prevActivitySelection = "";
uint64_t librarySizes[4];
uint32_t libraryEpochs[4];
int libraryCount=0,libraryPage=0;
bool libraryMore=false;
uint64_t librarySelectedSize=0;

static void loadAndStitchSelectedRoute() {
  if (previewLen < 2) return;
  bool hasGps = (ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && ride.lat != 0.0f);
  float curLat = hasGps ? (float)ride.lat : (float)preview[0].lat;
  float curLon = hasGps ? (float)ride.lon : (float)preview[0].lon;
  float startLat = (float)preview[0].lat;
  float startLon = (float)preview[0].lon;
  float distM = hasGps ? (haversineKm(curLat, curLon, startLat, startLon) * 1000.0f) : 0.0f;

  drawLoadingScreen("Preparing Route...", hasGps ? "Stitching to your location" : "Loading saved route", HOME_MAPS);

  if (distM >= 40.0f) {
    const int maxLeadIn = 64;
    RoutePoint leadIn[maxLeadIn];
    int leadInLen = AsyncNavRouting::fetchOnlineLeadIn(curLat, curLon, startLat, startLon, leadIn, maxLeadIn);

    int count = 0;
    for (int i = 0; i < leadInLen - 1 && count < MAX_ROUTE; i++) {
      route[count++] = leadIn[i];
    }
    int availableForGpx = MAX_ROUTE - count;
    int gpxStride = 1;
    if (previewLen > availableForGpx) {
      gpxStride = (previewLen + availableForGpx - 1) / availableForGpx;
      if (gpxStride < 1) gpxStride = 1;
    }
    for (int i = 0; i < previewLen && count < MAX_ROUTE; i += gpxStride) {
      if (i == 0 && count > 0) {
        float d = haversineKm(route[count - 1].lat, route[count - 1].lon, (float)preview[i].lat, (float)preview[i].lon) * 1000.0f;
        if (d < 15.0f) continue;
      }
      route[count++] = { (float)preview[i].lat, (float)preview[i].lon };
    }
    routeLen = count;
  } else {
    routeLen = min(previewLen, MAX_ROUTE);
    for (int i = 0; i < routeLen; i++) {
      route[i] = { (float)preview[i].lat, (float)preview[i].lon };
    }
  }

  mapDestLat = route[routeLen - 1].lat;
  mapDestLon = route[routeLen - 1].lon;
  mapHasDest = true;
  mapViewerLat = curLat;
  mapViewerLon = curLon;
  mapViewerZoom = 3;
  mapAutoFollow = true;
  g_mapCache.updatePosition(mapViewerLat, mapViewerLon, 16);

  nav.routeIndex = 0;
  nav.hasDestination = true;
  nav.destLat = mapDestLat;
  nav.destLon = mapDestLon;

  AsyncNavRouting::instance().generateTbtFromRoute(route, routeLen);
  fileDetailOpen = false;
  mapOptionsOpen = false;
  homePage = HOME_MAPS;
  prevActivityPage = HOME_APPS;
  uiRevision++;
}

static uint32_t extractActivitySortEpoch(const String& fullPath, const String& fileName, time_t fatWrite) {
  int fnLen = fileName.length();
  for (int i = 0; i + 18 < fnLen; i++) {
    if (fileName[i] == '2' && fileName[i + 1] == '0' &&
        isdigit((unsigned char)fileName[i + 2]) && isdigit((unsigned char)fileName[i + 3]) &&
        fileName[i + 4] == '-' &&
        isdigit((unsigned char)fileName[i + 5]) && isdigit((unsigned char)fileName[i + 6]) &&
        fileName[i + 7] == '-' &&
        isdigit((unsigned char)fileName[i + 8]) && isdigit((unsigned char)fileName[i + 9]) &&
        (fileName[i + 10] == '-' || fileName[i + 10] == '_' || fileName[i + 10] == 'T') &&
        isdigit((unsigned char)fileName[i + 11]) && isdigit((unsigned char)fileName[i + 12]) &&
        (fileName[i + 13] == '-' || fileName[i + 13] == ':') &&
        isdigit((unsigned char)fileName[i + 14]) && isdigit((unsigned char)fileName[i + 15]) &&
        (fileName[i + 16] == '-' || fileName[i + 16] == ':') &&
        isdigit((unsigned char)fileName[i + 17]) && isdigit((unsigned char)fileName[i + 18])) {
      struct tm tmv = {};
      tmv.tm_year = fileName.substring(i, i + 4).toInt() - 1900;
      tmv.tm_mon  = fileName.substring(i + 5, i + 7).toInt() - 1;
      tmv.tm_mday = fileName.substring(i + 8, i + 10).toInt();
      tmv.tm_hour = fileName.substring(i + 11, i + 13).toInt();
      tmv.tm_min  = fileName.substring(i + 14, i + 16).toInt();
      tmv.tm_sec  = fileName.substring(i + 17, i + 19).toInt();
      tmv.tm_isdst = -1;
      time_t ep = mktime(&tmv);
      if (ep > 946684800) return (uint32_t)ep;
    }
  }
  String sumPath = companion(fullPath, ".summary.json");
  if (!SD_MMC.exists(sumPath)) {
    int sl = sumPath.lastIndexOf('/');
    String fn = (sl >= 0) ? sumPath.substring(sl + 1) : sumPath;
    if (SD_MMC.exists("/activities/" + fn)) sumPath = "/activities/" + fn;
    else if (SD_MMC.exists("/routes/" + fn)) sumPath = "/routes/" + fn;
    else sumPath = "";
  }
  if (sumPath.length() > 0) {
    File sf = SD_MMC.open(sumPath, FILE_READ);
    if (sf) {
      JsonDocument doc;
      if (!deserializeJson(doc, sf)) {
        uint32_t ep = 0;
        if (doc["startEpoch"].is<uint32_t>() && doc["startEpoch"].as<uint32_t>() > 0) {
          ep = doc["startEpoch"].as<uint32_t>();
        } else if (doc["completedEpoch"].is<uint32_t>() && doc["completedEpoch"].as<uint32_t>() > 0) {
          ep = doc["completedEpoch"].as<uint32_t>();
        }
        if (ep > 0) { sf.close(); return ep; }
      }
      sf.close();
    }
  }
  if (fatWrite > 946684800) return (uint32_t)fatWrite;
  return 0;
}

static bool isLibrary(){return homePage==HOME_ACTIVITY || homePage==HOME_RIDES || homePage==HOME_ROUTES;}
static void loadLibrary(){
  archiveShareOpen=false; archiveShareMode=0;
  libraryCount=0;libraryMore=false;libraryMessage="";librarySelection="";
  for(int i=0;i<4;i++) libraryEpochs[i]=0;
  if(!sdOk){libraryMessage="SD card unavailable";return;}
  bool routes = (homePage == HOME_ROUTES);
  struct LibSortEntry {
    char name[72];
    char path[96];
    uint64_t size;
    uint32_t epoch;
  };
  static const int MAX_LIB_SORT = 64;
  PsramScratch sortGuard(sizeof(LibSortEntry) * MAX_LIB_SORT);
  LibSortEntry* entries = (LibSortEntry*)sortGuard.p;
  if(!entries){libraryMessage="Memory unavailable";return;}
  int total = 0;
  auto scan=[&](const char* path){
    File dir=SD_MMC.open(path,FILE_READ);
    if(!dir || !dir.isDirectory()){if(dir)dir.close();return;}
    while(true){
      File f=dir.openNextFile();if(!f)break;
      String n=f.name();int slash=n.lastIndexOf('/');if(slash>=0)n=n.substring(slash+1);
      String low=n;low.toLowerCase();
      bool accept = false;
      uint64_t fsize = f.size();
      String full=String(path)+(String(path)=="/"?"":"/")+n;
      if (!f.isDirectory()) {
        if (routes) {
          // Past Routes shows strictly non-empty .gpx route files; companion .fit/duplicates stay abstracted
          if (low.endsWith(".gpx") && fsize >= 512) {
            accept = true;
            if (!low.endsWith("-recovered.gpx")) {
              String recFull = full.substring(0, full.length() - 4) + "-recovered.gpx";
              if (SD_MMC.exists(recFull)) accept = false;
            }
          }
        } else {
          // My Activities shows strictly non-empty .fit files; companion CSV/GPX/summary stay abstracted
          if (low.endsWith(".fit") && fsize >= 1024) {
            accept = true;
            // Deduplicate interrupted original <base>.fit when finalized <base>-recovered.fit exists
            if (!low.endsWith("-recovered.fit")) {
              String recFull = full.substring(0, full.length() - 4) + "-recovered.fit";
              if (SD_MMC.exists(recFull)) accept = false;
            }
          }
        }
      }
      if(activityFile && full==activityPath)accept=false; // Never offer a recording still being written.
      if(accept && total < MAX_LIB_SORT){
        auto routeStemKey = [](String s) {
          s.toLowerCase();
          if (s.endsWith("-recovered.gpx")) s = s.substring(0, s.length() - 14);
          else if (s.endsWith(".gpx")) s = s.substring(0, s.length() - 4);
          else if (s.endsWith("-recovered.fit")) s = s.substring(0, s.length() - 14);
          else if (s.endsWith(".fit")) s = s.substring(0, s.length() - 4);
          return s;
        };
        String stemKey = routeStemKey(n);
        bool dup = false;
        for(int k=0;k<total;k++){
          if(full.equals(entries[k].path) || (routes && stemKey == routeStemKey(String(entries[k].name)))){
            dup = true;
            break;
          }
        }
        if(!dup){
          LibSortEntry& e = entries[total++];
          snprintf(e.name, sizeof(e.name), "%s", n.c_str());
          snprintf(e.path, sizeof(e.path), "%s", full.c_str());
          e.size = fsize;
          e.epoch = extractActivitySortEpoch(full, n, f.getLastWrite());
        }
      }
      f.close();
    }
    dir.close();
  };
  if(routes){scan("/routes");scan("/activities");scan("/");}
  else {scan("/activities");scan("/");}
  for(int i=0;i<total-1;i++){
    for(int j=i+1;j<total;j++){
      bool takeJ = false;
      if(entries[j].epoch != entries[i].epoch) takeJ = (entries[j].epoch > entries[i].epoch);
      else takeJ = (strcmp(entries[j].name, entries[i].name) > 0);
      if(takeJ){
        LibSortEntry tmp = entries[i];
        entries[i] = entries[j];
        entries[j] = tmp;
      }
    }
  }
  int startIdx = libraryPage * 4;
  if(startIdx >= total && libraryPage > 0){
    libraryPage = max(0, (total - 1) / 4);
    startIdx = libraryPage * 4;
  }
  for(int i=startIdx; i<total && libraryCount<4; i++){
    libraryNames[libraryCount] = String(entries[i].name);
    libraryPaths[libraryCount] = String(entries[i].path);
    librarySizes[libraryCount] = entries[i].size;
    libraryEpochs[libraryCount] = entries[i].epoch;
    libraryCount++;
  }
  libraryMore = (total > startIdx + 4);
}
static void openLibrary(HomePage page){homePage=page;const char* t=(page==HOME_ROUTES)?"Loading Routes...":"Loading Activities...";drawLoadingScreen(t, "Please wait!", page);libraryPage=0;loadLibrary();uiRevision++;}
// App refresh button removed per user request
static bool refreshPending=false;
static bool showAppRefresh(){ return false; }
static void drawAppRefresh(){}
static void serviceAppRefresh(){
  static uint32_t s_lastBgWeatherCheckMs = 0;
  uint32_t nowMs = millis();
  if (nowMs - s_lastBgWeatherCheckMs < 15000UL) return;
  s_lastBgWeatherCheckMs = nowMs;
  if (!rideStarted && WiFi.status() == WL_CONNECTED && ride.gpsFixed &&
      isfinite(ride.lat) && isfinite(ride.lon) && (ride.lat != 0.0 || ride.lon != 0.0) &&
      !WeatherService::instance().isFetching() &&
      !StravaSyncService::instance().isUploading() &&
      !AssistNowService::instance().isDownloading() &&
      WeatherService::instance().isDataStale((float)ride.lat, (float)ride.lon)) {
    WeatherService::instance().fetchWeather((float)ride.lat, (float)ride.lon);
  }
}
static uint8_t detectActivitySport(const String& name, const JsonDocument* summary = nullptr) {
  if (summary && (*summary)["sport"].is<const char*>()) {
    String s = String((*summary)["sport"].as<const char*>());
    s.toLowerCase();
    if (s == "walk") return SPORT_WALK;
    if (s == "run")  return SPORT_RUN;
    if (s == "ride") return SPORT_RIDE;
  }
  String low = name;
  low.toLowerCase();
  if (low.startsWith("walk-") || low.indexOf("walk") >= 0) return SPORT_WALK;
  if (low.startsWith("run-")  || low.indexOf("run") >= 0)  return SPORT_RUN;
  if (low.startsWith("ride-") || low.indexOf("ride") >= 0) return SPORT_RIDE;
  return SPORT_RIDE;
}

static CustomIcon sportLargeIconFor(uint8_t s) {
  if (s == SPORT_WALK) return CustomIcon::walkIconLarge;
  if (s == SPORT_RUN)  return CustomIcon::runIconLarge;
  return CustomIcon::bikeIconLarge;
}
#include "stitcher_service.h"
#include "stitcher_ui.h"
static int getArchiveMaxScroll() {
  int slash = librarySelection.lastIndexOf('/');
  String fn = (slash >= 0) ? librarySelection.substring(slash + 1) : librarySelection;
  fn.replace(".fit", ""); fn.replace(".gpx", ""); fn.replace(".csv", ""); fn.replace(".json", "");
  uint8_t sp = detectActivitySport(fn, &archiveSummary);
  return (sp == SPORT_WALK || sp == SPORT_RUN) ? ARCHIVE_MAX_SCROLL : (ARCHIVE_MAX_SCROLL + 90);
}

static bool isPhoneHotspotConnected() {
  if (WiFi.status() != WL_CONNECTED) return false;
  IPAddress lip = WiFi.localIP();
  if ((lip[0] == 172 && lip[1] == 20) || (lip[0] == 192 && lip[1] == 168 && lip[2] == 43)) return true;
  String s = WiFi.SSID();
  s.toLowerCase();
  return (s.indexOf("iphone") >= 0 || s.indexOf("hotspot") >= 0 || s.indexOf("android") >= 0 || s.indexOf("pixel") >= 0 || s.indexOf("galaxy") >= 0);
}

static void drawQrCodeBox(int boxX, int boxY, int boxSize, const char* text) {
  uint8_t tempBuf[qrcodegen_BUFFER_LEN_FOR_VERSION(6)];
  uint8_t qrBuf[qrcodegen_BUFFER_LEN_FOR_VERSION(6)];
  display.fillRoundRect(boxX, boxY, boxSize, boxSize, 14, 0xFFFF);
  if (!darkTheme) display.drawRoundRect(boxX, boxY, boxSize, boxSize, 14, 0xD6BA);
  if (!text || !text[0] ||
      !qrcodegen_encodeText(text, tempBuf, qrBuf, qrcodegen_Ecc_MEDIUM, 1, 6, qrcodegen_Mask_AUTO, true)) {
    centeredLabel(boxX, boxY + boxSize / 2 - 8, boxSize, "QR ERR", 1, 0xF800);
    return;
  }
  int qrSize = qrcodegen_getSize(qrBuf);
  if (qrSize <= 0) return;
  int modPx = max(2, (boxSize - 10) / qrSize);
  int gridPx = qrSize * modPx;
  int ox = boxX + (boxSize - gridPx) / 2;
  int oy = boxY + (boxSize - gridPx) / 2;
  for (int y = 0; y < qrSize; y++) {
    for (int x = 0; x < qrSize; x++) {
      if (qrcodegen_getModule(qrBuf, x, y)) {
        display.fillRect(ox + x * modPx, oy + y * modPx, modPx, modPx, 0x0000);
      }
    }
  }
}

static void drawStravaAuthSettingsPage() {
  uint16_t cardBg = uiCard();
  uint16_t cardBorder = darkTheme ? 0x2945 : 0xD6BA;
  uint16_t stravaOrange = 0xFA80;
  uint16_t greenFg = darkTheme ? 0x5E8A : 0x04A3;
  StravaSyncService& strava = StravaSyncService::instance();

  if (settingsPage == SET_STRAVA_AUTH_KB) {
    display.fillRect(0, 0, 240, 290, uiBg());
    statusBar(true, false);
    const char* hdr = (stravaAuthField == 0) ? "Client ID" : ((stravaAuthField == 1) ? "Client Secret" : "Refresh Token");
    const char* ph  = (stravaAuthField == 0) ? "Enter Client ID..." : ((stravaAuthField == 1) ? "Enter Client Secret..." : "Enter Refresh Token...");
    drawVirtualKeyboard(hdr, stravaAuthEdit, ph, false);
    drawGlobalNav();
    return;
  }

  display.fillRect(0, 26, 240, 264, uiBg());

  // Header centered
  const char* hdrLbl = "Strava Auth";
  int hw = 16 + 8 + textWidth(hdrLbl, 2);
  int hx = (DISP_W - hw) / 2;
  drawCustomIcon(display, hx, 32, stravaOrange, CustomIcon::stravaIcon, 16, 22);
  label(hx + 24, 35, hdrLbl, 2, uiFg());

  int cap2 = textFont(2).cap;
  int cap1 = textFont(1).cap;
  const char* rowLabels[3] = {"Client ID", "Client Secret", "Refresh Token"};
  for (int i = 0; i < 3; i++) {
    int ry = 66 + i * 64;
    String cur = strava.getCredential((uint8_t)i);
    String prev = StravaSyncService::formatPreview(cur, "Enter");
    display.fillRoundRect(8, ry, 224, 54, 27, cardBg);
    if (!darkTheme) display.drawRoundRect(8, ry, 224, 54, 27, cardBorder);
    label(20, ry + (54 - cap2) / 2, rowLabels[i], 2, uiFg());
    int pw = textWidth(prev, 1);
    label(214 - pw, ry + (54 - cap1) / 2, prev, 1, cur.length() ? uiFg() : uiMuted());
  }

  bool authOk = strava.hasAuthConfig();
  centeredLabel(10, 262, 220,
                authOk ? "Auth Configured • Auto-refreshes token" : "Fill all 3 fields for direct sync",
                1, authOk ? greenFg : uiMuted());

  statusBar(true, false);
  display.fillRect(0, 286, 240, 34, uiBg());
  drawGlobalNav();
}

static void tapStravaAuthSettingsPage(int x, int y) {
  if (settingsPage == SET_STRAVA_AUTH_KB) {
    if (handleVirtualKeyboardTouch(x, y, stravaAuthEdit)) uiRevision++;
    return;
  }
  if (x >= 8 && x <= 232) {
    for (int i = 0; i < 3; i++) {
      int ry = 66 + i * 64;
      if (y >= ry && y <= ry + 54) {
        stravaAuthField = (uint8_t)i;
        stravaAuthEdit = StravaSyncService::instance().getCredential((uint8_t)i);
        settingsPage = SET_STRAVA_AUTH_KB;
        uiRevision++;
        return;
      }
    }
  }
}

static void drawStravSyncScreens() {
  uint16_t cardBg = darkTheme ? 0x18C3 : 0xEF5D;
  uint16_t cardBorder = darkTheme ? 0x2945 : 0xD6BA;
  uint16_t stravaOrange = 0xFA80;
  uint16_t greenBg = darkTheme ? 0x1A40 : 0xE7FA;
  uint16_t greenBdr = darkTheme ? 0x3460 : 0x5E8A;
  uint16_t greenFg = darkTheme ? 0x5E8A : 0x04A3;
  uint16_t redFg = darkTheme ? 0xFBAE : 0xB800;
  bool staConn = (WiFi.status() == WL_CONNECTED);
  StravaSyncService& strava = StravaSyncService::instance();

  display.fillRect(0, 0, 240, 290, uiBg());
  statusBar(true, false);

  if (archiveShareMode == 0) {
    const char* hdrLbl = (homePage == HOME_STRAVSYNC) ? "StravaSync" : "Sync to Strava";
    int hw = 16 + 8 + textWidth(hdrLbl, 2);
    int hx = (DISP_W - hw) / 2;
    drawCustomIcon(display, hx, 32, stravaOrange, CustomIcon::stravaIcon, 16, 22);
    label(hx + 24, 35, hdrLbl, 2, uiFg());

    int cap2 = textFont(2).cap;
    uint16_t hsCol = darkTheme ? 0x5EFB : 0x0395;
    uint16_t wfCol = staConn ? greenFg : (darkTheme ? 0xFD20 : 0xC800);

    // Pill 1: Mobile Hotspot (y=74..128)
    display.fillRoundRect(8, 74, 224, 54, 27, cardBg);
    if (!darkTheme) display.drawRoundRect(8, 74, 224, 54, 27, cardBorder);
    drawCustomIcon(display, 22, 89, hsCol, CustomIcon::msHotspotIcon, 24, 24);
    label(58, 74 + (54 - cap2) / 2, "Mobile Hotspot", 2, uiFg());
    drawCustomIcon(display, 206, 93, uiMuted(), CustomIcon::goNextIcon, 16, 16);

    // Pill 2: Home Wi-Fi (y=140..194)
    display.fillRoundRect(8, 140, 224, 54, 27, cardBg);
    if (!darkTheme) display.drawRoundRect(8, 140, 224, 54, 27, cardBorder);
    drawCustomIcon(display, 22, 155, wfCol, staConn ? CustomIcon::msWifiIcon : CustomIcon::msWifiOffIcon, 24, 24);
    label(58, 140 + (54 - cap2) / 2, "Home Wi-Fi", 2, uiFg());
    drawCustomIcon(display, 206, 159, uiMuted(), CustomIcon::goNextIcon, 16, 16);

    // Pill 3: Sync Directly (y=206..260)
    display.fillRoundRect(8, 206, 224, 54, 27, cardBg);
    if (!darkTheme) display.drawRoundRect(8, 206, 224, 54, 27, cardBorder);
    drawCustomIcon(display, 25, 220, stravaOrange, CustomIcon::stravaIcon, 18, 26);
    label(58, 206 + (54 - cap2) / 2, "Sync Directly", 2, uiFg());
    if (strava.hasAuthConfig()) {
      drawCustomIcon(display, 186, 225, greenFg, CustomIcon::msCheckIcon, 16, 16);
    }
    drawCustomIcon(display, 206, 225, uiMuted(), CustomIcon::goNextIcon, 16, 16);
  } else if (archiveShareMode == 3) {
    // StravaSync -> Sync Directly: Auto Sync, Manual Sync, and Strava Auth Settings shortcut
    const char* hdrLbl = "Sync Directly";
    int hw = 16 + 8 + textWidth(hdrLbl, 2);
    int hx = (DISP_W - hw) / 2;
    drawCustomIcon(display, hx, 32, stravaOrange, CustomIcon::stravaIcon, 16, 22);
    label(hx + 24, 35, hdrLbl, 2, uiFg());

    int cap2 = textFont(2).cap;
    bool authReady = strava.hasAuthConfig();

    // Row 1 (y=72..126): Auto Sync Toggle Pill
    display.fillRoundRect(8, 72, 224, 54, 27, cardBg);
    if (!darkTheme) display.drawRoundRect(8, 72, 224, 54, 27, cardBorder);
    label(22, 72 + (54 - cap2) / 2, "Auto Sync", 2, uiFg());
    drawToggleSwitch(168, 72 + 27, strava.getAutoSync());

    // Row 2 (y=138..192): Sync Manually Pill (opens .FIT picker)
    display.fillRoundRect(8, 138, 224, 54, 27, cardBg);
    if (!darkTheme) display.drawRoundRect(8, 138, 224, 54, 27, cardBorder);
    drawCustomIcon(display, 25, 152, stravaOrange, CustomIcon::stravaIcon, 18, 26);
    label(58, 138 + (54 - cap2) / 2, "Sync Manually", 2, uiFg());
    drawCustomIcon(display, 206, 157, uiMuted(), CustomIcon::goNextIcon, 16, 16);

    // Row 3 (y=204..258): Strava Auth Settings Shortcut Pill
    display.fillRoundRect(8, 204, 224, 54, 27, cardBg);
    if (!darkTheme) display.drawRoundRect(8, 204, 224, 54, 27, cardBorder);
    drawCustomIcon(display, 22, 219, uiFg(), CustomIcon::configureIconLarge, 24, 24);
    label(58, 204 + (54 - cap2) / 2, "Strava Auth", 2, uiFg());
    drawCustomIcon(display, 186, 223, authReady ? greenFg : uiMuted(),
                   authReady ? CustomIcon::msCheckIcon : CustomIcon::msWarningIcon, 16, 16);
    drawCustomIcon(display, 206, 223, uiMuted(), CustomIcon::goNextIcon, 16, 16);
  } else if (archiveShareMode == 5) {
    // FIT File Picker Page
    if (s_stravaFitCount == 0) {
      centeredLabel(0, 34, DISP_W, "Sync Manually", 2, uiFg());
      centeredLabel(12, 138, 216, "No .FIT activities found", 2, uiMuted());
    } else {
      for (int i = 0; i < s_stravaFitCount; i++) {
        int ry = 68 + i * 62 - stravaFilesScroll;
        if (ry + 54 < 58 || ry > 290) continue;
        display.fillRoundRect(8, ry, 224, 54, 27, cardBg);
        if (!darkTheme) display.drawRoundRect(8, ry, 224, 54, 27, cardBorder);
        CustomIcon spIco = (s_stravaFits[i].sport == SPORT_WALK) ? CustomIcon::walkIcon
                         : ((s_stravaFits[i].sport == SPORT_RUN) ? CustomIcon::runIcon : CustomIcon::bikeIcon);
        uint16_t spCol = (s_stravaFits[i].sport == SPORT_WALK) ? 0x2EC8
                       : ((s_stravaFits[i].sport == SPORT_RUN) ? 0xFA40 : TEAL);
        drawCustomIcon(display, 20, ry + 15, spCol, spIco, 24, 24);
        String tLbl = fitEllipsisText(s_stravaFits[i].title, 0, 126);
        String mLbl = fitEllipsisText(s_stravaFits[i].meta, 1, 126);
        label(52, ry + 11, tLbl, 0, uiFg());
        label(52, ry + 32, mLbl, 1, uiMuted());
        // Circular upload action button on right; only tapping this arrow triggers upload
        display.fillCircle(205, ry + 27, 19, stravaOrange);
        drawCustomIcon(display, 205 - 8, ry + 27 - 8, 0xFFFF, CustomIcon::goNextIcon, 16, 16);
      }
      display.fillRect(0, 28, DISP_W, 34, uiBg());
      centeredLabel(0, 34, DISP_W, "Sync Manually", 2, uiFg());
    }
  } else if (archiveShareMode == 6) {
    // Direct Upload Loading / Result Screen (auto-refreshes stale auth token & retries in background)
    const int cx = 120, cy = 120, r = 82, thicc = 6;
    uint16_t trackBg = darkTheme ? 0x2104 : 0xCE79;
    StravaSyncService::UploadState st = strava.getUploadState();

    drawColoredArc(cx, cy, r, 0.0f, 360.0f, thicc, trackBg);

    if (st == StravaSyncService::UP_UPLOADING) {
      float sweepDeg = constrain((float)strava.getProgress() * 3.6f, 45.0f, 350.0f);
      float rotDeg = -90.0f + (float)((millis() / 8UL) % 360UL);
      drawColoredArc(cx, cy, r, rotDeg, max(75.0f, sweepDeg * 0.55f), thicc, stravaOrange);
      drawCustomIcon(display, cx - 15, cy - 22, stravaOrange, CustomIcon::stravaIcon, 30, 44);
      centeredLabel(10, 222, 220, "Uploading...", 2, uiFg());
      centeredLabel(10, 248, 220, fitBrowserText(strava.getStatusMsg(), 218), 1, uiMuted());
    } else if (st == StravaSyncService::UP_SUCCEEDED) {
      drawColoredArc(cx, cy, r, 0.0f, 360.0f, thicc, greenFg);
      drawCustomIcon(display, cx - 22, cy - 22, greenFg, CustomIcon::msCheckIcon, 44, 44);
      centeredLabel(10, 222, 220, "Upload Succeeded", 2, greenFg);
      centeredLabel(10, 248, 220, fitBrowserText(strava.getStatusMsg(), 218), 1, uiMuted());
    } else {
      drawColoredArc(cx, cy, r, 0.0f, 360.0f, thicc, redFg);
      drawCustomIcon(display, cx - 22, cy - 22, redFg, CustomIcon::msCloseIcon, 44, 44);
      centeredLabel(10, 222, 220, "Upload Failed", 2, redFg);
      centeredLabel(10, 248, 220, fitBrowserText(strava.getStatusMsg(), 218), 1, uiMuted());
    }
  } else {
    // QR Code View (archiveShareMode == 1 Mobile Hotspot OR 2 Home Wi-Fi)
    bool useHotspot = (archiveShareMode == 1);
    bool canShowHomeQr = (!useHotspot && staConn);
    bool usePhoneHotspotSta = (useHotspot && isPhoneHotspotConnected());
    bool needWifiSetup = (!useHotspot && !staConn);

    const char* hdrTitle = useHotspot ? "Mobile Hotspot" : "Home Wi-Fi";
    centeredLabel(0, 32, DISP_W, hdrTitle, 2, uiFg());

    if (needWifiSetup) {
      display.fillRoundRect(12, 68, 216, 136, 24, cardBg);
      if (!darkTheme) display.drawRoundRect(12, 68, 216, 136, 24, cardBorder);
      drawCustomIcon(display, 104, 86, 0xFD20, CustomIcon::msWifiOffIcon, 32, 32);
      centeredLabel(16, 130, 208, "Wi-Fi Not Connected", 2, uiFg());
      centeredLabel(16, 160, 208, "Join Home Wi-Fi to generate QR", 0, uiMuted());

      display.fillRoundRect(8, 218, 224, 54, 27, greenBg);
      display.drawRoundRect(8, 218, 224, 54, 27, greenBdr);
      centeredLabel(8, 236, 224, "Connect Wi-Fi", 2, greenFg);
    } else {
      String qrUrl = (canShowHomeQr || usePhoneHotspotSta)
                     ? ("http://" + WiFi.localIP().toString() + "/activities")
                     : "http://192.168.4.1/activities";
      drawQrCodeBox(42, 64, 156, qrUrl.c_str());

      String netLine = (canShowHomeQr || usePhoneHotspotSta)
                       ? (String("bike: ") + portalKey)
                       : String("CycloComp / bike: ") + portalKey;
      int l1Sz = (textWidth(netLine, 0) <= 228) ? 0 : 1;
      int l2Sz = (textWidth(qrUrl, 0) <= 228) ? 0 : 1;
      centeredLabel(6, 234, 228, netLine, l1Sz, uiFg());
      centeredLabel(6, 260, 228, fitBrowserText(qrUrl, 228), l2Sz, darkTheme ? 0x5EFB : 0x0395);
    }
  }

  display.fillRect(0, 290, 240, 30, uiBg());
  drawGlobalNav();
}

static void handleStravSyncTap(int x, int y) {
  StravaSyncService& strava = StravaSyncService::instance();
  if (archiveShareMode == 0) {
    if (x >= 8 && x <= 232 && y >= 74 && y <= 128) {
      archiveShareMode = 1;
      uiRevision++;
      return;
    }
    if (x >= 8 && x <= 232 && y >= 140 && y <= 194) {
      archiveShareMode = 2;
      uiRevision++;
      return;
    }
    if (x >= 8 && x <= 232 && y >= 206 && y <= 260) {
      if (isLibrary() && archiveShareOpen && librarySelection.length() > 0) {
        strava.startUpload(librarySelection);
        archiveShareMode = 6;
      } else {
        archiveShareMode = 3;
      }
      uiRevision++;
      return;
    }
  } else if (archiveShareMode == 3) {
    if (x >= 8 && x <= 232 && y >= 72 && y <= 126) {
      strava.setAutoSync(!strava.getAutoSync());
      uiRevision++;
      return;
    }
    if (x >= 8 && x <= 232 && y >= 138 && y <= 192) {
      loadStravaFitList();
      archiveShareMode = 5;
      uiRevision++;
      return;
    }
    if (x >= 8 && x <= 232 && y >= 204 && y <= 258) {
      stravaAuthReturnToSync = true;
      homePage = HOME_SETTINGS;
      settingsPage = SET_STRAVA_AUTH;
      settingsScroll = 0;
      uiRevision++;
      return;
    }
  } else if (archiveShareMode == 5) {
    // Only the right circular arrow button triggers Strava upload so scrolling doesn't mis-tap
    if (y >= 62 && y < 290 && x >= 182 && x <= 232) {
      for (int i = 0; i < s_stravaFitCount; i++) {
        int ry = 68 + i * 62 - stravaFilesScroll;
        if (y >= ry && y <= ry + 54) {
          strava.startUpload(s_stravaFits[i].path);
          archiveShareMode = 6;
          uiRevision++;
          return;
        }
      }
    }
  } else if (archiveShareMode == 6) {
    if (!strava.isUploading()) {
      if (isLibrary() && archiveShareOpen) {
        archiveShareOpen = false;
        archiveShareMode = 0;
      } else {
        archiveShareMode = 3;
      }
      uiRevision++;
    }
  } else if (archiveShareMode == 2 && WiFi.status() != WL_CONNECTED) {
    if (x >= 8 && x <= 232 && y >= 218 && y <= 272) {
      quickOpen = true;
      quickDetail = 1;
      uiRevision++;
      return;
    }
  }
}

static void drawLibrary(){
  bool routes=homePage==HOME_ROUTES;

  if(librarySelection.length()){
    if(routes){
      int slash = librarySelection.lastIndexOf('/');
      String title = (slash >= 0) ? librarySelection.substring(slash + 1) : librarySelection;
      title.replace(".gpx", ""); title.replace(".fit", ""); title.replace(".csv", "");
      title.replace("_", " ");
      String headTitle = truncateHeading(title, 13);
      int topY = 34 - archiveScroll;
      uint16_t rCardBorder = darkTheme ? 0x2945 : 0xD69A;

      // Clean Minimal Icon + Title + Zoom Pill Header
      if (topY + 24 >= 28 && topY < 290) {
        drawCustomIcon(display, 12, topY, 0xFA40, CustomIcon::routeMapIconLarge, 24, 24);
        label(42, topY + 3, headTitle, 2, uiFg());
        const char* zTxt = (previewZoomLevel == 0) ? "ALL" :
                           (previewZoomLevel == 1) ? "1X" :
                           (previewZoomLevel == 2) ? "2X" :
                           (previewZoomLevel == 3) ? "3X" : "4X";
        uint16_t zBg = (previewZoomLevel == 0) ? uiCard() : (darkTheme ? 0x09A5 : 0xCFF7);
        uint16_t zFg = (previewZoomLevel == 0) ? uiMuted() : (darkTheme ? 0x475F : 0x0395);
        display.fillRoundRect(186, topY, 46, 24, 12, zBg);
        if (!darkTheme && previewZoomLevel == 0) display.drawRoundRect(186, topY, 46, 24, 12, rCardBorder);
        centeredLabel(186, topY + 7, 46, zTxt, 1, zFg);
      }

      // 1. Floating Rounded Map Viewport Card (224x156, R=20)
      int mapY = topY + 32;
      previewDraw(mapY, 156, true);

      auto drawRouteStatPill = [&](int px, int py, CustomIcon ico, int icoSz, uint16_t icoCol, const String& val) {
        if (py + 54 <= 28 || py >= 290) return;
        display.fillRoundRect(px, py, 108, 54, 27, uiCard());
        if (!darkTheme) display.drawRoundRect(px, py, 108, 54, 27, rCardBorder);
        int vw = textWidth(val, 2);
        int gap = 6;
        int totalW = icoSz + gap + vw;
        int sx = px + max(8, (108 - totalW) / 2);
        drawCustomIcon(display, sx, py + (54 - icoSz) / 2, icoCol, ico, icoSz, icoSz);
        label(sx + icoSz + gap, py + 19, val, 2, uiFg());
      };

      // 2. Two Minimal Icon-Based Stat Pill Rows (108x54, R=27)
      int row1Y = mapY + 164;
      String distPillStr = (previewKm >= 100.0f) ? (String((int)round(previewKm)) + "KM") : (String(previewKm, 1) + "KM");
      int tMin = (int)round((previewKm / 20.0f) * 60.0f);
      String timePillStr = (tMin >= 60) ? (String(tMin / 60) + "h" + String(tMin % 60) + "m") : (String(tMin) + "m");
      drawRouteStatPill(8,   row1Y, CustomIcon::routeMapIconLarge, 20, TEAL, distPillStr);
      drawRouteStatPill(124, row1Y, CustomIcon::speedometerIcon,   20, darkTheme ? 0x475F : 0x03D4, timePillStr);

      int row2Y = row1Y + 62;
      String gainPillStr = previewElevation ? (String((int)round(previewGain)) + "M") : "--M";
      float showGain = (archiveSummary["elevationGainM"].is<float>() && archiveSummary["elevationGainM"].as<float>() > 0.0f)
                   ? archiveSummary["elevationGainM"].as<float>()
                   : previewGain;
      float grad = (previewKm > 0.01f && previewElevation) ? ((showGain / (previewKm * 1000.0f)) * 100.0f) : 0.0f;
      String gradPillStr = (grad > 0.0f) ? (String(grad, 1) + "%") : "--%";
      drawRouteStatPill(8,   row2Y, CustomIcon::elevationIcon,     18, 0xFDC0, gainPillStr);
      drawRouteStatPill(124, row2Y, CustomIcon::gradientIconLarge, 20, 0x2EC8, gradPillStr);

      // 3. Big Action Pill Button (224x54, R=27)
      int btnY = row2Y + 62;
      if (btnY + 54 > 28 && btnY < 290) {
        display.fillRoundRect(8, btnY, 224, 54, 27, 0x335F);
        display.drawRoundRect(8, btnY, 224, 54, 27, 0x5C1F);
        const char* btnLabel = (prevActivityPage == HOME_MAPS) ? "Load Route" : "Start Route";
        int lw = textWidth(btnLabel, 2);
        int totalW = 18 + 8 + lw;
        int sx = 8 + (224 - totalW) / 2;
        drawCustomIcon(display, sx, btnY + 18, 0xFFFF, CustomIcon::directionIcon, 18, 18);
        label(sx + 26, btnY + 19, btnLabel, 2, 0xFFFF);
      }
      if (libraryMessage.length() && btnY - 14 >= 28 && btnY - 14 < 290) {
        centeredLabel(8, btnY - 14, 224, fitBrowserText(libraryMessage, 218), 1, 0xF800);
      }

      statusBar(true, false);
      display.fillRect(0, 290, 240, 30, uiBg());
      drawGlobalNav();
      return;
    }

    // Past Activity / Ride History: Shared StravSync flow
    if (archiveShareOpen) {
      drawStravSyncScreens();
      return;
    }

    // Past Activity / Ride History: Full vertically scrollable activity report
    int topY = 70 - archiveScroll;

    // Determine Activity Title & sport type
    int slash = librarySelection.lastIndexOf('/');
    String fn = (slash >= 0) ? librarySelection.substring(slash + 1) : librarySelection;
    fn.replace(".fit", ""); fn.replace(".gpx", ""); fn.replace(".csv", ""); fn.replace(".json", "");
    uint8_t actSport = detectActivitySport(fn, &archiveSummary);
    bool isWalk = (actSport == SPORT_WALK);
    bool isRun  = (actSport == SPORT_RUN);
    String titleStr;
    if (archiveSummary["title"].is<const char*>() && strlen(archiveSummary["title"].as<const char*>()) > 0) {
      titleStr = String(archiveSummary["title"].as<const char*>());
    } else if (fn.startsWith("ride-") || fn.startsWith("run-") || fn.startsWith("walk-") || fn.startsWith("activity-") || fn.startsWith("activity_") || fn.length() == 0) {
      uint32_t ep = archiveSummary["completedEpoch"] | 0;
      String tod = "Evening";
      if (ep > 0) {
        time_t t = (time_t)ep; struct tm l; localtime_r(&t, &l);
        int h = l.tm_hour;
        if (h >= 5 && h < 12) tod = "Morning";
        else if (h >= 12 && h < 17) tod = "Afternoon";
        else if (h >= 17 && h < 21) tod = "Evening";
        else tod = "Night";
      }
      titleStr = tod + (isWalk ? " Walk" : (isRun ? " Run" : " Ride"));
    } else {
      fn.replace("_", " ");
      titleStr = truncateHeading(fn, 16);
    }

    uint32_t sec = archiveSummary["movingSeconds"].is<uint32_t>() ? archiveSummary["movingSeconds"].as<uint32_t>() : (archiveSummary["seconds"].is<uint32_t>() ? archiveSummary["seconds"].as<uint32_t>() : (archiveSummary["seconds"].is<float>() ? (uint32_t)archiveSummary["seconds"].as<float>() : 0));

    // --- ROW 1: Square Map (Left) + Stacked Distance & Duration (Right) ---
    // 1A. Square Map Card (108x104)
    drawActivitySquareMap(8, topY, 108, 104);

    // 1B. Distance Card (108x48)
    if (topY + 48 >= 68 && topY < 290) {
      display.fillRoundRect(124, topY, 108, 48, 24, uiCard());
      if (!darkTheme) display.drawRoundRect(124, topY, 108, 48, 24, 0xD69A);
      float showDist = (archiveSummary["distanceKm"].is<float>() && archiveSummary["distanceKm"].as<float>() > 0.001f)
                     ? archiveSummary["distanceKm"].as<float>()
                     : previewKm;
      String distStr = (showDist > 0.001f) ? (String(showDist, 2) + "KM") : "--KM";
      centeredLabel(124, topY + 16, 108, distStr, 2, uiFg());
    }

    // 1C. Duration Card (108x48)
    int durY = topY + 56;
    if (durY + 48 >= 68 && durY < 290) {
      display.fillRoundRect(124, durY, 108, 48, 24, uiCard());
      if (!darkTheme) display.drawRoundRect(124, durY, 108, 48, 24, 0xD69A);
      String timeStr;
      if (sec >= 3600) timeStr = String(sec / 3600) + "hr " + String((sec % 3600) / 60) + "m";
      else if (sec > 0) timeStr = String(sec / 60) + "m " + String(sec % 60) + "s";
      else timeStr = "--";
      centeredLabel(124, durY + 16, 108, timeStr, 2, uiFg());
    }

    // --- ROW 2: Speed (Left) & Heart Rate (Right) ---
    int row2Y = topY + 112;
    // 2A. Speed Card (108x68) - Exact uniform 24x24 icon size
    if (row2Y + 68 >= 68 && row2Y < 290) {
      display.fillRoundRect(8, row2Y, 108, 68, 10, uiCard());
      if (!darkTheme) display.drawRoundRect(8, row2Y, 108, 68, 10, 0xD69A);
      const uint16_t speedCol = darkTheme ? 0x475F : 0x03D4; // High-contrast deep cyan in light theme, neon cyan in dark theme
      drawCustomIcon(display, 8 + (108 - 24) / 2, row2Y + 9, speedCol, CustomIcon::speedometerIcon, 24, 24);
      float avgSpd = archiveSummary["avgSpeedKmh"].is<float>() ? archiveSummary["avgSpeedKmh"].as<float>() : ((sec > 0) ? (previewKm / (sec / 3600.0f)) : 0);
      String spdStr = (isWalk || isRun)
                      ? ((avgSpd >= 0.5f) ? (paceText(avgSpd) + "/KM") : "--:--")
                      : ((avgSpd > 0) ? (String(avgSpd, 1) + "KMPH") : "--KMPH");
      centeredLabel(8, row2Y + 44, 108, spdStr, 2, uiFg());
    }

    // 2B. Heart Rate Card (108x68) - Exact uniform 24x24 icon size
    if (row2Y + 68 >= 68 && row2Y < 290) {
      display.fillRoundRect(124, row2Y, 108, 68, 10, uiCard());
      if (!darkTheme) display.drawRoundRect(124, row2Y, 108, 68, 10, 0xD69A);
      float avgHr = archiveSummary["avgHeartRate"].is<float>() ? archiveSummary["avgHeartRate"].as<float>() : 0;
      int hrVal = (int)round(avgHr);
      if (hrVal > 0) {
        int zone = calcHrZone(hrVal);
        // Zone color-coded heart icon (uniform 24x24) + Zone label (size 2), center aligned together
        String zoneStr = "Z" + String(zone);
        int zw = textWidth(zoneStr, 2);
        int totalTopW = 24 + 6 + zw;
        int hrStartX = 124 + (108 - totalTopW) / 2;
        uint16_t zCol = hrZoneFgColor(hrVal);
        drawCustomIcon(display, hrStartX, row2Y + 9, zCol, CustomIcon::heartRateIcon, 24, 24);
        label(hrStartX + 24 + 6, row2Y + 12, zoneStr, 2, zCol);
        centeredLabel(124, row2Y + 44, 108, String(hrVal) + " BPM", 2, uiFg());
      } else {
        // Neutral fallback when no heart rate reading exists (stop showing zone 3)
        drawCustomIcon(display, 124 + (108 - 24) / 2, row2Y + 9, uiMuted(), CustomIcon::heartRateIcon, 24, 24);
        centeredLabel(124, row2Y + 44, 108, "-- BPM", 2, uiMuted());
      }
    }

    // --- ROW 3: Step Count (Walk) / Elevation Gain (Run & Ride) (Left) & Calories (Right) ---
    int row3Y = topY + 188;
    // 3A. Step Count (Walk) / Elevation Gain Card (108x68) - Exact uniform 24x24 icon size
    if (row3Y + 68 >= 68 && row3Y < 290) {
      display.fillRoundRect(8, row3Y, 108, 68, 10, uiCard());
      if (!darkTheme) display.drawRoundRect(8, row3Y, 108, 68, 10, 0xD69A);
      if (isWalk) {
        uint32_t savedSteps = archiveSummary["steps"].is<uint32_t>() ? archiveSummary["steps"].as<uint32_t>()
                            : (archiveSummary["steps"].is<int>() ? (uint32_t)max(0, archiveSummary["steps"].as<int>()) : 0);
        drawCustomIcon(display, 8 + (108 - 24) / 2, row3Y + 9, 0x2EC8, CustomIcon::msStepsIcon, 24, 24);
        String stepStr = (savedSteps > 0) ? formatCompactSteps(savedSteps) : "--";
        centeredLabel(8, row3Y + 44, 108, stepStr, 2, uiFg());
      } else {
        drawCustomIcon(display, 8 + (108 - 24) / 2, row3Y + 9, 0xFDC0, CustomIcon::elevationIcon, 24, 24);
        String elevStr = previewElevation ? (String((int)previewGain) + "M") : "--M";
        centeredLabel(8, row3Y + 44, 108, elevStr, 2, uiFg());
      }
    }

    // 3B. Calories Card (108x68) - Exact uniform 24x24 icon size
    if (row3Y + 68 >= 68 && row3Y < 290) {
      display.fillRoundRect(124, row3Y, 108, 68, 10, uiCard());
      if (!darkTheme) display.drawRoundRect(124, row3Y, 108, 68, 10, 0xD69A);
      drawCustomIcon(display, 124 + (108 - 24) / 2, row3Y + 9, 0xFA80, CustomIcon::caloriesIcon, 24, 24);
      float cal = archiveSummary["caloriesEstimate"].is<float>() ? archiveSummary["caloriesEstimate"].as<float>() : 0;
      String calStr = (cal > 0) ? (String((int)cal) + " KCAL") : "-- KCAL";
      centeredLabel(124, row3Y + 44, 108, calStr, 2, uiFg());
    }

    // --- ROW 4: Heart Rate Graph Card (224x82) ---
    int hrY = topY + 264;
    drawActivityGraph(8, hrY, 224, 82, 1);

    // --- ROW 5: Speed Graph Card (224x82) ---
    int spdY = topY + 354;
    drawActivityGraph(8, spdY, 224, 82, 2);

    // --- ROW 6: Estimated Power Graph Card (224x82) ---
    int pwrY = topY + 444;
    drawActivityGraph(8, pwrY, 224, 82, 3);

    // --- ROW 7 (Cycling only): Cadence Graph Card (224x82), hidden for Walk/Run ---
    int btnY = topY + 534;
    if (!isWalk && !isRun) {
      int cadY = topY + 534;
      drawActivityGraph(8, cadY, 224, 82, 4);
      btnY = topY + 624;
    }

    // --- Sync to Strava Button (224x48) ---
    drawStravaSyncButton(8, btnY, 224, 48);

    // Fixed Top Header & Status Bar (repainted so scrolled cards never overlap)
    display.fillRect(0, 0, 240, 68, uiBg());
    statusBar(true, false);
    // Square 32x32 icon, center aligned with the 2-line title & date text beside it
    drawCustomIcon(display, 14, 32, uiFg(), sportLargeIconFor(actSport), 32, 32);
    label(52, 32, titleStr, 2, uiFg());
    label(52, 49, completedText, 0, uiMuted());

    // Fixed Bottom Navigation Bar
    display.fillRect(0, 290, 240, 30, uiBg());
    drawGlobalNav();

// Scrollbar removed per user design request
    return;
  }

  statusBar();

  if(!libraryCount){
    display.fillRoundRect(8, 38, 224, 54, 27, uiCard());
    centeredLabel(8, 56, 224, libraryMessage.length() ? libraryMessage : (routes ? "No saved routes" : "No saved activities"), 1, uiMuted());
  }
  for(int i = 0; i < libraryCount; i++){
    int y = 38 + i * 64;
    display.fillRoundRect(8, y, 224, 54, 27, uiCard());
    uint8_t sp = detectActivitySport(libraryNames[i]);
    CustomIcon icon = routes ? CustomIcon::routeMapIconLarge : sportLargeIconFor(sp);
    drawCustomIcon(display, 22, y + 13, uiFg(), icon, 28, 28);

    String raw = libraryNames[i];
    String low = raw; low.toLowerCase();
    bool isRec = (low.indexOf("-recovered.") >= 0);
    String title = raw;
    title.replace("-recovered", "");
    title.replace(".fit", ""); title.replace(".json", ""); title.replace(".gpx", ""); title.replace("_", " ");
    String szStr = storageSize(librarySizes[i]);

    if(libraryEpochs[i] > 946684800){
      time_t ep = (time_t)libraryEpochs[i];
      struct tm lt;
      localtime_r(&ep, &lt);
      String mainTitle;
      String lowT = title; lowT.toLowerCase();
      if(lowT.startsWith("ride-") || lowT.startsWith("walk-") || lowT.startsWith("run-") || lowT.startsWith("activity-")){
        int h = lt.tm_hour;
        String tod = (h >= 5 && h < 12) ? "Morning" : ((h >= 12 && h < 17) ? "Afternoon" : ((h >= 17 && h < 21) ? "Evening" : "Night"));
        mainTitle = tod + (sp == SPORT_WALK ? " Walk" : (sp == SPORT_RUN ? " Run" : " Ride"));
      } else {
        mainTitle = title;
      }
      if(mainTitle.length() > 13) mainTitle = truncateHeading(mainTitle, 13);
      label(58, y + 11, mainTitle, 2, uiFg());

      char dateBuf[32];
      strftime(dateBuf, sizeof(dateBuf), "%d %b %I:%M%p", &lt);
      if(dateBuf[7] == '0') memmove(dateBuf + 7, dateBuf + 8, strlen(dateBuf + 8) + 1);
      String sub = String(dateBuf);
      if(isRec) sub += " rec";
      label(58, y + 34, sub, 1, uiMuted());

      int sw = textWidth(szStr, 1);
      label(218 - sw, y + 34, szStr, 1, uiMuted());
    } else {
      if(title.length() > 14) title = truncateHeading(title, 14);
      label(62, y + 19, title, 2, uiFg());
      int sw = textWidth(szStr, 1);
      label(220 - sw, y + 21, szStr, 1, uiMuted());
    }
  }
}
static void libraryTap(int x,int y){
  if(librarySelection.length()){
    bool routes=homePage==HOME_ROUTES;
    if(routes){
      int topY = 34 - archiveScroll;
      int mapY = topY + 32;
      int btnY = mapY + 164 + 62 + 62;

      // 1. Zoom + Circular Button Tap (cy = mapY + 24)
      if (x >= 190 && x <= 234 && y >= mapY + 8 && y < mapY + 41) {
        if (previewZoomLevel < 4) {
          if (previewZoomLevel == 0 && previewLen > 0) {
            previewPanLat = preview[0].lat;
            previewPanLon = preview[0].lon;
            g_mapCache.updatePosition(previewPanLat, previewPanLon);
          }
          previewZoomLevel++;
          uiRevision++;
        }
        return;
      }

      // 2. Zoom - Circular Button Tap (cy = mapY + 58)
      if (x >= 190 && x <= 234 && y >= mapY + 41 && y < mapY + 75) {
        if (previewZoomLevel > 0) {
          previewZoomLevel--;
          uiRevision++;
        }
        return;
      }

      // 3. Snap to Route Start Circular Button Tap (cy = mapY + 92)
      if (x >= 190 && x <= 234 && y >= mapY + 75 && y < mapY + 109) {
        if (previewLen > 0) {
          if (previewZoomLevel == 0) previewZoomLevel = 3;
          previewPanLat = preview[0].lat;
          previewPanLon = preview[0].lon;
          g_mapCache.updatePosition(previewPanLat, previewPanLon);
          uiRevision++;
        }
        return;
      }

      // 4. Snap to Route End Circular Button Tap (cy = mapY + 126)
      if (x >= 190 && x <= 234 && y >= mapY + 109 && y <= mapY + 144) {
        if (previewLen > 0) {
          if (previewZoomLevel == 0) previewZoomLevel = 3;
          previewPanLat = preview[previewLen - 1].lat;
          previewPanLon = preview[previewLen - 1].lon;
          g_mapCache.updatePosition(previewPanLat, previewPanLon);
          uiRevision++;
        }
        return;
      }

      if(y >= btnY && y < btnY + 54 && x >= 8 && x <= 232){
        if(rideStarted){libraryMessage="Save current activity first";uiRevision++;return;}
        if(previewLen<2){libraryMessage="GPX missing or invalid";uiRevision++;return;}
        if (prevActivityPage == HOME_MAPS) {
          loadAndStitchSelectedRoute();
          return;
        }
        drawLoadingScreen("Starting Route...", "Please wait!", HOME_ROUTES);
        routeLen=previewLen;
        for(int i=0;i<routeLen;i++)route[i]={float(preview[i].lat),float(preview[i].lon)};
        nav.routeIndex=0;
        nav.hasDestination=true;
        nav.destLat=route[routeLen-1].lat;
        nav.destLon=route[routeLen-1].lon;
        snapActiveRoute();
        AsyncNavRouting::instance().generateTbtFromRoute(route, routeLen);
        mapViewerLat = route[0].lat;
        mapViewerLon = route[0].lon;
        mapDestLat = route[routeLen-1].lat;
        mapDestLon = route[routeLen-1].lon;
        mapHasDest = true;
        mapViewerZoom = 3;
        g_mapCache.updatePosition(mapViewerLat, mapViewerLon);
        currentScreen=SCR_MAP;requestRideStart();
        return;
      }
      return;
    } else {
      // Past Activity / Ride History Details
      if (archiveShareOpen) {
        handleStravSyncTap(x, y);
        return;
      }
      int topY = 70 - archiveScroll;
      int slash = librarySelection.lastIndexOf('/');
      String fn = (slash >= 0) ? librarySelection.substring(slash + 1) : librarySelection;
      fn.replace(".fit", ""); fn.replace(".gpx", ""); fn.replace(".csv", ""); fn.replace(".json", "");
      uint8_t actSp = detectActivitySport(fn, &archiveSummary);
      int btnY = topY + ((actSp == SPORT_WALK || actSp == SPORT_RUN) ? 534 : 624);
      if (x >= 8 && x <= 232 && y >= btnY && y < btnY + 48) {
        archiveShareOpen = true;
        archiveShareMode = 0;
        uiRevision++;
        return;
      }
      int mapY = topY;
      if (x >= 8 && x <= 116 && y >= mapY && y < mapY + 104) {
        String gpxPath = companion(librarySelection, ".gpx");
        if (!SD_MMC.exists(gpxPath)) {
          int slash = gpxPath.lastIndexOf('/');
          String fn = (slash >= 0) ? gpxPath.substring(slash + 1) : gpxPath;
          if (SD_MMC.exists("/activities/" + fn)) gpxPath = "/activities/" + fn;
          else if (SD_MMC.exists("/routes/" + fn)) gpxPath = "/routes/" + fn;
          else if (SD_MMC.exists("/" + fn)) gpxPath = "/" + fn;
        }
        if (SD_MMC.exists(gpxPath) || previewLen >= 2) {
          drawLoadingScreen("Loading Route...", "Please wait!", HOME_ROUTES);
          prevActivityPage = homePage;
          prevActivitySelection = librarySelection;
          homePage = HOME_ROUTES;
          librarySelection = gpxPath;
          archiveScroll = 0;
          previewZoomLevel = 0;
          previewPanLat = 0.0;
          previewPanLon = 0.0;
          loadArchive(librarySelection);
          uiRevision++;
          return;
        }
      }
      return;
    }
    return;
  }
  int row = (y - 38) / 64;
  if(y >= 38 && row >= 0 && row < libraryCount && (y - 38) % 64 < 54 && x >= 8 && x <= 232){
    bool routes = (homePage == HOME_ROUTES);
    if (routes && prevActivityPage == HOME_MAPS) {
      drawLoadingScreen("Loading Route...", "Please wait!", HOME_MAPS);
      librarySelection = libraryPaths[row];
      loadArchive(librarySelection);
      loadAndStitchSelectedRoute();
      return;
    }
    drawLoadingScreen(routes ? "Loading Route..." : "Loading Activity...", "Please wait!", homePage);
    prevActivitySelection = "";
    prevActivityPage = HOME_APPS;
    librarySelection=libraryPaths[row];
    librarySelectedSize=librarySizes[row];
    libraryMessage="";
    archiveScroll=0;
    previewZoomLevel=0;previewPanLat=0.0;previewPanLon=0.0;
    loadArchive(librarySelection);
    uiRevision++;
  }
}
// ─── Wi-Fi Connection Manager & Interactive Virtual Keyboard Declarations ───
enum WifiViewMode {
  WIFI_VIEW_LIST = 0,
  WIFI_VIEW_KEYBOARD,
  WIFI_VIEW_DETAILS
};
static WifiViewMode wifiView = WIFI_VIEW_LIST;
static String wifiTargetSsid = "";
static String wifiInputPass = "";
static bool wifiPassMasked = false;
static bool wifiKeyboardShift = false;
static bool wifiKeyboardSymbols = false;
static String wifiListSsids[MAX_SCANNED_WIFI + 1];
static int wifiPage = 0;
static int wifiListCount = 0;
static void drawWifiManagerScreen();
static bool tapWifiManager(int x, int y);

// Shared tray reserves y=290..319 on every interactive page.
static int compassSubpage = 0; // 0 = Compass, 1 = Level Mode (Clinometer)
static bool compassCalModalOpen = false;
static bool altitudeEditor = false, altitudeError = false;
static int altitudeDraft = 0;
static bool compassCalFailHint = false;
static int sensorsScroll = 0;
static int sensorsGuideSubpage = 0;
static int sensorsDetailPage = 0; // 0 = animated hero + graph, 1 = sensor details + disconnect slider
static bool globalHasNext(){
  if(quickOpen && quickDetail == 1 && wifiView == WIFI_VIEW_KEYBOARD) return true;
  if(gpsWaiting || gpsRadarInspector) return true;
  if(!welcomeOpen) return true;
  if(quickOpen || shutdownDialog || countdownStart || countdownGoStart)return false;
  if(homePage==HOME_SENSORS) {
    if (sensorsGuideSubpage >= 1 && sensorsGuideSubpage <= 4 &&
        addProtocolCat!=sensorsGuideSubpage && sensCatBind[sensorsGuideSubpage - 1].proto != PROTO_NONE &&
        sensorsDetailPage == 0) {
      return true;
    }
    return false;
  }
  if(homePage==HOME_FILES && fileDetailOpen)return false;
  if(homePage==HOME_MAPS) {
    if (mapSavedView == 4) return (wifiView == WIFI_VIEW_KEYBOARD);
    if (mapSavedView == 0 && !mapOptionsOpen) return true;
    return false;
  }
  if(homePage==HOME_MAP_SEARCH) return true;
  if(homePage==HOME_COMPASS) return !compassCalModalOpen && !altitudeEditor;
  if(homePage==HOME_WEATHER) return true;
  if(homePage==HOME_GPS_ASSIST) return (assistView == ASSIST_VIEW_KEYBOARD);
  if(homePage==HOME_SETTINGS && settingsPage == SET_STRAVA_AUTH_KB) return true;
  if(homePage==HOME_STRAVSYNC) return false;
  if(homePage==HOME_STITCHER) return stitcherHasNext();
  if(homePage==HOME_APPS) return false;
  if(isLibrary()){
    if(archiveShareOpen) return false;
    if(homePage==HOME_ROUTES && librarySelection.length()) return false;
    return librarySelection.length()?true:libraryMore;
  }
  return homePage==HOME_FILES && browserMore;
}
static void globalNext(){
  if(!globalHasNext())return;
  if(quickOpen && quickDetail == 1 && wifiView == WIFI_VIEW_KEYBOARD) {
    AsyncNavRouting::instance().setHotspotCredentials(wifiTargetSsid.c_str(), wifiInputPass.c_str());
    AsyncNavRouting::instance().requestConnectHotspot();
    wifiView = WIFI_VIEW_DETAILS;
    uiRevision++;
    return;
  }
  if(homePage == HOME_COMPASS) {
    compassSubpage = (compassSubpage == 0) ? 1 : 0;
    uiRevision++;
    return;
  }
  if(homePage == HOME_WEATHER) {
    weatherSubpage = (weatherSubpage == 0) ? 1 : 0;
    uiRevision++;
    return;
  }
  if(homePage == HOME_STITCHER) {
    stitcherNext();
    return;
  }
  if(homePage == HOME_SENSORS) {
    if (sensorsGuideSubpage >= 1 && sensorsGuideSubpage <= 4 &&
        addProtocolCat!=sensorsGuideSubpage && sensCatBind[sensorsGuideSubpage - 1].proto != PROTO_NONE &&
        sensorsDetailPage == 0) {
      sensorsDetailPage = 1;
      sensorSliderOffset = 0;
      sensorSliderDragging = false;
      uiRevision++;
    }
    return;
  }
  if(homePage == HOME_GPS_ASSIST && assistView == ASSIST_VIEW_KEYBOARD) {
    if (assistFieldIndex == 0) AssistNowService::instance().setZtpToken(assistEditBuf);
    else AssistNowService::instance().setChipcode(assistEditBuf);
    assistView = ASSIST_VIEW_FORM;
    uiRevision++;
    return;
  }
  if(homePage == HOME_SETTINGS && settingsPage == SET_STRAVA_AUTH_KB) {
    StravaSyncService::instance().setCredential(stravaAuthField, stravaAuthEdit);
    settingsPage = SET_STRAVA_AUTH;
    uiRevision++;
    return;
  }
  if(homePage == HOME_MAPS && mapSavedView == 4 && wifiView == WIFI_VIEW_KEYBOARD) {
    AsyncNavRouting::instance().setHotspotCredentials(wifiTargetSsid.c_str(), wifiInputPass.c_str());
    AsyncNavRouting::instance().requestConnectHotspot();
    wifiView = WIFI_VIEW_DETAILS;
    uiRevision++;
    return;
  }
  if(homePage == HOME_MAPS && mapSavePlaceKbOpen) {
    String savedName = "";
    if (savePlaceToSd(mapSavePlaceName, mapSaveLat, mapSaveLon, savedName)) {
      mapSaveToastMsg = "Saved: " + savedName;
      mapSaveToastErr = false;
    } else {
      mapSaveToastMsg = sdOk ? "Save failed" : "No SD card";
      mapSaveToastErr = true;
    }
    mapSaveToastMs = millis();
    mapSavePlaceKbOpen = false;
    mapOptionsOpen = false;
    uiRevision++;
    return;
  }
  if(homePage == HOME_MAPS && !mapOptionsOpen) {
    mapOptionsOpen = true;
    uiRevision++;
    return;
  }
  if(homePage == HOME_MAP_SEARCH) {
    if (mapSearchField == 0) {
      mapSearchField = 1;
      uiRevision++;
      return;
    } else {
      double lat = mapSearchLat.toDouble();
      double lon = mapSearchLon.toDouble();
      if (isfinite(lat) && isfinite(lon) && (lat != 0.0 || lon != 0.0)) {
        mapDestLat = lat;
        mapDestLon = lon;
        mapHasDest = true;
        mapViewerLat = lat;
        mapViewerLon = lon;
        mapAutoFollow = false;
        g_mapCache.updatePosition(mapViewerLat, mapViewerLon, 16);
      }
      homePage = HOME_MAPS;
      uiRevision++;
      return;
    }
  }
  if(gpsWaiting){
    gpsWaiting = false;
    countdownStart = millis();
    uiRevision++;
    return;
  }
  if(gpsRadarInspector){
    gpsScroll = (gpsScroll == 0) ? 128 : 0;
    uiRevision++;
    return;
  }
  if(!welcomeOpen){
    currentScreen = (Screen)(((int)currentScreen + 1) % SCR_COUNT);
    uiRevision++;
    return;
  }
  if(isLibrary()){
    if(archiveShareOpen){
      return;
    }
    if(librarySelection.length()){
      int maxS = getArchiveMaxScroll();
      archiveScroll = (archiveScroll < maxS / 2) ? maxS : 0;
    } else {
      libraryPage++;
      loadLibrary();
    }
  }
  else {browserPage++;loadBrowser();}
  uiRevision++;
}
static bool isHomeScreen() {
  return (welcomeOpen && homePage == HOME_MAIN && !quickOpen && !shutdownDialog && !gpsWaiting && !gpsRadarInspector && !countdownStart && !countdownGoStart && !quickDetail);
}

static bool globalHasBack(){
  if(screenLocked) return false;
  if(shutdownDialog || gpsWaiting || gpsRadarInspector || countdownStart || countdownGoStart || quickOpen) return true;
  if(!welcomeOpen) return true;
  if(homePage != HOME_MAIN) return true;
  return false;
}
static void drawGlobalNav(){
  if(screenLocked || isHomeScreen()) return;
  display.fillRect(0,290,240,30,uiBg());
  if(globalHasBack())drawCustomIcon(display,42,297,uiFg(),CustomIcon::GoBackIcon);
  drawCustomIcon(display,112,297,uiFg(),CustomIcon::HomeIcon);
  if(globalHasNext())drawCustomIcon(display,182,297,uiFg(),CustomIcon::goNextIcon);
}
static void globalHome(){
  if(shutdownPending)return;
  sensorsStopAutoScan();
  sensorsGuideSubpage = 0;
  sensorsDetailPage = 0;
  sensorsScroll = 0;
  activityEndConfirm=false;
  activityShortDiscardConfirm=false;
  fileDetailOpen=false;fileDeleteConfirm=false;
  shutdownDialog=false;gpsWaiting=false;gpsRadarInspector=false;countdownStart=0;countdownGoStart=0;
  quickOpen=false;quickDetail=0;welcomeOpen=true;homePage=HOME_MAIN;appsPage=0;appsScroll=0;
  settingsPage=SET_MAIN;settingsScroll=0;settingChangePin=false;settingFormatConfirm=false;pinInput="";
  compassSubpage = 0;
  altitudeEditor = false;
  compassCalModalOpen = false;
  compassCalFailHint = false;
  assistView = ASSIST_VIEW_FORM; assistScroll = 0; assistGuideScroll = 0;
  archiveShareOpen = false; archiveShareMode = 0;
  mapOptionsOpen = false;
  mapSavePlaceKbOpen = false;
  mapSavedView = 0;
  mapSavedScroll = 0;
  mapSavedSelectedIdx = -1;
  mapNavWaitingNet = false;
  uiRevision++;
}
static void globalBack(){
  if(shutdownPending)return;
  if(shutdownDialog){shutdownDialog=false;}
  else if(gpsWaiting || countdownStart || countdownGoStart){gpsWaiting=false;countdownStart=0;countdownGoStart=0;}
  else if(gpsRadarInspector){gpsRadarInspector=false;}
  else if(quickOpen){
    if (quickDetail == 1 && wifiView == WIFI_VIEW_KEYBOARD) {
      wifiView = WIFI_VIEW_LIST;
      uiRevision++;
      return;
    } else if (quickDetail == 1 && wifiView == WIFI_VIEW_DETAILS) {
      wifiView = WIFI_VIEW_LIST;
      uiRevision++;
      return;
    }
    if(quickDetail)quickDetail=0;
    else quickOpen=false;
  }
  else if(welcomeOpen){
    if(homePage == HOME_ACTIVITY_SETTINGS) {
      homePage = HOME_APPS;
    }
    else if(homePage == HOME_COMPASS) {
      if(altitudeEditor) { altitudeEditor = false; uiRevision++; return; }
      if(compassCalModalOpen) {
        if (compass.calibrating) compass.calibrating = false;
        compassCalModalOpen = false;
        compassCalFailHint = false;
        uiRevision++;
        return;
      }
      if(compassSubpage == 1) {
        compassSubpage = 0;
        uiRevision++;
        return;
      }
      homePage = HOME_APPS;
      return;
    }
    else if(homePage == HOME_MAPS) {
      if (mapSavedView == 4) {
        if (wifiView == WIFI_VIEW_KEYBOARD || wifiView == WIFI_VIEW_DETAILS) {
          wifiView = WIFI_VIEW_LIST;
          uiRevision++;
          return;
        }
        mapSavedView = 3;
        uiRevision++;
        return;
      }
      if (mapSavedView == 3) {
        mapSavedView = 0;
        mapNavWaitingNet = false;
        uiRevision++;
        return;
      }
      if (mapSavedView == 2) {
        mapSavedView = 1;
        uiRevision++;
        return;
      }
      if (mapSavedView == 1) {
        mapSavedView = 0;
        mapOptionsOpen = true;
        uiRevision++;
        return;
      }
      if (mapSavePlaceKbOpen) {
        mapSavePlaceKbOpen = false;
        mapOptionsOpen = mapSaveReturnToOptions;
        uiRevision++;
        return;
      }
      if (mapOptionsOpen) {
        mapOptionsOpen = false;
        uiRevision++;
        return;
      }
      if (mapSelfLocOpen) {
        mapSelfLocOpen = false;
        uiRevision++;
        return;
      }
      if (mapHasDest || routeLen > 1) {
        mapHasDest = false;
        routeLen = 0;
        nav.hasDestination = false;
        AsyncNavRouting::instance().stopNavigation();
        uiRevision++;
        return;
      }
      homePage = HOME_APPS;
      return;
    }
    else if(homePage == HOME_SENSORS) {
      if (sensorsGuideSubpage >= 1 && sensorsGuideSubpage <= 4 &&
          addProtocolCat!=sensorsGuideSubpage && sensCatBind[sensorsGuideSubpage - 1].proto != PROTO_NONE &&
          sensorsDetailPage == 1) {
        sensorsDetailPage = 0;
        sensorSliderOffset = 0;
        sensorSliderDragging = false;
      } else if (sensorsGuideSubpage > 0) {
        sensorsStopAutoScan();
        sensorsGuideSubpage = 0;
        sensorsDetailPage = 0;
        sensorsScroll = 0;
      } else {
        sensorsStopAutoScan();
        sensorsDetailPage = 0;
        homePage = HOME_APPS;
      }
      uiRevision++;
    }
    else if(homePage == HOME_WEATHER) {
      if (weatherSubpage > 0) {
        weatherSubpage = 0;
      } else {
        homePage = HOME_APPS;
      }
      weatherScroll = 0;
      uiRevision++;
      return;
    }
    else if(homePage == HOME_GPS_ASSIST) {
      if (assistView != ASSIST_VIEW_FORM) {
        assistView = ASSIST_VIEW_FORM;
        assistGuideScroll = 0;
      } else {
        homePage = HOME_APPS;
        assistScroll = 0;
      }
      uiRevision++;
      return;
    }
    else if(homePage == HOME_STRAVSYNC) {
      if (archiveShareMode == 5 || archiveShareMode == 6) {
        if (StravaSyncService::instance().isUploading()) return;
        archiveShareMode = (archiveShareMode == 6 && s_stravaFitCount > 0) ? 5 : 3;
      } else if (archiveShareMode != 0) {
        archiveShareMode = 0;
      } else {
        homePage = HOME_APPS;
      }
      uiRevision++;
      return;
    }
    else if(homePage == HOME_HEARTRATE) {
      homePage = HOME_APPS;
      uiRevision++;
      return;
    }
    else if(homePage == HOME_STITCHER) {
      stitcherBack();
      return;
    }
    else if(homePage == HOME_MAP_SEARCH) {
      if (mapSearchField == 1) {
        mapSearchField = 0;
        uiRevision++;
        return;
      } else {
        homePage = HOME_MAPS;
        uiRevision++;
        return;
      }
    }
    else if(homePage == HOME_APPS) {
      homePage = HOME_MAIN;
      appsScroll = 0;
    }
    else if(homePage == HOME_SETTINGS) {
      if (settingsPage != SET_MAIN) {
        if (settingChangePin) { settingChangePin = false; pinInput = ""; secMessage = ""; }
        else if (settingFormatConfirm) { settingFormatConfirm = false; }
        else if (settingsPage == SET_STRAVA_AUTH_KB) { settingsPage = SET_STRAVA_AUTH; }
        else if (settingsPage == SET_STRAVA_AUTH) {
          if (stravaAuthReturnToSync) {
            stravaAuthReturnToSync = false;
            homePage = HOME_STRAVSYNC;
            archiveShareMode = 3;
          } else {
            settingsPage = SET_MAIN; settingsScroll = 0;
          }
        }
        else if (settingsPage == SET_LOCK_METRIC) { settingsPage = SET_SECURITY; settingsScroll = 0; }
        else if (settingsPage == SET_FONT) { settingsPage = SET_THEME; settingsScroll = 0; }
        else if (settingsPage == SET_APPS_LAYOUT) { settingsPage = SET_THEME; }
        else if (settingsPage == SET_THEME) { settingsPage = SET_MAIN; settingsScroll = 0; }
        else { settingsPage = SET_MAIN; settingsScroll = 0; }
      } else {
        homePage = HOME_APPS;
        settingsScroll = 0;
      }
    }
    else if(isLibrary()){
      if(archiveShareOpen){
        if (archiveShareMode == 6) {
          if (StravaSyncService::instance().isUploading()) return;
          archiveShareOpen = false;
          archiveShareMode = 0;
        } else if (archiveShareMode != 0) {
          archiveShareMode = 0;
        } else {
          archiveShareOpen = false;
        }
      }else if(librarySelection.length()){
        if(prevActivitySelection.length()){
          drawLoadingScreen("Loading Activity...", "Please wait!", prevActivityPage);
          homePage = prevActivityPage;
          librarySelection = prevActivitySelection;
          prevActivitySelection = "";
          prevActivityPage = HOME_APPS;
          archiveScroll = 0;
          previewZoomLevel = 0; previewPanLat = 0.0; previewPanLon = 0.0;
          loadArchive(librarySelection);
        } else {
          librarySelection="";libraryMessage="";archiveScroll=0;
          previewZoomLevel=0;previewPanLat=0.0;previewPanLon=0.0;
        }
      }else if(libraryPage>0){
        libraryPage--;loadLibrary();
      }else {
        if (prevActivityPage == HOME_MAPS) {
          homePage = HOME_MAPS;
          prevActivityPage = HOME_APPS;
        } else {
          homePage = HOME_APPS;
        }
      }
    }
    else if(homePage==HOME_FILES && fileDetailOpen){
      fileDetailOpen=false;
      fileDeleteConfirm=false;
    }
    else if(homePage==HOME_FILES && browserPage>0){browserPage--;loadBrowser();}
    else if(homePage==HOME_FILES && browserPath!="/"){
      int slash=browserPath.lastIndexOf('/');
      browserPath=slash<=0?"/":browserPath.substring(0,slash);
      browserPage=0;loadBrowser();
    }else if(homePage==HOME_FILES){
      if (prevActivityPage == HOME_MAPS) {
        homePage = HOME_MAPS;
        prevActivityPage = HOME_APPS;
      } else {
        homePage = HOME_APPS;
      }
    }
    else homePage=HOME_MAIN;
  } else if(!welcomeOpen) {
    if(activityShortDiscardConfirm) {
      activityShortDiscardConfirm = false;
      activityEndConfirm = false;
    } else if(activityEndConfirm) {
      activityEndConfirm = false;
    } else {
      currentScreen = (Screen)(((int)currentScreen - 1 + SCR_COUNT) % SCR_COUNT);
    }
  }
  uiRevision++;
}

static void saveMapNorthUpPref() {
  Preferences p;
  if (p.begin("cyclo", false)) {
    p.putBool("mapNorthUp", activityMapNorthUp);
    p.end();
  }
}

static void saveHomeHeroPref() {
  Preferences p;
  if (p.begin("cyclo", false)) {
    p.putBool("heroClock", homeHeroClock);
    p.end();
  }
}

static void saveActivityConfig() {
  if (sportMode == SPORT_WALK) cfg.maxSpeedKmh = cfg.maxSpeedWalk;
  else if (sportMode == SPORT_RUN) cfg.maxSpeedKmh = cfg.maxSpeedRun;
  else cfg.maxSpeedKmh = cfg.maxSpeedRide;
  cfg.massConfirmed = true;
  applyVirtualPowerConfig();
  Preferences p;
  if (p.begin("cyclo", false)) {
    p.putFloat("maxSpdRide", cfg.maxSpeedRide);
    p.putFloat("maxSpdRun", cfg.maxSpeedRun);
    p.putFloat("maxSpdWalk", cfg.maxSpeedWalk);
    p.putUChar("sportMode", (uint8_t)sportMode);
    p.putInt("cntdownSec", cfg.countdownSec);
    p.putInt("tgtCalories", cfg.targetCalories);
    p.putFloat("riderMass", cfg.riderMassKg);
    p.putFloat("bikeMass", cfg.bikeMassKg);
    p.putFloat("age", cfg.ageYears);
    p.putInt("calSex", cfg.calorieSex);
    p.putBool("massSet", true);
    p.putFloat("vpCda", cfg.vpCda);
    p.putFloat("vpCrr", cfg.vpCrr);
    p.putFloat("vpLoss", cfg.vpLoss);
    p.end();
  }
}

static void drawStepperPill(int y, CustomIcon icon, uint16_t iconCol,
                            const String& valStr, const char* unitStr) {
  if (y + 54 <= 28 || y >= 290) return;
  uint16_t pillBg = darkTheme ? 0x18C3 : 0xEF5D;
  uint16_t btnBg  = darkTheme ? 0x2945 : 0xCE79;
  display.fillRoundRect(8, y, 224, 54, 27, pillBg);
  if (!darkTheme) display.drawRoundRect(8, y, 224, 54, 27, 0xD69A);

  drawCustomIcon(display, 20, y + 15, iconCol, icon, 24, 24);
  int vw = textWidth(valStr, 2);
  label(52, y + 19, valStr, 2, uiFg());
  label(52 + vw + 4, y + 22, unitStr, 1, uiMuted());

  // Circular '-' and '+' buttons (R = 18)
  display.fillCircle(166, y + 27, 18, btnBg);
  centeredLabel(148, y + 19, 36, "-", 2, uiFg());
  display.fillCircle(206, y + 27, 18, btnBg);
  centeredLabel(188, y + 19, 36, "+", 2, uiFg());
}

static void drawActivitySettingsApp() {
  display.fillRect(0, 28, DISP_W, 262, uiBg());

  uint16_t idleBg = darkTheme ? 0x18C3 : 0xEF5D;
  int sc = activitySettingsScroll;

  // Row 1 (y = 38, two 108x54, R = 27 pills): Active Sport & Start Countdown
  int y1 = 38 - sc;
  if (y1 + 54 > 28 && y1 < 290) {
    uint16_t spBg = (sportMode == SPORT_WALK) ? (darkTheme ? 0x0940 : 0xD753)
                  : ((sportMode == SPORT_RUN) ? (darkTheme ? 0x2100 : 0xFDE7) : (darkTheme ? 0x09A5 : 0xCFF7));
    uint16_t spFg = (sportMode == SPORT_WALK) ? (darkTheme ? 0x2EC8 : 0x1B60)
                  : ((sportMode == SPORT_RUN) ? (darkTheme ? ORANGE : 0xD400) : (darkTheme ? TEAL : 0x0395));
    const char* badgeText = (sportMode == SPORT_WALK) ? "WALK" : ((sportMode == SPORT_RUN) ? "RUN" : "RIDE");
    display.fillRoundRect(8, y1, 108, 54, 27, spBg);
    if (!darkTheme) display.drawRoundRect(8, y1, 108, 54, 27, spFg);
    int bw = 24 + 8 + textWidth(badgeText, 2);
    int bx = 8 + (108 - bw) / 2;
    drawCustomIcon(display, bx, y1 + 15, spFg, currentSportIcon(), 24, 24);
    label(bx + 32, y1 + 19, badgeText, 2, spFg);

    // Countdown Timer Pill (3S / 5S / 10S)
    display.fillRoundRect(124, y1, 108, 54, 27, idleBg);
    if (!darkTheme) display.drawRoundRect(124, y1, 108, 54, 27, 0xD69A);
    String cdStr = String(cfg.countdownSec) + "S";
    int cw = 18 + 8 + textWidth(cdStr, 2);
    int cx = 124 + (108 - cw) / 2;
    drawCustomIcon(display, cx, y1 + 18, 0xFA40, CustomIcon::historyIcon, 18, 18);
    label(cx + 26, y1 + 19, cdStr, 2, uiFg());
  }

  // Row 2 (y = 100): Active Sport Max Speed Limit
  {
    int spdLimit = (sportMode == SPORT_WALK) ? (int)cfg.maxSpeedWalk
                 : ((sportMode == SPORT_RUN) ? (int)cfg.maxSpeedRun : (int)cfg.maxSpeedRide);
    uint16_t spdCol = (sportMode == SPORT_WALK) ? 0x2EC8 : ((sportMode == SPORT_RUN) ? ORANGE : TEAL);
    drawStepperPill(100 - sc, CustomIcon::speedometerIcon, spdCol, String(spdLimit), "KM/H");
  }

  // Row 3 (y = 162): Target Calories
  drawStepperPill(162 - sc, CustomIcon::caloriesIcon, ORANGE, String(cfg.targetCalories), "KCAL");

  // Row 4 (y = 224): Auto-Pause | Endurance
  int y4 = 224 - sc;
  if (y4 + 54 > 28 && y4 < 290) {
    for (int i = 0; i < 2; ++i) {
      int x = 8 + 116 * i;
      bool active = i ? enduranceMode : autoPauseEnabled;
      display.fillRoundRect(x, y4, 108, 54, 19, active ? (darkTheme ? 0x0940 : 0xD753) : idleBg);
      if (!darkTheme && !active) display.drawRoundRect(x, y4, 108, 54, 19, 0xD69A);
      centeredLabel(x, y4 + 9, 108, i ? "Endurance" : "Auto pause", 0, uiFg());
      centeredLabel(x, y4 + 30, 108, active ? "ON" : "OFF", 1, active ? (darkTheme ? 0x7FE0 : 0x2400) : uiMuted());
    }
  }

  // Section Divider: Rider & Bike Power / Calorie Inputs
  int ySec = 286 - sc;
  if (ySec >= 28 && ySec + 10 <= 289) {
    centeredLabel(8, ySec, 224, "POWER & CALORIE PROFILE", 0, uiMuted());
  }

  // Row 5 (y = 304): Rider Weight (kg)
  drawStepperPill(304 - sc, CustomIcon::heartRateIcon, darkTheme ? 0xFA6A : 0xD000, String((int)lroundf(cfg.riderMassKg)), "RIDER KG");

  // Row 6 (y = 366): Bike + Gear Mass (kg)
  drawStepperPill(366 - sc, CustomIcon::msBikeIcon, darkTheme ? TEAL : 0x0395, String(cfg.bikeMassKg, 1), "BIKE KG");

  // Row 7 (y = 428): Rider Age (yrs)
  {
    int ageShow = (int)lroundf((cfg.ageYears >= 12.0f && cfg.ageYears <= 90.0f) ? cfg.ageYears : 28.0f);
    drawStepperPill(428 - sc, CustomIcon::historyIcon, 0xFE20, String(ageShow), "AGE YRS");
  }

  // Row 8 (y = 490): Sex | Riding Position (CdA)
  int y8 = 490 - sc;
  if (y8 + 54 > 28 && y8 < 290) {
    const char* sexStr = (cfg.calorieSex == 1) ? "MALE" : ((cfg.calorieSex == 2) ? "FEMALE" : "AUTO");
    display.fillRoundRect(8, y8, 108, 54, 19, idleBg);
    if (!darkTheme) display.drawRoundRect(8, y8, 108, 54, 19, 0xD69A);
    centeredLabel(8, y8 + 9, 108, "Profile Sex", 0, uiMuted());
    centeredLabel(8, y8 + 29, 108, sexStr, 1, uiFg());

    const char* posStr = (cfg.vpCda < 0.29f) ? "AERO .25"
                       : ((cfg.vpCda < 0.35f) ? "DROP .32"
                       : ((cfg.vpCda > 0.41f) ? "UPRT .45" : "HOOD .38"));
    display.fillRoundRect(124, y8, 108, 54, 19, idleBg);
    if (!darkTheme) display.drawRoundRect(124, y8, 108, 54, 19, 0xD69A);
    centeredLabel(124, y8 + 9, 108, "Position CdA", 0, uiMuted());
    centeredLabel(124, y8 + 29, 108, posStr, 1, darkTheme ? 0xFE20 : 0xB460);
  }

  // Row 9 (y = 552): Tire/Road Surface (Crr) | Drivetrain Loss (%)
  int y9 = 552 - sc;
  if (y9 + 54 > 28 && y9 < 290) {
    const char* tireStr = (cfg.vpCrr < 0.0042f) ? "RACE .0035"
                        : ((cfg.vpCrr < 0.0075f) ? "ROAD .005"
                        : ((cfg.vpCrr < 0.0125f) ? "GRAVEL .01" : "MTB .015"));
    display.fillRoundRect(8, y9, 108, 54, 19, idleBg);
    if (!darkTheme) display.drawRoundRect(8, y9, 108, 54, 19, 0xD69A);
    centeredLabel(8, y9 + 9, 108, "Tire / Road", 0, uiMuted());
    centeredLabel(8, y9 + 29, 108, tireStr, 1, uiFg());

    String lossStr = String((int)lroundf(cfg.vpLoss * 100.0f)) + "% LOSS";
    display.fillRoundRect(124, y9, 108, 54, 19, idleBg);
    if (!darkTheme) display.drawRoundRect(124, y9, 108, 54, 19, 0xD69A);
    centeredLabel(124, y9 + 9, 108, "Drivetrain", 0, uiMuted());
    centeredLabel(124, y9 + 29, 108, lossStr, 1, uiFg());
  }

  // Repaint Status Bar & Nav Bar cleanly over scrolled edges
  display.fillRect(0, 0, DISP_W, 28, uiBg());
  statusBar(true, false);
  display.fillRect(0, 290, DISP_W, 30, uiBg());
  drawGlobalNav();
}

static void tapActivitySettings(int x, int y) {
  int sy = y + activitySettingsScroll;

  // Row 1 (y = 38..94): Sport Mode (Left) | Countdown (Right)
  if (sy >= 38 && sy < 94) {
    if (x < 120) {
      cycleSportMode();
    } else {
      if (cfg.countdownSec == 3) cfg.countdownSec = 5;
      else if (cfg.countdownSec == 5) cfg.countdownSec = 10;
      else cfg.countdownSec = 3;
    }
    saveActivityConfig();
    uiRevision++;
    return;
  }

  // Row 2 (y = 100..156): Active Sport Max Speed Stepper
  if (sy >= 100 && sy < 156) {
    if (x >= 142 && x < 186) {
      if (sportMode == SPORT_WALK) cfg.maxSpeedWalk = max(4.0f, cfg.maxSpeedWalk - 1.0f);
      else if (sportMode == SPORT_RUN) cfg.maxSpeedRun = max(10.0f, cfg.maxSpeedRun - 2.0f);
      else cfg.maxSpeedRide = max(20.0f, cfg.maxSpeedRide - 5.0f);
      saveActivityConfig();
      uiRevision++;
    } else if (x >= 186 && x <= 232) {
      if (sportMode == SPORT_WALK) cfg.maxSpeedWalk = min(16.0f, cfg.maxSpeedWalk + 1.0f);
      else if (sportMode == SPORT_RUN) cfg.maxSpeedRun = min(40.0f, cfg.maxSpeedRun + 2.0f);
      else cfg.maxSpeedRide = min(120.0f, cfg.maxSpeedRide + 5.0f);
      saveActivityConfig();
      uiRevision++;
    }
    return;
  }

  // Row 3 (y = 162..218): Target Calories Stepper
  if (sy >= 162 && sy < 218) {
    if (x >= 142 && x < 186) {
      cfg.targetCalories = max(200, cfg.targetCalories - 100);
      saveActivityConfig();
      uiRevision++;
    } else if (x >= 186 && x <= 232) {
      cfg.targetCalories = min(5000, cfg.targetCalories + 100);
      saveActivityConfig();
      uiRevision++;
    }
    return;
  }

  // Row 4 (y = 224..280): Auto-Pause | Endurance Toggle
  if (sy >= 224 && sy < 280) {
    if (x >= 120) {
      enduranceMode = !enduranceMode;
      Preferences pref;
      if (pref.begin("cyclo", false)) { pref.putBool("endurance", enduranceMode); pref.end(); }
      ++uiRevision;
      return;
    }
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
      nearZeroSpeedStartMs = 0;
      autoResumeMovementStartMs = 0;
      autoPauseAnchorLat = autoPauseAnchorLon = 0.0f;
    }
    uiRevision++;
    return;
  }

  // Row 5 (y = 304..360): Rider Weight (kg)
  if (sy >= 304 && sy < 360) {
    if (x >= 142 && x < 186) {
      cfg.riderMassKg = max(35.0f, cfg.riderMassKg - 1.0f);
      saveActivityConfig();
      uiRevision++;
    } else if (x >= 186 && x <= 232) {
      cfg.riderMassKg = min(150.0f, cfg.riderMassKg + 1.0f);
      saveActivityConfig();
      uiRevision++;
    }
    return;
  }

  // Row 6 (y = 366..422): Bike + Gear Mass (kg)
  if (sy >= 366 && sy < 422) {
    if (x >= 142 && x < 186) {
      cfg.bikeMassKg = max(5.0f, cfg.bikeMassKg - 0.5f);
      saveActivityConfig();
      uiRevision++;
    } else if (x >= 186 && x <= 232) {
      cfg.bikeMassKg = min(25.0f, cfg.bikeMassKg + 0.5f);
      saveActivityConfig();
      uiRevision++;
    }
    return;
  }

  // Row 7 (y = 428..484): Rider Age (years)
  if (sy >= 428 && sy < 484) {
    float curAge = (cfg.ageYears >= 12.0f && cfg.ageYears <= 90.0f) ? cfg.ageYears : 28.0f;
    if (x >= 142 && x < 186) {
      cfg.ageYears = max(14.0f, curAge - 1.0f);
      saveActivityConfig();
      uiRevision++;
    } else if (x >= 186 && x <= 232) {
      cfg.ageYears = min(85.0f, curAge + 1.0f);
      saveActivityConfig();
      uiRevision++;
    }
    return;
  }

  // Row 8 (y = 490..546): Profile Sex | Riding Position CdA
  if (sy >= 490 && sy < 546) {
    if (x < 120) {
      cfg.calorieSex = (cfg.calorieSex + 1) % 3; // Auto -> Male -> Female
    } else {
      if (cfg.vpCda > 0.41f) cfg.vpCda = 0.38f;
      else if (cfg.vpCda > 0.35f) cfg.vpCda = 0.32f;
      else if (cfg.vpCda > 0.29f) cfg.vpCda = 0.25f;
      else cfg.vpCda = 0.45f;
    }
    saveActivityConfig();
    uiRevision++;
    return;
  }

  // Row 9 (y = 552..608): Tire / Road Crr | Drivetrain Loss %
  if (sy >= 552 && sy < 608) {
    if (x < 120) {
      if (cfg.vpCrr < 0.0042f) cfg.vpCrr = 0.005f;
      else if (cfg.vpCrr < 0.0075f) cfg.vpCrr = 0.010f;
      else if (cfg.vpCrr < 0.0125f) cfg.vpCrr = 0.015f;
      else cfg.vpCrr = 0.0035f;
    } else {
      int pct = (int)lroundf(cfg.vpLoss * 100.0f);
      if (pct <= 2) cfg.vpLoss = 0.03f;
      else if (pct == 3) cfg.vpLoss = 0.04f;
      else if (pct == 4) cfg.vpLoss = 0.05f;
      else cfg.vpLoss = 0.02f;
    }
    saveActivityConfig();
    uiRevision++;
    return;
  }
}

static const char* getCardinalDirection(float deg) {
  deg = fmodf(deg + 360.0f, 360.0f);
  if (deg >= 337.5f || deg < 22.5f) return "N";
  if (deg < 67.5f) return "NE";
  if (deg < 112.5f) return "E";
  if (deg < 157.5f) return "SE";
  if (deg < 202.5f) return "S";
  if (deg < 247.5f) return "SW";
  if (deg < 292.5f) return "W";
  return "NW";
}

extern Qmi8658 imu;

static void drawLevelApp() {
  statusBar(true, false);
  display.fillRect(0, 28, 240, 262, uiBg());

  const int cx = 120, cy = 120;
  const int rOuter = 88;

  // Outer circular dial boundary (matching compass & radar dials)
  display.drawCircle(cx, cy, rOuter, uiFg());

  // Subtle concentric guide rings
  display.drawCircle(cx, cy, 58, darkTheme ? 0x2945 : 0xD69A);
  display.drawCircle(cx, cy, 30, darkTheme ? 0x2945 : 0xD69A);

  if (!imu.isReady()) {
    display.fillCircle(cx, cy, 14, darkTheme ? 0x18C3 : 0xE71C);
    display.drawCircle(cx, cy, 14, uiMuted());
    display.drawFastHLine(cx - 20, cy, 41, uiMuted());
    display.drawFastVLine(cx, cy - 20, 41, uiMuted());
    centeredLabel(0, 152, DISP_W, "IMU N/A", 1, uiMuted());
    int ySub = 228, yText = 246;
    centeredLabel(20, ySub, 90, "PITCH", 1, uiMuted());
    centeredLabel(130, ySub, 90, "GRADE", 1, uiMuted());
    centeredLabel(20, yText, 90, "--", 4, uiMuted());
    centeredLabel(130, yText, 90, "--", 4, uiMuted());
    drawGlobalNav();
    return;
  }

  // Live IMU tilt data
  float pitch = imu.pitchDeg;
  float roll = imu.rollDeg;
  float totalTilt = sqrtf(pitch * pitch + roll * roll);
  bool isLevel = (totalTilt <= 0.75f);

  // Center target ring (r = 14) and crosshairs
  uint16_t reticleColor = isLevel ? 0xF800 : (darkTheme ? 0x4A69 : 0xBDD7);
  uint16_t targetDiscColor = isLevel ? (darkTheme ? 0x3800 : 0xFDB8) : (darkTheme ? 0x18C3 : 0xE71C);
  display.fillCircle(cx, cy, 14, targetDiscColor);
  display.drawCircle(cx, cy, 14, reticleColor);

  display.drawFastHLine(cx - 20, cy, 41, reticleColor);
  display.drawFastVLine(cx, cy - 20, 41, reticleColor);

  // Floating bubble physics
  const float maxTiltDeg = 14.0f;
  const float rBubble = 10.0f;
  const float maxDisp = (float)rOuter - rBubble - 3.0f;
  const float pxPerDeg = maxDisp / maxTiltDeg;

  float targetDx = 0.0f;
  float targetDy = 0.0f;

  if (!isLevel) {
    targetDx = -roll * pxPerDeg;
    targetDy = -pitch * pxPerDeg;
    float dist = sqrtf(targetDx * targetDx + targetDy * targetDy);
    if (dist > maxDisp) {
      targetDx = (targetDx / dist) * maxDisp;
      targetDy = (targetDy / dist) * maxDisp;
    }
  }

  static float s_bubbleX = 120.0f;
  static float s_bubbleY = 120.0f;
  static bool s_bubbleInit = false;

  float targetBx = isLevel ? (float)cx : ((float)cx + targetDx);
  float targetBy = isLevel ? (float)cy : ((float)cy + targetDy);

  if (!s_bubbleInit) {
    s_bubbleX = targetBx;
    s_bubbleY = targetBy;
    s_bubbleInit = true;
  } else {
    // Highly responsive fluid bubble smoothing (zero perceived lag)
    s_bubbleX += 0.55f * (targetBx - s_bubbleX);
    s_bubbleY += 0.55f * (targetBy - s_bubbleY);
  }

  int bx = (int)lroundf(s_bubbleX);
  int by = (int)lroundf(s_bubbleY);

  // Render floating bubble
  if (isLevel && abs(bx - cx) <= 2 && abs(by - cy) <= 2) {
    // Reaches center and turns RED
    display.fillCircle(cx, cy, (int)rBubble, 0xF800);
    display.drawCircle(cx, cy, (int)rBubble, 0xFFFF);
    display.fillCircle(cx - 3, cy - 3, 2, 0xFFFF);
  } else {
    // Floats based on horizontal level data (white)
    display.fillCircle(bx, by, (int)rBubble, 0xFFFF);
    display.drawCircle(bx, by, (int)rBubble, 0xCE59);
    display.fillCircle(bx - 3, by - 3, 2, 0x8410);
  }

  // Big numerics below the dial
  String degValStr;
  String pctValStr;
  uint16_t numColor = isLevel ? 0xF800 : uiFg();

  if (isLevel) {
    degValStr = "0.0";
    pctValStr = "0%";
  } else {
    String sign = (pitch >= 0.05f) ? "+" : ((pitch <= -0.05f) ? "-" : "");
    degValStr = sign + String(fabsf(pitch), 1);
    String pctSign = (imu.gradePercent >= 0.5f) ? "+" : ((imu.gradePercent <= -0.5f) ? "-" : "");
    pctValStr = pctSign + String((int)lroundf(fabsf(imu.gradePercent))) + "%";
  }

  int wDeg = textWidth(degValStr, 4);
  const int degCircleW = 12;
  int wPct = textWidth(pctValStr, 4);
  const int spacing = 24;
  int totalW = wDeg + degCircleW + spacing + wPct;
  int startX = (DISP_W - totalW) / 2;
  int ySub = 228;
  int yText = 246;

  // Subtitles
  int degMidX = startX + (wDeg + degCircleW) / 2;
  int pctMidX = startX + wDeg + degCircleW + spacing + wPct / 2;
  label(degMidX - textWidth("PITCH", 1) / 2, ySub, "PITCH", 1, uiMuted());
  label(pctMidX - textWidth("GRADE", 1) / 2, ySub, "GRADE", 1, uiMuted());

  // Degree number
  label(startX, yText, degValStr, 4, numColor);

  // Degree symbol: 2-pixel hollow circle at top-right
  int degSymX = startX + wDeg + 5;
  int degSymY = yText + 6;
  display.drawCircle(degSymX, degSymY, 3, numColor);
  display.drawCircle(degSymX, degSymY, 4, numColor);

  // Grade percent number
  label(startX + wDeg + degCircleW + spacing, yText, pctValStr, 4, numColor);

  // Global navigation bar
  drawGlobalNav();
}

static void drawCompassCalScreen() {
  statusBar();
  display.fillRect(0, 30, 240, 260, uiBg());

  if (compass.calibrating) {
    // 3D rotation calibration live readout card (y=42..156)
    display.fillRoundRect(8, 42, 224, 114, 24, uiCard());
    display.drawRoundRect(8, 42, 224, 114, 24, darkTheme ? 0x2945 : 0xD6BA);
    centeredLabel(8, 56, 224, "Rotate Device in 3D", 2, uiFg());
    int sx = compass.span(0), sy = compass.span(1), sz = compass.span(2);
    char spanBuf[36];
    snprintf(spanBuf, sizeof(spanBuf), "X:%d  Y:%d  Z:%d", sx, sy, sz);
    bool spanReady = (sx >= 200 && sy >= 200);
    centeredLabel(8, 88, 224, spanBuf, 1, spanReady ? 0x07E0 : 0xFD20);
    centeredLabel(8, 110, 224, compassCalFailHint ? "Keep rotating in figure-8" : "Tumble slowly on all axes", 1, compassCalFailHint ? 0xF9A4 : uiMuted());
    centeredLabel(8, 128, 224, (sz >= 350) ? "3D Sphere Ready" : "Tilt up/down for 3D tilt lock", 1, (sz >= 350) ? 0x07E0 : uiMuted());

    // Finish Cal (y=166..218)
    display.fillRoundRect(8, 166, 224, 52, 26, darkTheme ? 0x0940 : 0xD753);
    display.drawRoundRect(8, 166, 224, 52, 26, darkTheme ? 0x07E0 : 0x2400);
    centeredLabel(8, 184, 224, "Finish Cal", 2, darkTheme ? 0x7FE0 : 0x2400);

    // Cancel (y=228..280)
    display.fillRoundRect(8, 228, 224, 52, 26, darkTheme ? 0x2840 : uiCard());
    display.drawRoundRect(8, 228, 224, 52, 26, darkTheme ? 0x6182 : 0xF9A4);
    centeredLabel(8, 246, 224, "Cancel", 2, 0xF9A4);
  } else {
    // 1. Align North (0 deg) (y=42..94)
    display.fillRoundRect(8, 42, 224, 52, 26, darkTheme ? 0x0210 : uiCard());
    display.drawRoundRect(8, 42, 224, 52, 26, 0x051F);
    centeredLabel(8, 60, 224, "Align North (0\xC2\xB0)", 2, 0x051F);

    // 2. 3D Calibrate (y=104..156)
    display.fillRoundRect(8, 104, 224, 52, 26, darkTheme ? 0x0940 : uiCard());
    display.drawRoundRect(8, 104, 224, 52, 26, darkTheme ? 0x07E0 : 0x2400);
    centeredLabel(8, 122, 224, "3D Calibrate", 2, darkTheme ? 0x7FE0 : 0x2400);

    // 3. Reset Offset (y=166..218)
    display.fillRoundRect(8, 166, 224, 52, 26, uiCard());
    display.drawRoundRect(8, 166, 224, 52, 26, darkTheme ? 0x2945 : 0xD6BA);
    centeredLabel(8, 184, 224, "Reset Offset", 2, uiFg());

    // 4. Cancel (y=228..280)
    display.fillRoundRect(8, 228, 224, 52, 26, darkTheme ? 0x2840 : uiCard());
    display.drawRoundRect(8, 228, 224, 52, 26, darkTheme ? 0x6182 : 0xF9A4);
    centeredLabel(8, 246, 224, "Cancel", 2, 0xF9A4);
  }

  display.fillRect(0, 290, 240, 30, uiBg());
  drawGlobalNav();
}

static void drawCompassApp() {
  if (altitudeEditor) {
    statusBar();
    display.fillRect(0,30,240,260,uiBg());
    centeredLabel(0,46,240,"Known altitude",2,uiFg());
    String meters = String(altitudeDraft) + " m";
    centeredLabel(0,84,240,meters.c_str(),3,uiFg());
    const char *buttons[] = {"-10","-1","+1","+10","Cancel","Save"};
    for (int i=0;i<6;i++) {
      int w=i<4?60:120, x=i<4?i*w:(i-4)*w, y=i<4?132:222;
      display.fillRoundRect(x+3,y,w-6,50,14,uiCard());
      centeredLabel(x,y+17,w,buttons[i],2,uiFg());
    }
    centeredLabel(0,196,240,rideStarted?"End activity first":altitudeError?"Check barometer or storage":"Use current location",1,uiMuted());
    drawGlobalNav();
    return;
  }
  if (compassCalModalOpen) {
    drawCompassCalScreen();
    return;
  }
  if (compassSubpage == 1) {
    drawLevelApp();
    return;
  }
  statusBar(true, false);
  display.fillRect(0, 28, 240, 262, uiBg());

  const int cx = 120, cy = 120;
  const int rOuter = 88;
  const int rDial = 68;

  // Current heading with spring-damped physical animation
  static float s_smoothCompassH = 0.0f;
  static float s_compassVelocity = 0.0f;
  static bool s_compassInit = false;
  static uint32_t s_lastCompassFrameMs = 0;
  uint32_t nowCompassMs = millis();
  float dtCompass = (s_lastCompassFrameMs > 0) ? constrain((nowCompassMs - s_lastCompassFrameMs) * 0.001f, 0.001f, 0.05f) : 0.016f;
  s_lastCompassFrameMs = nowCompassMs;

  bool hasCompassH = (compass.ready && isfinite(compass.heading));
  bool headingValid = hasCompassH || (ride.gpsFixed && isfinite(s_fusedHeading));
  float rawH = hasCompassH ? compass.heading : (ride.gpsFixed ? (float)ride.heading : 0.0f);
  if (!headingValid) {
    display.drawCircle(cx, cy, rOuter, uiFg());
    uint16_t hubDiscColor = darkTheme ? 0x2945 : 0xD69A;
    display.fillCircle(cx, cy, 14, hubDiscColor);
    display.drawCircle(cx, cy, 22, uiMuted());
    display.drawFastHLine(cx - 22, cy, 45, uiMuted());
    display.drawFastVLine(cx, cy - 22, 45, uiMuted());
    centeredLabel(0, 152, DISP_W, "COMPASS N/A", 1, uiMuted());
    bool altValid = altitudeAvailable();
    String altValStr = altValid ? (String((int)lroundf(ride.altM)) + "m") : "--m";
    int ySub = 228, yText = 246;
    centeredLabel(20, ySub, 90, "HEADING \xE2\x80\xA2 N/A", 1, uiMuted());
    centeredLabel(130, ySub, 90, "ALTITUDE", 1, uiMuted());
    centeredLabel(20, yText, 90, "--", 4, uiMuted());
    centeredLabel(130, yText, 90, altValStr, 4, altValid ? uiFg() : uiMuted());
    drawGlobalNav();
    return;
  }
  if (!s_compassInit) {
    s_smoothCompassH = rawH;
    s_compassVelocity = 0.0f;
    s_compassInit = true;
  } else {
    float diff = rawH - s_smoothCompassH;
    while (diff < -180.0f) diff += 360.0f;
    while (diff > 180.0f) diff -= 360.0f;

    float absDiff = fabsf(diff);

    // Adaptive spring damping (eliminates fractional EMI micro-jitter while preserving 100% full turn sensitivity):
    // For fractional differences (< 1.5 deg), heavy viscous damping (zeta up to 1.75) dampens high-frequency twitching.
    // For intentional turns (> 2.0 deg), zeta relaxes to 1.05 (responsive, critically damped swing).
    float t = constrain((absDiff - 0.35f) / 1.65f, 0.0f, 1.0f);
    float zeta = 1.75f - 0.70f * t;
    const float omega = 7.5f;
    float kSpring = omega * omega;
    float kDamping = 2.0f * zeta * omega;

    float accel = kSpring * diff - kDamping * s_compassVelocity;
    s_compassVelocity += accel * dtCompass;
    s_smoothCompassH += s_compassVelocity * dtCompass;

    // Smooth settle cushion at the end of motion
    if (absDiff < 0.20f && fabsf(s_compassVelocity) < 0.40f) {
      s_compassVelocity *= 0.80f;
      if (fabsf(s_compassVelocity) < 0.05f) {
        s_compassVelocity = 0.0f;
        s_smoothCompassH = rawH;
      }
    }

    while (s_smoothCompassH < 0.0f) s_smoothCompassH += 360.0f;
    while (s_smoothCompassH >= 360.0f) s_smoothCompassH -= 360.0f;
  }
  float h = s_smoothCompassH;
  int deg = (int)lroundf(fmodf(h + 360.0f, 360.0f)) % 360;
  bool isNorth = (deg >= 338 || deg <= 22);

  // Outer circular dial boundary (matching radar & level dials: R=88, Center=(120, 120))
  display.drawCircle(cx, cy, rOuter, uiFg());

  // Fixed solid red up-headed needle pointing to 12 o'clock
  // Vertex 1: Tip at (cx, 67)
  // Vertex 2: Base left at (cx - 10, 98)
  // Vertex 3: Base right at (cx + 10, 98)
  display.fillTriangle(cx, 67, cx - 10, 98, cx + 10, 98, 0xF800);

  // Reticle / Hub at center
  // 1. Center disc (radius 14): red accented #2D0000 when headed North, or dark gray/light gray otherwise
  uint16_t hubDiscColor = isNorth ? (darkTheme ? 0x2800 : 0xFDB8) : (darkTheme ? 0x2945 : 0xD69A);
  display.fillCircle(cx, cy, 14, hubDiscColor);

  // 2. Inner ring outline (radius 22): red accented when headed North, uiFg() otherwise
  uint16_t reticleColor = isNorth ? 0xF800 : uiFg();
  display.drawCircle(cx, cy, 22, reticleColor);

  // 3. Crosshair lines extending across the inner ring: red accented when headed North, uiFg() otherwise
  display.drawFastHLine(cx - 22, cy, 45, reticleColor);
  display.drawFastVLine(cx, cy - 22, 45, reticleColor);

  // Rotating Dial with 12 Steppings (4 Cardinals + 2 Intermediate dots between each)
  // Stepping angle d in degrees: 0, 30, 60, 90, 120, 150, 180, 210, 240, 270, 300, 330
  // When device faces heading h, direction d is at angle (d - h) from top (12 o'clock)
  uint16_t dotColor = darkTheme ? 0x632C : 0xA514;
  for (int i = 0; i < 12; i++) {
    float d = i * 30.0f;
    float rad = radians(d - h);
    int px = cx + (int)lroundf(rDial * sinf(rad));
    int py = cy - (int)lroundf(rDial * cosf(rad));

    if (i == 0) {
      // North: vibrant red
      int w = textWidth("N", 2);
      label(px - w / 2, py - 6, "N", 2, 0xF800);
    } else if (i == 3) {
      // East: uiFg
      int w = textWidth("E", 2);
      label(px - w / 2, py - 6, "E", 2, uiFg());
    } else if (i == 6) {
      // South: uiFg
      int w = textWidth("S", 2);
      label(px - w / 2, py - 6, "S", 2, uiFg());
    } else if (i == 9) {
      // West: uiFg
      int w = textWidth("W", 2);
      label(px - w / 2, py - 6, "W", 2, uiFg());
    } else {
      // 8 Intermediate stepping dots
      display.fillCircle(px, py, 2, dotColor);
    }
  }

  // Dual Metric Readout: Heading on Left, Altitude on Right (matching Level Page styling & positioning)
  const char* card = getCardinalDirection(deg);
  String degValStr = String(deg);
  bool altValid = altitudeAvailable();
  int altVal = altValid ? (int)lroundf(ride.altM) : 0;
  String altValStr = altValid ? (String(altVal) + "m") : "--m";

  uint16_t numColor = isNorth ? 0xF800 : uiFg();

  int wDeg = textWidth(degValStr, 4);
  const int degCircleW = 12;
  int wAlt = textWidth(altValStr, 4);
  const int spacing = 24;
  int totalW = wDeg + degCircleW + spacing + wAlt;
  int startX = (DISP_W - totalW) / 2;
  int ySub = 228;
  int yText = 246;

  // Subtitles at ySub = 228 (font 1, uiMuted, centered above each metric)
  String headingSub = String("HEADING \xE2\x80\xA2 ") + card;
  int degMidX = startX + (wDeg + degCircleW) / 2;
  int altMidX = startX + wDeg + degCircleW + spacing + wAlt / 2;
  label(degMidX - textWidth(headingSub, 1) / 2, ySub, headingSub, 1, uiMuted());
  label(altMidX - textWidth("ALTITUDE", 1) / 2, ySub, "ALTITUDE", 1, uiMuted());

  // Heading degree number (font 4) at yText = 246
  label(startX, yText, degValStr, 4, numColor);

  // Degree symbol: 2-pixel hollow circle at top-right
  int degSymX = startX + wDeg + 5;
  int degSymY = yText + 6;
  display.drawCircle(degSymX, degSymY, 3, numColor);
  display.drawCircle(degSymX, degSymY, 4, numColor);

  // Altitude number in meters (font 4) at yText = 246
  label(startX + wDeg + degCircleW + spacing, yText, altValStr, 4, numColor);

  // Redraw global navigation bar
  drawGlobalNav();
}

// Shared vector tile renderer for full-screen and slender card viewports
extern float s_fusedHeading;
extern double preciseLat;
extern double preciseLon;

static bool viewerDragging = false;
static float viewerDragHeading = 0;

// During a drag draw one solid stroke per road, clipping along its dominant axis.
static void drawDragRoad(float x, float y, float x1, float y1, int width, uint16_t color,
                         int left, int top, int right, int bottom, uint16_t* fb) {
  if (!fb) return;
  bool steep = fabsf(y1-y) > fabsf(x1-x);
  float a = steep ? y : x, b = steep ? x : y;
  float end = steep ? y1 : x1;
  float slope = end == a ? 0 : ((steep ? x1 : y1) - b) / (end - a);
  int first = max(steep ? top : left, (int)lroundf(fminf(a,end)));
  int last = min(steep ? bottom : right, (int)lroundf(fmaxf(a,end)));
  float pos = b + (first-a)*slope;
  for (int u=first; u<=last; ++u, pos+=slope) {
    int start = (int)lroundf(pos) - width/2;
    int lo = max(start, steep ? left : top);
    int hi = min(start+width-1, steep ? right : bottom);
    for (int v=lo; v<=hi; ++v) fb[steep ? u*DISP_W+v : v*DISP_W+u] = color;
  }
}

static void renderMapTiles(int clipX1, int clipY1, int clipX2, int clipY2, int cardCenterX, int cardCenterY, double centerLat, double centerLon, float scale, float rotHeading = 0.0f, bool dragging = false) {
  // Align PSRAM 16-slot LRU sliding window smoothly (center + up to 2 outer tiles per frame)
  if (!dragging) g_mapCache.updatePosition(centerLat, centerLon, 2);

  int centerTX, centerTY;
  float cfx, cfy;
  MapTileCache::latLonToTile(centerLat, centerLon, centerTX, centerTY, cfx, cfy);
  float centerU = cfx * 4096.0f;
  float centerV = cfy * 4096.0f;

  double latRad = centerLat * (PI / 180.0);
  float metersPerUnit = (float)((40075016.686 * cos(latRad) / 16384.0) / 4096.0);
  float pxPerUnit = metersPerUnit * scale;

  float rad = radians(rotHeading);
  float cosA = cosf(rad);
  float sinA = sinf(rad);
  float cosP = cosA * pxPerUnit;
  float sinP = sinA * pxPerUnit;

  float halfW = 0.5f * (float)(clipX2 - clipX1 + 1);
  float halfH = 0.5f * (float)(clipY2 - clipY1 + 1);
  float maxDistU = (sqrtf(halfW * halfW + halfH * halfH) / max(0.0001f, pxPerUnit)) + 120.0f;

  auto projectTilePointF = [&](float du, float dv, float &outX, float &outY) {
    outX = (float)cardCenterX + du * cosP + dv * sinP;
    outY = (float)cardCenterY - du * sinP + dv * cosP;
  };

  static float s_viewerPolyX[256];
  static float s_viewerPolyY[256];

  const uint16_t parkFill    = darkTheme ? 0x1A44 : 0xC673;
  const uint16_t parkBorder  = darkTheme ? 0x1222 : 0xAE30;
  const uint16_t waterFill   = darkTheme ? 0x1A36 : 0x9E5F;
  const uint16_t waterBorder = darkTheme ? 0x1171 : 0x7CD8;
  const uint16_t roadCasing  = darkTheme ? 0x3186 : 0xC618;
  const uint16_t roadFill    = darkTheme ? 0x52AA : 0xFFFF;

  uint16_t* fb = display.getBuffer();

  int minorCasingW = (scale >= 0.8f) ? 5 : (scale >= 0.45f) ? 4 : (scale >= 0.25f) ? 3 : 2;
  int minorFillW   = (scale >= 0.8f) ? 3 : (scale >= 0.45f) ? 2 : (scale >= 0.25f) ? 1 : 1;
  int majorCasingW = (scale >= 0.8f) ? 7 : (scale >= 0.45f) ? 5 : (scale >= 0.25f) ? 4 : 3;
  int majorFillW   = (scale >= 0.8f) ? 5 : (scale >= 0.45f) ? 3 : (scale >= 0.25f) ? 2 : 1;
  int roadFillCount = 0;

  // PASS 1: FILLED POLYGONS (Parks & Water) using precomputed feature AABBs
  for (int s = 0; s < MapTileCache::CACHE_SIZE; s++) {
    if (!g_mapCache.tiles[s].loaded || !g_mapCache.tiles[s].features || !g_mapCache.tiles[s].points) continue;
    int tx = g_mapCache.tiles[s].tileX;
    int ty = g_mapCache.tiles[s].tileY;
    if (abs(tx - centerTX) > 1 || abs(ty - centerTY) > 1) continue;

    float tileDeltaX = (float)((tx - centerTX) * 4096) - centerU;
    float tileDeltaY = (float)((ty - centerTY) * 4096) - centerV;
    if (tileDeltaX > maxDistU || tileDeltaX + 4096.0f < -maxDistU ||
        tileDeltaY > maxDistU || tileDeltaY + 4096.0f < -maxDistU) continue;

    float relMinU = -maxDistU - tileDeltaX;
    float relMaxU =  maxDistU - tileDeltaX;
    float relMinV = -maxDistU - tileDeltaY;
    float relMaxV =  maxDistU - tileDeltaY;

    MapFeatureRecord* feats = g_mapCache.tiles[s].features;
    MapPoint12* pts = g_mapCache.tiles[s].points;
    TileFeatBox* boxes = g_mapCache.tiles[s].boxes;
    uint16_t featCount = g_mapCache.tiles[s].header.featureCount;

    for (uint16_t f = 0; f < featCount; f++) {
      uint8_t ft = feats[f].type;
      if (ft != FEAT_WATER && ft != FEAT_PARK) continue;
      if (boxes) {
        const TileFeatBox& bx = boxes[f];
        if ((float)bx.maxU < relMinU || (float)bx.minU > relMaxU ||
            (float)bx.maxV < relMinV || (float)bx.minV > relMaxV) continue;
        if (((int)(bx.maxU - bx.minU) + (int)(bx.maxV - bx.minV)) * pxPerUnit < 2.0f) continue;
      }
      uint8_t cnt = feats[f].pointCount;
      uint16_t off = feats[f].pointOffset;
      if (cnt < 2 || cnt > 255) continue;

      bool hasJump = false;
      for (uint8_t k = 1; k < cnt; k++) {
        if (abs(pts[off + k].u - pts[off + k - 1].u) > 500 || abs(pts[off + k].v - pts[off + k - 1].v) > 500) {
          hasJump = true; break;
        }
      }
      if (hasJump) continue;

      bool isClosed = (cnt >= 3 && abs(pts[off].u - pts[off + cnt - 1].u) <= 35 &&
                                   abs(pts[off].v - pts[off + cnt - 1].v) <= 35);
      for (uint8_t k = 0; k < cnt; k++) {
        projectTilePointF(tileDeltaX + (float)pts[off + k].u, tileDeltaY + (float)pts[off + k].v, s_viewerPolyX[k], s_viewerPolyY[k]);
      }
      if (ft == FEAT_PARK || isClosed) {
        uint16_t fCol = (ft == FEAT_PARK) ? parkFill : waterFill;
        uint16_t bCol = (ft == FEAT_PARK) ? parkBorder : waterBorder;
        mapFillPolygonAA(s_viewerPolyX, s_viewerPolyY, cnt, fCol, clipX1, clipY1, clipX2, clipY2, fb, dragging);
        if (dragging) continue;
        for (uint8_t k = 1; k < cnt; k++) {
          mapRenderLineAA(s_viewerPolyX[k - 1], s_viewerPolyY[k - 1], s_viewerPolyX[k], s_viewerPolyY[k], bCol, 1, clipX1, clipY1, clipX2, clipY2, fb);
        }
      } else {
        for (uint8_t k = 1; k < cnt; k++) {
          mapRenderLineAA(s_viewerPolyX[k - 1], s_viewerPolyY[k - 1], s_viewerPolyX[k], s_viewerPolyY[k], waterFill, 3, clipX1, clipY1, clipX2, clipY2, fb);
        }
      }
    }
  }

  // PASS 2A: ROAD CASINGS (AABB-culled + sub-1.5px vertex decimation)
  for (int s = 0; s < MapTileCache::CACHE_SIZE; s++) {
    if (!g_mapCache.tiles[s].loaded || !g_mapCache.tiles[s].features || !g_mapCache.tiles[s].points) continue;
    int tx = g_mapCache.tiles[s].tileX;
    int ty = g_mapCache.tiles[s].tileY;
    if (abs(tx - centerTX) > 1 || abs(ty - centerTY) > 1) continue;

    float tileDeltaX = (float)((tx - centerTX) * 4096) - centerU;
    float tileDeltaY = (float)((ty - centerTY) * 4096) - centerV;
    if (tileDeltaX > maxDistU || tileDeltaX + 4096.0f < -maxDistU ||
        tileDeltaY > maxDistU || tileDeltaY + 4096.0f < -maxDistU) continue;

    float relMinU = -maxDistU - tileDeltaX;
    float relMaxU =  maxDistU - tileDeltaX;
    float relMinV = -maxDistU - tileDeltaY;
    float relMaxV =  maxDistU - tileDeltaY;

    MapFeatureRecord* feats = g_mapCache.tiles[s].features;
    MapPoint12* pts = g_mapCache.tiles[s].points;
    TileFeatBox* boxes = g_mapCache.tiles[s].boxes;
    uint16_t featCount = g_mapCache.tiles[s].header.featureCount;

    for (uint16_t f = 0; f < featCount; f++) {
      uint8_t ft = feats[f].type;
      if (ft != FEAT_MOTORWAY && ft != FEAT_PRIMARY && ft != FEAT_SECONDARY &&
          ft != FEAT_RESIDENTIAL && ft != FEAT_CYCLEWAY) continue;
      if (boxes) {
        const TileFeatBox& bx = boxes[f];
        if ((float)bx.maxU < relMinU || (float)bx.minU > relMaxU ||
            (float)bx.maxV < relMinV || (float)bx.minV > relMaxV) continue;
      }
      uint8_t cnt = feats[f].pointCount;
      uint16_t off = feats[f].pointOffset;
      if (cnt < 2) continue;

      bool isMajor = (ft == FEAT_MOTORWAY || ft == FEAT_PRIMARY || ft == FEAT_SECONDARY);
      int wCasing = isMajor ? majorCasingW : minorCasingW;
      int wFill   = isMajor ? majorFillW : minorFillW;

      float sx0, sy0;
      projectTilePointF(tileDeltaX + (float)pts[off].u, tileDeltaY + (float)pts[off].v, sx0, sy0);
      for (uint8_t k = 1; k < cnt; k++) {
        if (abs(pts[off + k].u - pts[off + k - 1].u) > 500 || abs(pts[off + k].v - pts[off + k - 1].v) > 500) {
          projectTilePointF(tileDeltaX + (float)pts[off + k].u, tileDeltaY + (float)pts[off + k].v, sx0, sy0);
          continue;
        }
        float sx1, sy1;
        projectTilePointF(tileDeltaX + (float)pts[off + k].u, tileDeltaY + (float)pts[off + k].v, sx1, sy1);
        float ddx = sx1 - sx0, ddy = sy1 - sy0;
        if (k + 1 < cnt && (ddx * ddx + ddy * ddy) < 2.25f) continue; // Collapse tiny <1.5px sub-segments
        bool segVis = !(fmaxf(sx0, sx1) < (float)(clipX1 - wCasing) ||
                        fminf(sx0, sx1) > (float)(clipX2 + wCasing) ||
                        fmaxf(sy0, sy1) < (float)(clipY1 - wCasing) ||
                        fminf(sy0, sy1) > (float)(clipY2 + wCasing));
        if (segVis && dragging) {
          drawDragRoad(sx0, sy0, sx1, sy1, wFill, roadFill, clipX1, clipY1, clipX2, clipY2, fb);
        } else if (segVis) {
          mapRenderLineAA(sx0, sy0, sx1, sy1, roadCasing, wCasing, clipX1, clipY1, clipX2, clipY2, fb);
          if (s_sharedRoadFills && roadFillCount < s_sharedRoadFillsCap) {
            s_sharedRoadFills[roadFillCount++] = {sx0, sy0, sx1, sy1, (uint8_t)wFill};
          }
        }
        sx0 = sx1;
        sy0 = sy1;
      }
    }
  }

  // PASS 2B: ROAD INNER FILLS
  if (s_sharedRoadFills) {
    for (int i = 0; i < roadFillCount; i++) {
      mapRenderLineAA(s_sharedRoadFills[i].x0, s_sharedRoadFills[i].y0,
                      s_sharedRoadFills[i].x1, s_sharedRoadFills[i].y1,
                      roadFill, s_sharedRoadFills[i].fillW, clipX1, clipY1, clipX2, clipY2, fb);
    }
  }
}

static inline void projectViewerPoint(double lat, double lon, int& outX, int& outY,
                                      double centerLat, double centerLon,
                                      int cardCenterX, int cardCenterY,
                                      float scale, float cosA, float sinA, double latRad) {
  double dLatM = (lat - centerLat) * 111320.0;
  double dLonM = (lon - centerLon) * (111320.0 * cos(latRad));
  float unrotX = (float)(dLonM * scale);
  float unrotY = -(float)(dLatM * scale);
  outX = cardCenterX + (int)lroundf(unrotX * cosA + unrotY * sinA);
  outY = cardCenterY + (int)lroundf(-unrotX * sinA + unrotY * cosA);
}

static inline void projectViewerPointF(double lat, double lon, float& outX, float& outY,
                                       double centerLat, double centerLon,
                                       int cardCenterX, int cardCenterY,
                                       float scale, float cosA, float sinA, double latRad) {
  double dLatM = (lat - centerLat) * 111320.0;
  double dLonM = (lon - centerLon) * (111320.0 * cos(latRad));
  float unrotX = (float)(dLonM * scale);
  float unrotY = -(float)(dLatM * scale);
  outX = (float)cardCenterX + unrotX * cosA + unrotY * sinA;
  outY = (float)cardCenterY - unrotX * sinA + unrotY * cosA;
}

static String sanitizeSavedPlaceStem(const String& name) {
  String s = name;
  s.trim();
  String out = "";
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
      out += '_';
    } else if ((uint8_t)c >= 32) {
      out += c;
    }
  }
  out.trim();
  while (out.endsWith(".")) out.remove(out.length() - 1);
  if (out.length() == 0) out = "Place";
  return out;
}

static bool savedPlaceNameExists(const String& candidate) {
  if (!sdOk) return false;
  String checkPath = "/saved_places/" + sanitizeSavedPlaceStem(candidate) + ".json";
  if (SD_MMC.exists(checkPath)) return true;
  File dir = SD_MMC.open("/saved_places", FILE_READ);
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    return false;
  }
  bool matched = false;
  while (true) {
    File f = dir.openNextFile();
    if (!f) break;
    if (!f.isDirectory()) {
      String fname = f.name();
      int slash = fname.lastIndexOf('/');
      if (slash >= 0) fname = fname.substring(slash + 1);
      String low = fname;
      low.toLowerCase();
      if (low.endsWith(".json")) {
        String stem = fname.substring(0, fname.length() - 5);
        if (stem.equalsIgnoreCase(candidate)) {
          matched = true;
        } else {
          JsonDocument doc;
          if (!deserializeJson(doc, f)) {
            const char* existingName = doc["name"] | "";
            if (existingName[0] != '\0' && candidate.equalsIgnoreCase(String(existingName))) {
              matched = true;
            }
          }
        }
      }
    }
    f.close();
    if (matched) break;
  }
  dir.close();
  return matched;
}

static bool savePlaceToSd(const String& rawName, double lat, double lon, String& outSavedName) {
  outSavedName = "";
  if (!sdOk || !isfinite(lat) || !isfinite(lon) || (lat == 0.0 && lon == 0.0)) return false;
  if (!SD_MMC.exists("/saved_places")) {
    if (!SD_MMC.mkdir("/saved_places")) return false;
  }

  String baseName = rawName;
  baseName.trim();
  if (baseName.length() == 0) baseName = "Place";
  if (baseName.length() > 32) {
    baseName = baseName.substring(0, 32);
    baseName.trim();
    if (baseName.length() == 0) baseName = "Place";
  }

  String finalName = baseName;
  int suffix = 2;
  while (savedPlaceNameExists(finalName) && suffix < 1000) {
    finalName = baseName + String(suffix);
    suffix++;
  }
  if (savedPlaceNameExists(finalName)) return false;

  String filePath = "/saved_places/" + sanitizeSavedPlaceStem(finalName) + ".json";
  File f = SD_MMC.open(filePath, FILE_WRITE);
  if (!f) return false;

  JsonDocument doc;
  doc["name"] = finalName;
  doc["lat"] = serialized(String(lat, 6));
  doc["lon"] = serialized(String(lon, 6));
  doc["savedEpoch"] = (long)time(nullptr);
  bool ok = (serializeJson(doc, f) > 0);
  f.close();
  if (ok) {
    outSavedName = finalName;
    s_savedPlacesLoaded = false;
  }
  return ok;
}

static void drawMapSavePlaceScreen() {
  display.fillRect(0, 0, 240, 290, uiBg());
  statusBar(true, false);
  drawVirtualKeyboard("Save Place", mapSavePlaceName, "Enter place name...", false);
  String coordHint = String(mapSaveLat, 3) + ", " + String(mapSaveLon, 3);
  int cw = textWidth(coordHint, 1);
  label(228 - cw, 35, coordHint, 1, uiMuted());
  display.fillRect(0, 290, 240, 30, uiBg());
  drawGlobalNav();
}

static void loadSavedPlacesList() {
  s_savedPlacesCount = 0;
  if (!sdOk) return;
  s_savedPlacesLoaded = true;
  if (!SD_MMC.exists("/saved_places")) return;
  File dir = SD_MMC.open("/saved_places", FILE_READ);
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    return;
  }
  while (s_savedPlacesCount < MAX_SAVED_PLACES) {
    File f = dir.openNextFile();
    if (!f) break;
    if (!f.isDirectory()) {
      String fname = f.name();
      int slash = fname.lastIndexOf('/');
      if (slash >= 0) fname = fname.substring(slash + 1);
      String low = fname;
      low.toLowerCase();
      if (low.endsWith(".json")) {
        JsonDocument doc;
        if (!deserializeJson(doc, f)) {
          const char* nm = doc["name"] | "";
          double lat = doc["lat"] | 0.0;
          double lon = doc["lon"] | 0.0;
          long ep = doc["savedEpoch"] | 0L;
          if (isfinite(lat) && isfinite(lon) && (lat != 0.0 || lon != 0.0)) {
            SavedPlaceItem& item = s_savedPlaces[s_savedPlacesCount++];
            if (nm[0] != '\0') {
              snprintf(item.name, sizeof(item.name), "%s", nm);
            } else {
              String stem = fname.substring(0, fname.length() - 5);
              snprintf(item.name, sizeof(item.name), "%s", stem.c_str());
            }
            item.lat = lat;
            item.lon = lon;
            item.savedEpoch = ep;
          }
        }
      }
    }
    f.close();
  }
  dir.close();

  // Sort newest saved first; ties ordered alphabetically
  for (int i = 0; i < s_savedPlacesCount - 1; i++) {
    for (int j = i + 1; j < s_savedPlacesCount; j++) {
      bool takeJ = false;
      if (s_savedPlaces[j].savedEpoch != s_savedPlaces[i].savedEpoch) {
        takeJ = (s_savedPlaces[j].savedEpoch > s_savedPlaces[i].savedEpoch);
      } else {
        takeJ = (strcasecmp(s_savedPlaces[j].name, s_savedPlaces[i].name) < 0);
      }
      if (takeJ) {
        SavedPlaceItem tmp = s_savedPlaces[i];
        s_savedPlaces[i] = s_savedPlaces[j];
        s_savedPlaces[j] = tmp;
      }
    }
  }
}

static inline int maxSavedPlacesScroll() {
  if (s_savedPlacesCount <= 0) return 0;
  int contentH = s_savedPlacesCount * 62 - 8;
  return max(0, contentH - (284 - 38));
}

static void drawSavedPlacesListScreen() {
  display.fillRect(0, 26, 240, 264, uiBg());

  uint16_t cardBorder = darkTheme ? 0x2945 : 0xD6BA;
  uint16_t pinCol = darkTheme ? 0x475F : 0x0395;

  if (s_savedPlacesCount == 0) {
    display.fillRoundRect(8, 38, 224, 68, 27, uiCard());
    display.drawRoundRect(8, 38, 224, 68, 27, cardBorder);
    centeredLabel(8, 52, 224, "No saved places yet", 2, uiFg());
    centeredLabel(8, 76, 224, "Use Add this Place in Maps", 1, uiMuted());
  } else {
    for (int i = 0; i < s_savedPlacesCount; i++) {
      int cy = 38 + i * 62 - mapSavedScroll;
      if (cy + 54 < 26 || cy >= 290) continue;

      display.fillRoundRect(8, cy, 224, 54, 27, uiCard());
      if (!darkTheme) display.drawRoundRect(8, cy, 224, 54, 27, cardBorder);

      drawCustomIcon(display, 20, cy + 15, pinCol, CustomIcon::locationPinIcon, 24, 24);
      String pName = fitBrowserText(String(s_savedPlaces[i].name), 146);
      label(52, cy + 11, pName, 2, uiFg());

      String coordStr = String(s_savedPlaces[i].lat, 4) + ", " + String(s_savedPlaces[i].lon, 4);
      label(52, cy + 34, coordStr, 1, uiMuted());

      drawCustomIcon(display, 208, cy + 20, uiMuted(), CustomIcon::goNextIcon, 14, 14);
    }
  }

  display.fillRect(0, 0, DISP_W, 26, uiBg());
  statusBar(true, false);
  display.fillRect(0, 290, DISP_W, 30, uiBg());
  drawGlobalNav();
}

static void drawSavedPlaceConfirmScreen() {
  display.fillRect(0, 26, 240, 264, uiBg());
  statusBar(true, false);

  if (mapSavedSelectedIdx < 0 || mapSavedSelectedIdx >= s_savedPlacesCount) {
    mapSavedView = 1;
    drawSavedPlacesListScreen();
    return;
  }

  const SavedPlaceItem& item = s_savedPlaces[mapSavedSelectedIdx];
  uint16_t badgeBg = darkTheme ? 0x09A5 : 0xCFF7;
  uint16_t pinCol = darkTheme ? 0x475F : 0x0395;
  uint16_t cardBorder = darkTheme ? 0x2945 : 0xD6BA;

  display.fillCircle(120, 74, 28, badgeBg);
  display.drawCircle(120, 74, 28, pinCol);
  drawCustomIcon(display, 106, 60, pinCol, CustomIcon::locationPinIcon, 28, 28);

  String qStr = "Navigating to " + String(item.name) + "?";
  if (textWidth(qStr, 2) <= 216) {
    centeredLabel(12, 118, 216, qStr, 2, uiFg());
  } else {
    centeredLabel(12, 112, 216, "Navigating to", 1, uiMuted());
    centeredLabel(12, 130, 216, fitBrowserText(String(item.name) + "?", 212), 2, uiFg());
  }

  String coordStr = String(item.lat, 4) + ", " + String(item.lon, 4);
  int cw = textWidth(coordStr, 1) + 28;
  cw = constrain(cw, 110, 216);
  int cx = (240 - cw) / 2;
  display.fillRoundRect(cx, 166, cw, 30, 15, uiCard());
  display.drawRoundRect(cx, 166, cw, 30, 15, cardBorder);
  centeredLabel(cx, 175, cw, coordStr, 1, uiMuted());

  // Navigate pill button (x=8, y=224, w=224, h=52, r=26)
  display.fillRoundRect(8, 224, 224, 52, 26, 0x335F);
  display.drawRoundRect(8, 224, 224, 52, 26, 0x5C1F);
  int nw = 18 + 8 + textWidth("Navigate", 2);
  int sx = 8 + (224 - nw) / 2;
  drawCustomIcon(display, sx, 241, 0xFFFF, CustomIcon::directionIcon, 18, 18);
  label(sx + 26, 242, "Navigate", 2, 0xFFFF);

  display.fillRect(0, 290, 240, 30, uiBg());
  drawGlobalNav();
}

static void drawNavNoNetWarningScreen() {
  display.fillRect(0, 26, 240, 264, uiBg());
  statusBar(true, false);

  uint16_t warnBg = darkTheme ? 0x2900 : 0xFEE0;
  uint16_t warnFg = darkTheme ? 0xFA80 : 0xC300;
  uint16_t cardBorder = darkTheme ? 0x2945 : 0xD6BA;

  display.fillCircle(120, 62, 24, warnBg);
  display.drawCircle(120, 62, 24, warnFg);
  drawCustomIcon(display, 108, 50, warnFg, CustomIcon::msWarningIcon, 24, 24);

  centeredLabel(10, 96, 220, "Please share network", 1, uiFg());
  centeredLabel(10, 112, 220, "through phone hotspot", 1, uiFg());
  centeredLabel(10, 128, 220, "or router", 1, uiFg());

  if (WiFi.status() == WL_CONNECTED && WiFi.SSID().length() > 0) {
    String connHint = "Wi-Fi: " + fitBrowserText(WiFi.SSID(), 170);
    centeredLabel(10, 146, 220, connHint, 0, darkTheme ? 0x5E8A : 0x04A3);
  }

  // 1. Retry button (y=166..218)
  display.fillRoundRect(8, 166, 224, 52, 26, 0x335F);
  display.drawRoundRect(8, 166, 224, 52, 26, 0x5C1F);
  centeredLabel(8, 184, 224, "Retry", 2, 0xFFFF);

  // 2. Connect Manually button (y=228..280)
  display.fillRoundRect(8, 228, 224, 52, 26, uiCard());
  display.drawRoundRect(8, 228, 224, 52, 26, cardBorder);
  centeredLabel(8, 246, 224, "Connect Manually", 2, uiFg());

  display.fillRect(0, 290, 240, 30, uiBg());
  drawGlobalNav();
}

static void drawMapOptionsScreen() {
  statusBar();
  display.fillRect(0, 30, 240, 260, uiBg());

  uint16_t cardBorder = darkTheme ? 0x2945 : 0xD6BA;
  uint16_t routeOrange = darkTheme ? 0xFA80 : 0xC300;
  uint16_t favBg = darkTheme ? 0x09A5 : 0xCFF7;
  uint16_t favBorder = darkTheme ? 0x475F : 0x0395;
  uint16_t favFg = darkTheme ? 0xFFFF : 0x0270;

  // Frame 402335: 4 Rounded Capsules (x=8, w=224, h=52, r=26)
  // 1. Load GPX File (y=42..94)
  display.fillRoundRect(8, 42, 224, 52, 26, uiCard());
  display.drawRoundRect(8, 42, 224, 52, 26, cardBorder);
  centeredLabel(8, 60, 224, "Load GPX File", 2, uiFg());

  // 2. Past Routes (y=104..156)
  display.fillRoundRect(8, 104, 224, 52, 26, darkTheme ? 0x2100 : uiCard());
  display.drawRoundRect(8, 104, 224, 52, 26, darkTheme ? 0x5180 : routeOrange);
  centeredLabel(8, 122, 224, "Past Routes", 2, routeOrange);

  // 3. Saved Places (y=166..218)
  display.fillRoundRect(8, 166, 224, 52, 26, uiCard());
  display.drawRoundRect(8, 166, 224, 52, 26, cardBorder);
  centeredLabel(8, 184, 224, "Saved Places", 2, uiFg());

  // 4. Add this Place (y=228..280)
  display.fillRoundRect(8, 228, 224, 52, 26, favBg);
  display.drawRoundRect(8, 228, 224, 52, 26, favBorder);
  centeredLabel(8, 246, 224, "Add this Place", 2, favFg);

  if (mapSaveToastMs > 0 && (millis() - mapSaveToastMs < 2400UL) && mapSaveToastMsg.length() > 0) {
    centeredLabel(8, 28, 224, fitBrowserText(mapSaveToastMsg, 220), 1, mapSaveToastErr ? 0xF800 : 0x0520);
  }

  display.fillRect(0, 290, 240, 30, uiBg());
  drawGlobalNav();
}

template<typename Project>
static void drawSavedPlaceMarkers(int clipX1, int clipY1, int clipX2, int clipY2,
                                  bool hasDest, double destLat, double destLon, Project project) {
  if (!s_savedPlacesLoaded && sdOk) loadSavedPlacesList();
  uint16_t* fb = display.getBuffer();
  if (!fb) return;
  const uint16_t markerColor = darkTheme ? 0xFD20 : 0xC240;
  for (int i = 0; i < s_savedPlacesCount; i++) {
    double pLat = s_savedPlaces[i].lat;
    double pLon = s_savedPlaces[i].lon;
    if (!isfinite(pLat) || !isfinite(pLon) || (pLat == 0.0 && pLon == 0.0)) continue;
    if (hasDest && fabs(pLat - destLat) < 0.0001 && fabs(pLon - destLon) < 0.0001) continue;
    float mx, my;
    project(pLat, pLon, mx, my);
    if (mx < clipX1 - 12 || mx > clipX2 + 12 || my < clipY1 - 12 || my > clipY2 + 12) continue;
    int left=lroundf(mx)-12, top=lroundf(my)-12;
    for(int y=0;y<24;y++)for(int x=0;x<24;x++){
      int px=left+x, py=top+y;
      if(px<clipX1||px>clipX2||py<clipY1||py>clipY2)continue;
      auto& dest=fb[py*DISP_W+px];
      dest=blendText(markerColor,dest,exploreNearbyAlpha[y*24+x]);
    }
  }
}

static void drawMapViewerApp() {
  if (mapSavedView == 1) {
    drawSavedPlacesListScreen();
    return;
  }
  if (mapSavedView == 2) {
    drawSavedPlaceConfirmScreen();
    return;
  }
  if (mapSavedView == 3) {
    drawNavNoNetWarningScreen();
    return;
  }
  if (mapSavedView == 4) {
    statusBar(true, false);
    display.fillRect(0, 26, 240, 264, uiBg());
    drawWifiManagerScreen();
    return;
  }
  if (mapSavePlaceKbOpen) {
    drawMapSavePlaceScreen();
    return;
  }
  if (mapOptionsOpen) {
    drawMapOptionsScreen();
    return;
  }
  statusBar(true, false);
  uint16_t terrainBg = darkTheme ? 0x18E3 : 0xE71B;
  display.fillRect(0, 28, 240, 262, terrainBg);

  const int clipX1 = 0, clipY1 = 28, clipX2 = 239, clipY2 = 289;
  const int cardCenterX = 120, cardCenterY = 158;

  // 4 Preset Zoom Levels:
  // Level 1: 0.15 (District, ~1.5 km across)
  // Level 2: 0.27 (Neighborhood, ~900 m across)
  // Level 3: 0.48 (Street View, ~500 m across)
  // Level 4: 0.85 (Max Zoom, ~280 m across)
  float scale = (mapViewerZoom == 1) ? 0.15f : (mapViewerZoom == 2) ? 0.27f : (mapViewerZoom == 3) ? 0.48f : 0.85f;

  bool hasUserGps = (ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && ride.lat != 0.0);
  double userLat = hasUserGps ? ((fabs(preciseLat) > 0.0001) ? preciseLat : (double)ride.lat) : 0.0;
  double userLon = hasUserGps ? ((fabs(preciseLon) > 0.0001) ? preciseLon : (double)ride.lon) : 0.0;

  bool tbtActive = AsyncNavRouting::instance().isNavigating();
  if (tbtActive) mapAutoFollow = true;

  double centerLat = mapViewerLat;
  double centerLon = mapViewerLon;
  if (hasUserGps && mapAutoFollow) {
    centerLat = userLat;
    centerLon = userLon;
    mapViewerLat = centerLat;
    mapViewerLon = centerLon;
    if (tbtActive && mapViewerZoom < 2) mapViewerZoom = 3;
  } else if (centerLat == 0.0 && centerLon == 0.0) {
    if (hasUserGps) {
      centerLat = mapViewerLat = userLat;
      centerLon = mapViewerLon = userLon;
      mapAutoFollow = true;
    } else if (routeLen > 0) {
      centerLat = mapViewerLat = route[0].lat;
      centerLon = mapViewerLon = route[0].lon;
    } else if (mapHasDest && mapDestLat != 0.0) {
      centerLat = mapViewerLat = mapDestLat;
      centerLon = mapViewerLon = mapDestLon;
    }
  }

  bool hasViewportCenter = (centerLat != 0.0 || centerLon != 0.0);
  float rotHeading = viewerDragging ? viewerDragHeading : (activityMapNorthUp ? 0.0f : s_fusedHeading);
  float markerHeading = activityMapNorthUp ? s_fusedHeading : 0.0f;
  float compassH = activityMapNorthUp ? 0.0f : fmodf(360.0f - s_fusedHeading + 360.0f, 360.0f);

  if (hasViewportCenter && mapViewerZoom > 1) {
    renderMapTiles(clipX1, clipY1, clipX2, clipY2, cardCenterX, cardCenterY, centerLat, centerLon, scale, rotHeading, viewerDragging);
  } else if (!hasViewportCenter) {
    centeredLabel(0, 140, DISP_W, "NO GPS FIX", 2, uiFg());
    centeredLabel(0, 166, DISP_W, "Wait for fix or search coords", 1, uiMuted());
  }

  bool mapPannedAway = hasViewportCenter && (!hasUserGps || (!mapAutoFollow && (fabs(mapViewerLat - userLat) > 0.0001 || fabs(mapViewerLon - userLon) > 0.0001)));

  float rad = radians(rotHeading);
  float cosA = cosf(rad);
  float sinA = sinf(rad);
  double latRad = centerLat * (PI / 180.0);

  // 1. Draw Super-imposed Vector Route Polyline (Dual-color, decimated & viewport-culled)
  if (routeLen > 1) {
    uint16_t* fb = display.getBuffer();
    float sx0, sy0;
    projectViewerPointF(route[0].lat, route[0].lon, sx0, sy0, centerLat, centerLon, cardCenterX, cardCenterY, scale, cosA, sinA, latRad);
    if (tbtActive && nav.routeIndex > 0) {
      mapFillCircleAA(fb, sx0, sy0, 4.0f, 0xFA40, clipX1, clipY1, clipX2, clipY2);
    }
    for (int i = 1; i < routeLen; i++) {
      float sx1, sy1;
      projectViewerPointF(route[i].lat, route[i].lon, sx1, sy1, centerLat, centerLon, cardCenterX, cardCenterY, scale, cosA, sinA, latRad);
      bool keepNode = (i == routeLen - 1) || (i == nav.routeIndex) || i == nav.routeIndex+1;
      if (!keepNode) {
        float ddx = sx1 - sx0, ddy = sy1 - sy0;
        if ((ddx * ddx + ddy * ddy) < 4.0f) continue;
      }
      uint16_t segCol = (tbtActive && nav.routeIndex > 0 && i <= nav.routeIndex) ? 0xFA40 : 0x05BF;
      mapRenderLineAA(sx0, sy0, sx1, sy1, segCol, 4, clipX1, clipY1, clipX2, clipY2, fb);
      if(i==nav.routeIndex+1){
        float t=AsyncNavRouting::instance().segmentFraction();
        if(t>0)mapRenderLineAA(sx0,sy0,sx0+t*(sx1-sx0),sy0+t*(sy1-sy0),0xFA40,4,clipX1,clipY1,clipX2,clipY2,fb);
      }
      sx0 = sx1;
      sy0 = sy1;
    }
  }

  if (hasViewportCenter) {
    drawSavedPlaceMarkers(clipX1, clipY1, clipX2, clipY2, mapHasDest, mapDestLat, mapDestLon,
      [&](double lat, double lon, float& x, float& y) {
        projectViewerPointF(lat, lon, x, y, centerLat, centerLon, cardCenterX, cardCenterY, scale, cosA, sinA, latRad);
      });
  }

  // 2b. Destination Pin (Frame 402333: Red pin with blue center dot)
  if (mapHasDest) {
    int pinScreenX, pinScreenY;
    projectViewerPoint(mapDestLat, mapDestLon, pinScreenX, pinScreenY, centerLat, centerLon, cardCenterX, cardCenterY, scale, cosA, sinA, latRad);
    if (pinScreenX >= -30 && pinScreenX <= 270 && pinScreenY >= 0 && pinScreenY <= 320) {
      display.drawBitmap(pinScreenX - 14, pinScreenY - 34, destPinMask28x35, 28, 35, 0xF9A4);
      display.fillCircle(pinScreenX, pinScreenY - 22, 4, 0x05BF);
    }
  }

  // 3. User self-location puck: pinned strictly to screen center while auto-following / TBT navigating
  if (hasUserGps && hasViewportCenter) {
    int userScreenX = cardCenterX, userScreenY = cardCenterY;
    if (!mapAutoFollow) {
      projectViewerPoint(userLat, userLon, userScreenX, userScreenY, centerLat, centerLon, cardCenterX, cardCenterY, scale, cosA, sinA, latRad);
    }
    if (userScreenX >= -25 && userScreenX <= 265 && userScreenY >= 5 && userScreenY <= 315) {
      drawSelfLocPuck(display, userScreenX, userScreenY, markerHeading, 0.75f);
    }
  }

  // 4. Top-Left Pill: Live remaining distance left to destination (Frame 402334)
  if (mapHasDest || routeLen > 1) {
    display.fillRoundRect(8, 36, 96, 34, 17, 0xF9A4);
    float remDistM = -1.0f;
    if (AsyncNavRouting::instance().isNavigating() && nav.remainDistKm > 0.0f) {
      remDistM = nav.remainDistKm * 1000.0f;
    } else if (AsyncNavRouting::instance().getRoadDistanceM() > 0.0f) {
      remDistM = AsyncNavRouting::instance().getRoadDistanceM();
    } else if (hasUserGps) {
      remDistM = haversineKm(ride.lat, ride.lon, mapDestLat, mapDestLon) * 1000.0f;
    }
    String distStr = (remDistM < 0.0f) ? String("--") : ((remDistM < 1000.0f) ? (String((int)lroundf(remDistM)) + "m") : (String(remDistM / 1000.0f, 1) + "km"));
    centeredLabel(8, 45, 96, distStr, 2, 0xFFFF);
    if (mapHasDest && (mapDestLat != 0.0 || mapDestLon != 0.0)) {
      display.fillCircle(129, 53, 17, uiCard());
      display.drawCircle(129, 53, 17, darkTheme ? 0x39E7 : 0xC618);
      drawCustomIcon(display, 129 - 9, 53 - 9, darkTheme ? 0x475F : 0x0395, CustomIcon::savePlaceIcon, 18, 18);
    }
  } else if (mapPannedAway) {
    // Drop Pin Pill at top-left (x=8, y=36, w=96, h=34, r=17, gutter = 8px left, 8px top)
    display.fillRoundRect(8, 36, 96, 34, 17, 0xF9A4);
    centeredLabel(8, 48, 96, "Drop Pin", 1, 0xFFFF);
  }

  // 5. Floating Circular Controls (All synchronized to Height = 34px, Radius = 17px)
  // Top-Right: Zoom In [+] at (215, 53), r=17 (gutter = 8px right, 8px top)
  display.fillCircle(215, 53, 17, uiCard());
  display.drawCircle(215, 53, 17, darkTheme ? 0x39E7 : 0xC618);
  display.drawFastHLine(210, 53, 11, uiFg());
  display.drawFastHLine(210, 54, 11, uiFg());
  display.drawFastVLine(215, 48, 11, uiFg());
  display.drawFastVLine(214, 48, 11, uiFg());

  // Top-Right: Zoom Out [-] at (215, 93), r=17
  display.fillCircle(215, 93, 17, uiCard());
  display.drawCircle(215, 93, 17, darkTheme ? 0x39E7 : 0xC618);
  display.drawFastHLine(210, 93, 11, uiFg());
  display.drawFastHLine(210, 94, 11, uiFg());

  // Top-Right: Compass Button at (215, 133), r=17
  drawCompassCoin(display, 215, 133, compassH, 17);

  // Bottom-Left: Search Button at (25, 265), r=17 (gutter = 8px left, 8px bottom from navbar at y=290)
  display.fillCircle(25, 265, 17, uiCard());
  display.drawCircle(25, 265, 17, darkTheme ? 0x39E7 : 0xC618);
  display.drawBitmap(17, 257, searchIconMask16x16, 16, 16, uiFg());

  // Bottom-Right: Snap to my location at (215, 265), r=17 (gutter = 8px right, 8px bottom from navbar at y=290)
  display.fillCircle(215, 265, 17, 0x335F);
  display.drawCircle(215, 265, 17, 0x541F);
  drawVectorReticle(display, 215, 265, 0xFFFF);

  // 6. Bottom Action / TBT Pill (between Search at x=25 and Snap at x=215)
  // Button at x=49..191 (w=142, h=34, r=17), centered at y=265 (y=248..282, gutter=8px to bottom nav)
  bool showError = (AsyncNavRouting::instance().getNetworkState() == NET_FAILED && millis() < AsyncNavRouting::instance().getErrorExpiryMs());

  if (AsyncNavRouting::instance().isFetchingRoute() || showError) {
    uint16_t pillBg = showError ? 0xF9A4 : 0x335F;
    uint16_t pillBorder = showError ? 0xFA40 : 0x5C1F;
    display.fillRoundRect(49, 248, 142, 34, 17, pillBg);
    display.drawRoundRect(49, 248, 142, 34, 17, pillBorder);
    const char* sMsg = AsyncNavRouting::instance().getRouteStatusMessage();
    centeredLabel(49, 258, 142, (sMsg && strlen(sMsg) > 0) ? sMsg : (showError ? "Route Error" : "Connecting..."), 1, 0xFFFF);
  } else if (AsyncNavRouting::instance().isNavigating()) {
    // Frame 402334: Vibrant Red TBT Pill at bottom center!
    display.fillRoundRect(49, 248, 142, 34, 17, 0xF9A4);
    
    const TurnInstruction* curTurn = AsyncNavRouting::instance().getCurrentTurn();
    String tbtStr = "Continue";
    if(AsyncNavRouting::instance().offCourse()) tbtStr="Off route";
    else if (curTurn) {
      float dM = AsyncNavRouting::instance().getDistanceToNextTurnM();
      String distText;
      if (dM < 7.0f) distText = "NOW";
      else if (dM >= 1000.0f) distText = String(dM / 1000.0f, 1) + "km";
      else distText = String((int)roundf(dM)) + "m";

      switch (curTurn->type) {
        case MANEUVER_RIGHT:        tbtStr = "Turn right " + distText; break;
        case MANEUVER_LEFT:         tbtStr = "Turn left " + distText; break;
        case MANEUVER_SLIGHT_RIGHT: tbtStr = "Bear right " + distText; break;
        case MANEUVER_SLIGHT_LEFT:  tbtStr = "Bear left " + distText; break;
        case MANEUVER_SHARP_RIGHT:  tbtStr = "Sharp right " + distText; break;
        case MANEUVER_SHARP_LEFT:   tbtStr = "Sharp left " + distText; break;
        case MANEUVER_UTURN:        tbtStr = "U-Turn " + distText; break;
        case MANEUVER_ROUNDABOUT:   tbtStr = "Roundabout " + distText; break;
        case MANEUVER_ARRIVE:       tbtStr = (dM < 7.0f) ? "Arriving" : ("Arrive in " + distText); break;
        case MANEUVER_DEPART:       tbtStr = "Depart " + distText; break;
        default:                    tbtStr = "Continue " + distText; break;
      }
    }
    int tw2 = textWidth(tbtStr, 2);
    int fSz = (tw2 <= 134) ? 2 : 1;
    int textY = (fSz == 2) ? 257 : 260;
    centeredLabel(49, textY, 142, tbtStr, fSz, 0xFFFF);
  } else if (routeLen > 1) {
    // Frame 402333: Blue "Start Route" pill with directions icon
    display.fillRoundRect(49, 248, 142, 34, 17, 0x335F);
    display.drawRoundRect(49, 248, 142, 34, 17, 0x5C1F);
    int totalW = 16 + 6 + textWidth("Start Route", 2);
    int startX = 49 + (142 - totalW) / 2;
    drawCustomIcon(display, startX, 257, 0xFFFF, CustomIcon::directionIcon);
    label(startX + 22, 258, "Start Route", 2, 0xFFFF);
  } else if (mapHasDest) {
    // Frame 402328: Blue "Navigate now" pill
    display.fillRoundRect(49, 248, 142, 34, 17, 0x335F);
    display.drawRoundRect(49, 248, 142, 34, 17, 0x5C1F);
    centeredLabel(49, 257, 142, "Navigate now", 2, 0xFFFF);
  }

  if (mapSaveToastMs > 0 && (millis() - mapSaveToastMs < 2400UL) && mapSaveToastMsg.length() > 0) {
    uint16_t tBg = mapSaveToastErr ? (darkTheme ? 0x3800 : 0xFDB8) : (darkTheme ? 0x0940 : 0xD753);
    uint16_t tBorder = mapSaveToastErr ? 0xF800 : (darkTheme ? 0x2FE8 : 0x0520);
    uint16_t tFg = mapSaveToastErr ? (darkTheme ? 0xFFFF : 0x8000) : (darkTheme ? 0xFFFF : 0x0270);
    display.fillRoundRect(20, 74, 200, 30, 15, tBg);
    display.drawRoundRect(20, 74, 200, 30, 15, tBorder);
    centeredLabel(26, 82, 188, fitBrowserText(mapSaveToastMsg, 184), 1, tFg);
  }

  display.fillRect(0, 290, 240, 30, uiBg());
  drawGlobalNav();
}

static void drawMapSearchApp() {
  statusBar();

  // Top display capsule (x=8, y=37, w=224, h=54, r=27)
  display.fillRoundRect(8, 37, 224, 54, 27, uiCard());
  display.drawRoundRect(8, 37, 224, 54, 27, darkTheme ? 0x2945 : 0xD6BA);

  String fieldLabel = (mapSearchField == 0) ? "LAT: " : "LON: ";
  String& fieldVal = (mapSearchField == 0) ? mapSearchLat : mapSearchLon;

  label(24, 55, fieldLabel, 2, uiMuted());
  label(24 + textWidth(fieldLabel, 2), 55, fieldVal, 2, uiFg());

  // Blue Snap to my location circular button at (202, 64), radius 15
  display.fillCircle(202, 64, 15, 0x335F);
  display.drawCircle(202, 64, 15, 0x541F);
  drawVectorReticle(display, 202, 64, 0xFFFF);

  // Keypad Row 1 (y=101, h=54, r=27)
  display.fillRoundRect(8, 101, 224, 54, 27, uiCard());
  display.drawRoundRect(8, 101, 224, 54, 27, darkTheme ? 0x2945 : 0xD6BA);
  centeredLabel(8 + 0 * 56, 119, 56, "1", 2, uiFg());
  centeredLabel(8 + 1 * 56, 119, 56, "2", 2, uiFg());
  centeredLabel(8 + 2 * 56, 119, 56, "3", 2, uiFg());
  centeredLabel(8 + 3 * 56, 119, 56, "4", 2, uiFg());

  // Keypad Row 2 (y=163, h=54, r=27)
  display.fillRoundRect(8, 163, 224, 54, 27, uiCard());
  display.drawRoundRect(8, 163, 224, 54, 27, darkTheme ? 0x2945 : 0xD6BA);
  centeredLabel(8 + 0 * 56, 181, 56, "5", 2, uiFg());
  centeredLabel(8 + 1 * 56, 181, 56, "6", 2, uiFg());
  centeredLabel(8 + 2 * 56, 181, 56, "7", 2, uiFg());
  centeredLabel(8 + 3 * 56, 181, 56, "8", 2, uiFg());

  // Keypad Row 3 (y=225, h=54, r=27)
  display.fillRoundRect(8, 225, 224, 54, 27, uiCard());
  display.drawRoundRect(8, 225, 224, 54, 27, darkTheme ? 0x2945 : 0xD6BA);
  centeredLabel(8 + 0 * 56, 243, 56, "9", 2, uiFg());
  centeredLabel(8 + 1 * 56, 243, 56, "0", 2, uiFg());
  centeredLabel(8 + 2 * 56, 243, 56, ".", 2, uiFg());

  // Red Circular Backspace button at (200, 252), radius 22
  display.fillCircle(200, 252, 22, 0x8800);
  display.drawBitmap(192, 246, bkspArrowMask16x12, 16, 12, 0xFFFF);

  display.fillRect(0, 290, 240, 30, uiBg());
  drawGlobalNav();
}

static void drawMapSelfLocApp() {
  statusBar();

  // Top slender map window (x=8, y=37, w=224, h=118, r=16)
  uint16_t terrainBg = darkTheme ? 0x18E3 : 0xE71B;
  display.fillRoundRect(8, 37, 224, 118, 16, terrainBg);

  const int clipX1 = 9, clipY1 = 38, clipX2 = 231, clipY2 = 153;
  const int cardCenterX = 120, cardCenterY = 96;

  float scale = 0.48f; // Street View scale for slender preview

  if (mapDetailsTarget == 1) {
    // Dropped Pin Details
    double centerLat = mapDestLat;
    double centerLon = mapDestLon;
    renderMapTiles(clipX1, clipY1, clipX2, clipY2, cardCenterX, cardCenterY, centerLat, centerLon, scale, 0.0f);
    // Red destination pin at center of slender preview window
    display.drawBitmap(cardCenterX - 14, cardCenterY - 34, destPinMask28x35, 28, 35, 0xF9A4);

    // Clean corner triangles and rounded border for slender window
    display.fillTriangle(8, 37, 24, 37, 8, 53, uiBg());
    display.fillTriangle(231, 37, 215, 37, 231, 53, uiBg());
    display.fillTriangle(8, 154, 24, 154, 8, 138, uiBg());
    display.fillTriangle(231, 154, 215, 154, 231, 138, uiBg());
    display.drawRoundRect(8, 37, 224, 118, 16, darkTheme ? 0x39E7 : 0xC618);

    // Middle capsule: LAT (x=8, y=163, w=224, h=54, r=27)
    display.fillRoundRect(8, 163, 224, 54, 27, uiCard());
    display.drawRoundRect(8, 163, 224, 54, 27, darkTheme ? 0x2945 : 0xD6BA);
    String latValStr = String(mapDestLat, 4);
    String latFull = "LAT: " + latValStr;
    int latW = textWidth(latFull, 2);
    int startX = (240 - latW) / 2;
    label(startX, 181, "LAT: ", 2, uiMuted());
    label(startX + textWidth("LAT: ", 2), 181, latValStr, 2, uiFg());

    // Bottom capsule: LON (x=8, y=225, w=224, h=54, r=27)
    display.fillRoundRect(8, 225, 224, 54, 27, uiCard());
    display.drawRoundRect(8, 225, 224, 54, 27, darkTheme ? 0x2945 : 0xD6BA);
    String lonValStr = String(mapDestLon, 4);
    String lonFull = "LON: " + lonValStr;
    int lonW = textWidth(lonFull, 2);
    int startX2 = (240 - lonW) / 2;
    label(startX2, 243, "LON: ", 2, uiMuted());
    label(startX2 + textWidth("LON: ", 2), 243, lonValStr, 2, uiFg());
  } else {
    // User Self-Location Details
    bool hasGpsLoc = (ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && ride.lat != 0.0);
    if (hasGpsLoc) {
      double centerLat = ride.lat;
      double centerLon = ride.lon;
      float markerHeading = activityMapNorthUp ? s_fusedHeading : 0.0f;
      float rotHeading = activityMapNorthUp ? 0.0f : s_fusedHeading;
      renderMapTiles(clipX1, clipY1, clipX2, clipY2, cardCenterX, cardCenterY, centerLat, centerLon, scale, rotHeading);
      drawSelfLocPuck(display, cardCenterX, cardCenterY, markerHeading, 0.75f);
    } else {
      display.fillRoundRect(8, 37, 224, 118, 16, uiCard());
      centeredLabel(8, 84, 224, "NO GPS FIX", 2, uiFg());
      centeredLabel(8, 106, 224, "Waiting for coordinates", 1, uiMuted());
    }

    // Clean corner triangles and rounded border for slender window
    display.fillTriangle(8, 37, 24, 37, 8, 53, uiBg());
    display.fillTriangle(231, 37, 215, 37, 231, 53, uiBg());
    display.fillTriangle(8, 154, 24, 154, 8, 138, uiBg());
    display.fillTriangle(231, 154, 215, 154, 231, 138, uiBg());
    display.drawRoundRect(8, 37, 224, 118, 16, darkTheme ? 0x39E7 : 0xC618);

    // Middle capsule: LAT (x=8, y=163, w=224, h=54, r=27)
    display.fillRoundRect(8, 163, 224, 54, 27, uiCard());
    display.drawRoundRect(8, 163, 224, 54, 27, darkTheme ? 0x2945 : 0xD6BA);
    String latValStr = hasGpsLoc ? String(ride.lat, 4) : "--.----";
    String latFull = "LAT: " + latValStr;
    int latW = textWidth(latFull, 2);
    int startX = (240 - latW) / 2;
    label(startX, 181, "LAT: ", 2, uiMuted());
    label(startX + textWidth("LAT: ", 2), 181, latValStr, 2, hasGpsLoc ? uiFg() : uiMuted());

    // Bottom capsule: LON (x=8, y=225, w=224, h=54, r=27)
    display.fillRoundRect(8, 225, 224, 54, 27, uiCard());
    display.drawRoundRect(8, 225, 224, 54, 27, darkTheme ? 0x2945 : 0xD6BA);
    String lonValStr = hasGpsLoc ? String(ride.lon, 4) : "--.----";
    String lonFull = "LON: " + lonValStr;
    int lonW = textWidth(lonFull, 2);
    int startX2 = (240 - lonW) / 2;
    label(startX2, 243, "LON: ", 2, uiMuted());
    label(startX2 + textWidth("LON: ", 2), 243, lonValStr, 2, hasGpsLoc ? uiFg() : uiMuted());
  }

  display.fillRect(0, 290, 240, 30, uiBg());
  drawGlobalNav();
}

static void drawSensorPillTile(int x, int y, int w, int h, CustomIcon icon,
                               const String& val, const char* subLabel,
                               bool active, uint16_t darkBg, uint16_t lightBg,
                               uint16_t darkFg, uint16_t lightFg) {
  uint16_t bg = active ? (darkTheme ? darkBg : lightBg) : (darkTheme ? 0x18C3 : 0xEF5D);
  uint16_t fg = darkTheme ? darkFg : lightFg;
  const int r = 28; // Heavily circular corners matching 54px/78px pill language
  display.fillRoundRect(x, y, w, h, r, bg);
  if (!darkTheme) {
    display.drawRoundRect(x, y, w, h, r, active ? fg : 0xD69A);
  }
  if (active) {
    display.fillCircle(x + w - 18, y + 17, 3, darkTheme ? 0x07E0 : 0x2400);
  }
  drawCustomIcon(display, x + (w - 24) / 2, y + 12, active ? fg : uiFg(), icon, 24, 24);
  centeredLabel(x, y + 41, w, val, 2, active ? fg : uiMuted());
  centeredLabel(x, y + 60, w, subLabel, 1, active ? fg : uiMuted());
}

static int sensorsProfileMaskForSubpage(int subpage) {
  if (subpage == 1) return 1;            // 0x180D HRM
  if (subpage == 2 || subpage == 3) return 2; // 0x1816 CSC (Speed / Cadence)
  return 4;                              // 0x1818 Cycling Power
}

struct DiscoveredBleRow { int idx; char name[32]; char addr[24]; };

static int collectMatchingBlePeers(int profileMask, DiscoveredBleRow* out, int maxOut) {
  int count = 0;
  if (!bleMutex || maxOut <= 0) return 0;
  xSemaphoreTake(bleMutex, portMAX_DELAY);
  for (int i = 0; i < bleFoundCount && count < maxOut; i++) {
    if (bleFound[i].profiles & profileMask) {
      if (out) {
        out[count].idx = i;
        snprintf(out[count].name, sizeof(out[count].name), "%s", bleFound[i].name);
        snprintf(out[count].addr, sizeof(out[count].addr), "%s", bleFound[i].address);
      }
      count++;
    }
  }
  xSemaphoreGive(bleMutex);
  return count;
}

struct UnifiedSensorRow {
  uint8_t proto; // PROTO_BLE or PROTO_ANT
  int bleIdx;
  char name[32];
  char subtitle[28];
  uint16_t antDevNum;
  uint8_t antDevType;
  uint8_t antTransType;
  int8_t rssi;
};

static const char* antTypeTag(uint8_t devType) {
  uint8_t t = devType & 0x7F;
  if (t == ANTPLUS_DEVTYPE_HRM) return "HRM";
  if (t == ANTPLUS_DEVTYPE_BIKE_SPDCAD) return "Spd/Cad";
  if (t == ANTPLUS_DEVTYPE_BIKE_SPEED) return "Speed";
  if (t == ANTPLUS_DEVTYPE_BIKE_CADENCE) return "Cadence";
  if (t == ANTPLUS_DEVTYPE_BIKE_POWER) return "Power";
  return "ANT+";
}

static int collectUnifiedPeers(int subpage, UnifiedSensorRow* out, int maxOut) {
  if (subpage < 1 || subpage > 4 || maxOut <= 0) return 0;
  int count = 0;
  uint8_t wantProto = getSensorCategoryPref(subpage);
  int mask = sensorsProfileMaskForSubpage(subpage);
  if (subpage == 3) mask |= 4; // Cycling Power meters also report crank cadence over BLE
  if (wantProto == PROTO_ANT && antEnabled) {
    AntDiscoveredPeer antPeers[12];
    int aCnt = antGetDiscovered(subpage, antPeers, 12);
    for (int i = 0; i < aCnt && count < maxOut; i++) {
      if (out) {
        out[count] = {};
        out[count].proto = PROTO_ANT;
        out[count].bleIdx = -1;
        out[count].antDevNum = antPeers[i].devNum;
        out[count].antDevType = antPeers[i].devType;
        out[count].antTransType = antPeers[i].transType;
        out[count].rssi = antPeers[i].rssi;
        snprintf(out[count].name, sizeof(out[count].name), "%s #%u", antTypeTag(antPeers[i].devType), (unsigned)antPeers[i].devNum);
        if (antPeers[i].rssi < 0) snprintf(out[count].subtitle, sizeof(out[count].subtitle), "ANT+  %d dBm", (int)antPeers[i].rssi);
        else snprintf(out[count].subtitle, sizeof(out[count].subtitle), "ANT+  2457MHz");
      }
      count++;
    }
  } else if (wantProto == PROTO_BLE && bleEnabled && bleMutex) {
    xSemaphoreTake(bleMutex, portMAX_DELAY);
    for (int i = 0; i < bleFoundCount && count < maxOut; i++) {
      if (!(bleFound[i].profiles & mask)) continue;
      if (out) {
        out[count] = {};
        out[count].proto = PROTO_BLE;
        out[count].bleIdx = i;
        out[count].rssi = bleFound[i].rssi;
        snprintf(out[count].name, sizeof(out[count].name), "%s", bleFound[i].name);
        if (bleFound[i].rssi < 0) snprintf(out[count].subtitle, sizeof(out[count].subtitle), "BLE  %d dBm", (int)bleFound[i].rssi);
        else snprintf(out[count].subtitle, sizeof(out[count].subtitle), "BLE  %s", bleFound[i].address + max(0, (int)strlen(bleFound[i].address) - 8));
      }
      count++;
    }
    xSemaphoreGive(bleMutex);
  }
  return count;
}

static int sensorsDiscoveryMaxScroll() {
  if (sensorsGuideSubpage < 1 || sensorsGuideSubpage > 4) return 0;
  if (addProtocolCat!=sensorsGuideSubpage && sensCatBind[sensorsGuideSubpage - 1].proto != PROTO_NONE) return 0;
  int n = collectUnifiedPeers(sensorsGuideSubpage, nullptr, 16);
  return max(0, n * 62 - 204);
}

static void drawSensorDiscoveryHeader(int cat, const char* title, CustomIcon ico,
                                      uint16_t accentCol) {
  int cap1 = textFont(1).cap;
  int cap2 = textFont(2).cap;
  drawCustomIcon(display, 18, 32 + (46 - 22) / 2, accentCol, ico, 22, 22);
  label(44, 32 + (46 - cap2) / 2, title, 2, uiFg());

  bool isBle = (getSensorCategoryPref(cat) == PROTO_BLE);
  bool radioOn = isBle ? bleEnabled : antEnabled;
  uint16_t pBg = isBle ? (darkTheme ? 0x0905 : 0xDF9F) : (darkTheme ? 0x28A1 : 0xFF7B);
  uint16_t pFg = isBle ? (darkTheme ? 0x475F : 0x0395) : (darkTheme ? 0xFC40 : 0xD2E0);
  if (!radioOn) {
    pBg = darkTheme ? 0x2104 : 0xE71C;
    pFg = uiMuted();
  }
  constexpr int pillX = 147, pillW = 76;
  display.fillRoundRect(pillX, 39, pillW, 32, 16, pBg);
  const char* pLbl = isBle ? "BLE" : "ANT+";
  const int tw = textWidth(pLbl, 1);
  // Reserve the dot even while dark so the group stays centered throughout the blink.
  const int groupW = 16 + 4 + tw + (radioOn ? 5 + 7 : 0);
  const int left = pillX + (pillW - groupW) / 2;
  drawCustomIcon(display, left, 47, pFg,
                 isBle ? CustomIcon::bluetoothConnectedIcon : CustomIcon::antIconLarge, 16, 16);
  label(left + 20, 39 + (32 - cap1) / 2, pLbl, 1, pFg);
  if (radioOn && ((millis() / 350UL) % 2 == 0))
    display.fillCircle(left + groupW - 4, 55, 3, pFg);
}

#include "favorite_mask.h"
#include "crank_motion.h"

static void drawSensorHeroCrank(uint16_t* fb, float cx, float cy, uint16_t col, float angleDeg) {
  uint16_t bg=uiBg();
  auto stroke=[&](float x,float y,float u,float v,uint16_t color,int w){
    mapRenderLineAA(x,y,u,v,color,w,2,30,154,146,fb);
  };
  float a=angleDeg*PI/180, dx=47*cosf(a), dy=47*sinf(a);
  auto arm=[&](float x,float y){
    stroke(cx,cy,x,y,col,10);
    stroke(cx,cy,x,y,bg,4);
    stroke(x-13,y,x+13,y,col,11);
    stroke(x-13,y,x+13,y,bg,5);
  };
  arm(cx-dx,cy-dy);
  stroke(22,cy-30,cx,cy-30,col,3);
  stroke(22,cy+47,cx+8,cy+29,col,3);
  mapFillCircleAA(fb,cx,cy,30,bg,2,30,154,146);
  mapStrokeArcAA(fb,cx,cy,30,3,0,360,col);
  arm(cx+dx,cy+dy);
  mapFillCircleAA(fb,cx,cy,7,bg,2,30,154,146);
  mapStrokeArcAA(fb,cx,cy,7,3,0,360,col);
}

// Resample only the animated heart mask.
static void sensorMask4(uint16_t* fb,int x,int y,int w,int h,const uint8_t* bits,
                        int sw,int sh,uint16_t color) {
  if(!fb || w<=0 || h<=0 || !sw || !sh)return;
  auto alpha=[&](int i){return (bits[i/2]>>((i&1)?0:4))&15;};
  for(int j=0;j<h;j++){
    if(y+j<30 || y+j>=150)continue;
    int v=j*(sh-1)*256/max(1,h-1), row=(v>>8)*sw, fy=v&255;
    int next=min(row+sw,(sh-1)*sw);
    for(int k=0;k<w;k++){
      if(unsigned(x+k)>=DISP_W)continue;
      int u=k*(sw-1)*256/max(1,w-1), l=u>>8, r=min(l+1,sw-1), fx=u&255;
      int top=alpha(row+l)*(256-fx)+alpha(row+r)*fx;
      int bot=alpha(next+l)*(256-fx)+alpha(next+r)*fx;
      int coverage=(top*(256-fy)+bot*fy+32768)>>16;
      if(coverage){
        auto& dst=fb[(y+j)*DISP_W+x+k];
        dst=blendText(color,dst,coverage);
      }
    }
  }
}

#include "sensor_digits.h"

// Draw at 1:1 pixel resolution. Select a compact strike for wide readings.
static void sensorReading(uint16_t* fb,const String& value,int cx,int cy,int width,uint16_t col){
  if(!fb || !value.length() || value.length()>3)return;
  unsigned face=unsigned(activeFontId)<6?unsigned(activeFontId):0;
  for(int compact=0;compact<2;compact++){
    auto& digits=sensorDigits[face*2+compact];
    int pos[3],pen=0,right=0;
    auto glyph=[&](char c)->const SmoothGlyph& {
      return digits[(c>='0' && c<='9')?c-'0':10];
    };
    for(unsigned i=0;i<value.length();i++){
      const auto& g=glyph(value[i]);
      pos[i]=(pen+8)/16+g.x;
      right=pos[i]+g.w;
      pen+=g.advance;
    }
    if(right-pos[0]>width && !compact)continue;
    int origin=cx-(right+pos[0])/2;
    int baseline=cy+(compact?17:21);
    for(unsigned i=0;i<value.length();i++){
      const auto& g=glyph(value[i]);
      for(int y=0;y<g.h;y++)for(int x=0;x<g.w;x++){
        int k=y*g.w+x;
        int alpha=(sensorBits[g.offset+k/2]>>((k&1)?0:4))&15;
        int px=origin+pos[i]+x,py=baseline-g.h-g.y+y;
        if(alpha && unsigned(px)<DISP_W && unsigned(py)<DISP_H){
          auto& dst=fb[py*DISP_W+px];
          dst=blendText(col,dst,alpha);
        }
      }
    }
    break;
  }
}

static void drawSensorHeroHeart(uint16_t* fb,float cx,float cy,uint16_t red,float pulse){
  for(int layer=2;layer>=0;--layer){
    int size=lroundf(80+17*layer+pulse*(7-layer));
    uint16_t color=layer ? blendText(red,uiBg(),layer==2?1:2) : red;
    sensorMask4(fb,int(cx)-size/2,int(cy)-size/2,size,size,favoriteAlpha,120,120,color);
  }
}

static void drawSensorHeroWheel(uint16_t* fb, float cx, float cy, uint16_t col, float angleDeg) {
  if (!fb) return;
  const int cX1 = 8, cY1 = 30, cX2 = 128, cY2 = 142;
  const uint16_t bg = uiBg();
  mapStrokeArcAA(fb, cx, cy, 36.0f, 3.5f, 0.0f, 360.0f, col);
  mapStrokeArcAA(fb, cx, cy, 30.0f, 1.5f, 0.0f, 360.0f, blendText(col, bg, 8));
  for (int i = 0; i < 6; i++) {
    float a = (angleDeg + (float)i * 60.0f) * (PI / 180.0f);
    mapRenderLineAA(cx + 5.0f * cosf(a), cy + 5.0f * sinf(a),
                    cx + 29.0f * cosf(a), cy + 29.0f * sinf(a), col, 2, cX1, cY1, cX2, cY2, fb);
  }
  mapFillCircleAA(fb, cx, cy, 6.0f, bg, cX1, cY1, cX2, cY2);
  mapStrokeArcAA(fb, cx, cy, 6.0f, 2.5f, 0.0f, 360.0f, col);
}

static void drawSensorHeroPower(uint16_t* fb, float cx, float cy, uint16_t col, float pulseAmt) {
  if (!fb) return;
  const int cX1 = 8, cY1 = 30, cX2 = 128, cY2 = 142;
  const uint16_t bg = uiBg();
  mapStrokeArcAA(fb, cx, cy, 35.0f + 3.0f * pulseAmt, 2.0f, 0.0f, 360.0f, blendText(col, bg, 3));
  mapStrokeArcAA(fb, cx, cy, 27.0f + 2.0f * pulseAmt, 2.5f, 0.0f, 360.0f, blendText(col, bg, 6));
  float s = 1.0f + 0.08f * pulseAmt;
  float bx[6] = { cx + 4.0f * s, cx - 15.0f * s, cx - 1.0f * s, cx - 5.0f * s, cx + 15.0f * s, cx + 1.0f * s };
  float by[6] = { cy - 24.0f * s, cy + 2.0f * s, cy + 2.0f * s, cy + 24.0f * s, cy - 2.0f * s, cy - 2.0f * s };
  mapFillPolygonAA(bx, by, 6, col, cX1, cY1, cX2, cY2, fb);
}

static void drawSensorsApp() {
  statusBar(true, false);
  display.fillRect(0, 26, DISP_W, 264, uiBg());

  uint16_t idleBg = darkTheme ? 0x18C3 : 0xEF5D;
  uint16_t borderCol = darkTheme ? 0x2945 : 0xD69A;
  int cap0 = textFont(0).cap;
  int cap1 = textFont(1).cap;
  int cap2 = textFont(2).cap;

  struct CatMeta {
    const char* title;
    const char* unit;
    CustomIcon ico;
    uint16_t darkBg, lightBg, darkFg, lightFg;
  };
  static const CatMeta kMeta[4] = {
    {"HRM",     "BPM",  CustomIcon::heartRateIcon,   0x3062, 0xFF1C, 0xF945, 0xC800},
    {"SPEED",   "KM/H", CustomIcon::speedometerIcon, 0x0905, 0xDF9F, 0x475F, 0x0395},
    {"CADENCE", "RPM",  CustomIcon::cadenceCrankIcon, 0x28A1, 0xFF7B, 0xFC40, 0xD2E0},
    {"POWER",   "W",    CustomIcon::powerIcon,       0x28E1, 0xFF9A, 0xFE42, 0xBB80}
  };

  bool catLive[4] = {
    bleHRReady && bleHR > 0,
    bleSpeedReady,
    bleCadReady,
    blePowerReady
  };
  String catVal[4] = {
    catLive[0] ? String(bleHR) : "--",
    catLive[1] ? String(bleSpeed, 1) : "--",
    catLive[2] ? String(bleCad) : "--",
    catLive[3] ? String(blePower) : "--"
  };

  if (sensorsGuideSubpage >= 1 && sensorsGuideSubpage <= 4) {
    int idx = sensorsGuideSubpage - 1;
    const CatMeta& m = kMeta[idx];
    SensorCatBinding bindCopy = {};
    if (bleMutex) {
      xSemaphoreTake(bleMutex, portMAX_DELAY);
      bindCopy = sensCatBind[idx];
      xSemaphoreGive(bleMutex);
    }
    uint16_t accentCol = darkTheme ? m.darkFg : m.lightFg;

    if (bindCopy.proto != PROTO_NONE && addProtocolCat != sensorsGuideSubpage) {
      if (sensScanCat == sensorsGuideSubpage) sensorsStopAutoScan();
      bool isBle = (bindCopy.proto == PROTO_BLE);
      bool live = catLive[idx];
      int hrZone = (idx == 0 && live) ? calcHrZone(bleHR) : 0;
      if (idx == 0 && live) accentCol = hrZoneFgColor(bleHR);
      uint16_t secTextCol = darkTheme ? 0xB596 : 0x4208;
      uint16_t valTextCol = live ? uiFg() : uiMuted();

      if (sensorsDetailPage == 0) {
        // ── Page 0: Animated Hero + Shaded Live Telemetry Graph ─────────────────
        uint32_t now = millis();
        uint16_t* fb = display.getBuffer();

        // Update continuous cadence & wheel rotation angles smoothly across frames
        static CrankMotion crank;
        static uint32_t s_cadPrevMs = 0;
        static float s_spdAngleDeg = 0.0f;
        static uint32_t s_spdPrevMs = 0;
        if (idx==2) {
          uint32_t elapsed=now-s_cadPrevMs;
          if (!s_cadPrevMs || elapsed>1000) crank.rpm=0;
          else crank.advance(live ? float(bleCad) : 0.f, elapsed*.001f);
          s_cadPrevMs=now;
          accentCol=darkTheme?0xFB00:0xC240;
        }
        if (s_spdPrevMs == 0 || (now - s_spdPrevMs > 250UL)) s_spdPrevMs = now;
        float spdDt = (float)(now - s_spdPrevMs) * 0.001f;
        s_spdPrevMs = now;
        if (idx == 1 && live && bleSpeed > 0.4f) {
          s_spdAngleDeg = fmodf(s_spdAngleDeg + bleSpeed * 12.0f * spdDt, 360.0f);
        }

        const float hCx = 64.0f, hCy = 84.0f;
        if (fb) {
          if (idx == 0) {
            uint16_t heartRed = darkTheme ? 0xF800 : 0xE000;
            float beatAmt = 0.0f;
            if (live && bleHR > 0) {
              uint32_t periodMs = constrain(60000UL / (uint32_t)bleHR, 260UL, 2000UL);
              uint32_t anchor = bleHrFromAnt ? antHrmLastBeatMs : bleHrmLastBeatMs;
              uint32_t rel = (anchor > 0 && now >= anchor) ? ((now - anchor) % periodMs) : (now % periodMs);
              float p = (float)rel / (float)periodMs;
              if (p < 0.16f) beatAmt = sinf((p / 0.16f) * PI);
              else if (p >= 0.20f && p < 0.36f) beatAmt = 0.55f * sinf(((p - 0.20f) / 0.16f) * PI);
            } else {
              beatAmt = 0.25f * (0.5f + 0.5f * sinf((float)now * 0.003f));
              heartRed = blendText(heartRed, uiBg(), 8);
            }
            drawSensorHeroHeart(fb, 67, 85, heartRed, beatAmt);
          } else if (idx == 1) {
            drawSensorHeroWheel(fb, hCx, hCy, live ? accentCol : uiMuted(), s_spdAngleDeg);
          } else if (idx == 2) {
            drawSensorHeroCrank(fb, 77, 85, live ? accentCol : uiMuted(), crank.angle);
          } else {
            float pAmt = live ? (0.4f + 0.6f * (0.5f + 0.5f * sinf((float)now * 0.007f))) : 0.0f;
            drawSensorHeroPower(fb, hCx, hCy, live ? accentCol : uiMuted(), pAmt);
          }
        } else {
          drawMaybeAnimatedSensorIcon(44, 64, live ? accentCol : uiMuted(), m.ico, 40, 40);
        }

        // Right-side Hero Value & Sublabel
        String bigVal = catVal[idx];
        int valFont = (textWidth(bigVal, 4) <= 108) ? 4 : 3;
        int valCap = textFont(valFont).cap;
        bool largeHero=fb && (idx==0 || idx==2);
        if(largeHero) sensorReading(fb,bigVal,idx==0?168:183,idx==0?82:86,idx==0?105:84,valTextCol);
        else centeredLabel(122, 46 + max(0, (44 - valCap) / 2), 112, bigVal, valFont, valTextCol);
        String heroSub = (idx == 0) ? (live ? ("ZONE " + String(hrZone)) : "ZONE --")
                                    : (idx == 3 ? String("WATTS") : String(m.unit));
        if(largeHero) centeredLabel(idx==0?112:127,idx==0?114:120,112,heroSub,0,live?accentCol:uiMuted());
        else centeredLabel(122, 102, 112, heroSub, 1, live ? accentCol : uiMuted());

        // Bottom Shaded Telemetry Graph
        const int gx=20, gy=156, gw=200, gh=115, baseY=gy+gh;
        uint16_t gridCol=blendText(uiFg(),uiBg(),1);
        for(int j=0;j<=5;j++)display.drawFastHLine(gx,gy+j*23,gw,gridCol);

        const SensorHistoryBuf& hb = sensHist[idx];
        if (hb.count >= 2) {
          float minV = hb.getOldest(0), maxV = minV;
          for (int i = 1; i < hb.count; i++) {
            float v = hb.getOldest(i);
            if (v < minV) minV = v;
            if (v > maxV) maxV = v;
          }
          float dispMax = fmaxf(maxV, hb.sessionMax());
          float minSpan = (idx == 1) ? 8.0f : 12.0f;
          if (maxV - minV < minSpan) {
            float mid = 0.5f * (minV + maxV);
            minV = max(0.0f, mid - minSpan * 0.5f);
            maxV = minV + minSpan;
          } else {
            float pad = (maxV - minV) * 0.12f;
            minV = max(0.0f, minV - pad);
            maxV += pad;
          }

          uint16_t fillCol = blendText(accentCol, uiBg(), 2);
          int denom = max(1, (int)hb.count - 1);
          int prevX = gx, prevY = baseY;
          for (int i = 0; i < hb.count; i++) {
            float v = hb.getOldest(i);
            int px = gx + (i * gw) / denom;
            float norm = constrain((v - minV) / (maxV - minV), 0.0f, 1.0f);
            int py = baseY - (int)lroundf(norm * (float)gh);
            if (i > 0) {
              if (fb && px > prevX) {
                for (int fx = prevX; fx <= px; fx++) {
                  float frac = (float)(fx - prevX) / (float)(px - prevX);
                  int fy = prevY + (int)lroundf(frac * (float)(py - prevY));
                  if (fy < baseY) {
                    int yTop = max(gy, fy);
                    for (int yFill = yTop; yFill <= baseY; yFill++) {
                      fb[yFill * DISP_W + fx] = (yFill-gy)%23 ? fillCol : blendText(uiFg(),fillCol,1);
                    }
                  }
                }
              }
              if (fb) {
                mapRenderLineAA((float)prevX, (float)prevY, (float)px, (float)py, accentCol, 3,
                                gx - 2, gy - 2, gx + gw + 2, baseY + 2, fb);
              } else {
                display.drawLine(prevX, prevY, px, py, accentCol);
              }
            }
            prevX = px;
            prevY = py;
          }
          if (fb) {
            mapFillCircleAA(fb, (float)prevX, (float)prevY, 4.5f, accentCol, gx - 5, gy - 5, gx + gw + 5, baseY + 5);
          } else {
            display.fillCircle(prevX, prevY, 4, accentCol);
          }

          String maxStr = (idx == 1) ? String(dispMax, 1) : String((int)lroundf(dispMax));
          String avgStr = ((idx == 1) ? String(hb.average(), 1) : String((int)lroundf(hb.average()))) + " AVG";
          label(20, 154, maxStr, 2, uiFg());
          label(20, 257, avgStr, 2, uiFg());
        } else {
          label(20, 154, "--", 2, uiMuted());
          centeredLabel(16, 206, 208, live ? "Sampling live data..." : "Awaiting signal...", 1, secTextCol);
          label(20, 257, "-- AVG", 2, uiMuted());
        }
        drawGlobalNav();
        return;
      }

      // ── Page 1: Sensor Hardware Details, Battery & Swipe-to-Disconnect ────────
      BoundSensorUiDetails det = getBoundSensorUiDetails(idx);
      isBle = det.isBle;

      // 1. Top Sensor Summary Pill (8, 34, 224, 58, R=24)
      display.fillRoundRect(8, 34, 224, 58, 24, idleBg);
      display.drawRoundRect(8, 34, 224, 58, 24, borderCol);
      drawCustomIcon(display, 18, 34 + (58 - 26) / 2, live ? accentCol : uiMuted(), m.ico, 26, 26);
      String rawName = isBle ? String(bindCopy.name[0] ? bindCopy.name : m.title) : String("ANT+ #") + String(bindCopy.antDevNum);
      String devTitle = fitEllipsisText(rawName, 2, 118);
      label(50, 34 + (58 - cap2) / 2, devTitle, 2, uiFg());

      uint16_t pBg = isBle ? (darkTheme ? 0x0905 : 0xDF9F) : (darkTheme ? 0x28A1 : 0xFF7B);
      uint16_t pFg = isBle ? (darkTheme ? 0x475F : 0x0395) : (darkTheme ? 0xFC40 : 0xD2E0);
      display.fillRoundRect(166, 49, 56, 28, 14, pBg);
      drawCustomIcon(display, 204, 57, pFg, CustomIcon::goNextIcon, 12, 12);
      centeredLabel(167, 49 + (28 - cap0) / 2, 38, isBle ? "BLE" : "ANT+", 0, pFg);

      // 2. Device Diagnostics & Battery Card (8, 100, 224, 120, R=20)
      display.fillRoundRect(8, 100, 224, 120, 20, idleBg);
      display.drawRoundRect(8, 100, 224, 120, 20, borderCol);

      String batStr = "Not reported";
      uint16_t batCol = uiMuted();
      if (det.batPct >= 0) {
        batStr = String((int)det.batPct) + "%";
        if (det.batVolts > 0.5f) batStr += " (" + String(det.batVolts, 2) + "V)";
        batCol = (det.batPct >= 40) ? (darkTheme ? 0x7FE0 : 0x2400) : ((det.batPct >= 20) ? (darkTheme ? 0xFC40 : 0xD2E0) : 0xF800);
      } else if (det.batStatus >= 1 && det.batStatus <= 5) {
        static const char* kAntBatNames[6] = {"--", "NEW", "GOOD", "OK", "LOW", "CRIT"};
        batStr = String(kAntBatNames[det.batStatus]);
        if (det.batVolts > 0.5f) batStr += " (" + String(det.batVolts, 2) + "V)";
        batCol = (det.batStatus <= 2) ? (darkTheme ? 0x7FE0 : 0x2400) : ((det.batStatus == 3) ? (darkTheme ? 0xFC40 : 0xD2E0) : 0xF800);
      }

      String idStr = isBle
        ? (det.mfgName[0] ? String(det.mfgName) : String(det.addr + max(0, (int)strlen(det.addr) - 11)))
        : ("#" + String((unsigned)det.antDevNum) + " (" + String(antTypeTag(det.antDevType)) + ")");
      if (isBle && det.fwRev[0]) idStr = fitEllipsisText(idStr + " v" + String(det.fwRev), 0, 122);
      else if (!isBle && det.antMfgId > 0) idStr += " M" + String((unsigned)det.antMfgId);
      else idStr = fitEllipsisText(idStr, 0, 122);

      String sigStr = (det.rssi < 0 ? (String((int)det.rssi) + " dBm") : String("-- dBm")) +
                      "  Pkt " + String((unsigned long)det.pkts);

      String stateStr = det.status[0] ? String(det.status) : (live ? String("Connected") : String("Waiting"));
      if (idx == 0 && det.rrMs > 0 && isBle) stateStr += "  RR " + String((unsigned)det.rrMs) + "ms";
      else if (idx == 1 && det.validTurns > 0) stateStr += "  " + String((unsigned long)det.validTurns) + " rev";
      stateStr = fitEllipsisText(stateStr, 0, 134);

      struct DetailRow { const char* k; String v; uint16_t vc; };
      DetailRow dRows[4] = {
        { "BATTERY", batStr, batCol },
        { "DEVICE",  idStr,  uiFg() },
        { "SIGNAL",  sigStr, uiFg() },
        { "LINK",    stateStr, live ? accentCol : secTextCol }
      };
      for (int r = 0; r < 4; r++) {
        int ry = 110 + r * 26;
        label(20, ry + 2, dRows[r].k, 0, secTextCol);
        int vw = textWidth(dRows[r].v, 0);
        label(220 - min(vw, 138), ry + 2, dRows[r].v, 0, dRows[r].vc);
        if (r < 3) display.drawFastHLine(20, ry + 20, 200, borderCol);
      }

      // 3. Swipe-to-Disconnect Slider (8, 228, 224, 52, R=26)
      display.fillRoundRect(8, 228, 224, 52, 26, idleBg);
      display.drawRoundRect(8, 228, 224, 52, 26, borderCol);
      const char* discTxt = bindCopy.antDevNum && bindCopy.addr[0] ? "Forget both" : "Swipe to Disconnect";
      int discW = textWidth(discTxt, 0);
      int trackTextX = 94 + max(0, (132 - discW) / 2);
      label(trackTextX, 228 + (52 - cap0) / 2, discTxt, 0, secTextCol);
      int pillX = 8 + sensorSliderOffset;
      display.fillRoundRect(pillX, 228, 84, 52, 26, 0xF800);
      drawCustomIcon(display, pillX + 22, 228 + (52 - 22) / 2, 0xFFFF,
                     isBle ? CustomIcon::bluetoothConnectedIcon : CustomIcon::antIconLarge, 22, 22);
      drawCustomIcon(display, pillX + 54, 228 + (52 - 12) / 2, 0xFFFF, CustomIcon::goNextIcon, 12, 12);
      drawGlobalNav();
      return;
    }

    // ── Discovery / Pairing View ──────────────────────────────────────────────
    sensorsStartAutoScan(sensorsGuideSubpage);

    bool pairingNow = bleIsWaiting();
    char stage[48] = {};
    if (bleMutex) {
      xSemaphoreTake(bleMutex, portMAX_DELAY);
      snprintf(stage, sizeof(stage), "%s", bleResult);
      xSemaphoreGive(bleMutex);
    }

    // Big circular Connecting screen matching Strava direct upload / activity start screen
    if (pairingNow) {
      const int cx = 120, cy = 122, r = 80, thicc = 6;
      uint16_t trackBg = darkTheme ? 0x2104 : 0xCE79;
      uint16_t ringCol = darkTheme ? 0x475F : 0x0395;
      drawColoredArc(cx, cy, r, 0.0f, 360.0f, thicc, trackBg);
      float rotDeg = -90.0f + (float)((millis() / 6UL) % 360UL);
      drawColoredArc(cx, cy, r, rotDeg, 108.0f, thicc, ringCol);
      drawCustomIcon(display, cx - 22, cy - 22, accentCol, m.ico, 44, 44);
      centeredLabel(10, 218, 220, "Connecting...", 2, uiFg());
      String sub = stage[0] ? String(stage) : (sensPairingName.length() ? sensPairingName : String(m.title));
      centeredLabel(10, 244, 220, fitBrowserText(sub, 218), 1, uiMuted());
      display.fillRect(0, 290, DISP_W, 30, uiBg());
      drawGlobalNav();
      return;
    }

    uint8_t wantProto = getSensorCategoryPref(sensorsGuideSubpage);
    bool isBlePref = (wantProto == PROTO_BLE);
    bool prefRadioOn = isBlePref ? bleEnabled : antEnabled;
    drawSensorDiscoveryHeader(sensorsGuideSubpage, m.title, m.ico, accentCol);

    UnifiedSensorRow rows[16];
    int rowCount = collectUnifiedPeers(sensorsGuideSubpage, rows, 16);
    int maxS = max(0, rowCount * 62 - 204);
    if (sensorsScroll > maxS) sensorsScroll = maxS;
    if (sensorsScroll < 0) sensorsScroll = 0;

    if (rowCount > 0) {
      for (int i = 0; i < rowCount; i++) {
        int ry = 84 - sensorsScroll + i * 62;
        if (ry + 54 <= 80 || ry >= 288) continue;
        const UnifiedSensorRow& r = rows[i];
        display.fillRoundRect(8, ry, 224, 54, 27, idleBg);
        display.drawRoundRect(8, ry, 224, 54, 27, borderCol);
        drawCustomIcon(display, 20, ry + (54 - 28) / 2, accentCol, m.ico, 28, 28);
        String devLbl = fitEllipsisText(String(r.name), 2, 118);
        label(56, ry + (54 - cap2) / 2, devLbl, 2, uiFg());

        bool isBle = (r.proto == PROTO_BLE);
        uint16_t pBg = isBle ? (darkTheme ? 0x0905 : 0xDF9F) : (darkTheme ? 0x28A1 : 0xFF7B);
        uint16_t pFg = isBle ? (darkTheme ? 0x475F : 0x0395) : (darkTheme ? 0xFC40 : 0xD2E0);
        const int btnCx = 201, btnCy = ry + 27, btnR = 18;
        display.fillCircle(btnCx, btnCy, btnR, pBg);
        if (!darkTheme) display.drawCircle(btnCx, btnCy, btnR, pFg);
        drawCustomIcon(display, btnCx - 10, btnCy - 10, pFg,
                       isBle ? CustomIcon::bluetoothConnectedIcon : CustomIcon::antIconLarge, 20, 20);
      }
      if (sensorsScroll > 0) {
        display.fillRect(0, 26, DISP_W, 56, uiBg());
        drawSensorDiscoveryHeader(sensorsGuideSubpage, m.title, m.ico, accentCol);
      }
    } else {
      drawCustomIcon(display, 96, 140, prefRadioOn ? accentCol : uiMuted(), m.ico, 48, 48);
      const char* emptyTitle = !prefRadioOn ? (isBlePref ? "BLE is Off" : "ANT+ is Off")
                                            : (isBlePref ? "Searching BLE..." : "Searching ANT+...");
      centeredLabel(16, 202, 208, emptyTitle, 2, prefRadioOn ? uiFg() : uiMuted());
    }

    display.fillRect(0, 290, DISP_W, 30, uiBg());
    drawGlobalNav();
    return;
  }

  // ── Category Selector Grid (HRM, SPEED, CADENCE, POWER) ─────────────────────
  if (sensScanCat) sensorsStopAutoScan();
  for (int i = 0; i < 4; i++) {
    int col = i % 2;
    int row = i / 2;
    int tx = (col == 0) ? 8 : 124;
    int ty = 36 + row * 100;
    const CatMeta& m = kMeta[i];
    bool active = catLive[i];
    bool bound = (sensCatBind[i].proto != PROTO_NONE);
    uint8_t catProto = bound ? sensCatBind[i].proto : getSensorCategoryPref(i + 1);
    if (bound && catLive[i] && sensCatBind[i].addr[0] && !(freshAntMask() & (1<<i))) catProto=PROTO_BLE;
    bool isBle = (catProto == PROTO_BLE);
    uint16_t iconFg = active ? ((i == 0) ? hrZoneFgColor(bleHR) : (darkTheme ? m.darkFg : m.lightFg)) : uiFg();
    uint16_t tileSubCol = darkTheme ? 0xB596 : 0x4208;
    display.fillRoundRect(tx, ty, 108, 92, 26, idleBg);
    display.drawRoundRect(tx, ty, 108, 92, 26, borderCol);

    uint16_t dotCol = active ? 0x07E0 : (isBle ? (darkTheme ? 0x475F : 0x0395) : (darkTheme ? 0xFC40 : 0xD2E0));
    display.fillCircle(tx + 90, ty + 18, 4, dotCol);
    drawMaybeAnimatedSensorIcon(tx + (108 - 24) / 2, ty + 14, iconFg, m.ico, 24, 24);
    centeredLabel(tx, ty + 46, 108, active ? catVal[i] : m.title, 2, uiFg());
    const char* sub = active ? m.unit : (bound ? (isBle ? "BLE AWAIT" : "ANT+ AWAIT") : (isBle ? "BLE MODE" : "ANT+ MODE"));
    centeredLabel(tx, ty + 68, 108, sub, 0, active ? tileSubCol : uiMuted());
  }

  // Bottom Radio Readiness Strip (8, 240, 224, 40, R=20)
  display.fillRoundRect(8, 240, 224, 40, 20, idleBg);
  display.drawRoundRect(8, 240, 224, 40, 20, borderCol);
  display.drawFastVLine(120, 248, 24, borderCol);
  drawCustomIcon(display, 22, 251, bleEnabled ? (darkTheme ? 0x475F : 0x0395) : uiMuted(), CustomIcon::bluetoothConnectedIcon, 18, 18);
  label(46, 240 + (40 - cap0) / 2, bleEnabled ? "BLE ON" : "BLE OFF", 0, bleEnabled ? uiFg() : uiMuted());
  drawCustomIcon(display, 134, 251, antEnabled ? (darkTheme ? 0xFC40 : 0xD2E0) : uiMuted(), CustomIcon::antIconLarge, 18, 18);
  label(158, 240 + (40 - cap0) / 2, antEnabled ? "ANT+ ON" : "ANT+ OFF", 0, antEnabled ? uiFg() : uiMuted());

  drawGlobalNav();
}

static uint32_t hrScanAntMs = 0;
static uint32_t hrScanBleMs = 0;

static void drawHeartRateApp() {
  statusBar(true, false);
  display.fillRect(0, 28, DISP_W, 262, uiBg());

  uint32_t now = millis();
  uint16_t cardBg = darkTheme ? 0x18C3 : 0xEF5D;
  uint16_t borderCol = darkTheme ? 0x2945 : 0xD6BA;
  int cap0 = textFont(0).cap;
  int cap1 = textFont(1).cap;
  int cap2 = textFont(2).cap;
  int cap4 = textFont(4).cap;

  bool antHrOk = (bleHrFromAnt && bleHR > 0);
  bool bleHrOk = (bleHrFromBle && bleHR > 0);
  bool hrConnected = antHrOk || bleHrOk;
  int curHr = hrConnected ? bleHR : 0;

  // Maintain live ECG pulse waveform sweep buffer across frames
  static const int kWaveCols = 196;
  static int8_t waveBuf[kWaveCols];
  static int waveHead = 0;
  static uint32_t waveLastTickMs = 0;
  static uint32_t lastBeatAnimMs = 0;
  static uint32_t lastSeenSensorBeatMs = 0;
  static bool waveCleared = false;

  if (!hrConnected) {
    if (!waveCleared) {
      memset(waveBuf, 0, sizeof(waveBuf));
      waveHead = 0;
      waveLastTickMs = now;
      waveCleared = true;
    }

    // Top Disconnected Status Capsule (8, 36, 224, 62, R=27)
    display.fillRoundRect(8, 36, 224, 62, 27, cardBg);
    display.drawRoundRect(8, 36, 224, 62, 27, borderCol);
    drawCustomIcon(display, 22, 55, darkTheme ? 0xF945 : 0xC800, CustomIcon::msHeartIcon, 24, 24);
    label(56, 36 + (62 - cap4) / 2, "--", 4, uiMuted());
    label(100, 36 + (62 - cap0) / 2 + 4, "BPM", 0, uiMuted());
    DiscoveredBleRow hrmList[2];
    int hrmFoundCount = collectMatchingBlePeers(1, hrmList, 2);
    bool bleBusyNow = bleIsWaiting();
    bool bleScanning  = bleBusyNow;
    bool antSearching = !bleScanning && (hrScanAntMs > 0 && (now - hrScanAntMs < 6000));
    char stage[48]={};
    if(bleMutex){
      xSemaphoreTake(bleMutex,portMAX_DELAY);
      snprintf(stage,sizeof(stage),"%s",bleResult);
      xSemaphoreGive(bleMutex);
    }
    const char* stStr = antSearching ? "ANT+ SCAN" : stage[0]?stage:bleScanning?"BLE WAIT":"NO HRM";
    int stW = textWidth(stStr, 0);
    label(218 - stW, 36 + (62 - cap0) / 2, stStr, 0, (bleScanning || antSearching) ? (darkTheme ? 0x7FE0 : 0x2400) : uiMuted());

    // Middle Discovery / Instructions Area (y=108..216)
    if (hrmFoundCount > 0 && !bleScanning) {
      for (int i = 0; i < hrmFoundCount; i++) {
        int ry = 108 + i * 56;
        display.fillRoundRect(8, ry, 224, 48, 24, cardBg);
        display.drawRoundRect(8, ry, 224, 48, 24, borderCol);
        drawCustomIcon(display, 20, ry + 14, darkTheme ? 0x475F : 0x0395, CustomIcon::bluetoothConnectedIcon, 20, 20);
        String nm = truncateHeading(String(hrmList[i].name), 13);
        label(46, ry + 10, nm, 1, uiFg());
        label(46, ry + 26, String(hrmList[i].addr).substring(max(0, (int)strlen(hrmList[i].addr) - 8)), 0, uiMuted());
        display.fillRoundRect(166, ry + 10, 56, 28, 14, darkTheme ? 0x0940 : 0xD753);
        centeredLabel(166, ry + 10 + (28 - cap0) / 2, 56, "PAIR", 0, darkTheme ? 0x7FE0 : 0x2400);
      }
    } else {
      display.fillRoundRect(8, 108, 224, 108, 24, cardBg);
      display.drawRoundRect(8, 108, 224, 108, 24, borderCol);
      if (bleScanning) {
        centeredLabel(16, 134, 208, stage[0]?stage:"Scanning BLE HRMs...", 2, darkTheme ? 0x475F : 0x0395);
        centeredLabel(16, 164, 208, "ANT+ stopped until done", 0, uiMuted());
      } else if (antSearching) {
        centeredLabel(16, 134, 208, "Listening ANT+ 2457MHz", 2, darkTheme ? 0xFC40 : 0xD2E0);
        centeredLabel(16, 164, 208, antReady ? "Coexist scan active" : "ANT+ standby", 0, uiMuted());
      } else {
        centeredLabel(16, 132, 208, "Connect HR Strap", 2, uiFg());
        centeredLabel(16, 160, 208, "Moisten strap & scan", 0, uiMuted());
        String antSt = antReady ? "ANT+ Listening" : "ANT+ Offline";
        centeredLabel(16, 180, 208, antSt, 0, antReady ? (darkTheme ? 0x7FE0 : 0x2400) : 0xF800);
      }
    }

    // Bottom Dual Scan Buttons (y=226, h=54, R=27): ANT+ (Left) and BLE (Right)
    uint16_t antBg = antSearching ? (darkTheme ? 0x0940 : 0xD753) : (bleScanning ? cardBg : (darkTheme ? 0x28A1 : 0xFF7B));
    uint16_t antFg = antSearching ? (darkTheme ? 0x7FE0 : 0x2400) : (bleScanning ? uiMuted() : (darkTheme ? 0xFC40 : 0xD2E0));
    display.fillRoundRect(8, 226, 108, 54, 27, antBg);
    display.drawRoundRect(8, 226, 108, 54, 27, darkTheme ? borderCol : antFg);
    int aw = 20 + 6 + textWidth(antSearching ? "WAIT" : "ANT+", 2);
    int ax = 8 + (108 - aw) / 2;
    drawCustomIcon(display, ax, 243, antFg, CustomIcon::antIconLarge, 20, 20);
    label(ax + 26, 226 + (54 - cap2) / 2, antSearching ? "WAIT" : "ANT+", 2, antFg);

    uint16_t bleBg = bleScanning ? (darkTheme ? 0x0940 : 0xD753) : (darkTheme ? 0x0905 : 0xDF9F);
    uint16_t bleFg = bleScanning ? (darkTheme ? 0x7FE0 : 0x2400) : (darkTheme ? 0x475F : 0x0395);
    display.fillRoundRect(124, 226, 108, 54, 27, bleBg);
    display.drawRoundRect(124, 226, 108, 54, 27, darkTheme ? borderCol : bleFg);
    int bw = 20 + 6 + textWidth(bleScanning ? "WAIT" : "BLE", 2);
    int bx = 124 + (108 - bw) / 2;
    drawCustomIcon(display, bx, 243, bleFg, CustomIcon::bluetoothConnectedIcon, 20, 20);
    label(bx + 26, 226 + (54 - cap2) / 2, bleScanning ? "WAIT" : "BLE", 2, bleFg);

    drawGlobalNav();
    return;
  }

  // ── Connected HRM Live View + ECG Waveform ─────────────────────────────────
  waveCleared = false;
  uint32_t sensorBeatMs = antHrOk ? antHrmLastBeatMs : bleHrmLastBeatMs;
  uint32_t periodMs = (curHr > 0) ? constrain(60000UL / (uint32_t)curHr, 240UL, 2000UL) : 800UL;

  if (sensorBeatMs != 0 && sensorBeatMs != lastSeenSensorBeatMs) {
    lastSeenSensorBeatMs = sensorBeatMs;
    lastBeatAnimMs = now;
  } else if (lastBeatAnimMs == 0 || (now - lastBeatAnimMs >= periodMs)) {
    lastBeatAnimMs = now;
  }

  if (waveLastTickMs == 0 || (now - waveLastTickMs > 500UL)) {
    waveLastTickMs = now;
  }
  while (now - waveLastTickMs >= 28UL) {
    waveLastTickMs += 28UL;
    uint32_t phase = (waveLastTickMs >= lastBeatAnimMs) ? (waveLastTickMs - lastBeatAnimMs) : 0;
    float amp = 0.0f;
    if (phase < 36) {
      amp = 0.16f * sinf((float)phase * (PI / 36.0f));
    } else if (phase >= 44 && phase < 58) {
      amp = -0.16f * sinf((float)(phase - 44) * (PI / 14.0f));
    } else if (phase >= 58 && phase < 84) {
      amp = 1.00f * sinf((float)(phase - 58) * (PI / 26.0f));
    } else if (phase >= 84 && phase < 104) {
      amp = -0.30f * sinf((float)(phase - 84) * (PI / 20.0f));
    } else if (phase >= 140 && phase < 210) {
      amp = 0.26f * sinf((float)(phase - 140) * (PI / 70.0f));
    }
    waveBuf[waveHead] = (int8_t)lroundf(amp * 100.0f);
    waveHead = (waveHead + 1) % kWaveCols;
  }

  int zone = calcHrZone(curHr);
  const HrZoneColors& zc = HR_ZONE_PALETTES[zone - 1];
  uint16_t zFg = darkTheme ? zc.textDark : zc.textLight;
  uint16_t secHrCol = darkTheme ? 0xB596 : 0x4208;
  uint16_t pulseCol = zFg;

  // Top Hero BPM Capsule (8, 34, 224, 72, R=24) matching unified sensor card styling
  display.fillRoundRect(8, 34, 224, 72, 24, cardBg);
  display.drawRoundRect(8, 34, 224, 72, 24, borderCol);
  bool beatThrob = (now - lastBeatAnimMs < 180UL);
  int hSize = beatThrob ? 28 : 24;
  drawCustomIcon(display, 20 + (28 - hSize) / 2, 70 - hSize / 2, pulseCol, CustomIcon::msHeartIcon, hSize, hSize);
  String hrStr = String(curHr);
  label(56, 34 + (72 - cap4) / 2, hrStr, 4, uiFg());
  int hrW = textWidth(hrStr, 4);
  label(56 + hrW + 6, 34 + (72 - cap1) / 2 + 6, "BPM", 1, secHrCol);

  // Zone Badge on right
  String zLbl = "ZONE " + String(zone);
  int zw = textWidth(zLbl, 0) + 16;
  display.fillRoundRect(222 - zw, 44, zw, 22, 11, zc.barColor);
  centeredLabel(222 - zw, 44 + (22 - cap0) / 2, zw, zLbl, 0, darkTheme ? 0x0001 : 0x0001);
  if (bleHrOk && bleHrmRrMs > 0 && !antHrOk) {
    String rrStr = String((unsigned)bleHrmRrMs) + "ms";
    int rrw = textWidth(rrStr, 0);
    label(220 - rrw, 76, rrStr, 0, secHrCol);
  } else if (antHrOk) {
    String beatStr = "#" + String((unsigned)antHrmBeatCount);
    int bsw = textWidth(beatStr, 0);
    label(220 - bsw, 76, beatStr, 0, secHrCol);
  }

  // Middle ECG Waveform Card (8, 114, 224, 110, R=22)
  uint16_t graphBg = darkTheme ? 0x18C3 : 0xF7BE;
  display.fillRoundRect(8, 114, 224, 110, 22, graphBg);
  display.drawRoundRect(8, 114, 224, 110, 22, borderCol);

  const int baseY = 186;
  const int waveX0 = 22;
  uint16_t gridCol = darkTheme ? 0x2945 : 0xDEFB;
  display.drawFastHLine(waveX0, 146, kWaveCols, gridCol);
  display.drawFastHLine(waveX0, baseY, kWaveCols, gridCol);

  const int gapCols = 10;
  uint16_t* ecgFb = display.getBuffer();
  for (int i = 1; i < kWaveCols; i++) {
    int prevCol = (i - 1);
    int curCol = i;
    int dPrev = (waveHead - 1 - prevCol + kWaveCols) % kWaveCols;
    int dCur  = (waveHead - 1 - curCol + kWaveCols) % kWaveCols;
    if (dPrev < gapCols || dCur < gapCols) continue;
    int y0 = baseY - ((int)waveBuf[prevCol] * 52) / 100;
    int y1 = baseY - ((int)waveBuf[curCol] * 52) / 100;
    uint16_t segCol = (dCur < 36) ? pulseCol : zc.barColor;
    if (ecgFb) {
      mapRenderLineAA((float)(waveX0 + prevCol), (float)y0, (float)(waveX0 + curCol), (float)y1, segCol, 3,
                      waveX0 - 1, 130, waveX0 + kWaveCols + 1, baseY + 8, ecgFb);
    } else {
      display.drawLine(waveX0 + prevCol, y0, waveX0 + curCol, y1, segCol);
    }
  }
  int headIdx = (waveHead - 1 + kWaveCols) % kWaveCols;
  int headY = baseY - ((int)waveBuf[headIdx] * 52) / 100;
  display.fillCircle(waveX0 + headIdx, headY, 4, pulseCol);

  // Subtle live packet indicator dot at top-right of ECG card
  uint32_t lastPktAge = antHrOk ? (now - antHRMs) : (now - bleHrmLastBeatMs);
  display.fillCircle(216, 128, 3, (lastPktAge < 350UL) ? 0x07E0 : gridCol);
  label(22, 124, antHrOk ? "ANT+ LIVE" : "BLE LIVE", 0, secHrCol);

  // Bottom Debug Info + Quick Rescan Capsule (8, 232, 224, 50, R=25)
  display.fillRoundRect(8, 232, 224, 50, 25, cardBg);
  display.drawRoundRect(8, 232, 224, 50, 25, borderCol);
  if (antHrOk) {
    String dbg1 = "ID #" + String(antHrmDevId) + "  " + String(antHrmRssi) + "dBm";
    String dbg2 = "Pkts " + String((unsigned)antHrmPagesRx) + (antHrmMfgId ? ("  Mfg " + String((unsigned)antHrmMfgId)) : "");
    label(24, 240, dbg1, 0, uiFg());
    label(24, 258, dbg2, 0, uiMuted());
  } else {
    String dbg1 = truncateHeading(String(bleHrmDevName[0] ? bleHrmDevName : "BLE HRM"), 16);
    String dbg2 = "Pkts " + String((unsigned)bleHrmPkts);
    label(24, 240, dbg1, 0, uiFg());
    label(24, 258, dbg2, 0, uiMuted());
  }
  display.fillCircle(206, 257, 16, darkTheme ? 0x2945 : 0xD6BA);
  drawCustomIcon(display, 197, 248, uiFg(), CustomIcon::refreshIcon, 18, 18);

  drawGlobalNav();
}

static void tapHeartRateApp(int x, int y) {
  uint32_t now = millis();
  bool antHrOk = (bleHrFromAnt && bleHR > 0);
  bool bleHrOk = (bleHrFromBle && bleHR > 0);
  bool hrConnected = antHrOk || bleHrOk;

  if (hrConnected) {
    // Tapping right rescan button on bottom debug pill disconnects/re-pairs
    if (x >= 180 && x <= 232 && y >= 230 && y <= 284) {
      if (bleIsWaiting()) return;
      if (antHrOk) {
        if (antEnabled) antSearchHrm(); else setAntSystemEnabled(true);
        hrScanAntMs = now;
      } else if (bleEnabled) {
        hrScanAntMs = 0;
        if (bleRequest(1, 0, 1)) hrScanBleMs = now;
      }
      uiRevision++;
    }
    return;
  }

  if (bleIsWaiting()) return;

  // Disconnected view: tap any discovered BLE HRM entry to pair/connect
  DiscoveredBleRow hrmRows[2];
  int hrmCount = bleEnabled ? collectMatchingBlePeers(1, hrmRows, 2) : 0;
  for (int i = 0; i < hrmCount; i++) {
    int ry = 108 + i * 56;
    if (x >= 8 && x <= 232 && y >= ry && y <= ry + 48) {
      hrScanAntMs = 0;
      if (bleRequest(2, hrmRows[i].idx, 1)) hrScanBleMs = now;
      uiRevision++;
      return;
    }
  }

  // Bottom Dual Scan Buttons: ANT+ (left) and BLE (right)
  if (y >= 224 && y <= 284) {
    if (x >= 8 && x < 118) {
      if (!antEnabled) setAntSystemEnabled(true);
      antSearchHrm();
      hrScanAntMs = now;
      uiRevision++;
    } else if (x >= 122 && x <= 232) {
      hrScanAntMs = 0;
      if (bleEnabled && bleRequest(1, 0, 1)) hrScanBleMs = now;
      uiRevision++;
    }
  }
}

static void drawWeatherApp() {
  statusBar(true, false);

  const WeatherData& wData = WeatherService::instance().getData();

  // Load SD cache immediately if needed, then fetch fresh weather + locality when online
  if (!wData.valid) {
    WeatherService::instance().loadFromSdCache();
  }
  bool hasGpsLoc = ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && (ride.lat != 0.0 || ride.lon != 0.0);
  if (!WeatherService::instance().isFetching() && WiFi.status() == WL_CONNECTED &&
      WeatherService::instance().isDataStale(hasGpsLoc ? (float)ride.lat : 0.0f, hasGpsLoc ? (float)ride.lon : 0.0f)) {
    if (hasGpsLoc) {
      WeatherService::instance().fetchWeather((float)ride.lat, (float)ride.lon);
    } else if (WeatherService::instance().hasSavedCoords()) {
      WeatherService::instance().fetchWeather(WeatherService::instance().savedLat(), WeatherService::instance().savedLon());
    }
  }

  display.fillRect(0, 26, 240, 260, uiBg());

  if (weatherSubpage == 0) {
    // =============================================================
    // PAGE 0: TODAY'S WEATHER (Figma Frame 402339)
    // =============================================================
    if (wData.valid) {
      // 1. Hero Line 1: Weather Condition Icon + Current Temperature
      String tStr = String((int)roundf(wData.curTemp)) + "\xC2\xB0" + "C";
      int tw = textWidth(tStr, 4);
      int iconW = 32;
      int gap = 10;
      int totalW = iconW + gap + tw;
      int startX = (DISP_W - totalW) / 2;
      WeatherService::drawConditionIcon(display, startX + iconW / 2, 54, iconW, wData.curWeatherCode, darkTheme);
      label(startX + iconW + gap, 38, tStr, 4, uiFg());

      // 2. Hero Line 2: "TODAY, LOCATION"
      char coordLocBuf[28];
      const char* lName = (wData.locationName[0] != '\0' && strcmp(wData.locationName, "Live Location") != 0) ? wData.locationName : "N/A";
      if (hasGpsLoc && WeatherService::instance().isSavedLocationDistant((float)ride.lat, (float)ride.lon, 2.0f)) {
        snprintf(coordLocBuf, sizeof(coordLocBuf), "%.2f%c, %.2f%c",
                 fabsf((float)ride.lat), (ride.lat >= 0.0) ? 'N' : 'S',
                 fabsf((float)ride.lon), (ride.lon >= 0.0) ? 'E' : 'W');
        lName = coordLocBuf;
      }
      String locStr = "TODAY, " + String(lName);
      locStr.toUpperCase();
      centeredLabel(0, 80, DISP_W, locStr, 1, uiMuted());

      // 3. Hero Line 3: "↑ 29°  ↓ 21°"
      String hlStr = "\xE2\x86\x91 " + String((int)roundf(wData.todayTempMax)) + "\xC2\xB0  \xE2\x86\x93 " + String((int)roundf(wData.todayTempMin)) + "\xC2\xB0";
      centeredLabel(0, 100, DISP_W, hlStr, 2, uiFg());

      // 4. 2x2 Metric Grid (Cards: 108x68, R=16) with Erik Flowers metric icons
      auto drawMetricHdr = [&](int cardX, int txtY, CustomIcon ico, uint16_t iCol, const char* title) {
        int tw = textWidth(title, 1);
        int totW = 12 + 4 + tw;
        int sx = cardX + (108 - totW) / 2;
        drawCustomIcon(display, sx, txtY - 2, iCol, ico, 12, 12);
        label(sx + 16, txtY, title, 1, uiMuted());
      };

      // 4A. Card 1: RAIN (Top-Left: X=8, Y=126)
      display.fillRoundRect(8, 126, 108, 68, 16, uiCard());
      drawMetricHdr(8, 136, CustomIcon::wiRaindropIcon, 0x05BF, "RAIN");
      centeredLabel(8, 150, 108, String(wData.todayRainProb) + "%", 3, uiFg());
      centeredLabel(8, 175, 108, String(wData.curPrecip, 1) + "mm", 1, uiMuted());

      // 4B. Card 2: HUMIDITY (Top-Right: X=124, Y=126)
      display.fillRoundRect(124, 126, 108, 68, 16, uiCard());
      drawMetricHdr(124, 136, CustomIcon::wiHumidityIcon, 0x5EFB, "HUMIDITY");
      centeredLabel(124, 150, 108, String(wData.curHumidity) + "%", 3, uiFg());
      String pressStr = (wData.curPressure > 100.0f) ? (String((int)roundf(wData.curPressure)) + "hPa") : "--hPa";
      centeredLabel(124, 175, 108, pressStr, 1, uiMuted());

      // 4C. Card 3: WIND (Bottom-Left: X=8, Y=202)
      display.fillRoundRect(8, 202, 108, 68, 16, uiCard());
      drawMetricHdr(8, 212, CustomIcon::wiStrongWindIcon, uiMuted(), "WIND");
      String windVal = String((int)roundf(wData.curWindSpeed));
      int windValW = textWidth(windVal, 3);
      int windUnitW = textWidth("km/h", 1);
      int windTotW = windValW + 3 + windUnitW;
      int windX = 8 + (108 - windTotW) / 2;
      label(windX, 226, windVal, 3, uiFg());
      label(windX + windValW + 3, 226 + textFont(3).cap - textFont(1).cap, "km/h", 1, uiMuted());
      const char* dirStr = WeatherService::getWindDirFriendly(wData.curWindDir);
      centeredLabel(8, 251, 108, dirStr, 1, uiMuted());

      // 4D. Card 4: UV INDEX (Bottom-Right: X=124, Y=202)
      display.fillRoundRect(124, 202, 108, 68, 16, uiCard());
      float uv = wData.todayUvIndex;
      const char* uvDesc = (uv < 3.0f) ? "LOW" : (uv < 6.0f) ? "MOD" : (uv < 8.0f) ? "HIGH" : "V.HIGH";
      uint16_t uvCol = (uv < 3.0f) ? 0x07E0 : (uv < 6.0f) ? 0xFFE0 : (uv < 8.0f) ? 0xFA60 : 0xF800;
      drawMetricHdr(124, 212, CustomIcon::wiHotIcon, uvCol, "UV INDEX");
      centeredLabel(124, 226, 108, String(uv, 1), 3, uiFg());
      centeredLabel(124, 251, 108, uvDesc, 1, uvCol);
    } else {
      // Offline / Syncing State
      WeatherService::drawConditionIcon(display, 120, 90, 48, 1, darkTheme);
      if (WeatherService::instance().isFetching()) {
        centeredLabel(0, 140, DISP_W, "Updating Weather...", 2, uiFg());
        centeredLabel(0, 166, DISP_W, "Connecting to Open-Meteo", 1, 0x05BF);
      } else {
        centeredLabel(0, 140, DISP_W, "Weather Offline", 2, uiFg());
        centeredLabel(0, 166, DISP_W, "Connect Wi-Fi to sync forecast", 1, uiMuted());
      }
      centeredLabel(0, 220, DISP_W, "Tap anywhere to refresh", 1, uiMuted());
    }
  } else {
    // =============================================================
    // PAGE 1: 5-DAY FORECAST (no mock forecast when offline)
    // =============================================================
    if (!wData.valid || wData.dailyCount <= 0) {
      WeatherService::drawConditionIcon(display, 120, 90, 48, 1, darkTheme);
      if (WeatherService::instance().isFetching()) {
        centeredLabel(0, 140, DISP_W, "Updating Forecast...", 2, uiFg());
        centeredLabel(0, 166, DISP_W, "Connecting to Open-Meteo", 1, 0x05BF);
      } else {
        centeredLabel(0, 140, DISP_W, "Forecast Unavailable", 2, uiFg());
        centeredLabel(0, 166, DISP_W, "Connect Wi-Fi & GPS to sync", 1, uiMuted());
      }
    } else {
      bool hasFullFuture = (wData.dailyCount >= 6);
      float allMin = 100.0f, allMax = -100.0f;
      for (int i = 0; i < 5; i++) {
        int dayIdx = hasFullFuture ? (i + 1) : i;
        if (dayIdx < wData.dailyCount) {
          if (wData.daily[dayIdx].tempMin < allMin) allMin = wData.daily[dayIdx].tempMin;
          if (wData.daily[dayIdx].tempMax > allMax) allMax = wData.daily[dayIdx].tempMax;
        }
      }
      if (allMax <= allMin) { allMin = 15.0f; allMax = 30.0f; }
      float span = allMax - allMin;
      if (span < 1.0f) span = 1.0f;

      int shownDays = min(5, hasFullFuture ? (wData.dailyCount - 1) : wData.dailyCount);
      for (int i = 0; i < shownDays; i++) {
        int y = 34 + i * 50;
        display.fillRoundRect(8, y, 224, 40, 20, uiCard());

        int dayIdx = hasFullFuture ? (i + 1) : i;
        const char* dName = hasFullFuture
                            ? ((i == 0) ? "TOM" : wData.daily[dayIdx].dayName)
                            : ((dayIdx == 0) ? "TODAY" : wData.daily[dayIdx].dayName);
        label(22, y + 13, dName, 2, uiFg());

        int wCode = wData.daily[dayIdx].weatherCode;
        WeatherService::drawConditionIcon(display, 78, y + 21, 28, wCode, darkTheme);

        float tMin = wData.daily[dayIdx].tempMin;
        float tMax = wData.daily[dayIdx].tempMax;
        String minStr = String((int)roundf(tMin)) + "\xC2\xB0" + "C";
        String maxStr = String((int)roundf(tMax)) + "\xC2\xB0" + "C";
        label(98, y + 13, minStr, 2, uiFg());

        int barX = 144, barW = 30;
        int segX = barX + constrain((int)(((tMin - allMin) / span) * barW), 0, barW - 6);
        int segW = max(6, (int)(((tMax - tMin) / span) * barW));
        if (segX + segW > barX + barW) segW = (barX + barW) - segX;
        display.fillRoundRect(barX, y + 19, barW, 4, 2, darkTheme ? 0x3186 : 0xCE79);
        display.fillRoundRect(segX, y + 19, segW, 4, 2, 0xFA60);

        label(184, y + 13, maxStr, 2, uiFg());
      }
    }
  }

  // Fixed Navigation Bar
  display.fillRect(0, 286, DISP_W, 34, uiBg());
  drawGlobalNav();
}

static int kbPressedKey = -1;
static uint32_t kbPressedMs = 0;

static void drawVirtualKeyboard(const String& headerText, const String& inputVal, const char* placeholder, bool masked) {
  label(14, 32, headerText, 2, uiFg());

  int activeKey = (kbPressedKey >= 0 && (millis() - kbPressedMs < 160UL)) ? kbPressedKey : -1;

  // Text input box (x=10, y=54, w=220, h=38, r=10)
  display.fillRoundRect(10, 54, 220, 38, 10, darkTheme ? 0x1082 : 0xF7BE);
  display.drawRoundRect(10, 54, 220, 38, 10, darkTheme ? 0x3186 : 0xAD55);

  int inpY = 54 + (38 - textFont(0).cap) / 2;
  if (inputVal.length() == 0) {
    label(20, inpY, placeholder, 0, uiMuted());
  } else {
    String displayStr = "";
    if (masked) {
      for (size_t i = 0; i < inputVal.length(); i++) displayStr += "*";
    } else {
      displayStr = inputVal;
    }
    if (displayStr.length() > 19) {
      displayStr = displayStr.substring(displayStr.length() - 19);
    }
    label(20, inpY, displayStr + "|", 0, uiFg());
  }

  // Clear "X" button centered in circular container (cx=212, cy=73, r=10)
  if (inputVal.length() > 0 || activeKey == 33) {
    uint16_t clrBg = (activeKey == 33) ? 0x33FB : (darkTheme ? 0x3186 : 0xD69A);
    display.fillCircle(212, 73, 10, clrBg);
    centeredGlyphInCircle(212, 73, 'X', 0, (activeKey == 33) ? 0xFFFF : uiFg());
  }

  const char* r0_letters_l = "qwertyuiop";
  const char* r0_letters_u = "QWERTYUIOP";
  const char* r0_sym       = "1234567890";
  const char* r0 = wifiKeyboardSymbols ? r0_sym : (wifiKeyboardShift ? r0_letters_u : r0_letters_l);

  const char* r1_letters_l = "asdfghjkl";
  const char* r1_letters_u = "ASDFGHJKL";
  const char* r1_sym       = "@#$%&*+-()";
  const char* r1 = wifiKeyboardSymbols ? r1_sym : (wifiKeyboardShift ? r1_letters_u : r1_letters_l);

  const char* r2_letters_l = "zxcvbnm";
  const char* r2_letters_u = "ZXCVBNM";
  const char* r2_sym       = "!?\"':;/";
  const char* r2 = wifiKeyboardSymbols ? r2_sym : (wifiKeyboardShift ? r2_letters_u : r2_letters_l);

  uint16_t keyBg = darkTheme ? 0x2124 : 0xEF5D;
  uint16_t keyBorder = darkTheme ? 0x39E7 : 0xD69A;
  const uint16_t hiBg = 0x33FB;
  const int keyH = 42;
  int kyOff = (keyH - textFont(0).cap) / 2;

  // Row 0 (keys 0..9, w=21, h=42, y=98..140)
  for (int k = 0; k < 10; k++) {
    int kx = 6 + k * 23;
    bool hit = (activeKey == k);
    display.fillRoundRect(kx, 98, 21, keyH, 5, hit ? hiBg : keyBg);
    display.drawRoundRect(kx, 98, 21, keyH, 5, hit ? hiBg : keyBorder);
    char ch[2] = {r0[k], '\0'};
    centeredLabel(kx, 98 + kyOff, 21, ch, 0, hit ? 0xFFFF : uiFg());
  }

  // Row 1 (keys 10..18, w=23, h=42, y=144..186)
  for (int k = 0; k < 9; k++) {
    int kx = 8 + k * 25;
    bool hit = (activeKey == (10 + k));
    display.fillRoundRect(kx, 144, 23, keyH, 5, hit ? hiBg : keyBg);
    display.drawRoundRect(kx, 144, 23, keyH, 5, hit ? hiBg : keyBorder);
    char ch[2] = {r1[k], '\0'};
    centeredLabel(kx, 144 + kyOff, 23, ch, 0, hit ? 0xFFFF : uiFg());
  }

  // Row 2 (key 19 Shift + keys 20..26 + key 27 Backspace, h=42, y=190..232)
  bool hitShift = (activeKey == 19);
  uint16_t shiftBg = hitShift ? hiBg : (wifiKeyboardShift ? (darkTheme ? 0x09A5 : 0x0395) : keyBg);
  display.fillRoundRect(6, 190, 32, keyH, 5, shiftBg);
  display.drawRoundRect(6, 190, 32, keyH, 5, hitShift ? hiBg : keyBorder);
  drawCustomIconRotated90CW(display, 14, 205, (hitShift || wifiKeyboardShift) ? 0xFFFF : uiFg(), CustomIcon::GoBackIcon);

  for (int k = 0; k < 7; k++) {
    int kx = 41 + k * 23;
    bool hit = (activeKey == (20 + k));
    display.fillRoundRect(kx, 190, 21, keyH, 5, hit ? hiBg : keyBg);
    display.drawRoundRect(kx, 190, 21, keyH, 5, hit ? hiBg : keyBorder);
    char ch[2] = {r2[k], '\0'};
    centeredLabel(kx, 190 + kyOff, 21, ch, 0, hit ? 0xFFFF : uiFg());
  }

  bool hitBksp = (activeKey == 27);
  display.fillRoundRect(203, 190, 31, keyH, 5, hitBksp ? hiBg : keyBg);
  display.drawRoundRect(203, 190, 31, keyH, 5, hitBksp ? hiBg : keyBorder);
  drawCustomIcon(display, 212, 203, hitBksp ? 0xFFFF : uiFg(), CustomIcon::GoBackIcon);

  // Row 3 (28:?123/ABC, 29:SPACE, 30:., 31:_, 32:-, h=42, y=236..278)
  bool hitSym = (activeKey == 28);
  display.fillRoundRect(6, 236, 42, keyH, 5, hitSym ? hiBg : keyBg);
  display.drawRoundRect(6, 236, 42, keyH, 5, hitSym ? hiBg : keyBorder);
  centeredLabel(6, 236 + kyOff, 42, wifiKeyboardSymbols ? "ABC" : "?123", 0, hitSym ? 0xFFFF : uiFg());

  bool hitSpace = (activeKey == 29);
  display.fillRoundRect(51, 236, 100, keyH, 5, hitSpace ? hiBg : keyBg);
  display.drawRoundRect(51, 236, 100, keyH, 5, hitSpace ? hiBg : keyBorder);
  centeredLabel(51, 236 + kyOff, 100, "SPACE", 0, hitSpace ? 0xFFFF : uiMuted());

  bool hitDot = (activeKey == 30);
  display.fillRoundRect(154, 236, 24, keyH, 5, hitDot ? hiBg : keyBg);
  display.drawRoundRect(154, 236, 24, keyH, 5, hitDot ? hiBg : keyBorder);
  centeredLabel(154, 236 + kyOff, 24, ".", 0, hitDot ? 0xFFFF : uiFg());

  bool hitUnd = (activeKey == 31);
  display.fillRoundRect(181, 236, 24, keyH, 5, hitUnd ? hiBg : keyBg);
  display.drawRoundRect(181, 236, 24, keyH, 5, hitUnd ? hiBg : keyBorder);
  centeredLabel(181, 236 + kyOff, 24, "_", 0, hitUnd ? 0xFFFF : uiFg());

  bool hitDash = (activeKey == 32);
  display.fillRoundRect(208, 236, 26, keyH, 5, hitDash ? hiBg : keyBg);
  display.drawRoundRect(208, 236, 26, keyH, 5, hitDash ? hiBg : keyBorder);
  centeredLabel(208, 236 + kyOff, 26, "-", 0, hitDash ? 0xFFFF : uiFg());
}

static bool handleVirtualKeyboardTouch(int x, int y, String& inputVal) {
  auto markKey = [&](int id) {
    kbPressedKey = id;
    kbPressedMs = millis();
  };

  if (inputVal.length() > 0 && x >= 196 && x <= 234 && y >= 54 && y <= 92) {
    inputVal = "";
    markKey(33);
    return true;
  }

  const char* r0_letters_l = "qwertyuiop";
  const char* r0_letters_u = "QWERTYUIOP";
  const char* r0_sym       = "1234567890";
  const char* r0 = wifiKeyboardSymbols ? r0_sym : (wifiKeyboardShift ? r0_letters_u : r0_letters_l);

  const char* r1_letters_l = "asdfghjkl";
  const char* r1_letters_u = "ASDFGHJKL";
  const char* r1_sym       = "@#$%&*+-()";
  const char* r1 = wifiKeyboardSymbols ? r1_sym : (wifiKeyboardShift ? r1_letters_u : r1_letters_l);

  const char* r2_letters_l = "zxcvbnm";
  const char* r2_letters_u = "ZXCVBNM";
  const char* r2_sym       = "!?\"':;/";
  const char* r2 = wifiKeyboardSymbols ? r2_sym : (wifiKeyboardShift ? r2_letters_u : r2_letters_l);

  if (y >= 98 && y <= 140) {
    for (int k = 0; k < 10; k++) {
      int kx = 6 + k * 23;
      if (x >= kx && x <= kx + 21) { inputVal += r0[k]; markKey(k); return true; }
    }
  }
  if (y >= 144 && y <= 186) {
    for (int k = 0; k < 9; k++) {
      int kx = 8 + k * 25;
      if (x >= kx && x <= kx + 23) { inputVal += r1[k]; markKey(10 + k); return true; }
    }
  }
  if (y >= 190 && y <= 232) {
    if (x >= 6 && x <= 38) { wifiKeyboardShift = !wifiKeyboardShift; markKey(19); return true; }
    for (int k = 0; k < 7; k++) {
      int kx = 41 + k * 23;
      if (x >= kx && x <= kx + 21) { inputVal += r2[k]; markKey(20 + k); return true; }
    }
    if (x >= 203 && x <= 236) {
      if (inputVal.length() > 0) inputVal.remove(inputVal.length() - 1);
      markKey(27);
      return true;
    }
  }
  if (y >= 236 && y <= 280) {
    if (x >= 6 && x <= 48) { wifiKeyboardSymbols = !wifiKeyboardSymbols; markKey(28); return true; }
    if (x >= 51 && x <= 151) { inputVal += " "; markKey(29); return true; }
    if (x >= 154 && x <= 178) { inputVal += "."; markKey(30); return true; }
    if (x >= 181 && x <= 205) { inputVal += "_"; markKey(31); return true; }
    if (x >= 208 && x <= 236) { inputVal += "-"; markKey(32); return true; }
  }
  return false;
}

static String formatAssistValuePreview(const String& val, const char* emptyText) {
  if (val.length() == 0) return String(emptyText);
  if (val.length() <= 11) return val;
  return val.substring(0, 4) + ".." + val.substring(val.length() - 4);
}

static void drawGpsAssistApp() {
  display.fillScreen(uiBg());
  uint16_t cardBg      = darkTheme ? 0x18C3 : 0xEF5D;
  uint16_t cardBorder  = darkTheme ? 0x2945 : 0xD6BA;
  uint16_t greenBg     = darkTheme ? 0x1A40 : 0xE7FA;
  uint16_t greenBorder = darkTheme ? 0x3460 : 0x5E8A;
  uint16_t greenFg     = darkTheme ? 0x5E8A : 0x04A3;
  uint16_t maroonBg    = darkTheme ? 0x2800 : 0xFDE7;
  uint16_t maroonBdr   = darkTheme ? 0x6182 : 0xD800;
  uint16_t redFg       = darkTheme ? 0xFBAE : 0xB800;

  if (assistView == ASSIST_VIEW_KEYBOARD) {
    statusBar(true, false);
    String hdr = (assistFieldIndex == 0) ? "ZTP Token" : "Chipcode";
    const char* ph = (assistFieldIndex == 0) ? "Type Thingstream UUID..." : "Auto via ZTP if empty...";
    drawVirtualKeyboard(hdr, assistEditBuf, ph, false);
    drawGlobalNav();
    return;
  }

  if (assistView == ASSIST_VIEW_GUIDE) {
    struct GuideStep { const char* badge; const char* title; const char* l1; const char* l2; };
    static const GuideStep kSteps[] = {
      {"?", "WHAT IT DOES", "Downloads 7-day orbits over", "Wi-Fi for fast offline lock."},
      {"1", "THINGSTREAM ACCOUNT", "Open portal.thingstream.io", "and create a free account."},
      {"2", "CREATE PROFILE", "Services > Device Profiles.", "OTHER | Predictive | Eval."},
      {"3", "COPY ZTP TOKEN", "Open profile, copy ZTP Token.", "Leave Chipcode blank (auto)."},
      {"4", "SAVE & SYNC NOW", "Fill ZTP Token, join Wi-Fi,", "tap Provision & Sync Now."}
    };
    const int kNumSteps = 5;
    int cap0 = textFont(0).cap;
    for (int i = 0; i < kNumSteps; i++) {
      int cy = 36 + i * 96 - assistGuideScroll;
      if (cy + 88 < 26 || cy > 290) continue;
      display.fillRoundRect(8, cy, 224, 88, 22, cardBg);
      display.drawRoundRect(8, cy, 224, 88, 22, cardBorder);
      display.fillCircle(28, cy + 23, 13, (i == 0) ? 0x05EB : 0x33FB);
      centeredGlyphInCircle(28, cy + 23, kSteps[i].badge[0], 0, 0xFFFF);
      label(48, cy + 23 - cap0 / 2, kSteps[i].title, 0, uiFg());
      label(18, cy + 44, kSteps[i].l1, 0, uiFg());
      label(18, cy + 62, kSteps[i].l2, 0, uiMuted());
    }
    display.fillRect(0, 0, DISP_W, 29, uiBg());
    statusBar(true, false);
    display.fillRect(0, 290, DISP_W, 30, uiBg());
    drawGlobalNav();
    return;
  }

  // ── ASSIST_VIEW_FORM (Scrollable Form Fields + Status + "See How To") ──
  AssistNowService& svc = AssistNowService::instance();
  String ztpTok = svc.getZtpToken();
  String cc     = svc.getChipcode();
  bool hasCfg   = svc.isConfigured();
  bool hasCache = svc.hasCache();
  bool dlBusy   = svc.isDownloading();
  bool injBusy  = svc.isInjecting();

  const int rowPitch = 62;
  const int rowH = 54;
  int cap2 = textFont(2).cap;
  int cap0 = textFont(0).cap;
  int cy2 = (rowH - cap2) / 2;
  int cy0 = (rowH - cap0) / 2;

  for (int i = 0; i < 7; i++) {
    int ry = 126 + i * rowPitch - assistScroll;
    if (ry + rowH < 118 || ry > 290) continue;

    if (i == 0) {
      display.fillRoundRect(8, ry, 224, rowH, 27, cardBg);
      display.drawRoundRect(8, ry, 224, rowH, 27, cardBorder);
      label(22, ry + cy2, "ZTP Token", 2, uiFg());
      String val = formatAssistValuePreview(ztpTok, "Tap to set");
      label(216 - textWidth(val, 0), ry + cy0, val, 0, ztpTok.length() ? uiFg() : uiMuted());
    } else if (i == 1) {
      display.fillRoundRect(8, ry, 224, rowH, 27, cardBg);
      display.drawRoundRect(8, ry, 224, rowH, 27, cardBorder);
      label(22, ry + cy2, "Chipcode", 2, uiFg());
      String val = formatAssistValuePreview(cc, "Auto (ZTP)");
      label(216 - textWidth(val, 0), ry + cy0, val, 0, cc.length() ? uiFg() : uiMuted());
    } else if (i == 2) {
      display.fillRoundRect(8, ry, 224, rowH, 27, cardBg);
      display.drawRoundRect(8, ry, 224, rowH, 27, cardBorder);
      label(22, ry + cy2, "Orbit Horizon", 2, uiFg());
      String dStr = String((int)svc.getOrbitDays()) + (svc.getOrbitDays() == 1 ? " Day" : " Days");
      display.fillRoundRect(150, ry + 10, 70, 34, 17, darkTheme ? 0x2945 : 0xD6BA);
      centeredLabel(150, ry + 10 + (34 - cap0) / 2, 70, dStr, 0, uiFg());
    } else if (i == 3) {
      bool autoOn = svc.getAutoSync();
      display.fillRoundRect(8, ry, 224, rowH, 27, cardBg);
      display.drawRoundRect(8, ry, 224, rowH, 27, cardBorder);
      label(22, ry + cy2, "Auto Sync", 2, uiFg());
      drawToggleSwitch(168, ry + 27, autoOn);
    } else if (i == 4) {
      uint16_t dlCnt = svc.getMonthlyDownloads();
      uint16_t qCol = (dlCnt >= 290) ? redFg : ((dlCnt >= 240) ? 0xFD20 : greenFg);
      uint16_t qBg  = (dlCnt >= 290) ? maroonBg : (darkTheme ? 0x2945 : 0xD6BA);
      display.fillRoundRect(8, ry, 224, rowH, 27, cardBg);
      display.drawRoundRect(8, ry, 224, rowH, 27, cardBorder);
      label(22, ry + cy2, "Downloads", 2, uiFg());
      String qStr = String((unsigned)dlCnt) + " / 300";
      int qw = max(72, textWidth(qStr, 0) + 20);
      display.fillRoundRect(220 - qw, ry + 10, qw, 34, 17, qBg);
      centeredLabel(220 - qw, ry + 10 + (34 - cap0) / 2, qw, qStr, 0, qCol);
    } else if (i == 5) {
      bool wifiOn = (WiFi.status() == WL_CONNECTED);
      display.fillRoundRect(8, ry, 224, rowH, 27, hasCfg ? greenBg : cardBg);
      display.drawRoundRect(8, ry, 224, rowH, 27, hasCfg ? greenBorder : cardBorder);
      const char* actText = dlBusy ? "Syncing..." :
                            (!hasCfg ? "Enter Token" :
                            (!wifiOn ? "Connect Wi-Fi" :
                            (svc.isProvisioned() ? "Sync Orbits" : "Provision & Sync")));
      int sz = (textWidth(actText, 2) <= 200) ? 2 : 0;
      centeredLabel(8, ry + (rowH - textFont(sz).cap) / 2, 224, actText, sz, hasCfg ? greenFg : uiMuted());
    } else if (i == 6) {
      display.fillRoundRect(8, ry, 224, rowH, 27, maroonBg);
      display.drawRoundRect(8, ry, 224, rowH, 27, maroonBdr);
      centeredLabel(8, ry + cy2, 224, "Clear Setup", 2, redFg);
    }
  }

  // Fixed Top Header + 54px Status Capsule (clips scrolling cards above y=122)
  display.fillRect(0, 0, DISP_W, 122, uiBg());
  statusBar(true, false);
  label(14, 34, "GPS Assist", 2, uiFg());

  // Small "See How To" button (x=136..232, y=32..58)
  display.fillRoundRect(136, 32, 96, 26, 13, cardBg);
  display.drawRoundRect(136, 32, 96, 26, 13, 0x05EB);
  centeredLabel(136, 32 + (26 - cap0) / 2, 96, "See How To", 0, 0x05EB);

  // Live Status Pill (y=64, h=54, R=27 - matches form pills)
  String stText;
  uint16_t stBg = cardBg, stBdr = cardBorder, stCol = uiMuted();
  if (dlBusy) {
    stText = svc.isProvisioned() ? "Syncing Orbits..." : "Provisioning ZTP...";
    stCol = 0xFDA0;
  } else if (injBusy) {
    stText = "Injecting Orbits...";
    stCol = 0xFDA0;
  } else if (hasCache && svc.isProvisioned()) {
    stBg = greenBg; stBdr = greenBorder; stCol = greenFg;
    stText = "Active • " + String((unsigned)(svc.getLastBytes() / 1024)) + "KB (" + String((unsigned)geprcGps.mgaAckOkCount) + ")";
  } else if (strlen(svc.getUiStatusMsg()) > 0 && hasCfg) {
    stText = String(svc.getUiStatusMsg());
    stCol = (svc.getLastHttpCode() == 429 || svc.getLastHttpCode() >= 400 || svc.getLastHttpCode() < 0) ? redFg : uiFg();
  } else if (hasCfg) {
    stText = svc.isProvisioned() ? "Ready • Join Wi-Fi" : "Token Set • Needs Wi-Fi";
    stCol = 0xFDA0;
  } else {
    stText = "Not Setup • Standard GPS";
  }
  display.fillRoundRect(8, 64, 224, 54, 27, stBg);
  display.drawRoundRect(8, 64, 224, 54, 27, stBdr);
  int stBlockW = 18 + 8 + textWidth(stText, 0);
  int stStartX = 8 + max(12, (224 - stBlockW) / 2);
  drawCustomIcon(display, stStartX, 64 + 18, stCol, CustomIcon::satelliteIcon, 18, 18);
  label(stStartX + 26, 64 + cy0, stText, 0, stCol);

  // Fixed Navigation Bar
  display.fillRect(0, 290, DISP_W, 30, uiBg());
  drawGlobalNav();
}

static void drawHomeSubpage(){

  statusBar();
  if(isLibrary()){drawLibrary();return;}
  if(homePage==HOME_APPS){
    struct AppItem {
      const char* name;
      CustomIcon icon;
      uint16_t color;
    };
    static const AppItem kApps[] = {
      {"Maps", CustomIcon::mapAppIconLarge, 0x33FB},           // Bright Blue (#3578DD)
      {"Sensors", CustomIcon::msDiagnosticsIcon, 0x051F},      // Neon Cyan / Royal (#00A2FF)
      {"Compass", CustomIcon::compassIconLarge, 0xE800},        // Bright Red (#EE0000)
      {"Weather", CustomIcon::weatherIconLarge, 0x04FF},        // Sky Blue (#009FFF)
      {"My Activities", CustomIcon::activitiesIconLarge, 0xFA61}, // Bright Orange (#F4510C)
      {"Past Routes", CustomIcon::routeMapIconLarge, 0x5444},   // Leaf Green (#558920)
      {"Settings", CustomIcon::systemIconLarge, 0x79F7},        // Purple (#7C3AED)
      {"Activity Settings", CustomIcon::configureIconLarge, 0xDBC0}, // Amber (#D97706)
      {"My Files", CustomIcon::folderIconLarge, 0x0CA1},         // Teal (#0D9488)
      {"GPS Assist", CustomIcon::satelliteIconLarge, 0x05EB},    // Emerald (#05BD5B)
      {"StravaSync", CustomIcon::stravaIcon, 0xFA80},            // Strava Orange (#FC5200)
      {"HeartRate", CustomIcon::msHeartIcon, 0xE800},            // Heart Red (#EE0000)
      {"Stitcher", CustomIcon::stitchIcon, 0xE320}               // Burnt Orange (#E06400)
    };
    const int kNumApps = 13;
    if (appsLayoutMode == 2) {
      // HONEYCOMB VIEW: Staggered 2-3-2-3-1 hexagonal cluster

      // Header: "::: All Apps" centered at top
      int hw = 14 + 6 + textWidth("All Apps", 1);
      int hx = (240 - hw) / 2;
      int hy = 44 - appsScroll;
      if (hy + 14 >= 26 && hy <= 290) {
        drawCustomIcon(display, hx, hy - 1, uiFg(), CustomIcon::allAppsIcon, 14, 14);
        label(hx + 20, hy, "All Apps", 1, uiFg());
      }

      const int btnR = 27; // Diameter 54px
      for (int i = 0; i < kNumApps; i++) {
        int cx = kHoneyPos[i][0];
        int cy = kHoneyPos[i][1] - appsScroll;

        // Cull items completely offscreen
        if (cy + btnR < 26 || cy - btnR > 290) continue;

        display.fillCircle(cx, cy, btnR, kApps[i].color);
        if (i == 12) {
          drawStitchIcon(cx - 14, cy - 14, 28, 0xFFFF);
        } else if (kApps[i].icon == CustomIcon::stravaIcon) {
          drawCustomIcon(display, cx - 10, cy - 15, 0xFFFF, kApps[i].icon);
        } else {
          drawCustomIcon(display, cx - 14, cy - 14, 0xFFFF, kApps[i].icon, 28, 28);
        }
      }
    } else if (appsListView) {
      // LIST VIEW: 1 app per row, large button with label beside, clean minimal background
      const int rowH = 56;
      const int rowPitch = 64;
      const int gutterX = 20;
      const int btnR = 24;
      const int btnCx = gutterX + btnR; // 44

      for (int i = 0; i < kNumApps; i++) {
        int cardY = 34 + i * rowPitch - appsScroll;
        if (cardY + rowH < 26 || cardY > 290) continue;

        // Circular colored app button on the left (R = 24, diameter 48)
        int btnCy = cardY + rowH / 2;
        display.fillCircle(btnCx, btnCy, btnR, kApps[i].color);
        if (i == 12) {
          drawStitchIcon(btnCx - 16, btnCy - 16, 32, 0xFFFF);
        } else if (kApps[i].icon == CustomIcon::stravaIcon) {
          drawCustomIcon(display, btnCx - 11, btnCy - 16, 0xFFFF, kApps[i].icon, 22, 32);
        } else {
          drawCustomIcon(display, btnCx - 16, btnCy - 16, 0xFFFF, kApps[i].icon, 32, 32);
        }

        // App label beside button in row (size 2 = 18pt font, more than double size 1)
        label(btnCx + btnR + 14, cardY + 20, kApps[i].name, 2, uiFg());
      }
    } else {
      // GRID VIEW: Compact 3-column icon grid
      const int R = 26;
      const int rowPitch = 96;

      for (int i = 0; i < kNumApps; i++) {
        int col = i % 3;
        int row = i / 3;
        int cx = (col == 0) ? 44 : ((col == 1) ? 120 : 196);
        int cy = 62 + row * rowPitch - appsScroll;

        // Cull items completely offscreen
        if (cy + R + 34 < 26 || cy - R > 290) continue;

        display.fillCircle(cx, cy, R, kApps[i].color);
        if (i == 12) {
          drawStitchIcon(cx - 14, cy - 14, 28, 0xFFFF);
        } else if (kApps[i].icon == CustomIcon::stravaIcon) {
          drawCustomIcon(display, cx - 10, cy - 15, 0xFFFF, kApps[i].icon);
        } else {
          drawCustomIcon(display, cx - 14, cy - 14, 0xFFFF, kApps[i].icon, 28, 28);
        }

        String nm = kApps[i].name;
        if (textWidth(nm, 0) <= 74) {
          centeredLabel(cx - 38, cy + R + 9, 76, nm, 0, uiFg());
        } else {
          int sp = nm.indexOf(' ');
          if (sp > 0) {
            centeredLabel(cx - 38, cy + R + 8, 76, nm.substring(0, sp), 0, uiFg());
            centeredLabel(cx - 38, cy + R + 22, 76, nm.substring(sp + 1), 0, uiFg());
          } else {
            centeredLabel(cx - 38, cy + R + 9, 76, truncateHeading(nm, 9), 0, uiFg());
          }
        }
      }
    }

    // Re-draw status bar to cleanly clip top scroll
    display.fillRect(0, 0, DISP_W, 26, uiBg());
    statusBar(true, false);

    // Re-draw fixed bottom nav bar to cleanly clip bottom scroll
    display.fillRect(0, 290, DISP_W, 30, uiBg());
    drawGlobalNav();
  }else if(homePage==HOME_SETTINGS){
    drawSettingsApp();
  }else if(homePage==HOME_ACTIVITY_SETTINGS){
    drawActivitySettingsApp();
  }else if(homePage==HOME_COMPASS){
    drawCompassApp();
  }else if(homePage==HOME_MAPS){
    if (mapSelfLocOpen) drawMapSelfLocApp(); else drawMapViewerApp();
  }else if(homePage==HOME_MAP_SEARCH){
    drawMapSearchApp();
  }else if(homePage==HOME_SENSORS){
    drawSensorsApp();
  }else if(homePage==HOME_WEATHER){
    drawWeatherApp();
  }else if(homePage==HOME_GPS_ASSIST){
    drawGpsAssistApp();
  }else if(homePage==HOME_STRAVSYNC){
    drawStravSyncScreens();
  }else if(homePage==HOME_HEARTRATE){
    drawHeartRateApp();
  }else if(homePage==HOME_STITCHER){
    drawStitcherApp();
  }else{
    if(fileDetailOpen){
      drawFileDetail();
      return;
    }
    statusBar();
    bool isRoot = (browserPath == "/");
    // Themed identically to the compass button on the home page (0x2900 in dark, 0xEEF7 in light)
    uint16_t folderCardBg = darkTheme ? 0x2900 : 0xEEF7;
    uint16_t folderAmber  = darkTheme ? 0xFE64 : 0xAC63;

    if(!sdOk){
      display.fillRoundRect(8, 38, 224, 54, 27, uiCard());
      centeredLabel(8, 56, 224, "SD card unavailable", 1, 0xFA08);
    }
    else if(browserError.length()){
      display.fillRoundRect(8, 38, 224, 54, 27, uiCard());
      centeredLabel(8, 56, 224, browserError, 1, 0xFA08);
    }
    else if(isRoot){
      // Root Directory: Frame 33 style - up to 4 folder pills (224x54, R=27)
      if(!browserCount){
        display.fillRoundRect(8, 38, 224, 54, 27, folderCardBg);
        centeredLabel(8, 56, 224, "No folders found", 1, folderAmber);
      }
      for(int i = 0; i < browserCount; i++){
        int y = 38 + i * 64;
        display.fillRoundRect(8, y, 224, 54, 27, folderCardBg);
        // Large Folder Icon (amber, 30x30 square centered at y+27)
        drawCustomIcon(display, 22, y + 12, folderAmber, CustomIcon::folderIconLarge, 30, 30);
        // Folder Name (amber, font size 2) - truncated post 16 characters
        String folderName = browserNames[i];
        if(folderName.length() > 16) folderName = truncateHeading(folderName, 16);
        label(62, y + 20, folderName, 2, folderAmber);
        // Cached file count or size on right (amber, font size 3 centered at y+27)
        if(browserDirs[i]){
          String cStr = String(browserDirCounts[i]);
          int cw = textWidth(cStr, 3);
          label(216 - cw, y + 17, cStr, 3, folderAmber);
        } else {
          String sz = storageSize(browserSizes[i]);
          int sw = textWidth(sz, 2);
          label(216 - sw, y + 20, sz, 2, folderAmber);
        }
      }
    } else {
      // Subdirectory: Frame 34 style
      // Row 1: Folder Header Pill (tapping navigates back)
      int slash = browserPath.lastIndexOf('/');
      String curFolder = (slash >= 0) ? browserPath.substring(slash + 1) : browserPath;
      if(curFolder.isEmpty()) curFolder = "files";
      if(curFolder.length() > 16) curFolder = truncateHeading(curFolder, 16);
      display.fillRoundRect(8, 38, 224, 54, 27, folderCardBg);
      drawCustomIcon(display, 22, 38 + 12, folderAmber, CustomIcon::folderIconLarge, 30, 30);
      label(62, 38 + 20, curFolder, 2, folderAmber);

      // Rows 2, 3, 4: File / Subfolder Pills (224x54, R=27)
      if(!browserCount){
        display.fillRoundRect(8, 102, 224, 54, 27, uiCard());
        centeredLabel(8, 120, 224, "This folder is empty", 1, uiMuted());
      }
      for(int i = 0; i < browserCount; i++){
        int y = 102 + i * 64;
        bool isDir = browserDirs[i];
        display.fillRoundRect(8, y, 224, 54, 27, isDir ? folderCardBg : uiCard());

        String low = browserNames[i];
        low.toLowerCase();
        CustomIcon icon;
        uint16_t iconCol = isDir ? folderAmber : uiFg();
        uint16_t textCol = isDir ? folderAmber : uiFg();
        if(isDir){
          icon = CustomIcon::folderIconLarge;
        } else if(low.endsWith(".fit")){
          icon = sportLargeIconFor(detectActivitySport(low));
        } else if(low.endsWith(".gpx")){
          icon = CustomIcon::routeMapIconLarge;
        } else if(low.endsWith(".bin")){
          icon = CustomIcon::mapAppIconLarge;
        } else {
          icon = CustomIcon::msDescriptionIcon;
        }

        // Left Icon (folderAmber for folder, uiFg for files, 30x30 square centered at y+27)
        drawCustomIcon(display, 22, y + 12, iconCol, icon, 30, 30);

        // Center: Formatted File / Folder Display Name (truncated post 16 chars for folders, 14 chars for files)
        String dispName = browserNames[i];
        if(isDir){
          if(dispName.length() > 16) dispName = truncateHeading(dispName, 16);
        } else {
          dispName.replace(".fit", "");
          dispName.replace(".gpx", "");
          dispName.replace(".bin", "");
          dispName.replace("_", " ");
          if(dispName.length() > 14) dispName = truncateHeading(dispName, 14);
        }
        label(62, y + 20, dispName, 2, textCol);

        // Right: Cached File Count (if folder) or File Size in uiMuted() (e.g. "50KB")
        if(isDir){
          String cStr = String(browserDirCounts[i]);
          int cw = textWidth(cStr, 3);
          label(216 - cw, y + 17, cStr, 3, folderAmber);
        } else {
          String szStr = storageSize(browserSizes[i]);
          int sw = textWidth(szStr, 1);
          label(220 - sw, y + 23, szStr, 1, uiMuted());
        }
      }
    }
  }

}
static unsigned startSatellites(){
  if(!gpsDataReady)return 0;
  if(geprcGps.lastStatus && millis()-geprcGps.lastStatus<3000)return geprcGps.satellitesUsed;
  return gps.satellites.isValid() && gps.satellites.age()<3000 ? gps.satellites.value():0;
}
static bool gpsStartReady(){return gpsDataReady && ride.gpsFixed && startSatellites()>=6;}
static void requestRideStart() {
  if(rideStarted || countdownStart || gpsWaiting)return;
  gpsWaiting=true;gpsWaitStartMs=millis();gpsRadarInspector=false;gpsScroll=0;quickOpen=false;uiRevision++;
}
static void openGpsInspector() {
  gpsRadarInspector=true;gpsWaiting=false;gpsScroll=0;quickOpen=false;quickDetail=0;uiRevision++;
}
static void enterPowerOff() {
  SystemLogs::instance().logShutdown();
  persistSystemTime(true);
  // Always finish FIT before releasing the battery latch.
  if(rideStarted || activityFile) saveActivity();
  countdownStart=0;gpsWaiting=false;gpsRadarInspector=false;
  display.fillScreen(0); digitalWrite(5,LOW);
  // Caller waited for PWR release: it must not hold the latch on or wake sleep.
  esp_sleep_enable_ext0_wakeup(GPIO_NUM_6,0);
  digitalWrite(7,LOW);
  delay(100);
  // Reached on USB power only; battery power normally disappears above.
  esp_deep_sleep_start();
}
static void pollPowerUi() {
  static bool armed=false, fired=false, wasPressed=false;
  static uint32_t down=0;
  bool pressed=digitalRead(6)==LOW;
  if(!pressed){
    if(armed && wasPressed && !fired && !shutdownDialog && !shutdownPending && down>0 && (millis()-down>=35)){
      lastTouchActivityMs=millis();
      if(screenBlanked){
        wakeScreenFromSleep("pwr");
      } else if(!screenLocked){
        quickOpen=false; quickDetail=0;
        screenLocked=true;
        lockScreenMode=LOCK_HERO;
        pinInput=""; pinError=false;
        uiRevision++;
      } else {
        if(!screenLockEnabled){
          screenLocked=false;
        } else if(lockScreenMode==LOCK_HERO){
          lockScreenMode=LOCK_KEYPAD;
          pinInput=""; pinError=false;
        } else {
          lockScreenMode=LOCK_HERO;
          pinInput=""; pinError=false;
        }
        uiRevision++;
      }
    }
    armed=true;down=0;fired=false;wasPressed=false;
  }
  if(shutdownPending){if(!pressed)enterPowerOff();return;}
  if(armed && pressed && !fired) {
    wasPressed=true;
    if(!down) down=millis();
    if(millis()-down>=1500){shutdownDialog=true;countdownStart=0;gpsWaiting=false;gpsRadarInspector=false;fired=true;uiRevision++;}
  }
}

static bool touchCommand(uint32_t c) {
  touchBus.beginTransmission(0x58);
  for (int n = 24; n >= 0; n -= 8) touchBus.write((uint8_t)(c >> n));
  uint8_t error=touchBus.endTransmission();
  if(error) Serial.printf("Touch I2C: command 0x%08lX, error %u\n",(unsigned long)c,error);
  return error == 0;
}

static void initQuickTouch() {
  static bool busStarted = false;
  if (busStarted) {
    touchBus.end();
    busStarted = false;
  }
  if (!busStarted) busStarted = touchBus.begin(1, 3, 400000);
  if (!busStarted) {
    touchReady = false;
    Serial.println("Touch: I2C bus initialization failed");
    return;
  }
  touchBus.setTimeOut(20);
  pinMode(4, INPUT_PULLUP);
  pinMode(2, OUTPUT);
  digitalWrite(2, LOW); delay(10);
  digitalWrite(2, HIGH); delay(10);
  pinMode(4, INPUT_PULLUP);
  uint8_t info[50];
  touchReady = false;
  for (int retry = 0; retry < 5 && !touchReady; retry++) {
    if (touchCommand(0xD0030000) && touchBus.requestFrom((uint8_t)0x58, (uint8_t)50) == 50) {
      for (int i = 0; i < 50; i++) info[i] = touchBus.read();
      touchReady = (info[2] == 0xCA && info[3] == 0xCA);
    }
    delay(10);
  }
  Serial.println(touchReady ? "Touch ready (CST3530)" : "Touch: hardware not ready");
}

static String pendingFitSync;
static uint32_t syncRequestedMs = 0;
static bool confirmLiveOnly = false;
static void toggleRide(bool allowLive = false) {
  if (!rideStarted) {
    if (!allowLive && !beginActivityFile()) {
      confirmLiveOnly = true;
      ++uiRevision;
      return;
    }
    if (allowLive) SystemLogs::instance().logActivityStart((uint8_t)sportMode);
    distAccum=0; trackLen=0; ride.distanceKm=0;ride.elevationGainM=0;ride.elevationLossM=0;ride.elapsedSec=0;
    s_rideElevSeaLevelPa = 0.0f; s_hasRideElevTrackAlt = false; s_elevInit = false; altHadValid = false;
    s_altRef.freeze();
    ride.avgSpeedKmh=0;ride.maxSpeedKmh=0;ride.maxPowerW=0;
    resetMaxSpeedTracker();
    hrSum=powerSum=0;hrSamples=powerSamples=0;hrMax=0;lastLat=lastLon=0;distAnchorLat=distAnchorLon=0;
    softApRequested = false;
  portalUntil = 0; // Keep web requests out of the ride loop.
    rideStarted = true;
    rideStartMs = millis();
    statsMs = rideStartMs;
    maxLoopGapMs = slowLoopCount = 0;
    ridePaused = false;
  } else if (!ridePaused) {
    if (autoPaused) {
      if (autoPauseStartMs > 0) {
        rideStartMs += (millis() - autoPauseStartMs);
        autoPauseStartMs = 0;
      }
      autoPaused = false;
      nearZeroSpeedStartMs = 0;
      autoResumeMovementStartMs = 0;
      autoPauseAnchorLat = autoPauseAnchorLon = 0.0f;
    } else {
      flushPendingTrackCandidate();
      fitEvent(4);
      if (activityFile) checkpointSample(true);
    }
    ridePaused = true;
    pauseStart = millis();
    s_manualResumePromptOpen = false;
    s_manualPauseAnchorLat = (ride.gpsFixed && gps.location.isValid()) ? (float)gps.location.lat() : 0.0f;
    s_manualPauseAnchorLon = (ride.gpsFixed && gps.location.isValid()) ? (float)gps.location.lng() : 0.0f;
    s_manualPauseStepsAnchor = imu.getStepCount();
  } else {
    fitEvent(0);
    if (autoPaused) {
      autoPaused = false;
      autoPauseStartMs = 0;
      nearZeroSpeedStartMs = 0;
      autoResumeMovementStartMs = 0;
      autoPauseAnchorLat = autoPauseAnchorLon = 0.0f;
    }
    rideStartMs += (millis() - pauseStart);
    ridePaused = false;
    s_manualResumePromptOpen = false;
    distAnchorLat = distAnchorLon = 0;
  }
  uiRevision++;
}

static void updateRideCountdown() {
  // 1. GPS waiting: show GPS status for at least 2000 ms, then advance when gpsStartReady()
  if (gpsWaiting && !shutdownDialog) {
    if (millis() - gpsWaitStartMs >= 2000 && gpsStartReady()) {
      gpsWaiting = false;
      countdownStart = millis();
      countdownGoStart = 0;
      uiRevision++;
    }
  }

  // 2. Countdown phase: run for cfg.countdownSec seconds
  uint32_t totalCountdownMs = (uint32_t)cfg.countdownSec * 1000UL;
  if (countdownStart && !countdownGoStart && !shutdownDialog) {
    if (millis() - countdownStart >= totalCountdownMs) {
      // Countdown finished -> Show big "GO" screen!
      countdownGoStart = millis();
      uiRevision++;
    }
  }

  // 3. "GO" screen phase: display for 700ms before launching activity panes
  if (countdownGoStart && !shutdownDialog) {
    if (millis() - countdownGoStart >= 700) {
      countdownStart = 0;
      countdownGoStart = 0;
      if (!rideStarted) {
        toggleRide();
      }
      welcomeOpen = false;
      currentScreen = (nav.hasDestination && routeLen > 1) ? SCR_MAP : SCR_DASH;
      uiRevision++;
    }
  }
}
static void drawBigNumber(int rightX, int y, int value, uint16_t fg = 0xFFFF) {
  String s = String(value);
  int w = textWidth(s, 4);
  label(rightX - w, y, s, 4, fg);
}

static void drawGpsRadarScreen() {
  const int cx = 120;
  const int cy = 120 - gpsScroll;
  const uint32_t t = millis();

  // Theme-aware color palette
  uint16_t outerFill, middleFill, radarLineColor, centerDiscColor;
  if (darkTheme) {
    outerFill = 0x0040;        // subtle deep dark green (0, 8, 0)
    middleFill = 0x00A0;       // slightly lighter dark green (0, 20, 0)
    radarLineColor = 0x3620;   // vibrant neon green outline and sweep line (#34C200)
    centerDiscColor = 0x3620;  // solid neon green center disc
  } else {
    outerFill = 0xEFBD;        // soft pastel mint tint (238, 246, 238)
    middleFill = 0xD79A;       // deeper pastel mint (213, 242, 213)
    radarLineColor = 0x24C0;   // rich crisp green outline and sweep line (32, 153, 0)
    centerDiscColor = 0x24C0;  // rich green center disc
  }

  // Outer ring (R=88): increased dial size shifted upward to comfortably fit all satellite dots
  display.fillCircle(cx, cy, 88, outerFill);
  display.drawCircle(cx, cy, 88, radarLineColor);

  // Middle ring (R=55): proportional concentric division
  display.fillCircle(cx, cy, 55, middleFill);

  // Single Rotating Radar Sweep Line (radius 22 to 88)
  int deg = (t / 8) % 360;
  float rad = radians((float)deg);
  int x1 = cx + (int)(22.0f * cosf(rad));
  int y1 = cy + (int)(22.0f * sinf(rad));
  int x2 = cx + (int)(88.0f * cosf(rad));
  int y2 = cy + (int)(88.0f * sinf(rad));
  display.drawLine(x1, y1, x2, y2, radarLineColor);

  // Satellite Dots (calibrated radii 36..76 to stay comfortably within the R=88 boundary)
  struct SatPoint { uint8_t r; uint16_t deg; };
  static const SatPoint satPoints[24] = {
    {38, 60},   {66, 25},   {76, 0},    {42, 160},
    {62, 235},  {72, 120},  {46, 310},  {74, 280},
    {36, 85},   {68, 195},  {58, 345},  {44, 215},
    {65, 30},   {48, 140},  {75, 95},   {40, 275},
    {70, 160},  {54, 45},   {74, 220},  {42, 15},
    {65, 180},  {50, 105},  {76, 320},  {68, 240}
  };
  int sats = startSatellites();
  int numDots = constrain(sats, 0, 24);
  for (int i = 0; i < numDots; i++) {
    float sRad = radians((float)satPoints[i].deg);
    int sx = cx + (int)(satPoints[i].r * cosf(sRad));
    int sy = cy + (int)(satPoints[i].r * sinf(sRad));
    display.fillCircle(sx, sy, 3, radarLineColor);
  }

  // Center Disc: solid vibrant green disc (R=22)
  display.fillCircle(cx, cy, 22, centerDiscColor);
  // Center White Satellite Icon
  drawCustomIcon(display, cx - 14, cy - 14, 0xFFFF, CustomIcon::satelliteIconLarge, 28, 28);

  // Content Below Radar: Lowered sat count row for balanced progress bar gap
  int textY = 217 - gpsScroll;
  bool isReady = gpsStartReady();
  label(20, textY, isReady ? "LOCKED" : "SEARCHING", 2, uiFg());
  label(20, textY + 23, "SATELLITES", 2, uiFg());
  if (!isReady && sats == 0 && geprcGps.lastGsvMs && (millis() - geprcGps.lastGsvMs < 4000) && geprcGps.satellitesInView > 0) {
    label(20, textY + 42, "IN VIEW: " + String((int)geprcGps.satellitesInView), 0, uiMuted());
  }
  uint16_t satNumColor = isReady ? (darkTheme ? 0x3620 : 0x24C0) : (darkTheme ? 0xF800 : 0xD000);
  drawBigNumber(220, textY + 5, sats, satNumColor);

  // Satellite Connection Quality Progress Bar (max 6 sats for stable connection)
  int barY = 270 - gpsScroll;
  if (barY < 282 && barY > 24) {
    const int barX = 20;
    const int barW = 200;
    const int barH = 7;
    const int barR = 3;
    const int maxSats = 6;
    uint16_t trackColor = darkTheme ? 0x31A6 : 0xD6BA;
    uint16_t fillColor = isReady ? radarLineColor : (darkTheme ? 0xF800 : 0xD000);
    display.fillRoundRect(barX, barY, barW, barH, barR, trackColor);
    static float s_animBarW = 0.0f;
    static uint32_t s_lastRadarMs = 0;
    uint32_t nowRadarMs = millis();
    float dtBar = (s_lastRadarMs > 0) ? constrain((nowRadarMs - s_lastRadarMs) * 0.001f, 0.001f, 0.05f) : 0.016f;
    s_lastRadarMs = nowRadarMs;

    float targetW = (sats <= 0) ? 0.0f : constrain((float)sats * (float)barW / (float)maxSats, (float)barH, (float)barW);
    float alphaBar = 1.0f - expf(-dtBar * 10.0f);
    s_animBarW += (targetW - s_animBarW) * alphaBar;
    if (fabsf(targetW - s_animBarW) < 0.2f) s_animBarW = targetW;

    int fillW = (int)lroundf(s_animBarW);
    if (sats > 0 && fillW < barH) fillW = barH;
    if (fillW > 0) {
      display.fillRoundRect(barX, barY, fillW, barH, barR, fillColor);
    }
  }

  // Coordinates: Increased space between progressbar and lat/lon block below
  int latY = 312 - gpsScroll;
  if (latY < 280 && latY > 24) {
    centeredLabel(0, latY, 240, "LATITUDE", 1, uiMuted());
    bool hasCoord = gps.location.isValid() && gps.location.age() < 3000;
    String latStr = hasCoord ? String(gps.location.lat(), 6) : ((ride.lat != 0.0f) ? String(ride.lat, 6) : "--.------");
    centeredLabel(0, latY + 18, 240, latStr, 2, uiFg());
  }
  int lonY = 368 - gpsScroll;
  if (lonY < 280 && lonY > 24) {
    centeredLabel(0, lonY, 240, "LONGITUDE", 1, uiMuted());
    bool hasCoord = gps.location.isValid() && gps.location.age() < 3000;
    String lonStr = hasCoord ? String(gps.location.lng(), 6) : ((ride.lon != 0.0f) ? String(ride.lon, 6) : "--.------");
    centeredLabel(0, lonY + 18, 240, lonStr, 2, uiFg());
  }

  // Overlay clean top status bar and bottom nav bar
  statusBar(true, false);
  drawGlobalNav();
}
static void drawCenteredBigNumber(int cx, int cy, int value, uint16_t fg = 0xFFFF) {
  String s = String(value);
  int w = textWidth(s, 4);
  const auto& f = textFont(4);
  int startY = cy - f.cap / 2;
  label(cx - w / 2, startY, s, 4, fg);
}

static void drawColoredArc(int cx, int cy, int r, float startDeg, float spanDeg, int thickness, uint16_t color) {
  if (spanDeg <= 0.0f || r <= 0 || thickness <= 0) return;
  if (spanDeg > 360.0f) spanDeg = 360.0f;
  const bool fullCircle = (spanDeg >= 359.8f);

  const float halfW = 0.5f * (float)thickness;
  const float rMid  = (float)r - 0.5f * (float)(thickness - 1);
  const float rOuterLim = rMid + halfW + 1.0f;
  const float rInnerLim = max(0.0f, rMid - halfW - 1.0f);
  const float rOuter2 = rOuterLim * rOuterLim;
  const float rInner2 = rInnerLim * rInnerLim;

  const float twoPi = 6.28318530718f;
  float startRad = fmodf(startDeg * 0.01745329252f, twoPi);
  if (startRad < 0.0f) startRad += twoPi;
  const float spanRad = spanDeg * 0.01745329252f;
  const float endRad  = startRad + spanRad;

  const float capX0 = rMid * cosf(startRad);
  const float capY0 = rMid * sinf(startRad);
  const float capX1 = rMid * cosf(endRad);
  const float capY1 = rMid * sinf(endRad);

  const int x0 = max(0, (int)floorf((float)cx - rOuterLim));
  const int x1 = min(DISP_W - 1, (int)ceilf((float)cx + rOuterLim));
  const int y0 = max(0, (int)floorf((float)cy - rOuterLim));
  const int y1 = min(DISP_H - 1, (int)ceilf((float)cy + rOuterLim));

  uint16_t* fb = display.getBuffer();
  for (int y = y0; y <= y1; y++) {
    const float dy = (float)(y - cy);
    const float dy2 = dy * dy;
    uint16_t* rowPtr = fb ? (fb + y * DISP_W) : nullptr;
    for (int x = x0; x <= x1; x++) {
      const float dx = (float)(x - cx);
      const float d2 = dx * dx + dy2;
      if (d2 > rOuter2 || d2 < rInner2) continue;

      float signedDist;
      if (fullCircle) {
        signedDist = fabsf(sqrtf(d2) - rMid) - halfW;
      } else {
        float ang = atan2f(dy, dx);
        if (ang < 0.0f) ang += twoPi;
        float rel = ang - startRad;
        if (rel < 0.0f) rel += twoPi;
        if (rel <= spanRad) {
          signedDist = fabsf(sqrtf(d2) - rMid) - halfW;
        } else {
          float d0x = dx - capX0, d0y = dy - capY0;
          float d1x = dx - capX1, d1y = dy - capY1;
          float dc2 = min(d0x * d0x + d0y * d0y, d1x * d1x + d1y * d1y);
          if (dc2 > (halfW + 1.0f) * (halfW + 1.0f)) continue;
          signedDist = sqrtf(dc2) - halfW;
        }
      }

      if (signedDist >= 0.65f) continue;
      int alpha = 15;
      if (signedDist > -0.65f) {
        alpha = (int)lroundf((0.65f - signedDist) * (15.0f / 1.30f));
      }
      if (alpha <= 0) continue;
      if (rowPtr) {
        rowPtr[x] = (alpha >= 15) ? color : blendText(color, rowPtr[x], alpha);
      } else if (alpha >= 8) {
        display.drawPixel(x, y, color);
      }
    }
  }
}

static void drawCountdownScreen() {
  statusBar(true, false);

  const int cx = 120, cy = 120, r = 88, thicc = 5;
  const uint16_t orangeCol = 0xFA40; // Vibrant Strava Orange (#FC5200)
  const uint16_t trackBg   = darkTheme ? 0x2104 : 0xCE79; // Dark/muted base ring

  // 1. Base Ring (Full circle, smooth subpixel SDF AA)
  drawColoredArc(cx, cy, r, 0.0f, 360.0f, thicc, trackBg);

  if (countdownGoStart) {
    // "GO" PHASE: Full circle in orange, theme-contrast GO text!
    drawColoredArc(cx, cy, r, 0.0f, 360.0f, thicc, orangeCol);
    centeredLabel(0, cy - 10, DISP_W, "GO", 3, uiFg());

    int iconSize = 28, gap = 8;
    int textW = textWidth("GO", 3);
    int totalW = iconSize + gap + textW;
    int startX = (DISP_W - totalW) / 2;
    int yBottom = 238;

    drawCustomIcon(display, startX, yBottom - 2, uiFg(), currentSportIcon(), iconSize, iconSize);
    label(startX + iconSize + gap, yBottom + 1, "GO", 3, uiFg());

  } else {
    // COUNTDOWN PHASE
    uint32_t totalMs = (uint32_t)cfg.countdownSec * 1000UL;
    uint32_t elapsedMs = millis() - countdownStart;
    if (elapsedMs > totalMs) elapsedMs = totalMs;

    int remainingSec = (int)ceil((float)(totalMs - elapsedMs) / 1000.0f);
    if (remainingSec < 1) remainingSec = 1;

    float frac = (float)elapsedMs / (float)totalMs;
    float spanDeg = frac * 360.0f;

    // Active animated orange progress arc starting at 12 o'clock (-90 deg)
    drawColoredArc(cx, cy, r, -90.0f, spanDeg, thicc, orangeCol);

    // Big central number (Montserrat 48px anti-aliased digits)
    drawCenteredBigNumber(cx, cy, remainingSec, uiFg());

    // Below dial (Frame 18): Theme-contrast activity icon + "Ready" text
    int iconSize = 28, gap = 8;
    int textW = textWidth("Ready", 3);
    int totalW = iconSize + gap + textW;
    int startX = (DISP_W - totalW) / 2;
    int yBottom = 238;

    drawCustomIcon(display, startX, yBottom - 2, uiFg(), currentSportIcon(), iconSize, iconSize);
    label(startX + iconSize + gap, yBottom + 1, "Ready", 3, uiFg());
  }

  drawGlobalNav();
}

static void drawHomeClockWidget() {
  uint16_t fg = uiFg();
  time_t now = time(nullptr);
  struct tm local;
  bool timeValid = (now >= 1704067200);
  if (timeValid) {
    localtime_r(&now, &local);
  } else {
    memset(&local, 0, sizeof(local));
    uint32_t sec = millis() / 1000UL;
    local.tm_hour = (sec / 3600UL) % 24;
    local.tm_min = (sec / 60UL) % 60;
    local.tm_sec = sec % 60;
    local.tm_mday = 6;
    local.tm_mon = 10;
    local.tm_year = 126;
  }

  const char* const days[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
  const char* const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  int h12 = local.tm_hour % 12;
  if (h12 == 0) h12 = 12;

  char timeBuf[16];
  snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", local.tm_hour, local.tm_min);

  String dateStr;
  if (timeValid) {
    dateStr = String(days[local.tm_wday]) + " " + String(local.tm_mday) + " " + String(months[local.tm_mon]) + ", " + String(1900 + local.tm_year);
  } else {
    dateStr = "Friday 6 Nov, 2026";
  }

  // Large 56px smooth digits lowered slightly to Y = 46 (height 44px)
  drawSmoothClock56(46, local.tm_hour, local.tm_min, fg);
  centeredLabel(0, 98, DISP_W, dateStr, 0, fg);
}


static bool lifecycleUnchanged = false;
bool drawLifecycleScreen() {
  lifecycleUnchanged = false;
  if (confirmLiveOnly && !screenLocked && !shutdownDialog) {
    display.fillScreen(uiBg());
    centeredLabel(0, 60, 240, "Cannot record", 2, 0xF800);
    centeredLabel(0, 102, 240, activityMessage == "Clock unavailable" ? "Sync device time" : "Check the microSD card", 1, uiFg());
    display.fillRoundRect(10, 142, 220, 52, 22, uiCard());
    centeredLabel(10, 160, 220, "Cancel", 1, uiFg());
    display.fillRoundRect(10, 208, 220, 52, 22, uiCard());
    centeredLabel(10, 226, 220, "Live only - no save", 1, uiFg());
    return true;
  }
  static String previous;
  String state;
  if(screenLocked) {
    if (lockScreenMode == LOCK_HERO) {
      time_t now = time(nullptr);
      struct tm l;
      localtime_r(&now, &l);
      if (rideStarted) {
        char lbuf[128];
        snprintf(lbuf, sizeof(lbuf), "lock_hero_act:%d:%d:%u:%d:%lu:%lu:%d:%d:%d:%d:%d:%d:%u:%u",
                 l.tm_hour, l.tm_min, (unsigned)uiRevision, (int)sportMode,
                 (unsigned long)ride.elapsedSec, (unsigned long)ride.stepCount,
                 (int)(ride.speedKmh * 10.0f), (int)(ride.distanceKm * 100.0f),
                 (int)roundf(ride.altM), bleHRReady ? bleHR : 0,
                 (blePowerReady || virtualPowerActive) ? ride.powerW : 0, (int)roundf(ride.elevationGainM),
                 (unsigned)((ridePaused || autoPaused) ? 1 : 0), (unsigned)lockMetric3);
        state = lbuf;
      } else {
        state = "lock_hero:" + String(l.tm_hour) + ":" + String(l.tm_min) + ":" + String(uiRevision);
      }
    } else {
      state = "lock_keypad:" + pinInput + ":" + String(pinError) + ":" + String(uiRevision);
    }
  }
  else if(shutdownDialog) state=shutdownPending?"release":"shutdown";
  else if(gpsWaiting || gpsRadarInspector) state="gpsRadar:"+String(millis()/16)+":"+String(startSatellites())+":"+String(gpsDataReady)+":"+String(gpsScroll)+":"+String(gpsRadarInspector)+":"+String(darkTheme);
  else if(countdownGoStart) state="countGo:"+String((millis()-countdownGoStart)/40);
  else if(countdownStart) state="count:"+String((millis()-countdownStart)/40);
  else if((welcomeOpen || quickOpen) && homePage == HOME_COMPASS) state="fast:"+String(millis()/33)+":"+String((int)(compass.heading*10))+":"+String(darkTheme);
  else if((welcomeOpen || quickOpen) && homePage == HOME_MAPS) {
    char mbuf[192];
    snprintf(mbuf, sizeof(mbuf), "maps:%u:%ld:%ld:%ld:%ld:%d:%d:%d:%d:%d:%u:%u:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%u",
             (unsigned)uiRevision,
             (long)llround(preciseLat * 1e6), (long)llround(preciseLon * 1e6),
             (long)llround(mapViewerLat * 1e6), (long)llround(mapViewerLon * 1e6),
             (int)mapViewerZoom, (int)lroundf(s_fusedHeading), (int)mapAutoFollow,
             (int)AsyncNavRouting::instance().isNavigating(),
             (int)AsyncNavRouting::instance().getCurrentTurnIndex(),
             (unsigned)(AsyncNavRouting::instance().getDistanceToNextTurnM()),
             (unsigned)(g_mapCache.hasPendingTiles ? (millis() / 32) : 0),
             (int)darkTheme, (int)mapOptionsOpen, (int)mapSavePlaceKbOpen, (int)mapSelfLocOpen,
             (int)mapSavedView, mapSavedScroll,
             (int)AsyncNavRouting::instance().getNetworkState(), (int)wifiView, (int)wifiPage,
             (int)(mapSaveToastMs > 0 && (millis() - mapSaveToastMs < 2400UL)),
             (unsigned)(AsyncNavRouting::instance().isTurnAlertActive() ? ((millis() / 200) % 2) : 0));
    state = mbuf;
  }
  else if((welcomeOpen || quickOpen) && homePage == HOME_SENSORS) {
    int sIdx = constrain(sensorsGuideSubpage - 1, 0, 3);
    int bProto = (sensorsGuideSubpage >= 1 && sensorsGuideSubpage <= 4) && addProtocolCat!=sensorsGuideSubpage ? (int)sensCatBind[sIdx].proto : 0;
    int hCnt = (sensorsGuideSubpage >= 1 && sensorsGuideSubpage <= 4) ? (int)sensHist[sIdx].count : 0;
    int uCnt = (sensorsGuideSubpage >= 1 && sensorsGuideSubpage <= 4 && !bProto) ? collectUnifiedPeers(sensorsGuideSubpage, nullptr, 16) : 0;
    int prefMask = (int)getSensorCategoryPref(1) | ((int)getSensorCategoryPref(2) << 2) |
                   ((int)getSensorCategoryPref(3) << 4) | ((int)getSensorCategoryPref(4) << 6);
    bool animatingHero = (sensorsGuideSubpage >= 1 && sensorsGuideSubpage <= 4 && bProto != 0 && sensorsDetailPage == 0);
    bool animating = (sensorsGuideSubpage >= 1 && sensorsGuideSubpage <= 4 && !bProto) && (sensScanPhase != SCAN_IDLE || bleIsWaiting());
    unsigned long tick = animatingHero ? (unsigned long)(millis() / 25)
                       : (animating ? (unsigned long)(millis() / 350) : (unsigned long)(millis() / 500));
    if (bleIsWaiting()) tick = (unsigned long)(millis() / 40);
    char sbuf[184];
    int cadFlip = (sensorsGuideSubpage == 0) ? (int)cadenceAnimPhase() : 0;
    snprintf(sbuf, sizeof(sbuf), "sens:%lu:%d:%d:%d:%d:%d:%d:%u:%d:%d:%d:%d:%d:%d:%s:%d:%d:%d:%d:%d",
             tick, (int)bleHR, (int)bleCad, (int)(bleSpeed * 10), (int)blePower,
             bleSensorConnectedCount(), antConnectedCount(), (unsigned)uiRevision,
             (int)bleEnabled, (int)antEnabled, sensorsGuideSubpage, sensorsDetailPage, bProto,
             (int)sensScanPhase, bleIsWaiting() ? bleResult : "", hCnt, uCnt + sensorsScroll, sensorSliderOffset, cadFlip, prefMask);
    state = sbuf;
  }
  else if((welcomeOpen || quickOpen) && homePage == HOME_WEATHER) {
    char sbuf[128];
    snprintf(sbuf, sizeof(sbuf), "weather:%d:%u:%d:%d:%d:%d:%d:%u:%d:%d",
             weatherSubpage,
             (unsigned)uiRevision,
             (int)WeatherService::instance().getData().valid,
             (int)(WeatherService::instance().getData().curTemp * 10),
             (int)WeatherService::instance().isFetching(),
             (int)(WiFi.status() == WL_CONNECTED),
             (int)(batteryCharging ? ((millis() / 300) % 5) : 0),
             (unsigned)batteryPercent,
             (int)batteryCharging,
             (int)darkTheme);
    state = sbuf;
  }
  else if((welcomeOpen || quickOpen) && homePage == HOME_GPS_ASSIST) {
    char sbuf[128];
    int activeKey = (kbPressedKey >= 0 && (millis() - kbPressedMs < 160UL)) ? kbPressedKey : -1;
    snprintf(sbuf, sizeof(sbuf), "assist:%d:%d:%u:%d:%d:%lu:%d:%d:%d:%d",
             (int)assistView, assistFieldIndex, (unsigned)uiRevision,
             (int)AssistNowService::instance().isDownloading(),
             (int)AssistNowService::instance().isInjecting(),
             (unsigned long)geprcGps.mgaAckOkCount,
             (int)assistEditBuf.length(),
             activeKey,
             (int)(WiFi.status() == WL_CONNECTED),
             (int)darkTheme);
    state = sbuf;
  }
  else if((welcomeOpen || quickOpen) && (homePage == HOME_STRAVSYNC || (isLibrary() && archiveShareOpen) || (homePage == HOME_SETTINGS && (settingsPage == SET_STRAVA_AUTH || settingsPage == SET_STRAVA_AUTH_KB)))) {
    char sbuf[112];
    int activeKey = (kbPressedKey >= 0 && (millis() - kbPressedMs < 160UL)) ? kbPressedKey : -1;
    StravaSyncService& strava = StravaSyncService::instance();
    snprintf(sbuf, sizeof(sbuf), "stravsync:%d:%d:%u:%d:%d:%d:%d:%d:%d:%d:%d:%lu",
             (int)archiveShareMode, (int)settingsPage, (unsigned)uiRevision, (int)homePage,
             (int)stravaAuthEdit.length(), (int)strava.hasAuthConfig(),
             (int)strava.getAutoSync(), (int)strava.getUploadState(),
             (int)strava.getProgress(), stravaFilesScroll,
             activeKey, strava.isUploading() ? (unsigned long)(millis() / 40UL) : (unsigned long)(WiFi.status() == WL_CONNECTED ? 1 : 0));
    state = sbuf;
  }
  else if((welcomeOpen || quickOpen) && homePage == HOME_HEARTRATE) {
    char sbuf[96];
    snprintf(sbuf, sizeof(sbuf), "hr:%lu:%d:%d:%lu:%d:%d:%u:%d",
             (unsigned long)(millis() / 28UL), antHR, bleHR,
             (unsigned long)antHrmPagesRx, (int)bleBusy, bleFoundCount,
             (unsigned)uiRevision, (int)darkTheme);
    state = sbuf;
  }
  else if(welcomeOpen && !quickOpen && homePage == HOME_STITCHER) {
    char sbuf[96];
    int toastOn = (stitchToast.length() && millis() - stitchToastMs < 1800UL) ? 1 : 0;
    snprintf(sbuf, sizeof(sbuf), "stitch:%d:%d:%d:%d:%d:%u:%d:%d",
             (int)stitchPage, stitchSelectedCount(), stitchListScroll, stitchMetricsScroll,
             stitchItemCount, (unsigned)uiRevision, toastOn, (int)darkTheme);
    state = sbuf;
  }
  else if(welcomeOpen && !quickOpen && homePage == HOME_FILES) {
    time_t now = time(nullptr);
    struct tm l;
    localtime_r(&now, &l);
    char fbuf[128];
    snprintf(fbuf, sizeof(fbuf), "files:%s:%d:%d:%d:%d:%u:%d:%d:%d:%d:%d:%d:%d",
             browserPath.c_str(), browserPage, browserCount,
             (int)fileDetailOpen, (int)fileDeleteConfirm, (unsigned)uiRevision,
             (int)sdOk, (int)darkTheme, l.tm_hour, l.tm_min,
             (int)batteryPercent, (int)batteryCharging, bleCount() + ((WiFi.status() == WL_CONNECTED) ? 100 : 0));
    state = fbuf;
  }
  else if(welcomeOpen && !quickOpen) {
    char sbuf[72];
    int cadFlip = (homePage == HOME_MAIN && !homeHeroClock) ? (int)cadenceAnimPhase() : 0;
    snprintf(sbuf, sizeof(sbuf), "w:%d:%d:%d:%d:%u:%d:%d:%u:%d:%d:%d",
             (int)homePage, (int)homeHeroClock, startSatellites(), (int)gpsDataReady,
             (unsigned)uiRevision, (int)ride.gpsFixed, (int)sdOk, (unsigned)(millis()/500),
             bleCount(), (int)WiFi.status(), cadFlip);
    state = sbuf;
  }
  if(quickOpen && !screenLocked && !shutdownDialog && !gpsWaiting && !gpsRadarInspector && !countdownStart && !countdownGoStart){previous="";return false;}
  if(state.isEmpty()){previous="";return false;}
  if(state==previous){lifecycleUnchanged = true;return true;}
  previous=state;
  if(screenLocked){
    drawLockScreen();
    return true;
  }
  if(shutdownDialog) {
    drawPowerMenuScreen(false);
    return true;
  } else if(gpsWaiting || gpsRadarInspector) {
    display.fillScreen(uiBg());
    drawGpsRadarScreen();
  } else if(countdownStart || countdownGoStart) {
    display.fillScreen(uiBg());
    drawCountdownScreen();
  } else {
    if(homePage!=HOME_MAIN){drawHomeSubpage();return true;}
    display.fillScreen(uiBg());
    statusBar();
    // Hero Section: Full-width 4-Sensor Array Card (8, 34, 224, 82, R=24 -> 10px gap matching rows below)
    {
      uint16_t heroBg = uiCard();
      uint16_t heroBorder = darkTheme ? 0x2945 : 0xC618;
      uint16_t offCol = darkTheme ? 0x4208 : 0x8C71;
      display.fillRoundRect(8, 34, 224, 82, 24, heroBg);

      struct HeroSensCell {
        CustomIcon ico;
        bool active;
        uint16_t color;
        String val;
        const char* unit;
      };
      bool hrAct = bleHRReady && bleHR > 0;
      const HeroSensCell cells[4] = {
        { CustomIcon::msHeartIcon,     hrAct,         hrAct ? hrZoneFgColor(bleHR) : offCol, hrAct ? String(bleHR) : "--",         "BPM" },
        { CustomIcon::speedometerIcon, bleSpeedReady, (uint16_t)(bleSpeedReady ? (darkTheme ? 0x475F : 0x0395) : offCol), bleSpeedReady ? String(bleSpeed, 1) : "--", "KMH" },
        { CustomIcon::cadenceCrankIcon, bleCadReady,  (uint16_t)(bleCadReady   ? (darkTheme ? 0xFC40 : 0xD2E0) : offCol), bleCadReady   ? String(bleCad) : "--",      "RPM" },
        { CustomIcon::msBoltIcon,      blePowerReady, (uint16_t)(blePowerReady ? (darkTheme ? 0xFE60 : 0xC440) : offCol), blePowerReady ? String(blePower) : "--",    "W"   }
      };
      const int icoY = 45;
      for (int i = 0; i < 4; i++) {
        int colX = 8 + i * 56;
        if (i > 0) display.drawFastVLine(colX, 44, 62, heroBorder);
        uint16_t icoCol = cells[i].active ? cells[i].color : offCol;
        uint16_t valCol = cells[i].active ? uiFg() : offCol;
        drawMaybeAnimatedSensorIcon(colX + (56 - 24) / 2, icoY, icoCol, cells[i].ico, 24, 24);
        int valSz = (textWidth(cells[i].val, 2) <= 50) ? 2 : 1;
        int valCap = textFont(valSz).cap;
        int valY = icoY + 24 + ((valSz == 2) ? 6 : 9);
        int unitY = valY + valCap + 4;
        centeredLabel(colX, valY, 56, cells[i].val, valSz, valCol);
        centeredLabel(colX, unitY, 56, cells[i].unit, 0, cells[i].active ? uiMuted() : offCol);
      }
    }

    // Row 1: Two Clean Pill Cards (108x54, R=27, Y=126..180)
    int sats = startSatellites();
    bool ready = gpsStartReady();
    bool countValid = gpsDataReady && (sats > 0 || (geprcGps.lastStatus && millis() - geprcGps.lastStatus < 3000) || (gps.satellites.isValid() && gps.satellites.age() < 3000));
    uint16_t gpsBg = darkTheme ? (ready ? 0x0900 : (gpsDataReady ? 0x2800 : 0x1082)) : (ready ? 0xD753 : 0xFDE7);
    uint16_t gpsFg = darkTheme ? (ready ? 0x7FE0 : (gpsDataReady ? 0xF800 : 0x8410)) : (ready ? 0x2400 : 0xC800);

    // Row 1 Left: GPS Status Pill
    display.fillRoundRect(8, 126, 108, 54, 27, gpsBg);
    String satStr = (countValid && sats > 0) ? String(sats) : (gpsDataReady ? "0" : "--");
    int satNumW = textWidth(satStr, 3);
    int iconW = 28;
    int gap = 8;
    int totalGpsW = iconW + gap + satNumW;
    int gpsStartX = 8 + (108 - totalGpsW) / 2;
    drawCustomIcon(display, gpsStartX, 126 + 13, gpsFg, CustomIcon::satelliteIconLarge, iconW, iconW);
    label(gpsStartX + iconW + gap, 126 + 17, satStr, 3, gpsFg);

    // Row 1 Right: Sport Switcher Pill (108x54, R=27)
    display.fillRoundRect(124, 126, 108, 54, 27, uiCard());
    int switchStartX = 124 + (108 - (24 + 12 + 24)) / 2;
    uint16_t sportColor = (sportMode == SPORT_WALK)
                        ? (darkTheme ? 0x2EC8 : 0x1482)
                        : ((sportMode == SPORT_RUN)
                           ? (darkTheme ? ORANGE : 0xC360)
                           : (darkTheme ? TEAL : 0x0395));
    drawCustomIcon(display, switchStartX, 126 + 15, sportColor, currentSportIcon(), 24, 24);
    drawCustomIcon(display, switchStartX + 24 + 12, 126 + 15, darkTheme ? uiMuted() : 0x52AA, CustomIcon::switchIcon, 24, 24);

    // Row 2: Slide-to-Start Slider (224x54, R=27, Y=190..244)
    display.fillRoundRect(8, 190, 224, 54, 27, uiCard());
    const char* sliderText = rideStarted ? "Swipe to open" : "Swipe to start";
    int textW = textWidth(sliderText, 0);
    int trackStartX = 116 + (116 - textW) / 2;
    label(trackStartX, 190 + 21, sliderText, 0, uiMuted());
    int pillX = 8 + homeSliderOffset;
    display.fillRoundRect(pillX, 190, 108, 54, 27, 0xF800);
    drawCustomIcon(display, pillX + 27, 190 + 13, 0xFFFF, currentSportIcon(), 28, 28);
    drawCustomIcon(display, pillX + 67, 190 + 20, 0xFFFF, CustomIcon::goNextIcon, 14, 14);

    // Row 3: Two Clean Pill Cards (108x54, R=27, Y=254..308)
    // Row 3 Left: Compass App Pill (warm amber in dark theme, brown on transparent brown in light theme)
    uint16_t compassBg = darkTheme ? 0x2900 : 0xEEF7;
    uint16_t compassFg = darkTheme ? 0xFE64 : 0xAC63;
    display.fillRoundRect(8, 254, 108, 54, 27, compassBg);
    drawCustomIcon(display, 8 + (108 - 28) / 2, 254 + 13, compassFg, CustomIcon::compassIconLarge, 28, 28);

    // Row 3 Right: All Apps Launcher Pill (3x3 white dot matrix)
    display.fillRoundRect(124, 254, 108, 54, 27, uiCard());
    int dotCx = 124 + 54;
    int dotCy = 254 + 27;
    for (int dy = -7; dy <= 7; dy += 7) {
      for (int dx = -7; dx <= 7; dx += 7) {
        display.fillCircle(dotCx + dx, dotCy + dy, 2, uiFg());
      }
    }
  }
  return true;
}

// ─── Wi-Fi Connection Manager & Interactive Virtual Keyboard ────────────────
static void drawWifiManagerScreen() {
  uint16_t cardBg           = darkTheme ? 0x18C3 : 0xEF5D;
  uint16_t cardBorder       = darkTheme ? 0x2945 : 0xD6BA;
  uint16_t greenCardBg      = darkTheme ? 0x1A40 : 0x2E4A;
  uint16_t greenCardBorder  = darkTheme ? 0x3460 : 0x4D69;
  uint16_t greenText        = 0x5E8A;
  uint16_t maroonCardBg     = darkTheme ? 0x2800 : 0x3800;
  uint16_t maroonCardBorder = darkTheme ? 0x6182 : 0x7182;
  uint16_t redText          = 0xFBAE;

  if (wifiView == WIFI_VIEW_LIST) {
    // Frame 402336: Networks List
    // 3 Large Network Capsules + 1 "Scan Now" Capsule (x=8, w=224, h=52, r=26)
    bool isConn = (WiFi.status() == WL_CONNECTED);
    String connSsid = isConn ? WiFi.SSID() : "";

    wifiListCount = 0;
    if (isConn && connSsid.length() > 0) {
      wifiListSsids[wifiListCount++] = connSsid;
    }

    int scannedTotal = AsyncNavRouting::instance().getScannedCount();
    for (int i = 0; i < scannedTotal && wifiListCount <= MAX_SCANNED_WIFI; i++) {
      const ScannedWifiInfo& net = AsyncNavRouting::instance().getScannedNetwork(i);
      if (strlen(net.ssid) == 0) continue;
      if (isConn && strcmp(connSsid.c_str(), net.ssid) == 0) continue;
      bool dup = false;
      for (int d = 0; d < wifiListCount; d++) {
        if (wifiListSsids[d] == net.ssid) { dup = true; break; }
      }
      if (dup) continue;
      wifiListSsids[wifiListCount++] = String(net.ssid);
    }

    if (wifiPage * 3 >= wifiListCount) wifiPage = 0;
    // Capsules 0..2 (y=42, 104, 166)
    if (wifiListCount == 0) {
      bool isScanning = (AsyncNavRouting::instance().getNetworkState() == NET_SCANNING);
      display.fillRoundRect(8, 42, 224, 52, 26, cardBg);
      display.drawRoundRect(8, 42, 224, 52, 26, cardBorder);
      centeredLabel(8, 60, 224, isScanning ? "Scanning..." : "No Networks", 2, uiMuted());
    } else {
      for (int i = wifiPage*3; i < wifiListCount && i < wifiPage*3+3; i++) {
        int capY = 42 + (i%3) * 62;
        bool isThisConnected = (isConn && wifiListSsids[i] == connSsid);
        uint16_t thisBg = isThisConnected ? greenCardBg : cardBg;
        uint16_t thisBorder = isThisConnected ? greenCardBorder : cardBorder;
        uint16_t iconColor = isThisConnected ? 0x07E0 : uiFg();

        display.fillRoundRect(8, capY, 224, 52, 26, thisBg);
        display.drawRoundRect(8, capY, 224, 52, 26, thisBorder);

        // Wi-Fi Icon at left (x=24, y=capY+16)
        drawCustomIcon(display, 24, capY + 16, iconColor, CustomIcon::wifiConnectedIconLarge, 20, 20);

        // Network SSID in Font Size 2 (x=54, y=capY+18)
        String dispName = wifiListSsids[i];
        if (dispName.length() > 13) dispName = dispName.substring(0, 11) + "..";
        label(54, capY + 18, dispName, 2, isThisConnected ? 0xFFFF : uiFg());
      }
    }

    // Capsule 3 (y=228..280): "Scan Now" button in default grey look
    bool isScanning = (AsyncNavRouting::instance().getNetworkState() == NET_SCANNING);
    display.fillRoundRect(8, 228, 224, 52, 26, cardBg);
    display.drawRoundRect(8, 228, 224, 52, 26, cardBorder);
    if (wifiListCount > 3 && !isScanning) {
      centeredLabel(8,246,110,"Scan",2,uiFg());
      display.drawFastVLine(120,238,32,cardBorder);
      centeredLabel(122,246,110,"Next",2,uiFg());
    } else centeredLabel(8, 246, 224, isScanning ? "Scanning..." : "Scan Now", 2, uiFg());

  } else if (wifiView == WIFI_VIEW_DETAILS) {
    AsyncNavRouting::instance().pauseAutoConnect(30000);
    // Frame 402337: Network Action View
    String targetName = wifiTargetSsid.length() ? wifiTargetSsid : (WiFi.SSID().length() ? WiFi.SSID() : "Wi-Fi");
    if (wifiTargetSsid.length() == 0) wifiTargetSsid = targetName;

    bool isConn = (WiFi.status() == WL_CONNECTED && (strcmp(WiFi.SSID().c_str(), wifiTargetSsid.c_str()) == 0));
    uint16_t ssidBg = isConn ? greenCardBg : cardBg;
    uint16_t ssidBorder = isConn ? greenCardBorder : cardBorder;
    uint16_t iconColor = isConn ? 0x07E0 : uiFg();

    // Capsule 0 (y=42..94): Target SSID Card (Highlighted in green if connected)
    display.fillRoundRect(8, 42, 224, 52, 26, ssidBg);
    display.drawRoundRect(8, 42, 224, 52, 26, ssidBorder);
    drawCustomIcon(display, 24, 58, iconColor, CustomIcon::wifiConnectedIconLarge, 20, 20);
    String dispName = targetName;
    if (dispName.length() > 13) dispName = dispName.substring(0, 11) + "..";
    label(54, 60, dispName, 2, isConn ? 0xFFFF : uiFg());

    String savedPass = AsyncNavRouting::instance().getSavedPassword(wifiTargetSsid.c_str());
    bool hasSavedPass = (savedPass.length() > 0);
    NetConnState nState = AsyncNavRouting::instance().getNetworkState();
    HandshakeState hState = AsyncNavRouting::instance().getHandshakeState();

    if (isConn) {
      // ── STATE A: CURRENTLY CONNECTED (Exact match to Frame 402337) ──
      // Capsule 1 (y=104..156): Test Connection
      display.fillRoundRect(8, 104, 224, 52, 26, greenCardBg);
      display.drawRoundRect(8, 104, 224, 52, 26, greenCardBorder);

      const char* testText = "Test Connection";
      uint16_t testColor = greenText;
      if (hState == HANDSHAKE_RUNNING) {
        testText = "Testing...";
        testColor = 0xFDA0;
      } else if (hState == HANDSHAKE_SUCCESS) {
        int lat = AsyncNavRouting::instance().getInternetLatency();
        static char latBuf[32];
        if (lat > 0) snprintf(latBuf, sizeof(latBuf), "Online (%dms)", lat);
        else snprintf(latBuf, sizeof(latBuf), "Online");
        testText = latBuf;
        testColor = greenText;
      } else if (hState == HANDSHAKE_FAILED) {
        testText = "No Internet";
        testColor = redText;
      }
      centeredLabel(8, 122, 224, testText, 2, testColor);

      // Capsule 2 (y=166..218): Disconnect
      display.fillRoundRect(8, 166, 224, 52, 26, cardBg);
      display.drawRoundRect(8, 166, 224, 52, 26, cardBorder);
      centeredLabel(8, 184, 224, "Disconnect", 2, redText);

      // Capsule 3 (y=228..280): Forget
      display.fillRoundRect(8, 228, 224, 52, 26, maroonCardBg);
      display.drawRoundRect(8, 228, 224, 52, 26, maroonCardBorder);
      centeredLabel(8, 246, 224, "Forget", 2, redText);

    } else if (hasSavedPass) {
      // ── STATE B: SAVED NETWORK (Not connected, has password) ──
      // Capsule 1 (y=104..156): Connect
      display.fillRoundRect(8, 104, 224, 52, 26, greenCardBg);
      display.drawRoundRect(8, 104, 224, 52, 26, greenCardBorder);
      const char* connText = (nState == NET_CONNECTING) ? "Connecting..." : "Connect";
      uint16_t connColor = (nState == NET_CONNECTING) ? 0xFDA0 : greenText;
      centeredLabel(8, 122, 224, connText, 2, connColor);

      // Capsule 2 (y=166..218): Forget
      display.fillRoundRect(8, 166, 224, 52, 26, maroonCardBg);
      display.drawRoundRect(8, 166, 224, 52, 26, maroonCardBorder);
      centeredLabel(8, 184, 224, "Forget", 2, redText);

      // Capsule 3: Empty

    } else {
      // ── STATE C: NEVER CONNECTED TO (User: "connect button, and nothing else") ──
      // Capsule 1 (y=104..156): Connect
      display.fillRoundRect(8, 104, 224, 52, 26, greenCardBg);
      display.drawRoundRect(8, 104, 224, 52, 26, greenCardBorder);
      const char* connText = (nState == NET_CONNECTING) ? "Connecting..." : "Connect";
      uint16_t connColor = (nState == NET_CONNECTING) ? 0xFDA0 : greenText;
      centeredLabel(8, 122, 224, connText, 2, connColor);

      // Capsules 2 & 3: Empty
    }

  } else if (wifiView == WIFI_VIEW_KEYBOARD) {
    AsyncNavRouting::instance().pauseAutoConnect(30000);
    String headerText = "Key: " + (wifiTargetSsid.length() > 14 ? wifiTargetSsid.substring(0, 12) + ".." : wifiTargetSsid);
    drawVirtualKeyboard(headerText, wifiInputPass, "Enter password...", wifiPassMasked);
  }

  // Draw Bottom Nav Bar
  drawGlobalNav();
}

static bool tapWifiManager(int x, int y) {
  if (wifiView == WIFI_VIEW_LIST) {
    // 1. Capsule 3 (y in 228..280, x in 8..232): "Scan Now"
    if (x >= 8 && x <= 232 && y >= 228 && y <= 280) {
      if (AsyncNavRouting::instance().getNetworkState() == NET_SCANNING) return true;
      if (wifiListCount > 3 && x >= 120) {
        wifiPage = (wifiPage + 1) % ((wifiListCount + 2)/3);
        ++uiRevision;
      } else {
        wifiPage = 0;
        AsyncNavRouting::instance().requestScanWifi();
      }
      return true;
    }

    // 2. Capsules 0..2 (y in 42..94, 104..156, 166..218, x in 8..232)
    for (int i = wifiPage*3; i < wifiListCount && i < wifiPage*3+3; i++) {
      int capY = 42 + (i%3) * 62;
      if (x >= 8 && x <= 232 && y >= capY && y <= capY + 52) {
        wifiTargetSsid = wifiListSsids[i];
        wifiView = WIFI_VIEW_DETAILS;
        return true;
      }
    }
  } else if (wifiView == WIFI_VIEW_DETAILS) {
    bool isConn = (WiFi.status() == WL_CONNECTED && (strcmp(WiFi.SSID().c_str(), wifiTargetSsid.c_str()) == 0));
    String savedPass = AsyncNavRouting::instance().getSavedPassword(wifiTargetSsid.c_str());
    bool hasSavedPass = (savedPass.length() > 0);

    // Capsule 1 (y in 104..156, x in 8..232): Primary Action ("Test Connection" or "Connect")
    if (x >= 8 && x <= 232 && y >= 104 && y <= 156) {
      if (isConn) {
        AsyncNavRouting::instance().requestTestInternet();
      } else if (hasSavedPass) {
        AsyncNavRouting::instance().setHotspotCredentials(wifiTargetSsid.c_str(), savedPass.c_str());
        AsyncNavRouting::instance().requestConnectHotspot();
      } else {
        // Never connected before: check if secure
        bool isSec = true;
        int scCount = AsyncNavRouting::instance().getScannedCount();
        for (int i = 0; i < scCount; i++) {
          if (strcmp(AsyncNavRouting::instance().getScannedNetwork(i).ssid, wifiTargetSsid.c_str()) == 0) {
            isSec = AsyncNavRouting::instance().getScannedNetwork(i).isSecure;
            break;
          }
        }
        if (isSec) {
          wifiInputPass = "";
          wifiView = WIFI_VIEW_KEYBOARD;
        } else {
          AsyncNavRouting::instance().setHotspotCredentials(wifiTargetSsid.c_str(), "");
          AsyncNavRouting::instance().requestConnectHotspot();
        }
      }
      return true;
    }

    // Capsule 2 (y in 166..218, x in 8..232):
    // If isConn -> "Disconnect"
    // If !isConn && hasSavedPass -> "Forget"
    if (x >= 8 && x <= 232 && y >= 166 && y <= 218) {
      if (isConn) {
        AsyncNavRouting::instance().requestDisconnectHotspot();
        return true;
      } else if (hasSavedPass) {
        AsyncNavRouting::instance().forgetCredentials(wifiTargetSsid.c_str());
        wifiView = WIFI_VIEW_LIST;
        return true;
      }
    }

    // Capsule 3 (y in 228..280, x in 8..232):
    // Only exists when isConn -> "Forget"
    if (x >= 8 && x <= 232 && y >= 228 && y <= 280) {
      if (isConn) {
        AsyncNavRouting::instance().forgetCredentials(wifiTargetSsid.c_str());
        wifiView = WIFI_VIEW_LIST;
        return true;
      }
    }

    // Bottom Navigation Bar: y >= 290
    if (y >= 290) {
      if (x >= 26 && x <= 78) {
        wifiView = WIFI_VIEW_LIST;
        return true;
      }
    }
  } else if (wifiView == WIFI_VIEW_KEYBOARD) {
    if (handleVirtualKeyboardTouch(x, y, wifiInputPass)) return true;

    // Bottom Navigation Bar: y >= 290
    if (y >= 290) {
      if (x >= 26 && x <= 78) {
        // Back / Cancel
        wifiView = WIFI_VIEW_LIST;
        return true;
      }
      if (x >= 164 && x <= 216) {
        // Go Next / Connect!
        AsyncNavRouting::instance().setHotspotCredentials(wifiTargetSsid.c_str(), wifiInputPass.c_str());
        AsyncNavRouting::instance().requestConnectHotspot();
        wifiView = WIFI_VIEW_DETAILS;
        return true;
      }
    }
  }
  return false;
}

static uint32_t bleQuickScanMs = 0;
static uint32_t antQuickScanMs = 0;

static void quickTap(int x, int y) {
  if (confirmLiveOnly && !screenLocked && !shutdownDialog) {
    if (x < 10 || x > 230) return;
    if (y >= 142 && y < 194) { welcomeOpen = true; homePage = HOME_MAIN; }
    else if (y >= 208 && y < 260) { toggleRide(true); welcomeOpen = false; }
    else return;
    confirmLiveOnly = false;
    ++uiRevision;
    return;
  }
  if (screenLocked) {
    return;
  }
  if (s_manualResumePromptOpen) {
    if (y >= 200 && y < 260 && x >= 10 && x <= 230) {
      // RESUME NOW button
      fitEvent(0);
      rideStartMs += (millis() - pauseStart);
      ridePaused = false;
      s_manualResumePromptOpen = false;
      distAnchorLat = distAnchorLon = 0;
      activityMessage = "Activity resumed";
      uiRevision++;
      return;
    }
    if (y >= 260 && y <= 315 && x >= 10 && x <= 230) {
      // KEEP PAUSED button
      s_manualResumePromptOpen = false;
      s_manualPauseAnchorLat = (ride.gpsFixed && gps.location.isValid()) ? (float)gps.location.lat() : 0.0f;
      s_manualPauseAnchorLon = (ride.gpsFixed && gps.location.isValid()) ? (float)gps.location.lng() : 0.0f;
      s_manualPauseStepsAnchor = imu.getStepCount();
      activityMessage = "Activity kept paused";
      uiRevision++;
      return;
    }
    // Tap outside also dismisses and keeps paused
    s_manualResumePromptOpen = false;
    s_manualPauseAnchorLat = (ride.gpsFixed && gps.location.isValid()) ? (float)gps.location.lat() : 0.0f;
    s_manualPauseAnchorLon = (ride.gpsFixed && gps.location.isValid()) ? (float)gps.location.lng() : 0.0f;
    s_manualPauseStepsAnchor = imu.getStepCount();
    uiRevision++;
    return;
  }
  // Tap on Status Bar Battery area (top-right x >= 160, y < 28) opens Battery Settings page
  if (y < 28 && x >= 160) {
    welcomeOpen = true;
    quickOpen = false;
    homePage = HOME_SETTINGS;
    settingsPage = SET_BATTERY;
    uiRevision++;
    return;
  }
  if(y>=280 && !isHomeScreen()){
    if(x>=26 && x<78){if(globalHasBack())globalBack();}
    else if(x>=94 && x<146)globalHome();
    else if(x>=164 && x<216)globalNext();
    return;
  }
  if(shutdownDialog) {
    if(!shutdownPending && y>=142 && y<=206 && x>=14 && x<=226) {
      drawLoadingScreen("Shutting down...", "Saving data", HOME_SETTINGS);
      delay(300);
      enterPowerOff();
      return;
    } else if(!shutdownPending && y>=214 && y<=278 && x>=14 && x<=226) {
      SystemLogs::instance().logShutdown(true);
      if (rideStarted || activityFile) saveActivity();
      persistSystemTime(true);
      ESP.restart();
      return;
    } else if(y >= 286 || (x < 14 || x > 226 || (y > 206 && y < 214))) {
      shutdownDialog = false;
      uiRevision++;
      return;
    }
    return;
  }
  if(gpsWaiting){
    gpsWaiting = false;
    countdownStart = millis();
    countdownGoStart = 0;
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
  }
  if(welcomeOpen && !quickOpen && y>=29) {
    if(isLibrary()){libraryTap(x,y);return;}
    if(homePage==HOME_SETTINGS){tapSettings(x,y);return;}
    if(homePage==HOME_FILES){
      if(fileDetailOpen){
        if(y>=29 && y<60 && x<60){
          fileDetailOpen=false;
          fileDeleteConfirm=false;
          uiRevision++;
          return;
        }
        if(fileDetailIsGpx && y >= 200 && y < 244){
          // Tapped "LOAD INTO MAP"!
          drawLoadingScreen("Loading GPX Route...", "Please wait!", HOME_MAPS);
          readGPX(fileDetailPath);
          if (previewLen > 1) {
            loadAndStitchSelectedRoute();
            return;
          } else {
            drawLoadingScreen("Invalid GPX File!", "Trackpoints < 2", HOME_FILES);
            delay(1200);
            uiRevision++;
            return;
          }
        }
        int delYMin = fileDetailIsGpx ? 244 : 204;
        int delYMax = fileDetailIsGpx ? 288 : 250;
        if(y>=delYMin && y<delYMax){
          if(!fileDeleteConfirm){
            fileDeleteConfirm=true;
            uiRevision++;
            return;
          } else {
            if(x<118){
              fileDeleteConfirm=false;
              uiRevision++;
              return;
            } else if(x>=124){
              SD_MMC.remove(fileDetailPath);
              fileDetailOpen=false;
              fileDeleteConfirm=false;
              loadBrowser();
              uiRevision++;
              return;
            }
          }
        }
        return;
      }
      if(browserPath != "/"){
        // Tapping Row 1 (Folder Header Pill) goes back to root
        if(y >= 38 && y < 92 && x >= 8 && x <= 232){
          int slash = browserPath.lastIndexOf('/');
          browserPath = slash <= 0 ? "/" : browserPath.substring(0, slash);
          browserPage = 0;
          loadBrowser();
          uiRevision++;
          return;
        }
        // File rows (Rows 2, 3, 4 at y=102, 166, 230)
        int row = (y - 102) / 64;
        if(y >= 102 && row >= 0 && row < browserCount && (y - 102) % 64 < 54 && x >= 8 && x <= 232){
          if(browserDirs[row]) openBrowser((browserPath == "/" ? String("") : browserPath) + "/" + browserNames[row]);
          else {
            String bName = browserNames[row]; bName.toLowerCase();
            if (prevActivityPage == HOME_MAPS && bName.endsWith(".gpx")) {
              String fullGpx = (browserPath == "/" ? String("") : browserPath) + "/" + browserNames[row];
              drawLoadingScreen("Loading GPX Route...", "Please wait!", HOME_MAPS);
              readGPX(fullGpx);
              if (previewLen > 1) {
                loadAndStitchSelectedRoute();
                return;
              }
            }
            openFileDetail(row);
          }
          return;
        }
        return;
      } else {
        // Root folder rows (Rows 1, 2, 3, 4 at y=38, 102, 166, 230)
        int row = (y - 38) / 64;
        if(y >= 38 && row >= 0 && row < browserCount && (y - 38) % 64 < 54 && x >= 8 && x <= 232){
          if(browserDirs[row]) openBrowser((browserPath == "/" ? String("") : browserPath) + "/" + browserNames[row]);
          else {
            String bName = browserNames[row]; bName.toLowerCase();
            if (prevActivityPage == HOME_MAPS && bName.endsWith(".gpx")) {
              String fullGpx = (browserPath == "/" ? String("") : browserPath) + "/" + browserNames[row];
              drawLoadingScreen("Loading GPX Route...", "Please wait!", HOME_MAPS);
              readGPX(fullGpx);
              if (previewLen > 1) {
                loadAndStitchSelectedRoute();
                return;
              }
            }
            openFileDetail(row);
          }
          return;
        }
        return;
      }
    }
    if(homePage==HOME_ACTIVITY_SETTINGS){
      tapActivitySettings(x, y);
      return;
    }
    if(homePage==HOME_COMPASS){
      if (altitudeEditor) {
        if (y>=132 && y<182 && x>=0 && x<240) {
          const int steps[] = {-10,-1,1,10};
          altitudeDraft = constrain(altitudeDraft + steps[x/60],-500,9000);
          altitudeError = false;
        } else if (y>=222 && y<272) {
          if (x<120) altitudeEditor=false;
          else if (!rideStarted) altitudeEditor=altitudeError=!calibrateAltitudeTo(altitudeDraft);
        }
        uiRevision++;
        return;
      }
      if (compassCalModalOpen) {
        if (compass.calibrating) {
          if (x >= 8 && x <= 232 && y >= 166 && y <= 218) {
            if (compass.finish()) {
              compassCalModalOpen = false;
              compassCalFailHint = false;
            } else {
              compassCalFailHint = true;
            }
            uiRevision++;
            return;
          }
          if (x >= 8 && x <= 232 && y >= 228 && y <= 280) {
            compass.calibrating = false;
            compassCalModalOpen = false;
            compassCalFailHint = false;
            uiRevision++;
            return;
          }
          return;
        } else {
          if (x >= 8 && x <= 232 && y >= 42 && y <= 94) {
            compass.alignNorth();
            compassCalModalOpen = false;
            compassCalFailHint = false;
            uiRevision++;
            return;
          }
          if (x >= 8 && x <= 232 && y >= 104 && y <= 156) {
            compass.start();
            compassCalFailHint = false;
            uiRevision++;
            return;
          }
          if (x >= 8 && x <= 232 && y >= 166 && y <= 218) {
            compass.clearAlignment();
            compassCalModalOpen = false;
            compassCalFailHint = false;
            uiRevision++;
            return;
          }
          if (x >= 8 && x <= 232 && y >= 228 && y <= 280) {
            compassCalModalOpen = false;
            compassCalFailHint = false;
            uiRevision++;
            return;
          }
          return;
        }
      }
      if (compassSubpage == 1) {
        // Tap within level dial (cx=120, cy=133, r=89) to zero calibration on-device
        int dx = x - 120;
        int dy = y - 133;
        if (dx * dx + dy * dy <= 89 * 89) {
          imu.calibrateLevel();
          uiRevision++;
          return;
        }
      } else if (compassSubpage == 0) {
        // Tap heading readout (X=4..118, Y=220..280) or center hub reticle (r<=40) to open Compass Cal / Align North
        int dx = x - 120;
        int dy = y - 120;
        if ((x >= 4 && x <= 118 && y >= 220 && y <= 280) || (dx * dx + dy * dy <= 40 * 40)) {
          compassCalModalOpen = true;
          compassCalFailHint = false;
          uiRevision++;
          return;
        }
        if (x >= 120 && x <= 236 && y >= 220 && y <= 280) {
          altitudeDraft = altitudeAvailable() ? (int)lroundf(ride.altM) : 0;
          altitudeEditor = true;
          altitudeError = false;
          uiRevision++;
          return;
        }
      }
      return;
    }
    if(homePage==HOME_MAPS){
      if (mapSavedView == 4) {
        if (tapWifiManager(x, y)) uiRevision++;
        return;
      }
      if (mapSavedView == 3) {
        // Retry button (y in 166..218)
        if (x >= 8 && x <= 232 && y >= 166 && y <= 218) {
          mapSavedView = 0;
          mapNavWaitingNet = true;
          AsyncNavRouting::instance().requestRoute((float)mapDestLat, (float)mapDestLon);
          uiRevision++;
          return;
        }
        // Connect Manually button (y in 228..280)
        if (x >= 8 && x <= 232 && y >= 228 && y <= 280) {
          wifiView = WIFI_VIEW_LIST;
          wifiPage = 0;
          wifiListCount = 0;
          mapSavedView = 4;
          AsyncNavRouting::instance().requestScanWifi();
          uiRevision++;
          return;
        }
        return;
      }
      if (mapSavedView == 2) {
        if (mapSavedSelectedIdx >= 0 && mapSavedSelectedIdx < s_savedPlacesCount &&
            x >= 8 && x <= 232 && y >= 224 && y <= 276) {
          const SavedPlaceItem& item = s_savedPlaces[mapSavedSelectedIdx];
          mapDestLat = item.lat;
          mapDestLon = item.lon;
          mapHasDest = true;
          mapViewerLat = item.lat;
          mapViewerLon = item.lon;
          mapAutoFollow = false;
          mapSavedView = 0;
          mapOptionsOpen = false;
          mapNavWaitingNet = true;
          g_mapCache.updatePosition(mapViewerLat, mapViewerLon, 16);
          AsyncNavRouting::instance().requestRoute((float)mapDestLat, (float)mapDestLon);
          uiRevision++;
          return;
        }
        return;
      }
      if (mapSavedView == 1) {
        if (y >= 28 && y < 290 && x >= 8 && x <= 232) {
          int adjY = y - 38 + mapSavedScroll;
          if (adjY >= 0) {
            int row = adjY / 62;
            if (row >= 0 && row < s_savedPlacesCount && (adjY % 62) <= 54) {
              mapSavedSelectedIdx = row;
              mapSavedView = 2;
              uiRevision++;
              return;
            }
          }
        }
        return;
      }
      if (mapSavePlaceKbOpen) {
        if (handleVirtualKeyboardTouch(x, y, mapSavePlaceName)) uiRevision++;
        return;
      }
      if (mapOptionsOpen) {
        // Frame 402335: Map Options Modal Touch Dispatch
        // Capsule 1: Load GPX File (y in 42..94)
        if (x >= 8 && x <= 232 && y >= 42 && y <= 94) {
          mapOptionsOpen = false;
          prevActivityPage = HOME_MAPS;
          if (!SD_MMC.exists("/routes")) {
            SD_MMC.mkdir("/routes");
          }
          openBrowser("/routes");
          return;
        }
        // Capsule 2: Past Routes (y in 104..156)
        if (x >= 8 && x <= 232 && y >= 104 && y <= 156) {
          mapOptionsOpen = false;
          prevActivityPage = HOME_MAPS;
          openLibrary(HOME_ROUTES);
          return;
        }
        // Capsule 3: Saved Places (y in 166..218)
        if (x >= 8 && x <= 232 && y >= 166 && y <= 218) {
          mapOptionsOpen = false;
          loadSavedPlacesList();
          mapSavedScroll = 0;
          mapSavedSelectedIdx = -1;
          mapSavedView = 1;
          uiRevision++;
          return;
        }
        // Capsule 4: Add this Place (y in 228..280)
        if (x >= 8 && x <= 232 && y >= 228 && y <= 280) {
          double placeLat = 0.0, placeLon = 0.0;
          if (mapHasDest && !mapAutoFollow && (mapDestLat != 0.0 || mapDestLon != 0.0)) {
            placeLat = mapDestLat;
            placeLon = mapDestLon;
          } else if (isfinite(mapViewerLat) && isfinite(mapViewerLon) && (mapViewerLat != 0.0 || mapViewerLon != 0.0)) {
            placeLat = mapViewerLat;
            placeLon = mapViewerLon;
          } else if (ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && (ride.lat != 0.0 || ride.lon != 0.0)) {
            placeLat = (fabs(preciseLat) > 0.0001) ? preciseLat : (double)ride.lat;
            placeLon = (fabs(preciseLon) > 0.0001) ? preciseLon : (double)ride.lon;
          } else if (mapHasDest && (mapDestLat != 0.0 || mapDestLon != 0.0)) {
            placeLat = mapDestLat;
            placeLon = mapDestLon;
          }
          if (!isfinite(placeLat) || !isfinite(placeLon) || (placeLat == 0.0 && placeLon == 0.0)) {
            mapSaveToastMsg = "No valid coordinates";
            mapSaveToastErr = true;
            mapSaveToastMs = millis();
            uiRevision++;
            return;
          }
          mapSaveLat = placeLat;
          mapSaveLon = placeLon;
          mapSavePlaceName = "";
          wifiKeyboardShift = false;
          wifiKeyboardSymbols = false;
          mapOptionsOpen = false;
          mapSaveReturnToOptions = true;
          mapSavePlaceKbOpen = true;
          uiRevision++;
          return;
        }
        if (y < 290) {
          mapOptionsOpen = false;
          uiRevision++;
          return;
        }
        return;
      }
      if (mapSelfLocOpen) {
        return;
      }
      // Zoom in [+] (center 215, 53, radius 19)
      if ((x - 215)*(x - 215) + (y - 53)*(y - 53) <= 361) {
        if (mapViewerZoom < 4) { mapViewerZoom++; uiRevision++; }
        return;
      }
      // Zoom out [-] (center 215, 93, radius 19)
      if ((x - 215)*(x - 215) + (y - 93)*(y - 93) <= 361) {
        int minZoom = AsyncNavRouting::instance().isNavigating() ? 2 : 1;
        if (mapViewerZoom > minZoom) { mapViewerZoom--; uiRevision++; }
        return;
      }
      // Compass button (center 215, 133, radius 19)
      if ((x - 215)*(x - 215) + (y - 133)*(y - 133) <= 361) {
        activityMapNorthUp = !activityMapNorthUp;
        saveMapNorthUpPref();
        uiRevision++;
        return;
      }
      // Snap to my location (center 215, 265, radius 19)
      if ((x - 215)*(x - 215) + (y - 265)*(y - 265) <= 361) {
        mapAutoFollow = true;
        if (ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && (ride.lat != 0.0 || ride.lon != 0.0)) {
          mapViewerLat = (fabs(preciseLat) > 0.0001) ? preciseLat : (double)ride.lat;
          mapViewerLon = (fabs(preciseLon) > 0.0001) ? preciseLon : (double)ride.lon;
          g_mapCache.updatePosition(mapViewerLat, mapViewerLon, 4);
        }
        uiRevision++;
        return;
      }
      // Search button (center 25, 265, radius 19)
      if ((x - 25)*(x - 25) + (y - 265)*(y - 265) <= 361) {
        mapSearchField = 0;
        if (mapSearchLat.length() == 0 && ride.gpsFixed && isfinite(ride.lat) && ride.lat != 0.0) {
          mapSearchLat = String(ride.lat, 4);
        }
        if (mapSearchLon.length() == 0 && ride.gpsFixed && isfinite(ride.lon) && ride.lon != 0.0) {
          mapSearchLon = String(ride.lon, 4);
        }
        homePage = HOME_MAP_SEARCH;
        uiRevision++;
        return;
      }
      // Bottom Action Button (between Search and Snap): x in 45..195, y in 244..286
      if (x >= 45 && x <= 195 && y >= 244 && y <= 286) {
        if (AsyncNavRouting::instance().getNetworkState() == NET_FAILED && millis() < AsyncNavRouting::instance().getErrorExpiryMs()) {
          AsyncNavRouting::instance().clearError();
          uiRevision++;
          return;
        }
        if (AsyncNavRouting::instance().isFetchingRoute()) {
          return;
        } else if (AsyncNavRouting::instance().isNavigating()) {
          AsyncNavRouting::instance().stopNavigation();
          uiRevision++;
          return;
        } else if (routeLen > 1) {
          mapAutoFollow = true;
          AsyncNavRouting::instance().startNavigation();
          mapViewerZoom = 3;
          uiRevision++;
          return;
        } else if (mapHasDest) {
          mapAutoFollow = true;
          mapNavWaitingNet = true;
          AsyncNavRouting::instance().requestRoute((float)mapDestLat, (float)mapDestLon);
          uiRevision++;
          return;
        }
      }
      // Top-Left Pill: "Drop Pin" (when panned) OR Red Distance Pill (when destination dropped)
      bool hasGps = (ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && (ride.lat != 0.0 || ride.lon != 0.0));
      bool hasCenter = (isfinite(mapViewerLat) && isfinite(mapViewerLon) && (mapViewerLat != 0.0 || mapViewerLon != 0.0));
      bool mapPannedAway = hasCenter && (!hasGps || fabs(mapViewerLat - ride.lat) > 0.0001 || fabs(mapViewerLon - ride.lon) > 0.0001);

      if (mapHasDest && (mapDestLat != 0.0 || mapDestLon != 0.0) &&
          ((x - 129)*(x - 129) + (y - 53)*(y - 53) <= 441)) {
        mapSaveLat = mapDestLat;
        mapSaveLon = mapDestLon;
        mapSavePlaceName = "";
        wifiKeyboardShift = false;
        wifiKeyboardSymbols = false;
        mapOptionsOpen = false;
        mapSaveReturnToOptions = false;
        mapSavePlaceKbOpen = true;
        uiRevision++;
        return;
      }

      if (x >= 6 && x <= 108 && y >= 32 && y <= 72) {
        if (AsyncNavRouting::instance().isNavigating()) {
          return;
        } else if (mapHasDest) {
          // Tap red distance pill -> Open dropped pin coordinate details!
          mapDetailsTarget = 1;
          mapSelfLocOpen = true;
          uiRevision++;
          return;
        } else if (mapPannedAway) {
          // Tap "Drop Pin" pill -> Drop red pin at center of viewport!
          mapDestLat = mapViewerLat;
          mapDestLon = mapViewerLon;
          mapHasDest = true;
          uiRevision++;
          return;
        }
      }

      // Tapping Self-Location Puck opens Screen 5 (Self-Location Details View)
      if (hasGps && hasCenter) {
        float scale = (mapViewerZoom == 1) ? 0.15f : (mapViewerZoom == 2) ? 0.27f : (mapViewerZoom == 3) ? 0.48f : 0.85f;
        float rotHeading = activityMapNorthUp ? 0.0f : s_fusedHeading;
        float rad = radians(rotHeading);
        float cosA = cosf(rad);
        float sinA = sinf(rad);
        double latRad = mapViewerLat * (PI / 180.0);
        double dUserLatM = (ride.lat - mapViewerLat) * 111320.0;
        double dUserLonM = (ride.lon - mapViewerLon) * (111320.0 * cos(latRad));
        float unrotUserX = (float)(dUserLonM * scale);
        float unrotUserY = -(float)(dUserLatM * scale);
        int userScreenX = 120 + (int)lroundf(unrotUserX * cosA + unrotUserY * sinA);
        int userScreenY = 158 + (int)lroundf(-unrotUserX * sinA + unrotUserY * cosA);

        if ((x - userScreenX)*(x - userScreenX) + (y - userScreenY)*(y - userScreenY) <= 484) { // radius 22
          mapDetailsTarget = 0;
          mapSelfLocOpen = true;
          uiRevision++;
          return;
        }
      }
      return;
    }
    if(homePage==HOME_MAP_SEARCH){
      // Top card Snap button (center 202, 64, radius 19)
      if ((x - 202)*(x - 202) + (y - 64)*(y - 64) <= 361) {
        if (mapSearchField == 0) {
          if (ride.gpsFixed && isfinite(ride.lat) && ride.lat != 0.0) mapSearchLat = String(ride.lat, 4);
        } else {
          if (ride.gpsFixed && isfinite(ride.lon) && ride.lon != 0.0) mapSearchLon = String(ride.lon, 4);
        }
        uiRevision++;
        return;
      }

      String& target = (mapSearchField == 0) ? mapSearchLat : mapSearchLon;

      // Keypad Row 1 (y=101..156): 1, 2, 3, 4
      if (y >= 101 && y <= 156 && x >= 8 && x <= 232) {
        int col = constrain((x - 8) / 56, 0, 3);
        const char* r1Keys[4] = {"1", "2", "3", "4"};
        if (target.length() < 10) target += r1Keys[col];
        uiRevision++;
        return;
      }

      // Keypad Row 2 (y=163..218): 5, 6, 7, 8
      if (y >= 163 && y <= 218 && x >= 8 && x <= 232) {
        int col = constrain((x - 8) / 56, 0, 3);
        const char* r2Keys[4] = {"5", "6", "7", "8"};
        if (target.length() < 10) target += r2Keys[col];
        uiRevision++;
        return;
      }

      // Keypad Row 3 (y=225..280): 9, 0, ., and BKSP
      if (y >= 225 && y <= 280 && x >= 8 && x <= 232) {
        int col = constrain((x - 8) / 56, 0, 3);
        if (col == 3 || ((x - 200)*(x - 200) + (y - 252)*(y - 252) <= 576)) {
          if (target.length() > 0) target.remove(target.length() - 1);
          uiRevision++;
          return;
        } else if (col == 0) {
          if (target.length() < 10) target += "9";
          uiRevision++;
          return;
        } else if (col == 1) {
          if (target.length() < 10) target += "0";
          uiRevision++;
          return;
        } else if (col == 2) {
          if (target.indexOf('.') < 0 && target.length() < 10) target += ".";
          uiRevision++;
          return;
        }
      }
      return;
    }
    if (homePage == HOME_SENSORS) {
      if (y < 28 || y >= 290) return;
      if (sensorsGuideSubpage >= 1 && sensorsGuideSubpage <= 4) {
        int catIdx = sensorsGuideSubpage - 1;
        uint8_t curProto = PROTO_NONE;
        if (bleMutex) {
          xSemaphoreTake(bleMutex, portMAX_DELAY);
          curProto = sensCatBind[catIdx].proto;
          xSemaphoreGive(bleMutex);
        }
        if (curProto != PROTO_NONE && addProtocolCat != sensorsGuideSubpage) {
          if (sensorsDetailPage == 1 && x >= 166 && x <= 232 && y >= 34 && y <= 92) {
            addProtocolCat = sensorsGuideSubpage;
            setSensorCategoryPref(sensorsGuideSubpage, getBoundSensorUiDetails(catIdx).isBle ? PROTO_ANT : PROTO_BLE);
            sensorsDetailPage = 0;
            sensorsScroll = 0;
            sensorsStartAutoScan(sensorsGuideSubpage);
            uiRevision++;
            return;
          }
          // Bound view Page 1 top capsule returns to Page 0; Page 0 uses bottom nav (< back to grid, > details/disconnect)
          if (sensorsDetailPage == 1 && x >= 8 && x <= 232 && y >= 34 && y <= 92) {
            sensorSliderOffset = 0;
            sensorSliderDragging = false;
            sensorsDetailPage = 0;
            uiRevision++;
            return;
          }
          return;
        }
        // Unbound discovery view: tap right pill to toggle ANT+/BLE preference, left header to return, or device pill to pair
        if (x >= 144 && x <= 232 && y >= 32 && y <= 78) {
          uint8_t curPref = getSensorCategoryPref(sensorsGuideSubpage);
          setSensorCategoryPref(sensorsGuideSubpage, (curPref == PROTO_ANT) ? PROTO_BLE : PROTO_ANT);
          sensorsScroll = 0;
          return;
        }
        if (x >= 8 && x < 144 && y >= 32 && y <= 78) {
          sensorsStopAutoScan();
          sensorsGuideSubpage = 0;
          sensorsScroll = 0;
          uiRevision++;
          return;
        }
        if (!bleIsWaiting() && y >= 80 && y <= 288) {
          UnifiedSensorRow rows[16];
          int rowCount = collectUnifiedPeers(sensorsGuideSubpage, rows, 16);
          for (int i = 0; i < rowCount; i++) {
            int ry = 84 - sensorsScroll + i * 62;
            if (ry + 54 <= 80 || ry >= 288) continue;
            if (x >= 8 && x <= 232 && y >= max(80, ry) && y <= min(288, ry + 54)) {
              sensPairingName = String(rows[i].name);
              if (rows[i].proto == PROTO_BLE) {
                bleRequest(2, rows[i].bleIdx, sensorsGuideSubpage);
              } else if (rows[i].proto == PROTO_ANT) {
                bindAntCategory(sensorsGuideSubpage, rows[i].antDevNum, rows[i].antDevType, rows[i].antTransType);
              }
              uiRevision++;
              return;
            }
          }
        }
        return;
      }
      // 2x2 Category Selector Cards
      int picked = 0;
      if (y >= 36 && y < 128) {
        if (x >= 8 && x < 116) picked = 1;
        else if (x >= 124 && x <= 232) picked = 2;
      } else if (y >= 136 && y < 228) {
        if (x >= 8 && x < 116) picked = 3;
        else if (x >= 124 && x <= 232) picked = 4;
      }
      if (picked > 0) {
        sensorsGuideSubpage = picked;
        sensorsDetailPage = 0;
        sensorsScroll = 0;
        if (sensCatBind[picked - 1].proto == PROTO_NONE) sensorsStartAutoScan(picked);
        else if (sensCatBind[picked - 1].proto == PROTO_BLE) bleFastReconnectRequested = true;
        uiRevision++;
      }
      return;
    }
    if (homePage == HOME_WEATHER) {
      if (y < 28 || y >= 280) return;
      if (weatherSubpage == 0) {
        if (WiFi.status() == WL_CONNECTED) {
          if (ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && (ride.lat != 0.0f || ride.lon != 0.0f)) {
            WeatherService::instance().fetchWeather((float)ride.lat, (float)ride.lon, true);
          } else if (WeatherService::instance().getData().valid) {
            // Re-fetch using already cached real GPS coordinates if available? No fake fallback coords.
          }
        } else if (!WeatherService::instance().getData().valid) {
          quickOpen = true;
          quickDetail = 1; // Wi-Fi settings
        }
        uiRevision++;
      }
      return;
    }
    if (homePage == HOME_GPS_ASSIST) {
      if (y < 28 || y >= 290) return;
      if (assistView == ASSIST_VIEW_KEYBOARD) {
        if (handleVirtualKeyboardTouch(x, y, assistEditBuf)) uiRevision++;
        return;
      }
      if (assistView == ASSIST_VIEW_GUIDE) {
        return;
      }
      // "See How To" pill button (x=136..232, y=32..62)
      if (x >= 134 && x <= 234 && y >= 30 && y <= 62) {
        assistView = ASSIST_VIEW_GUIDE;
        assistGuideScroll = 0;
        uiRevision++;
        return;
      }
      // Scrollable form rows (y >= 122..289)
      if (y >= 122 && x >= 8 && x <= 232) {
        for (int i = 0; i < 7; i++) {
          int ry = 126 + i * 62 - assistScroll;
          if (y >= ry && y <= ry + 54) {
            AssistNowService& svc = AssistNowService::instance();
            if (i == 0) {
              assistFieldIndex = 0;
              assistEditBuf = svc.getZtpToken();
              assistView = ASSIST_VIEW_KEYBOARD;
            } else if (i == 1) {
              assistFieldIndex = 1;
              assistEditBuf = svc.getChipcode();
              assistView = ASSIST_VIEW_KEYBOARD;
            } else if (i == 2) {
              svc.cycleOrbitDays();
            } else if (i == 3) {
              svc.setAutoSync(!svc.getAutoSync());
            } else if (i == 4) {
              return; // Monthly quota info row (display only)
            } else if (i == 5) {
              if (!svc.isConfigured()) {
                assistFieldIndex = 0;
                assistEditBuf = svc.getZtpToken();
                assistView = ASSIST_VIEW_KEYBOARD;
              } else if (WiFi.status() == WL_CONNECTED) {
                svc.requestDownload(true);
              } else {
                quickOpen = true;
                quickDetail = 1; // Open Wi-Fi settings so user can connect hotspot
              }
            } else if (i == 6) {
              svc.clearCredentials();
            }
            uiRevision++;
            return;
          }
        }
      }
      return;
    }
    if (homePage == HOME_STRAVSYNC) {
      if (y < 28 || y >= 290) return;
      handleStravSyncTap(x, y);
      return;
    }
    if (homePage == HOME_HEARTRATE) {
      if (y < 28 || y >= 290) return;
      tapHeartRateApp(x, y);
      return;
    }
    if (homePage == HOME_STITCHER) {
      if (y < 28 || y >= 290) return;
      tapStitcherApp(x, y);
      return;
    }
    if(homePage==HOME_APPS){
      if(y < 26 || y >= 290) return;
      int hitApp = -1;
      if (appsLayoutMode == 2) {
        for (int i = 0; i < 13; i++) {
          int cx = kHoneyPos[i][0];
          int cy = kHoneyPos[i][1] - appsScroll;
          int dx = x - cx;
          int dy = y - cy;
          if (dx * dx + dy * dy <= 30 * 30) {
            hitApp = i;
            break;
          }
        }
      } else if (appsListView) {
        const int rowH = 56;
        const int rowPitch = 64;
        for (int i = 0; i < 13; i++) {
          int cardY = 34 + i * rowPitch - appsScroll;
          if (x >= 10 && x <= 235 && y >= cardY && y <= cardY + rowH) {
            hitApp = i;
            break;
          }
        }
      } else {
        for(int i = 0; i < 13; i++){
          int col = i % 3;
          int row = i / 3;
          int cx = (col == 0) ? 44 : ((col == 1) ? 120 : 196);
          int cy = 62 + row * 96 - appsScroll;
          int dx = x - cx;
          int dy = y - cy;
          bool inCircle = (dx * dx + dy * dy <= 32 * 32);
          bool inLabel = (abs(dx) <= 38 && (y >= cy + 20 && y <= cy + 62));
          if (inCircle || inLabel) {
            hitApp = i;
            break;
          }
        }
      }
      if (hitApp >= 0) {
        if(hitApp == 0){ // Maps
          mapAutoFollow = true;
          if(ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && ride.lat != 0.0){
            mapViewerLat = (fabs(preciseLat) > 0.0001) ? preciseLat : (double)ride.lat;
            mapViewerLon = (fabs(preciseLon) > 0.0001) ? preciseLon : (double)ride.lon;
          }
          homePage = HOME_MAPS;
          drawLoadingScreen("Loading Maps...", "Please wait!", HOME_MAPS);
          g_mapCache.updatePosition(mapViewerLat, mapViewerLon, 9);
          uiRevision++;
        }
        else if(hitApp == 1){ // Sensors
          homePage = HOME_SENSORS;
          drawLoadingScreen("Loading Sensors...", "Please wait!", HOME_SENSORS);
          sensorsScroll = 0;
          sensorsGuideSubpage = 0;
          sensorsStopAutoScan();
          uiRevision++;
        }
        else if(hitApp == 2){ // Compass
          homePage = HOME_COMPASS;
          compassSubpage = 0;
          compassCalModalOpen = false;
          compassCalFailHint = false;
          drawLoadingScreen("Loading Compass...", "Please wait!", HOME_COMPASS);
          uiRevision++;
        }
        else if(hitApp == 3){ // Weather
          homePage = HOME_WEATHER;
          weatherSubpage = 0;
          weatherScroll = 0;
          if (!WeatherService::instance().getData().valid) {
            WeatherService::instance().loadFromSdCache();
          }
          bool hasGpsLoc = ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && (ride.lat != 0.0 || ride.lon != 0.0);
          if (WiFi.status() == WL_CONNECTED && (!WeatherService::instance().getData().valid ||
              WeatherService::instance().isDataStale(hasGpsLoc ? (float)ride.lat : 0.0f, hasGpsLoc ? (float)ride.lon : 0.0f))) {
            if (hasGpsLoc) {
              WeatherService::instance().fetchWeather((float)ride.lat, (float)ride.lon);
            } else if (WeatherService::instance().hasSavedCoords()) {
              WeatherService::instance().fetchWeather(WeatherService::instance().savedLat(), WeatherService::instance().savedLon());
            }
          }
          uiRevision++;
        }
        else if(hitApp == 4){ // My Activities
          openLibrary(HOME_ACTIVITY);
        }
        else if(hitApp == 5){ // Past Routes
          openLibrary(HOME_ROUTES);
        }
        else if(hitApp == 6){ // Settings
          homePage = HOME_SETTINGS;
          drawLoadingScreen("Loading Settings...", "Please wait!", HOME_SETTINGS);
          settingsPage = SET_MAIN;
          settingsScroll = 0;
          uiRevision++;
        }
        else if(hitApp == 7){ // Activity Settings
          homePage = HOME_ACTIVITY_SETTINGS;
          activitySettingsScroll = 0;
          drawLoadingScreen("Loading Settings...", "Please wait!", HOME_ACTIVITY_SETTINGS);
          uiRevision++;
        }
        else if(hitApp == 8){ // My Files
          openBrowser("/");
        }
        else if(hitApp == 9){ // GPS Assist
          homePage = HOME_GPS_ASSIST;
          assistView = ASSIST_VIEW_FORM;
          assistScroll = 0;
          assistGuideScroll = 0;
          drawLoadingScreen("GPS Assist...", "Please wait!", HOME_GPS_ASSIST);
          uiRevision++;
        }
        else if(hitApp == 10){ // StravaSync
          homePage = HOME_STRAVSYNC;
          archiveShareMode = 0;
          drawLoadingScreen("StravaSync...", "Please wait!", HOME_STRAVSYNC);
          uiRevision++;
        }
        else if(hitApp == 11){ // HeartRate
          homePage = HOME_HEARTRATE;
          drawLoadingScreen("HeartRate...", "Please wait!", HOME_HEARTRATE);
          uiRevision++;
        }
        else if(hitApp == 12){ // Stitcher
          homePage = HOME_STITCHER;
          stitchPage = STITCH_PAGE_SELECT;
          drawLoadingScreen("Loading Stitcher...", "Please wait!", HOME_STITCHER);
          stitchLoadActivities();
          uiRevision++;
        }
        return;
      }
    }
    if (y >= 30 && y < 124 && x >= 8 && x < 232) {
      homePage = HOME_SENSORS;
      drawLoadingScreen("Loading Sensors...", "Please wait!", HOME_SENSORS);
      sensorsScroll = 0;
      sensorsGuideSubpage = 0;
      sensorsStopAutoScan();
      uiRevision++;
      return;
    }
    if (y >= 124 && y < 184) {
      if (x < 120) {
        openGpsInspector();
      } else {
        if (rideStarted) {
          activityMessage = "Save activity before switching mode";
        } else {
          cycleSportMode();
          saveActivityConfig();
          if (sportMode == SPORT_WALK) activityMessage = "Walking mode";
          else if (sportMode == SPORT_RUN) activityMessage = "Running mode";
          else activityMessage = "Cycling mode";
        }
        uiRevision++;
      }
      return;
    }
    if (y >= 250 && y < 320) {
      if (x < 120) {
        homePage = HOME_COMPASS;
        compassSubpage = 0;
        compassCalModalOpen = false;
        compassCalFailHint = false;
        drawLoadingScreen("Loading Compass...", "Please wait!", HOME_COMPASS);
        uiRevision++;
      } else {
        homePage = HOME_APPS;
        appsScroll = 0;
        uiRevision++;
      }
      return;
    }
    return;
  }
  if (y < 29) {
    quickOpen = !quickOpen;
    quickDetail = 0;
    uiRevision++;
    return;
  }
  if (!quickOpen) {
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
        autoResumeMovementStartMs = 0;
        autoPauseAnchorLat = autoPauseAnchorLon = 0.0f;
        distAnchorLat = distAnchorLon = 0.0f;
        fitEvent(0);
        uiRevision++;
        return;
      }
      return;
    }
    if (currentScreen == SCR_CONTROLS) {
      if (activityShortDiscardConfirm) {
        // Button 1: Save anyways (y = 166..220)
        if (y >= 160 && y <= 224 && x >= 8 && x <= 232) {
          activityShortDiscardConfirm = false;
          activityEndConfirm = false;
          bool saved = saveActivity();
          if (saved && StravaSyncService::instance().getAutoSync() && StravaSyncService::instance().hasAuthConfig() && activityPath.endsWith(".fit")) {
            pendingFitSync = activityPath;
            syncRequestedMs = millis();
          }
          ridePaused = false;
          welcomeOpen = true;
          homePage = HOME_MAIN;
          currentScreen = SCR_DASH;
          uiRevision++;
          return;
        }
        // Button 2: Dont Save (y = 230..284)
        if (y >= 226 && y <= 288 && x >= 8 && x <= 232) {
          activityShortDiscardConfirm = false;
          activityEndConfirm = false;
          discardActivity();
          ridePaused = false;
          welcomeOpen = true;
          homePage = HOME_MAIN;
          currentScreen = SCR_DASH;
          uiRevision++;
          return;
        }
        // Tapping outside cancels confirmation safely back to controls
        activityShortDiscardConfirm = false;
        activityEndConfirm = false;
        uiRevision++;
        return;
      }
      if (activityEndConfirm) {
        // Big Capsule Button 1: Save & Finish (y = 166..220)
        if (y >= 160 && y <= 224 && x >= 8 && x <= 232) {
          if (ride.distanceKm < 0.200f) {
            activityShortDiscardConfirm = true;
            uiRevision++;
            return;
          }
          activityEndConfirm = false;
          bool saved = saveActivity();
          if (saved && StravaSyncService::instance().getAutoSync() && StravaSyncService::instance().hasAuthConfig() && activityPath.endsWith(".fit")) {
            pendingFitSync = activityPath;
            syncRequestedMs = millis();
          }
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
          activityShortDiscardConfirm = false;
          uiRevision++;
          return;
        }
        // Tapping anywhere else also cancels confirmation safely
        activityEndConfirm = false;
        activityShortDiscardConfirm = false;
        uiRevision++;
        return;
      }

      // Row 2: Auto Pause Activity toggle (y = 102..156)
      if (y >= 102 && y < 156 && x >= 8 && x < 232) {
        if (x >= 120) {
      enduranceMode = !enduranceMode;
      Preferences pref;
      if (pref.begin("cyclo", false)) { pref.putBool("endurance", enduranceMode); pref.end(); }
      ++uiRevision;
      return;
    }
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
          nearZeroSpeedStartMs = 0;
          autoResumeMovementStartMs = 0;
          autoPauseAnchorLat = autoPauseAnchorLon = 0.0f;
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
      return;
    }
    if (currentScreen == SCR_MAP) {
      // Tap on Top-Right Compass Coin (cx = 202, cy = 54) to toggle North-Up vs Course-Up
      if (x >= 180 && x <= 226 && y >= 34 && y <= 76) {
        activityMapNorthUp = !activityMapNorthUp;
        saveMapNorthUpPref();
        uiRevision++;
        return;
      }
      if (y > 240) {
        mapZoom = constrain((int)mapZoom + (x >= 120 ? 1 : -1), 1, 5);
        uiRevision++;
        return;
      }
      return;
    }
    return;
  }
  if (quickDetail == 1) {
    if (tapWifiManager(x, y)) {
      uiRevision++;
      return;
    }
    if (y < 32) {
      quickDetail = 0;
      uiRevision++;
      return;
    }
    uiRevision++;
    return;
  }
  if (quickDetail) {
    quickDetail = 0;
    uiRevision++;
    return;
  }
  y+=quickScroll;
  if(y>=30 && y<78 && x>=8 && x<232){
    quickOpen=false;
    quickDetail=0;
    welcomeOpen=true;
    homePage=HOME_SENSORS;
    sensorsScroll=0;
    sensorsGuideSubpage=0;
    sensorsStopAutoScan();
    uiRevision++;
    return;
  }
  if(y>=86 && y<140 && x>=8 && x<232){setBrightnessFromTouch(x);saveBrightnessIfNeeded(true);return;}
  // Hit-test the capsule pill rectangles; gutters do not activate neighbours.
  int col = (x>=124 && x<232) ? 1 : ((x>=8 && x<116) ? 0 : -1);
  int row = (y>=148 && y<202) ? 0 :
            ((y>=212 && y<266) ? 1 :
            ((y>=276 && y<330) ? 2 :
            ((y>=340 && y<394) ? 3 : -1)));
  if(col<0 || row<0)return;
  int tile=row*2+col;
  if (tile == 4) {
    setDarkTheme(!darkTheme);
  } else if (tile == 1) {
    setBleSystemEnabled(!bleEnabled);
  } else if (tile == 2) {
    openGpsInspector();
  } else if (tile == 3) {
    setAntSystemEnabled(!antEnabled);
  } else if (tile == 5) {
    quickDetail = 5;
  } else if (tile == 6) {
    quickOpen = false;
    quickDetail = 0;
    screenLocked = true;
    lockScreenMode = LOCK_HERO;
    pinInput = "";
    pinError = false;
    uiRevision++;
    return;
  } else if (tile == 7) {
    quickOpen = false;
    quickDetail = 0;
    shutdownDialog = true;
    shutdownPending = false;
    uiRevision++;
    return;
  } else if (tile == 0) {
    quickDetail = 1;
    wifiView = WIFI_VIEW_LIST;
    wifiPage = 0;
    if (AsyncNavRouting::instance().getScannedCount() == 0) {
      AsyncNavRouting::instance().requestScanWifi();
    }
  } else {
    quickDetail = tile + 1;
  }
  uiRevision++;
}

// ─── 60 FPS Kinetic Scrolling Engine ───────────────────────────────────────
static float scrollVelocity = 0.0f;
static bool touchScrolling = false;
static int lastTouchY = 0;
static uint32_t lastTouchYMs = 0;

bool isScrollingActive() {
  if (welcomeOpen && !quickOpen && (homePage == HOME_MAPS || homePage == HOME_COMPASS)) return true;
  return (fabsf(scrollVelocity) > 0.2f) || touchScrolling;
}

static void serviceKineticScroll() {
  static uint32_t lastKineticMs = 0;
  uint32_t now = millis();
  if (now - lastKineticMs < 16) return; // Locked 60 FPS tick
  lastKineticMs = now;

  if (fabsf(scrollVelocity) > 0.25f && !touchScrolling) {
    if (quickOpen && !quickDetail) {
      int next = constrain((int)roundf(quickScroll + scrollVelocity), 0, 120);
      if (next == quickScroll || next == 0 || next == 120) scrollVelocity = 0.0f;
      quickScroll = next;
    } else if (isLibrary() && librarySelection.length() && !archiveShareOpen) {
      int maxS = (homePage == HOME_ROUTES) ? 128 : getArchiveMaxScroll();
      int next = constrain((int)roundf(archiveScroll + scrollVelocity), 0, maxS);
      if (next == archiveScroll || next == 0 || next == maxS) scrollVelocity = 0.0f;
      archiveScroll = next;
    } else if (welcomeOpen && !quickOpen && homePage == HOME_ACTIVITY_SETTINGS) {
      int next = constrain((int)roundf(activitySettingsScroll + scrollVelocity), 0, ACT_SET_MAX_SCROLL);
      if (next == activitySettingsScroll || next == 0 || next == ACT_SET_MAX_SCROLL) scrollVelocity = 0.0f;
      activitySettingsScroll = next;
    } else if (welcomeOpen && !quickOpen && homePage == HOME_MAPS && mapSavedView == 1) {
      int maxS = maxSavedPlacesScroll();
      int next = constrain((int)roundf(mapSavedScroll + scrollVelocity), 0, maxS);
      if (next == mapSavedScroll || next == 0 || next == maxS) scrollVelocity = 0.0f;
      mapSavedScroll = next;
    } else if (welcomeOpen && !quickOpen && homePage == HOME_APPS) {
      int maxS = getAppsMaxScroll();
      int next = constrain((int)roundf(appsScroll + scrollVelocity), 0, maxS);
      if (next == appsScroll || next == 0 || next == maxS) scrollVelocity = 0.0f;
      appsScroll = next;
    } else if (welcomeOpen && !quickOpen && homePage == HOME_WEATHER) {
      scrollVelocity = 0.0f;
    } else if (welcomeOpen && !quickOpen && homePage == HOME_STRAVSYNC && archiveShareMode == 5) {
      int next = constrain((int)roundf(stravaFilesScroll + scrollVelocity), 0, stravaFilesMaxScroll);
      if (next == stravaFilesScroll || next == 0 || next == stravaFilesMaxScroll) scrollVelocity = 0.0f;
      stravaFilesScroll = next;
    } else if (welcomeOpen && !quickOpen && homePage == HOME_STITCHER &&
               (stitchPage == STITCH_PAGE_SELECT || stitchPage == STITCH_PAGE_METRICS)) {
      int &sc = (stitchPage == STITCH_PAGE_SELECT) ? stitchListScroll : stitchMetricsScroll;
      int maxS = stitchCurrentMaxScroll();
      int next = constrain((int)roundf(sc + scrollVelocity), 0, maxS);
      if (next == sc || next == 0 || next == maxS) scrollVelocity = 0.0f;
      sc = next;
    } else if (welcomeOpen && !quickOpen && homePage == HOME_GPS_ASSIST && assistView != ASSIST_VIEW_KEYBOARD) {
      int maxS = (assistView == ASSIST_VIEW_GUIDE) ? ASSIST_GUIDE_MAX_SCROLL : ASSIST_FORM_MAX_SCROLL;
      int &sc = (assistView == ASSIST_VIEW_GUIDE) ? assistGuideScroll : assistScroll;
      int next = constrain((int)roundf(sc + scrollVelocity), 0, maxS);
      if (next == sc || next == 0 || next == maxS) scrollVelocity = 0.0f;
      sc = next;
    } else if (welcomeOpen && !quickOpen && homePage == HOME_SENSORS && sensorsGuideSubpage > 0) {
      int maxS = sensorsDiscoveryMaxScroll();
      int next = constrain((int)roundf(sensorsScroll + scrollVelocity), 0, maxS);
      if (next == sensorsScroll || next == 0 || next == maxS) scrollVelocity = 0.0f;
      sensorsScroll = next;
    } else if (welcomeOpen && !quickOpen && homePage == HOME_SETTINGS && (settingsPage == SET_MAIN || settingsPage == SET_FONT || settingsPage == SET_LOCK_METRIC || (settingsPage == SET_LOGS && logsTab == 0))) {
      int maxS = settingsPage == SET_LOGS ? logsMaxScroll() : (settingsPage == SET_LOCK_METRIC) ? max(0, NUM_LOCK_METRICS * 64 - 236) : ((settingsPage == SET_FONT) ? 140 : 394);
      int next = constrain((int)roundf(settingsScroll + scrollVelocity), 0, maxS);
      if (next == settingsScroll || next == 0 || next == maxS) scrollVelocity = 0.0f;
      settingsScroll = next;
    } else if (gpsWaiting || gpsRadarInspector) {
      int next = constrain((int)roundf(gpsScroll + scrollVelocity), 0, 128);
      if (next == gpsScroll || next == 0 || next == 128) scrollVelocity = 0.0f;
      gpsScroll = next;
    } else {
      scrollVelocity = 0.0f;
    }
    scrollVelocity *= 0.92f; // Smooth physical glide per 16ms frame
    if (fabsf(scrollVelocity) <= 0.25f) scrollVelocity = 0.0f;
    uiRevision++;
  }
}

static void pollQuickTouch() {
  static uint32_t poll = 0, lastContact = 0;
  static bool held = false;
  static int candidateX=-1,candidateY=-1;
  static uint32_t candidateMs=0;
  static bool rootGesture=false, sliderGesture=false, moved=false;
  static int startX=0,startY=0,startScroll=0,endX=0,endY=0;
  auto release = [&]() {
    if (viewerDragging) {
      viewerDragging = false;
      uiRevision++; // Restore full detail and resume tile loading even without GPS changes.
    }
    if (screenLocked) {
      if (rootGesture && lockScreenMode == LOCK_HERO) {
        // Swipe up: moved upward by >= 25 px
        if (startY - endY >= 25) {
          if (screenLockEnabled) {
            lockScreenMode = LOCK_KEYPAD;
            pinInput = "";
            pinError = false;
          } else {
            screenLocked = false;
          }
          uiRevision++;
        }
        // Tap on circular lock button (cx = 120, cy = 246, radius = 36)
        else {
          int dx = endX - 120, dy = endY - 246;
          if (dx * dx + dy * dy <= 36 * 36) {
            if (screenLockEnabled) {
              lockScreenMode = LOCK_KEYPAD;
              pinInput = "";
              pinError = false;
            } else {
              screenLocked = false;
            }
            uiRevision++;
          }
        }
      }
      rootGesture = false; sliderGesture = false; mapPanGesture = false; held = false; candidateX = -1;
      return;
    }
    if (homeSliderDragging) {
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
    if (sensorSliderDragging) {
      if (sensorSliderOffset >= 100 && sensorsGuideSubpage >= 1 && sensorsGuideSubpage <= 4) {
        unpairSensorCategory(sensorsGuideSubpage);
        sensorsDetailPage = 0;
        sensorsScroll = 0;
      }
      sensorSliderOffset = 0;
      sensorSliderDragging = false;
      uiRevision++;
      rootGesture = false; sliderGesture = false; mapPanGesture = false; held = false; candidateX = -1;
      return;
    }
    if (controlSliderDragging) {
      if (controlSliderOffset <= -85) {
        activityEndConfirm = true;
        activityShortDiscardConfirm = false;
      }
      controlSliderOffset = 0;
      controlSliderDragging = false;
      uiRevision++;
      rootGesture = false; sliderGesture = false; mapPanGesture = false; held = false; candidateX = -1;
      return;
    }
    if(rootGesture && !sliderGesture) {
      if (welcomeOpen && !quickOpen && homePage == HOME_MAIN) {
        int dx = endX - startX;
        int dy = endY - startY;
        if (!moved || (abs(dx) < 20 && abs(dy) < 20)) {
          quickTap(startX, startY);
        }
      } else if (welcomeOpen && !quickOpen && homePage == HOME_WEATHER) {
        int dx = endX - startX;
        if (dx < -30 && weatherSubpage == 0) {
          weatherSubpage = 1;
          uiRevision++;
        } else if (dx > 30 && weatherSubpage == 1) {
          weatherSubpage = 0;
          uiRevision++;
        } else if (!moved) {
          quickTap(endX, endY);
        }
      } else if (!moved) {
        quickTap(endX, endY);
      }
    }
    touchScrolling = false;
    if (moved && !sliderGesture && !mapPanGesture) {
      if (fabsf(scrollVelocity) >= 0.8f) {
        scrollVelocity = constrain(scrollVelocity, -28.0f, 28.0f);
      } else {
        scrollVelocity = 0.0f;
      }
    } else {
      scrollVelocity = 0.0f;
    }
    rootGesture=false;sliderGesture=false;mapPanGesture=false;held=false;candidateX=-1;
  };
  if (millis() - poll < 8) return;
  poll = millis();

  // Auto Screen Timeout: turns display off from LockScreen or any other screen when NO live activity is active
  if (screenTimeoutSec > 0 && !rideStarted && !screenBlanked) {
    if (lastTouchActivityMs == 0) lastTouchActivityMs = millis();
    if (millis() - lastTouchActivityMs >= (uint32_t)screenTimeoutSec * 1000UL) {
      screenBlanked = true;
      s_screenBlankStartMs = millis();
      resetSleepTapState();
      analogWrite(5, 0); // Turn off LCD backlight completely
      if (screenLockEnabled && !screenLocked) {
        quickOpen = false;
        quickDetail = 0;
        screenLocked = true;
        lockScreenMode = LOCK_HERO;
        pinInput = "";
        pinError = false;
      }
      uiRevision++;
      Serial.printf("[SLEEP] screen blanked after %ds (locked=%d)\n", screenTimeoutSec, (int)screenLocked);
      return;
    }
  }

  // Wake on genuine 1-Tap or 2-Tap (checksummed CST3530 contact or sustained TP_INT >= 45ms)
  if (screenBlanked) {
    static uint32_t s_sleepPollMs = 0;
    uint32_t nowMs = millis();
    if (nowMs - s_screenBlankStartMs < 350UL) {
      resetSleepTapState();
      return;
    }

    bool intLow = (digitalRead(4) == LOW);
    if (!intLow) {
      s_sleepIntLowSinceMs = 0;
    } else if (s_sleepIntLowSinceMs == 0) {
      s_sleepIntLowSinceMs = nowMs;
    }

    if (s_sleepTapStage == 2 && (nowMs - s_sleepTap1UpMs > 650UL)) {
      resetSleepTapState();
    }

    uint32_t pollInterval = (s_sleepTapStage != 0) ? 16UL : 80UL;
    if (!intLow && (nowMs - s_sleepPollMs < pollInterval)) return;
    s_sleepPollMs = nowMs;

    bool i2cOk = touchCommand(0xD0070000);
    bool genuineTouch = false;
    bool hasCoords = false;
    int tx = -1, ty = -1;

    if (i2cOk) {
      uint8_t sb[32] = {0};
      int n = touchBus.requestFrom((uint8_t)0x58, (uint8_t)32);
      for (int i = 0; i < n && i < 32; i++) sb[i] = touchBus.read();
      touchCommand(0xD00002AB);
      if (n == 32 && sb[2] == 0xFF) {
        int cnt = sb[3] & 15, kys = sb[3] >> 4;
        if (cnt == 1 && (kys + cnt) * 5 + 4 <= 32) {
          uint16_t s = 0x55;
          for (int j = 4; j < 4 + (kys + cnt) * 5; j++) s += sb[j];
          int idx = kys * 5;
          if (s == (uint16_t)(sb[0] | (sb[1] << 8)) && (sb[idx + 8] >> 4) > 0) {
            tx = sb[idx + 4] | ((sb[idx + 7] & 15) << 8);
            ty = sb[idx + 5] | ((sb[idx + 7] & 240) << 4);
            if (tx >= 0 && tx < DISP_W && ty >= 0 && ty < DISP_H) {
              genuineTouch = true;
              hasCoords = true;
            }
          }
        }
      }
    } else if (intLow && s_sleepIntLowSinceMs > 0 && (nowMs - s_sleepIntLowSinceMs >= 45UL)) {
      initQuickTouch();
      genuineTouch = true;
    }

    if (!doubleTapWake) {
      if (genuineTouch) {
        held = true;
        rootGesture = false;
        lastContact = nowMs;
        wakeScreenFromSleep(intLow ? "touch_1tap_int" : "touch_1tap_i2c");
      }
      return;
    }

    // 2-Tap wake state machine
    if (s_sleepTapStage == 0) {
      if (genuineTouch) {
        s_sleepTapStage = 1;
        s_sleepTap1Ms = nowMs;
        s_sleepTap1X = hasCoords ? tx : -1;
        s_sleepTap1Y = hasCoords ? ty : -1;
      }
    } else if (s_sleepTapStage == 1) {
      if (!genuineTouch && !intLow) {
        if (nowMs - s_sleepTap1Ms <= 500UL) {
          s_sleepTapStage = 2;
          s_sleepTap1UpMs = nowMs;
        } else {
          resetSleepTapState();
        }
      } else if (nowMs - s_sleepTap1Ms > 650UL) {
        resetSleepTapState();
      }
    } else if (s_sleepTapStage == 2) {
      if (genuineTouch) {
        bool nearTap1 = !hasCoords || s_sleepTap1X < 0 ||
                        (abs(tx - s_sleepTap1X) <= 75 && abs(ty - s_sleepTap1Y) <= 75);
        if (nearTap1) {
          held = true;
          rootGesture = false;
          lastContact = nowMs;
          wakeScreenFromSleep(intLow ? "touch_2tap_int" : "touch_2tap_i2c");
        } else {
          s_sleepTapStage = 1;
          s_sleepTap1Ms = nowMs;
          s_sleepTap1X = tx;
          s_sleepTap1Y = ty;
        }
      }
    }
    return;
  }

  if (!touchReady) {
    static uint32_t lastTouchRetry = 0;
    if (millis() - lastTouchRetry > 1000) {
      lastTouchRetry = millis();
      initQuickTouch();
    }
    if (!touchReady) return;
  }

  // Auto-reset PIN error dots after 1.5 seconds
  if (screenLocked && lockScreenMode == LOCK_KEYPAD && pinError) {
    if (millis() - pinErrorMs >= 1500) {
      pinError = false;
      uiRevision++;
    }
  }
  // Poll the manufacturer data register even between interrupt pulses.
  // Only an explicit release may re-arm a tap; IRQ gaps are not releases.
  uint8_t b[32] = {0};
  bool valid = touchCommand(0xD0070000);
  if (valid) {
    int n = touchBus.requestFrom((uint8_t)0x58, (uint8_t)32);
    valid = (n == 32);
    for (int i = 0; i < n; i++) b[i] = touchBus.read();
  }
  if (valid) valid=touchCommand(0xD00002AB);
  static int s_consecutiveTouchFails = 0;
  if (!valid) {
    s_consecutiveTouchFails++;
    if (s_consecutiveTouchFails >= 15) {
      initQuickTouch();
      s_consecutiveTouchFails = 0;
    }
    return;
  }
  s_consecutiveTouchFails = 0;
  if (b[2] != 0xFF) return;
  int count = b[3] & 15, keys = b[3] >> 4;
  if (!count) { release(); return; }
  if (count > 5 || (keys + count) * 5 + 4 > 32) return;
  // Ignore multi-finger gestures rather than dispatching an arbitrary point.
  if (count != 1) { held = true; return; }
  uint16_t sum = 0x55;
  for (int i = 4; i < 4 + (keys + count) * 5; i++) sum += b[i];
  if (sum != (uint16_t)(b[0] | (b[1] << 8))) return;
  int i = keys * 5;
  if (!(b[i + 8] >> 4)) { release(); return; }
  int x = b[i + 4] | ((b[i + 7] & 15) << 8);
  int y = b[i + 5] | ((b[i + 7] & 240) << 4);
  // Preserve the calibrated native-axis mapping, then rotate with the panel.
  // Reject invalid points before either transform.
  if(x<0 || x>=DISP_W || y<0 || y>=DISP_H)return;
  x=DISP_W-1-x;
  y=DISP_H-1-y;
  // The panel is now 180 degrees from the previously calibrated orientation.
  x=DISP_W-1-x;
  y=DISP_H-1-y;
  lastContact = millis();
  lastTouchActivityMs = millis();
  auto panViewer = [&]() {
    mapAutoFollow = false;
    viewerDragging = true;
    float scale = (mapViewerZoom == 1) ? 0.15f : (mapViewerZoom == 2) ? 0.27f : (mapViewerZoom == 3) ? 0.48f : 0.85f;
    float rotHeading = viewerDragHeading;
    float rad = radians(rotHeading);
    float cosA = cosf(rad);
    float sinA = sinf(rad);
    float dXs = (float)(x - startX);
    float dYs = (float)(y - startY);
    float dX_unrot = dXs * cosA - dYs * sinA;
    float dY_unrot = dXs * sinA + dYs * cosA;
    double co = cos(radians(startPanLat));
    double dXm = dX_unrot / max(0.0001f, scale);
    double dYm = dY_unrot / max(0.0001f, scale);
    mapViewerLon = startPanLon - (dXm / max(0.0001, co * 111320.0));
    mapViewerLat = startPanLat + (dYm / 111320.0);
    uiRevision++;
  };
  if(rootGesture){
    endX=x;endY=y;
    int threshold = mapPanGesture && homePage == HOME_MAPS ? 2 : 5;
    if(abs(y-startY)>threshold || abs(x-startX)>threshold){
      moved=true;
      touchScrolling=true;
    }
    if(sliderGesture)setBrightnessFromTouch(x);
    else if(homeSliderDragging){
      homeSliderOffset = constrain(x - homeSliderStartX, 0, 116);
      uiRevision++;
    } else if(sensorSliderDragging){
      sensorSliderOffset = constrain(x - sensorSliderStartX, 0, 140);
      uiRevision++;
    } else if(controlSliderDragging){
      controlSliderOffset = constrain(x - controlSliderStartX, -116, 0);
      uiRevision++;
    } else if(moved){
      if(gpsWaiting || gpsRadarInspector){
        int offset=constrain(startScroll+startY-y,0,128);
        if(offset!=gpsScroll){gpsScroll=offset;uiRevision++;}
      } else if(isLibrary() && librarySelection.length()){
        if (mapPanGesture) {
          double co = cos(radians(startPanLat));
          double dXm = (x - startX) / max(0.0001, previewScale);
          double dYm = (y - startY) / max(0.0001, previewScale);
          previewPanLon = startPanLon - (dXm / max(0.0001, co * 111320.0));
          previewPanLat = startPanLat + (dYm / 111320.0);
          g_mapCache.updatePosition(previewPanLat, previewPanLon);
          uiRevision++;
        } else {
          uint32_t now = millis();
          if (lastTouchYMs > 0 && now > lastTouchYMs) {
            uint32_t dt = now - lastTouchYMs;
            if (dt <= 60) {
              float v = (float)(lastTouchY - y) / (float)dt * 16.0f;
              scrollVelocity = 0.45f * scrollVelocity + 0.55f * v;
            }
          }
          lastTouchY = y;
          lastTouchYMs = now;
          if (!archiveShareOpen) {
            int maxS = (homePage == HOME_ROUTES) ? 128 : getArchiveMaxScroll();
            int offset=constrain(startScroll+startY-y,0,maxS);
            if(offset!=archiveScroll){archiveScroll=offset;uiRevision++;}
          }
        }
      } else if(welcomeOpen && !quickOpen && homePage == HOME_MAPS){
        if (mapSavedView == 1) {
          uint32_t now = millis();
          if (lastTouchYMs > 0 && now > lastTouchYMs) {
            uint32_t dt = now - lastTouchYMs;
            if (dt <= 60) {
              float v = (float)(lastTouchY - y) / (float)dt * 16.0f;
              scrollVelocity = 0.45f * scrollVelocity + 0.55f * v;
            }
          }
          lastTouchY = y;
          lastTouchYMs = now;
          int offset = constrain(startScroll + startY - y, 0, maxSavedPlacesScroll());
          if (offset != mapSavedScroll) { mapSavedScroll = offset; uiRevision++; }
        } else if (mapPanGesture && !mapOptionsOpen && !mapSavePlaceKbOpen && mapSavedView == 0 && !AsyncNavRouting::instance().isNavigating()) {
          panViewer();
        }
      } else if(welcomeOpen && !quickOpen && homePage == HOME_APPS){
        uint32_t now = millis();
        if (lastTouchYMs > 0 && now > lastTouchYMs) {
          uint32_t dt = now - lastTouchYMs;
          if (dt <= 60) {
            float v = (float)(lastTouchY - y) / (float)dt * 16.0f;
            scrollVelocity = 0.45f * scrollVelocity + 0.55f * v;
          }
        }
        lastTouchY = y;
        lastTouchYMs = now;
        int maxS = getAppsMaxScroll();
        int offset=constrain(startScroll+startY-y,0,maxS);
        if(offset!=appsScroll){appsScroll=offset;uiRevision++;}
      } else if(welcomeOpen && !quickOpen && homePage == HOME_WEATHER){
        // Fixed 2-page weather app: no vertical scrolling
      } else if(welcomeOpen && !quickOpen && homePage == HOME_STRAVSYNC && archiveShareMode == 5){
        uint32_t now = millis();
        if (lastTouchYMs > 0 && now > lastTouchYMs) {
          uint32_t dt = now - lastTouchYMs;
          if (dt <= 60) {
            float v = (float)(lastTouchY - y) / (float)dt * 16.0f;
            scrollVelocity = 0.45f * scrollVelocity + 0.55f * v;
          }
        }
        lastTouchY = y;
        lastTouchYMs = now;
        int offset = constrain(startScroll + startY - y, 0, stravaFilesMaxScroll);
        if (offset != stravaFilesScroll) { stravaFilesScroll = offset; uiRevision++; }
      } else if(welcomeOpen && !quickOpen && homePage == HOME_STITCHER &&
                (stitchPage == STITCH_PAGE_SELECT || stitchPage == STITCH_PAGE_METRICS)){
        uint32_t now = millis();
        if (lastTouchYMs > 0 && now > lastTouchYMs) {
          uint32_t dt = now - lastTouchYMs;
          if (dt <= 60) {
            float v = (float)(lastTouchY - y) / (float)dt * 16.0f;
            scrollVelocity = 0.45f * scrollVelocity + 0.55f * v;
          }
        }
        lastTouchY = y;
        lastTouchYMs = now;
        int &sc = (stitchPage == STITCH_PAGE_SELECT) ? stitchListScroll : stitchMetricsScroll;
        int offset = constrain(startScroll + startY - y, 0, stitchCurrentMaxScroll());
        if (offset != sc) { sc = offset; uiRevision++; }
      } else if(welcomeOpen && !quickOpen && homePage == HOME_GPS_ASSIST && assistView != ASSIST_VIEW_KEYBOARD){
        uint32_t now = millis();
        if (lastTouchYMs > 0 && now > lastTouchYMs) {
          uint32_t dt = now - lastTouchYMs;
          if (dt <= 60) {
            float v = (float)(lastTouchY - y) / (float)dt * 16.0f;
            scrollVelocity = 0.45f * scrollVelocity + 0.55f * v;
          }
        }
        lastTouchY = y;
        lastTouchYMs = now;
        int maxS = (assistView == ASSIST_VIEW_GUIDE) ? ASSIST_GUIDE_MAX_SCROLL : ASSIST_FORM_MAX_SCROLL;
        int &sc = (assistView == ASSIST_VIEW_GUIDE) ? assistGuideScroll : assistScroll;
        int offset = constrain(startScroll + startY - y, 0, maxS);
        if (offset != sc) { sc = offset; uiRevision++; }
      } else if(welcomeOpen && !quickOpen && homePage == HOME_SENSORS && sensorsGuideSubpage > 0){
        uint32_t now = millis();
        if (lastTouchYMs > 0 && now > lastTouchYMs) {
          uint32_t dt = now - lastTouchYMs;
          if (dt <= 60) {
            float v = (float)(lastTouchY - y) / (float)dt * 16.0f;
            scrollVelocity = 0.45f * scrollVelocity + 0.55f * v;
          }
        }
        lastTouchY = y;
        lastTouchYMs = now;
        int maxS = sensorsDiscoveryMaxScroll();
        int offset = constrain(startScroll + startY - y, 0, maxS);
        if (offset != sensorsScroll) { sensorsScroll = offset; uiRevision++; }
      } else if(welcomeOpen && !quickOpen && homePage == HOME_SETTINGS && (settingsPage == SET_MAIN || settingsPage == SET_FONT || settingsPage == SET_LOCK_METRIC || (settingsPage == SET_LOGS && logsTab == 0))){
        uint32_t now = millis();
        if (lastTouchYMs > 0 && now > lastTouchYMs) {
          uint32_t dt = now - lastTouchYMs;
          if (dt <= 60) {
            float v = (float)(lastTouchY - y) / (float)dt * 16.0f;
            scrollVelocity = 0.45f * scrollVelocity + 0.55f * v;
          }
        }
        lastTouchY = y;
        lastTouchYMs = now;
        int maxS = settingsPage == SET_LOGS ? logsMaxScroll() : (settingsPage == SET_LOCK_METRIC) ? max(0, NUM_LOCK_METRICS * 64 - 236) : ((settingsPage == SET_FONT) ? 140 : 394);
        int offset=constrain(startScroll+startY-y,0,maxS);
        if(offset!=settingsScroll){settingsScroll=offset;uiRevision++;}
      } else if(welcomeOpen && !quickOpen && homePage == HOME_ACTIVITY_SETTINGS){
        uint32_t now = millis();
        if (lastTouchYMs > 0 && now > lastTouchYMs) {
          uint32_t dt = now - lastTouchYMs;
          if (dt <= 60) {
            float v = (float)(lastTouchY - y) / (float)dt * 16.0f;
            scrollVelocity = 0.45f * scrollVelocity + 0.55f * v;
          }
        }
        lastTouchY = y;
        lastTouchYMs = now;
        int offset = constrain(startScroll + startY - y, 0, ACT_SET_MAX_SCROLL);
        if (offset != activitySettingsScroll) { activitySettingsScroll = offset; uiRevision++; }
      } else if (quickOpen) {
        uint32_t now = millis();
        if (lastTouchYMs > 0 && now > lastTouchYMs) {
          uint32_t dt = now - lastTouchYMs;
          if (dt <= 60) {
            float v = (float)(lastTouchY - y) / (float)dt * 16.0f;
            scrollVelocity = 0.45f * scrollVelocity + 0.55f * v;
          }
        }
        lastTouchY = y;
        lastTouchYMs = now;
        int offset=constrain(startScroll+startY-y,0,120);
        if(offset!=quickScroll){quickScroll=offset;uiRevision++;}
      }
    }
    return;
  }
  if (!held && x < 240 && y < 320) {
    // Require two nearby reports before activating a control. A noisy or
    // stale first sample must not navigate to another screen.
    // Allow faster movement only inside the map canvas, away from controls.
    bool canvas = welcomeOpen && !quickOpen && !screenLocked && homePage == HOME_MAPS &&
                  !mapOptionsOpen && !mapSavePlaceKbOpen && !mapSelfLocOpen && mapSavedView == 0 &&
                  !AsyncNavRouting::instance().isNavigating() && x < 195 && candidateX < 195 &&
                  y > 72 && y < 245 && candidateY > 72 && candidateY < 245;
    int tolerance = canvas ? 48 : 12;
    if(candidateX<0 || abs(x-candidateX)>tolerance || abs(y-candidateY)>tolerance){
      candidateX=x;candidateY=y;candidateMs=millis();return;
    }
    if(!canvas && millis()-candidateMs<10)return;
    int anchorX = canvas ? candidateX : x, anchorY = canvas ? candidateY : y;
    held = true;candidateX=-1;
    if (fabsf(scrollVelocity) > 0.8f) {
      scrollVelocity = 0.0f; // Finger catch halts running glide
      moved = true;          // Prevent accidental item tap
    }
    lastTouchY = y;
    lastTouchYMs = millis();
    if (screenLocked) {
      if (lockScreenMode == LOCK_KEYPAD) {
        rootGesture = false;
        tapLockScreen(x, y);
        return;
      }
      rootGesture = true;
      moved = false;
      startX = endX = x;
      startY = endY = y;
      sliderGesture = false;
      return;
    } else if(quickOpen && !quickDetail && y>=29 && y<290){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;startScroll=quickScroll;
      sliderGesture=y+quickScroll>=86 && y+quickScroll<140 && x>=36 && x<225;
      if(sliderGesture)setBrightnessFromTouch(x);
    } else if((gpsWaiting || gpsRadarInspector) && y>=29 && y<290){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;startScroll=gpsScroll;
      sliderGesture=false;
    } else if(isLibrary() && librarySelection.length() && y>=29 && y<290){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;startScroll=archiveScroll;
      sliderGesture=false;
      int mapY = 34 - archiveScroll + 32;
      mapPanGesture = (homePage == HOME_ROUTES && previewZoomLevel > 0 &&
                       x >= 8 && x <= 232 && y >= mapY && y < mapY + 156 &&
                       !(x >= 190 && y >= mapY + 6 && y < mapY + 144));
      if (mapPanGesture) {
        startPanLat = previewPanLat;
        startPanLon = previewPanLon;
      }
    } else if(welcomeOpen && !quickOpen && homePage == HOME_MAPS && y >= 28 && y < 290){
      rootGesture=true;moved=false;startX=anchorX;endX=x;startY=anchorY;endY=y;startScroll=mapSavedScroll;
      sliderGesture=false;
      bool hasGps = (ride.gpsFixed && isfinite(ride.lat) && isfinite(ride.lon) && (ride.lat != 0.0 || ride.lon != 0.0));
      bool hasCenter = (isfinite(mapViewerLat) && isfinite(mapViewerLon) && (mapViewerLat != 0.0 || mapViewerLon != 0.0));
      bool mapPannedAway = hasCenter && (!hasGps || fabs(mapViewerLat - ride.lat) > 0.0001 || fabs(mapViewerLon - ride.lon) > 0.0001);
      bool inBottomButton = (x >= 46 && x <= 194 && y >= 246 && y <= 288 && (mapHasDest || routeLen > 1 || AsyncNavRouting::instance().isFetchingRoute()));
      bool inButtons = mapOptionsOpen || mapSavePlaceKbOpen || (mapSavedView != 0) || mapSelfLocOpen || (x >= 195 && y <= 145) || (x <= 45 && y >= 245) || (x >= 195 && y >= 245) || inBottomButton || (x <= 152 && y >= 32 && y <= 72 && (mapHasDest || mapPannedAway));
      mapPanGesture = !inButtons && hasCenter && !AsyncNavRouting::instance().isNavigating();
      if (mapPanGesture) {
        viewerDragHeading = activityMapNorthUp ? 0.0f : s_fusedHeading;
        startPanLat = mapViewerLat;
        startPanLon = mapViewerLon;
        if (canvas && (abs(x-startX)>2 || abs(y-startY)>2)) {
          moved = touchScrolling = true;
          panViewer();
        }
      }
    } else if(welcomeOpen && !quickOpen && homePage == HOME_APPS && y >= 28 && y < 290){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;startScroll=appsScroll;
      sliderGesture=false;
    } else if(welcomeOpen && !quickOpen && homePage == HOME_WEATHER && y >= 28 && y < 280){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;startScroll=weatherScroll;
      sliderGesture=false;
    } else if(welcomeOpen && !quickOpen && homePage == HOME_STRAVSYNC && archiveShareMode == 5 && y >= 28 && y < 290){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;startScroll=stravaFilesScroll;
      sliderGesture=false;
    } else if(welcomeOpen && !quickOpen && homePage == HOME_STITCHER &&
              (stitchPage == STITCH_PAGE_SELECT || stitchPage == STITCH_PAGE_METRICS) && y >= 58 && y < 290){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;
      startScroll = (stitchPage == STITCH_PAGE_SELECT) ? stitchListScroll : stitchMetricsScroll;
      sliderGesture=false;
    } else if(welcomeOpen && !quickOpen && homePage == HOME_GPS_ASSIST && assistView != ASSIST_VIEW_KEYBOARD && y >= 28 && y < 290){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;
      startScroll = (assistView == ASSIST_VIEW_GUIDE) ? assistGuideScroll : assistScroll;
      sliderGesture=false;
    } else if(welcomeOpen && !quickOpen && homePage == HOME_SENSORS && sensorsGuideSubpage >= 1 && sensorsGuideSubpage <= 4 &&
              addProtocolCat!=sensorsGuideSubpage && sensCatBind[sensorsGuideSubpage - 1].proto != PROTO_NONE &&
              sensorsDetailPage == 1 &&
              y >= 224 && y < 284 && x >= 4 && x <= 8 + sensorSliderOffset + 92) {
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;
      sliderGesture=false;
      sensorSliderDragging=true;
      sensorSliderStartX=x;
      sensorSliderOffset=0;
    } else if(welcomeOpen && !quickOpen && homePage == HOME_SENSORS && sensorsGuideSubpage > 0 && y >= 80 && y < 288){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;startScroll=sensorsScroll;
      sliderGesture=false;
    } else if(welcomeOpen && !quickOpen && homePage == HOME_SETTINGS && (settingsPage == SET_MAIN || settingsPage == SET_FONT || settingsPage == SET_LOCK_METRIC || (settingsPage == SET_LOGS && logsTab == 0)) && y >= 28 && y < 286){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;startScroll=settingsScroll;
      sliderGesture=false;
    } else if(welcomeOpen && !quickOpen && homePage == HOME_ACTIVITY_SETTINGS && y >= 28 && y < 286){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;startScroll=activitySettingsScroll;
      sliderGesture=false;
    } else if(welcomeOpen && !quickOpen && homePage == HOME_MAIN && y >= 28 && y < 320){
      rootGesture=true;moved=false;startX=endX=x;startY=endY=y;
      sliderGesture=false;
      if (y >= 186 && y < 248 && x >= 4 && x <= 8 + homeSliderOffset + 116) {
        homeSliderDragging = true;
        homeSliderStartX = x;
        homeSliderOffset = 0;
      }
    } else if(!welcomeOpen && !quickOpen && currentScreen == SCR_CONTROLS && !activityEndConfirm && !activityShortDiscardConfirm && y >= 226 && y < 288 && x >= 110) {
      rootGesture = true; moved = false; startX = endX = x; startY = endY = y;
      sliderGesture = false;
      controlSliderDragging = true;
      controlSliderStartX = x;
      controlSliderOffset = 0;
    } else quickTap(x, y);
  }
}

static void drawQuickSettings() {
  statusBar(false);
  // Pull-down chevron handle
  drawCustomIcon(display, 108, 12, 0x8430, CustomIcon::downArrowIcon);

  if (quickDetail) {
    if (quickDetail == 1) {
      drawWifiManagerScreen();
      return;
    }
    uint16_t qCardBg = darkTheme ? 0x18C3 : 0xEF5D;
    uint16_t qBorder = darkTheme ? 0x2945 : 0xD6BA;
    int cap2 = textFont(2).cap;
    int cap0 = textFont(0).cap;

    if (quickDetail == 5) {
      // Minimal Hardware Sensors Panel (3x2 Icon Grid, zero verbose text)
      extern bool isBaroAvailable;
      struct SysTile { CustomIcon ico; const char* lbl; bool ok; };
      bool compOk = compass.ready && (compass.lastSample == 0 || (millis() - compass.lastSample < 3000));
      const SysTile tiles[6] = {
        {CustomIcon::switchIcon,         "TOUCH",   touchReady},
        {CustomIcon::satelliteIconLarge, "GPS",     gpsDataReady},
        {CustomIcon::compassIconLarge,   "COMPASS", compOk},
        {CustomIcon::elevationIcon,      "BARO",    isBaroAvailable},
        {CustomIcon::gradientIconLarge,  "IMU",     imu.isReady()},
        {CustomIcon::sdCardIcon,         "SD CARD", sdOk}
      };
      for (int i = 0; i < 6; i++) {
        int col = i % 2;
        int row = i / 2;
        int tx = (col == 0) ? 8 : 124;
        int ty = 38 + row * 82;
        bool ok = tiles[i].ok;
        uint16_t tBg = ok ? (darkTheme ? 0x0940 : 0xD753) : qCardBg;
        uint16_t tFg = ok ? (darkTheme ? 0x7FE0 : 0x2400) : uiMuted();
        display.fillRoundRect(tx, ty, 108, 74, 26, tBg);
        if (!darkTheme) display.drawRoundRect(tx, ty, 108, 74, 26, ok ? tFg : qBorder);
        display.fillCircle(tx + 90, ty + 17, 3, ok ? (darkTheme ? 0x07E0 : 0x2400) : 0xF800);
        drawCustomIcon(display, tx + (108 - 24) / 2, ty + 14, ok ? tFg : uiFg(), tiles[i].ico, 24, 24);
        centeredLabel(tx, ty + 46, 108, tiles[i].lbl, 0, ok ? tFg : uiMuted());
      }
      return;
    }

    if (quickDetail == 3) {
      // Minimal GPS Pill Fallback
      drawSensorPillTile(8, 38, 224, 96, CustomIcon::satelliteIconLarge,
                         ride.gpsFixed ? (String(startSatellites()) + " SATS") : "SEARCHING",
                         ride.gpsFixed ? "LOCKED" : "WAIT FIX",
                         ride.gpsFixed, 0x0940, 0xD753, 0x7FE0, 0x2400);
      display.fillRoundRect(8, 144, 224, 54, 27, qCardBg);
      if (!darkTheme) display.drawRoundRect(8, 144, 224, 54, 27, qBorder);
      String coord = ride.gpsFixed ? (String(ride.lat, 4) + ", " + String(ride.lon, 4)) : "--.----, --.----";
      centeredLabel(8, 144 + (54 - cap0) / 2, 224, coord, 0, ride.gpsFixed ? uiFg() : uiMuted());
      display.fillRoundRect(8, 208, 224, 54, 27, qCardBg);
      if (!darkTheme) display.drawRoundRect(8, 208, 224, 54, 27, qBorder);
      centeredLabel(8, 208 + (54 - cap2) / 2, 224, String(ride.speedKmh, 1) + " km/h", 2, uiFg());
      return;
    }

    if (quickDetail == 6) {
      // Minimal Configure AP Pills
      display.fillRoundRect(8, 52, 224, 54, 27, qCardBg);
      if (!darkTheme) display.drawRoundRect(8, 52, 224, 54, 27, qBorder);
      centeredLabel(8, 52 + (54 - cap2) / 2, 224, "Wi-Fi: CycloComp", 2, uiFg());
      display.fillRoundRect(8, 118, 224, 54, 27, qCardBg);
      if (!darkTheme) display.drawRoundRect(8, 118, 224, 54, 27, qBorder);
      centeredLabel(8, 118 + (54 - cap2) / 2, 224, String(portalKey), 2, uiMuted());
      display.fillRoundRect(8, 184, 224, 54, 27, darkTheme ? 0x09A5 : 0xCFF7);
      centeredLabel(8, 184 + (54 - cap2) / 2, 224, "192.168.4.1", 2, darkTheme ? 0x475F : 0x0395);
      return;
    }
    return;
  }

  const int offset=quickScroll;
  uint16_t cardBg = darkTheme ? 0x18C3 : 0xEF5D;

  // 1. Sensors Array Shortcut Capsule (Top position: always shows all 4 sensor icons; connected ones colored, idle ones dimmed)
  {
    int sensY = 30 - offset;
    uint16_t offCol = darkTheme ? 0x4208 : 0xBDF7;
    bool hrAct = bleHRReady && bleHR > 0;
    bool anyActive = hrAct || bleSpeedReady || bleCadReady || blePowerReady;
    uint16_t pillBg = anyActive ? (darkTheme ? 0x10C4 : 0xE7FB) : cardBg;
    display.fillRoundRect(8, sensY, 224, 48, 24, pillBg);
    if (anyActive) {
      display.drawRoundRect(8, sensY, 224, 48, 24, darkTheme ? 0x2968 : TEAL);
    } else if (!darkTheme) {
      display.drawRoundRect(8, sensY, 224, 48, 24, 0xD69A);
    }

    struct QSensIcon { CustomIcon icon; int sz; bool active; uint16_t activeCol; };
    const QSensIcon items[4] = {
      { CustomIcon::msHeartIcon,     24, hrAct,         hrAct ? hrZoneFgColor(bleHR) : offCol },
      { CustomIcon::speedometerIcon, 24, bleSpeedReady, (uint16_t)(darkTheme ? 0x475F : 0x0395) },
      { CustomIcon::cadenceCrankIcon, 24, bleCadReady,  (uint16_t)(darkTheme ? 0xFC40 : 0xD2E0) },
      { CustomIcon::msBoltIcon,      24, blePowerReady, (uint16_t)(darkTheme ? 0xFE60 : 0xC440) }
    };
    for (int i = 0; i < 4; i++) {
      int gx = 8 + i * 56 + (56 - items[i].sz) / 2;
      int gy = sensY + (48 - items[i].sz) / 2;
      drawMaybeAnimatedSensorIcon(gx, gy, items[i].active ? items[i].activeCol : offCol, items[i].icon, items[i].sz, items[i].sz);
    }
  }

  // 2. Brightness Slider Capsule (224x54, R=27, matching homepage/activity pills)
  int brightY = 86 - offset;
  display.fillRoundRect(8, brightY, 224, 54, 27, cardBg);
  if (!darkTheme) display.drawRoundRect(8, brightY, 224, 54, 27, 0xD69A);
  drawCrispBrightnessIcon(34, brightY + 27, uiFg());
  display.fillRoundRect(56, brightY + 24, 146, 6, 3, darkTheme ? 0x31A6 : 0xD69A);
  int thumb = 56 + (brightnessPercent - 5) * 146 / 95;
  display.fillRoundRect(56, brightY + 24, max(4, thumb - 56), 6, 3, TEAL);
  display.fillCircle(thumb, brightY + 27, 8, uiFg());

  // 3. 2x4 Grid of Symmetrical Capsule Tiles (108x54, R=27, 8px col gap, 10px row gap)
  // Showing ONLY icons and numericals (no text labels!)
  
  // Row 0: Wi-Fi & Bluetooth (y = 148 - offset)
  int r0Y = 148 - offset;
  // Tile 0: Wi-Fi
  {
    int x = 8, y = r0Y;
    bool isConnected = (WiFi.status() == WL_CONNECTED);
    bool wifiOn = (WiFi.getMode() != WIFI_OFF);
    uint16_t bg = isConnected ? (darkTheme ? 0x09A5 : 0xCFF7) : cardBg;
    uint16_t fg = isConnected ? (darkTheme ? 0x475F : 0x0395) : uiFg();
    display.fillRoundRect(x, y, 108, 54, 27, bg);
    if (!darkTheme) display.drawRoundRect(x, y, 108, 54, 27, 0xD69A);
    CustomIcon wifiIco = isConnected ? CustomIcon::wifiConnectedIconLarge : CustomIcon::wifiDisconnectedIconLarge;
    drawCustomIcon(display, x + (108 - 28) / 2, y + (54 - 28) / 2, fg, wifiIco, 28, 28);
    if (isConnected) display.fillCircle(x + 108 - 20, y + 16, 3, 0x07E0);
  }

  // Tile 1: Bluetooth System Toggle (ON -> Icon + Sensor Count, OFF -> Icon + OFF)
  {
    int x = 124, y = r0Y;
    bool on = bleEnabled;
    int bCount = bleSensorConnectedCount();
    bool active = on && (bCount > 0);
    uint16_t bg = active ? (darkTheme ? 0x09A5 : 0xCFF7) : cardBg;
    uint16_t fg = !on ? uiMuted() : (active ? (darkTheme ? 0x475F : 0x0395) : uiFg());
    display.fillRoundRect(x, y, 108, 54, 27, bg);
    if (!darkTheme) display.drawRoundRect(x, y, 108, 54, 27, active ? fg : 0xD69A);
    if (on && blePhoneConnected()) display.fillCircle(x + 108 - 20, y + 16, 3, 0x07E0);
    String bStr = on ? String(bCount) : "OFF";
    int fontSz = on ? 3 : 2;
    int numW = textWidth(bStr, fontSz);
    int blockW = 26 + 8 + numW;
    int startX = x + (108 - blockW) / 2;
    drawCrispBluetoothIcon(startX + 13, y + 27, fg, active);
    label(startX + 34, y + (54 - textFont(fontSz).cap) / 2, bStr, fontSz, fg);
  }

  // Row 1: GPS & ANT+ Toggle (y = 212 - offset)
  int r1Y = 212 - offset;
  // Tile 2: GPS (Icon + Satellite Count)
  {
    int x = 8, y = r1Y;
    bool locked = ride.gpsFixed;
    int sats = startSatellites();
    uint16_t bg = locked ? (darkTheme ? 0x0940 : 0xD753) : cardBg;
    uint16_t fg = locked ? (darkTheme ? 0x7FE0 : 0x2400) : uiFg();
    display.fillRoundRect(x, y, 108, 54, 27, bg);
    if (!darkTheme) display.drawRoundRect(x, y, 108, 54, 27, 0xD69A);
    String satStr = String(sats);
    int numW = textWidth(satStr, 3);
    int blockW = 26 + 10 + numW;
    int startX = x + (108 - blockW) / 2;
    drawCustomIcon(display, startX, y + (54 - 26) / 2, fg, CustomIcon::satelliteIconLarge, 26, 26);
    label(startX + 36, y + 18, satStr, 3, fg);
  }

  // Tile 3: ANT+ System Toggle (ON -> Icon + Connected Count, OFF -> Icon + OFF)
  {
    int x = 124, y = r1Y;
    bool on = antEnabled;
    int aCount = antConnectedCount();
    bool active = on && (aCount > 0);
    uint16_t bg = active ? (darkTheme ? 0x0940 : 0xD753) : cardBg;
    uint16_t fg = !on ? uiMuted() : (active ? (darkTheme ? 0x7FE0 : 0x2400) : uiFg());
    display.fillRoundRect(x, y, 108, 54, 27, bg);
    if (!darkTheme) display.drawRoundRect(x, y, 108, 54, 27, active ? fg : 0xD69A);
    if (on && antReady) display.fillCircle(x + 108 - 20, y + 16, 3, 0x07E0);
    String aStr = on ? String(aCount) : "OFF";
    int fontSz = on ? 3 : 2;
    int numW = textWidth(aStr, fontSz);
    int blockW = 24 + 8 + numW;
    int startX = x + (108 - blockW) / 2;
    drawCustomIcon(display, startX, y + (54 - 24) / 2, fg, CustomIcon::antIconLarge, 24, 24);
    label(startX + 32, y + (54 - textFont(fontSz).cap) / 2, aStr, fontSz, fg);
  }

  // Row 2: Theme Toggle & System Diagnostics (y = 276 - offset)
  int r2Y = 276 - offset;
  // Tile 4: Theme Toggle (Icon Only)
  {
    int x = 8, y = r2Y;
    display.fillRoundRect(x, y, 108, 54, 27, cardBg);
    if (!darkTheme) display.drawRoundRect(x, y, 108, 54, 27, 0xD69A);
    drawCrispThemeIcon(x + 54, y + 27, uiFg());
  }

  // Tile 5: System Diagnostics (Icon Only)
  {
    int x = 124, y = r2Y;
    display.fillRoundRect(x, y, 108, 54, 27, cardBg);
    if (!darkTheme) display.drawRoundRect(x, y, 108, 54, 27, 0xD69A);
    drawCustomIcon(display, x + (108 - 28) / 2, y + (54 - 28) / 2, uiFg(), CustomIcon::systemIconLarge, 28, 28);
  }

  // Row 3: Lock Screen & Power Off (y = 340 - offset)
  int r3Y = 340 - offset;
  // Tile 6: Lock Screen (Icon Only)
  {
    int x = 8, y = r3Y;
    display.fillRoundRect(x, y, 108, 54, 27, cardBg);
    if (!darkTheme) display.drawRoundRect(x, y, 108, 54, 27, 0xD69A);
    drawCustomIcon(display, x + (108 - 24) / 2, y + (54 - 24) / 2, uiFg(), CustomIcon::lockIconLarge, 24, 24);
  }

  // Tile 7: Power Off (Icon Only, Red Accent)
  {
    int x = 124, y = r3Y;
    uint16_t pwrBg = darkTheme ? 0x3800 : 0xFDD0;
    display.fillRoundRect(x, y, 108, 54, 27, pwrBg);
    if (!darkTheme) display.drawRoundRect(x, y, 108, 54, 27, 0xF800);
    drawCustomIcon(display, x + (108 - 28) / 2, y + (54 - 28) / 2, 0xF800, CustomIcon::powerIcon, 28, 28);
  }
  // Scrolled content can overlap the header. Repaint only its strip,
  // not the whole page: a full clear here erases every settings tile.
  statusBar(false, false);
  drawCustomIcon(display,108,12,0x8430,CustomIcon::downArrowIcon);
  // Scrollbar removed per user design request

}
