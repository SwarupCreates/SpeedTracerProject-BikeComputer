#pragma once

#include <Arduino.h>
#include <FS.h>
#include <SD_MMC.h>
#include <math.h>
#include <vector>
#include <algorithm>

#define MAP_ZOOM_LEVEL 14

// Feature Types matching compiler
enum MapFeatureType : uint8_t {
  FEAT_NONE = 0,
  FEAT_MOTORWAY = 1,     // Motorways / Trunks (corridor)
  FEAT_PRIMARY = 2,      // Primary roads
  FEAT_SECONDARY = 3,    // Secondary / Tertiary roads
  FEAT_RESIDENTIAL = 4,  // Residential / Minor roads
  FEAT_CYCLEWAY = 5,     // Dedicated bike lanes
  FEAT_WATER = 6,        // Rivers / Canals / Water bodies
  FEAT_PARK = 7          // Parks / Green spaces
};

struct __attribute__((packed)) MapTileHeader {
  char     magic[4];       // 'M','A','P','1'
  uint16_t tileX;          // Slippy tile X (Zoom 14)
  uint16_t tileY;          // Slippy tile Y (Zoom 14)
  uint8_t  zoom;           // Zoom level (14)
  uint8_t  flags;          // Reserved
  uint16_t featureCount;   // Number of feature records
  uint16_t totalPoints;    // Total point coordinates in tile
  uint16_t reserved;
};

struct __attribute__((packed)) MapFeatureRecord {
  uint8_t  type;           // MapFeatureType
  uint8_t  pointCount;     // Points in this polyline (2..255)
  uint16_t pointOffset;    // Offset into points buffer
};

struct __attribute__((packed)) MapPoint12 {
  uint16_t u;  // 0..4095: X relative to tile west edge
  uint16_t v;  // 0..4095: Y relative to tile north edge
};

struct __attribute__((packed)) PakIndexEntry {
  uint16_t tileX;
  uint16_t tileY;
  uint32_t offset;
  uint32_t length;
};

struct TileFeatBox {
  uint16_t minU;
  uint16_t minV;
  uint16_t maxU;
  uint16_t maxV;
};

// Cached tile in PSRAM
struct CachedTile {
  bool loaded = false;
  uint16_t tileX = 0;
  uint16_t tileY = 0;
  uint32_t lastUsedSeq = 0;
  MapTileHeader header;
  MapFeatureRecord* features = nullptr; // Allocated in PSRAM
  MapPoint12* points = nullptr;         // Allocated in PSRAM
  TileFeatBox* boxes = nullptr;         // Per-feature AABB in PSRAM for fast culling

  void freeBuffers() {
    if (features) { free(features); features = nullptr; }
    if (points) { free(points); points = nullptr; }
    if (boxes) { free(boxes); boxes = nullptr; }
    loaded = false;
    lastUsedSeq = 0;
  }

  void buildBoxes() {
    if (boxes) { free(boxes); boxes = nullptr; }
    uint16_t fc = header.featureCount;
    if (fc == 0 || !features || !points) return;
    size_t boxBytes = (size_t)fc * sizeof(TileFeatBox);
    boxes = (TileFeatBox*)ps_malloc(boxBytes);
    if (!boxes) boxes = (TileFeatBox*)malloc(boxBytes);
    if (!boxes) return;
    uint16_t totPts = header.totalPoints;
    for (uint16_t f = 0; f < fc; f++) {
      uint8_t cnt = features[f].pointCount;
      uint16_t off = features[f].pointOffset;
      if (cnt == 0 || (uint32_t)off + cnt > totPts) {
        boxes[f] = {0, 0, 0, 0};
        continue;
      }
      uint16_t x0 = points[off].u, x1 = x0, y0 = points[off].v, y1 = y0;
      for (uint8_t k = 1; k < cnt; k++) {
        uint16_t u = points[off + k].u;
        uint16_t v = points[off + k].v;
        if (u < x0) x0 = u; else if (u > x1) x1 = u;
        if (v < y0) y0 = v; else if (v > y1) y1 = v;
      }
      boxes[f] = {x0, y0, x1, y1};
    }
  }
};

class MapTileCache {
public:
  static const int CACHE_SIZE = 16; // 3x3 active viewport + 7 warm LRU neighbor tiles in PSRAM
  CachedTile tiles[CACHE_SIZE];
  
  bool pakLoaded = false;
  String pakPath = "";
  File pakFile;
  PakIndexEntry* pakIndex = nullptr; // Sorted by (tileX, tileY) in PSRAM for O(log N) lookup
  uint32_t pakTileCount = 0;

  uint8_t* readScratch = nullptr;
  size_t readScratchCap = 0;
  uint32_t lruSeq = 1;
  bool hasPendingTiles = false;

  int currentCenterTileX = -1;
  int currentCenterTileY = -1;

  struct Region {
    String path;
    PakIndexEntry* index = nullptr;
    uint32_t count = 0;
  };
  Region regions[8];
  int regionCount = 0;
  uint16_t absent = 0;

  void begin() {
    closePak();
    for (auto& tile : tiles) tile.freeBuffers();
    currentCenterTileX = currentCenterTileY = -1;
    absent = 0;
    // Prefer the seam-corrected pack. Keep only one live SD file handle.
    const char* priority[] = {"/maps/kolkata_ride_z14.pak", "/maps/kolkata_z14.pak",
                              "/maps/wb_z14.pak", "/maps/eastern_z14.pak"};
    for (auto path : priority) if (SD_MMC.exists(path)) openPak(path);
    File dir = SD_MMC.open("/maps");
    if (dir) {
      for (File f = dir.openNextFile(); f && regionCount < 8; f = dir.openNextFile()) {
        String path = f.path();
        f.close();
        if (path.endsWith(".pak")) openPak(path.c_str());
      }
      dir.close();
    }
    Serial.printf("[MAP] Indexed %d regional packs\n", regionCount);
  }

  bool openPak(const char* path) {
    if (regionCount >= 8) return false;
    for (int i=0; i<regionCount; ++i) if (regions[i].path == path) return true;
    pakFile = SD_MMC.open(path, FILE_READ);
    if (!pakFile) return false;

    char magic[4];
    if (pakFile.read((uint8_t*)magic, 4) != 4 || memcmp(magic, "PAK1", 4) != 0) {
      pakFile.close();
      return false;
    }

    if (pakFile.read((uint8_t*)&pakTileCount, 4) != 4 || pakTileCount == 0 || pakTileCount > 50000) {
      pakFile.close();
      return false;
    }

    size_t indexSize = pakTileCount * sizeof(PakIndexEntry);
    pakIndex = (PakIndexEntry*)ps_malloc(indexSize);

    if (!pakIndex) {
      pakFile.close();
      return false;
    }

    if (pakFile.read((uint8_t*)pakIndex, indexSize) != indexSize) {
      free(pakIndex);
      pakIndex = nullptr;
      pakFile.close();
      return false;
    }

    auto lessTile = [](const PakIndexEntry& a, const PakIndexEntry& b) {
      if (a.tileX != b.tileX) return a.tileX < b.tileX;
      return a.tileY < b.tileY;
    };
    if (!std::is_sorted(pakIndex, pakIndex + pakTileCount, lessTile))
      std::sort(pakIndex, pakIndex + pakTileCount, lessTile);
    regions[regionCount++] = {String(path), pakIndex, pakTileCount};
    pakFile.close();
    pakPath = "";
    pakIndex = nullptr;
    pakLoaded = true;
    return true;
  }

  void closePak() {
    if (pakFile) pakFile.close();
    for (int i=0; i<regionCount; ++i) { free(regions[i].index); regions[i] = {}; }
    regionCount = 0;
    pakIndex = nullptr;
    pakPath = "";
    if (readScratch) { free(readScratch); readScratch = nullptr; readScratchCap = 0; }
    pakLoaded = false;
    pakTileCount = 0;
  }

  // Convert lat/lon to Zoom 14 tile coordinates
  static void latLonToTile(double lat, double lon, int &tileX, int &tileY, float &fracX, float &fracY) {
    double latRad = lat * (PI / 180.0);
    double n = 16384.0; // 2^14
    double x = (lon + 180.0) / 360.0 * n;
    double y = (1.0 - asinh(tan(latRad)) / PI) / 2.0 * n;
    tileX = (int)floor(x);
    tileY = (int)floor(y);
    fracX = (float)(x - floor(x));
    fracY = (float)(y - floor(y));
  }

  // O(log N) binary search in sorted PAK index
  int findInPak(uint16_t tx, uint16_t ty) {
    if (!pakLoaded || !pakIndex || pakTileCount == 0) return -1;
    uint32_t lo = 0, hi = pakTileCount;
    while (lo < hi) {
      uint32_t mid = lo + (hi - lo) / 2;
      const PakIndexEntry& e = pakIndex[mid];
      if (e.tileX < tx || (e.tileX == tx && e.tileY < ty)) lo = mid + 1;
      else if (e.tileX > tx || e.tileY > ty) hi = mid;
      else return (int)mid;
    }
    return -1;
  }

  uint8_t* ensureScratch(size_t needBytes) {
    if (needBytes == 0) return nullptr;
    if (readScratch && readScratchCap >= needBytes) return readScratch;
    size_t allocSz = max<size_t>(needBytes, 32768);
    uint8_t* nb = (uint8_t*)ps_malloc(allocSz);
    if (!nb) nb = (uint8_t*)malloc(allocSz);
    if (!nb) return nullptr;
    if (readScratch) free(readScratch);
    readScratch = nb;
    readScratchCap = allocSz;
    return readScratch;
  }

  bool populateTileFromBuffer(const uint8_t* raw, size_t rawLen, uint16_t tx, uint16_t ty, CachedTile &dst) {
    if (!raw || rawLen < sizeof(MapTileHeader)) return false;
    memcpy(&dst.header, raw, sizeof(MapTileHeader));
    if (memcmp(dst.header.magic, "MAP1", 4) != 0 || dst.header.tileX != tx ||
        dst.header.tileY != ty || dst.header.zoom != MAP_ZOOM_LEVEL) return false;

    size_t featBytes = (size_t)dst.header.featureCount * sizeof(MapFeatureRecord);
    size_t ptBytes = (size_t)dst.header.totalPoints * sizeof(MapPoint12);
    if (sizeof(MapTileHeader) + featBytes + ptBytes > rawLen) return false;

    if (featBytes > 0) {
      dst.features = (MapFeatureRecord*)ps_malloc(featBytes);
      if (!dst.features) dst.features = (MapFeatureRecord*)malloc(featBytes);
      if (!dst.features) return false;
      memcpy(dst.features, raw + sizeof(MapTileHeader), featBytes);
    }
    if (ptBytes > 0) {
      dst.points = (MapPoint12*)ps_malloc(ptBytes);
      if (!dst.points) dst.points = (MapPoint12*)malloc(ptBytes);
      if (!dst.points) { dst.freeBuffers(); return false; }
      memcpy(dst.points, raw + sizeof(MapTileHeader) + featBytes, ptBytes);
    }

    dst.tileX = tx;
    dst.tileY = ty;
    dst.buildBoxes();
    dst.loaded = true;
    dst.lastUsedSeq = ++lruSeq;
    return true;
  }

  // Load a single tile into destination CachedTile (1 contiguous SD read when packed)
  bool loadTile(uint16_t tx, uint16_t ty, CachedTile &dst) {
    dst.freeBuffers();

    // 1. Try PAK archive in a single contiguous SD read
    for (int i=0; i<regionCount; ++i) {
      pakIndex = regions[i].index;
      pakTileCount = regions[i].count;
      int idx = findInPak(tx, ty);
      if (idx < 0) continue;
      if (pakPath != regions[i].path || !pakFile) {
        if (pakFile) pakFile.close();
        pakPath = regions[i].path;
        pakFile = SD_MMC.open(pakPath, FILE_READ);
        if (!pakFile) continue;
      }
      if (idx >= 0 && pakIndex[idx].length >= sizeof(MapTileHeader) && pakIndex[idx].length <= 512UL * 1024UL) {
        size_t len = (size_t)pakIndex[idx].length;
        uint8_t* buf = ensureScratch(len);
        if (buf && pakFile.seek(pakIndex[idx].offset) && pakFile.read(buf, len) == len) {
          if (populateTileFromBuffer(buf, len, tx, ty, dst)) return true;
        }
      }
    }

    // 2. Fallback to loose tile file
    char path[64];
    snprintf(path, sizeof(path), "/maps/tiles/%d_%d_%d.bin", MAP_ZOOM_LEVEL, tx, ty);
    if (!SD_MMC.exists(path)) return false;

    File f = SD_MMC.open(path, FILE_READ);
    if (!f) return false;
    size_t len = (size_t)f.size();
    bool ok = false;
    if (len >= sizeof(MapTileHeader) && len <= 512UL * 1024UL) {
      uint8_t* buf = ensureScratch(len);
      if (buf && f.read(buf, len) == len) {
        ok = populateTileFromBuffer(buf, len, tx, ty, dst);
      }
    }
    f.close();
    return ok;
  }

  // Update 3x3 target neighborhood inside 16-slot LRU cache (center tile first, incremental cap optional)
  void updatePosition(double lat, double lon, uint8_t maxNewLoads = 16) {
    if (lat == 0.0 && lon == 0.0) return;
    int tx, ty;
    float fx, fy;
    latLonToTile(lat, lon, tx, ty, fx, fy);

    if (tx == currentCenterTileX && ty == currentCenterTileY && !hasPendingTiles) return;

    if (currentCenterTileX != tx || currentCenterTileY != ty) absent = 0;
    currentCenterTileX = tx;
    currentCenterTileY = ty;

    // Prioritized 3x3 order: center (0,0) -> orthogonal neighbors -> diagonal corners
    static const int8_t dxOrder[9] = { 0,  0, -1, 1, 0, -1,  1, -1, 1 };
    static const int8_t dyOrder[9] = { 0, -1,  0, 0, 1, -1, -1,  1, 1 };

    uint8_t loadsThisCall = 0;
    bool stillMissing = false;

    for (int i = 0; i < 9; i++) {
      if (absent & (1U << i)) continue;
      uint16_t wantX = (uint16_t)(tx + dxOrder[i]);
      uint16_t wantY = (uint16_t)(ty + dyOrder[i]);

      // 1. Already present in LRU cache? Refresh timestamp and keep warm!
      int foundSlot = -1;
      for (int s = 0; s < CACHE_SIZE; s++) {
        if (tiles[s].loaded && tiles[s].tileX == wantX && tiles[s].tileY == wantY) {
          foundSlot = s;
          break;
        }
      }
      if (foundSlot >= 0) {
        tiles[foundSlot].lastUsedSeq = ++lruSeq;
        continue;
      }

      // Skip missing tiles when incremental per-frame budget is reached (unless center tile missing)
      if (loadsThisCall >= maxNewLoads && i > 0) {
        stillMissing = true;
        continue;
      }

      // 2. Find an empty slot, or evict least-recently-used slot outside the current 3x3
      int victim = -1;
      uint32_t oldestSeq = UINT32_MAX;
      for (int s = 0; s < CACHE_SIZE; s++) {
        if (!tiles[s].loaded) { victim = s; break; }
        bool inActive3x3 = (abs((int)tiles[s].tileX - tx) <= 1 && abs((int)tiles[s].tileY - ty) <= 1);
        if (!inActive3x3 && tiles[s].lastUsedSeq < oldestSeq) {
          oldestSeq = tiles[s].lastUsedSeq;
          victim = s;
        }
      }
      if (victim >= 0) {
        if (!loadTile(wantX, wantY, tiles[victim])) absent |= 1U << i;
        loadsThisCall++;
      }
    }

    hasPendingTiles = stillMissing;
  }

  // Snapping algorithm: project point P(lat, lon) onto nearest road centerline segment
  bool snapPointToRoad(double &ptLat, double &ptLon, float maxSnapMeters = 25.0f) {
    if (currentCenterTileX < 0) updatePosition(ptLat, ptLon, 16);

    int ptx, pty;
    float pfx, pfy;
    latLonToTile(ptLat, ptLon, ptx, pty, pfx, pfy);

    float pu = (float)ptx * 4096.0f + pfx * 4096.0f;
    float pv = (float)pty * 4096.0f + pfy * 4096.0f;
    float localU = pfx * 4096.0f;
    float localV = pfy * 4096.0f;

    double latRad = ptLat * (PI / 180.0);
    float metersPerUnit = (float)((40075016.686 * cos(latRad) / 16384.0) / 4096.0);
    float maxDistUnits = maxSnapMeters / metersPerUnit;
    float bestDistSq = maxDistUnits * maxDistUnits;
    float bestProjU = pu, bestProjV = pv;
    bool found = false;

    for (int s = 0; s < CACHE_SIZE; s++) {
      if (!tiles[s].loaded || !tiles[s].features || !tiles[s].points) continue;
      if (abs((int)tiles[s].tileX - ptx) > 1 || abs((int)tiles[s].tileY - pty) > 1) continue;
      float baseU = (float)tiles[s].tileX * 4096.0f;
      float baseV = (float)tiles[s].tileY * 4096.0f;
      float relU = pu - baseU;
      float relV = pv - baseV;

      for (uint16_t f = 0; f < tiles[s].header.featureCount; f++) {
        uint8_t ftype = tiles[s].features[f].type;
        // Only snap to road types (exclude water and parks)
        if (ftype != FEAT_MOTORWAY && ftype != FEAT_PRIMARY &&
            ftype != FEAT_SECONDARY && ftype != FEAT_RESIDENTIAL &&
            ftype != FEAT_CYCLEWAY) continue;

        if (tiles[s].boxes) {
          const TileFeatBox& bx = tiles[s].boxes[f];
          if (relU + maxDistUnits < (float)bx.minU || relU - maxDistUnits > (float)bx.maxU ||
              relV + maxDistUnits < (float)bx.minV || relV - maxDistUnits > (float)bx.maxV) {
            continue;
          }
        }

        uint8_t cnt = tiles[s].features[f].pointCount;
        uint16_t off = tiles[s].features[f].pointOffset;

        for (uint8_t i = 1; i < cnt; i++) {
          float ax = baseU + (float)tiles[s].points[off + i - 1].u;
          float ay = baseV + (float)tiles[s].points[off + i - 1].v;
          float bx = baseU + (float)tiles[s].points[off + i].u;
          float by = baseV + (float)tiles[s].points[off + i].v;

          float abx = bx - ax;
          float aby = by - ay;
          float segLenSq = abx * abx + aby * aby;
          if (segLenSq < 1.0f) continue;

          float t = ((pu - ax) * abx + (pv - ay) * aby) / segLenSq;
          if (t < 0.0f) t = 0.0f;
          else if (t > 1.0f) t = 1.0f;

          float prx = ax + t * abx;
          float pry = ay + t * aby;
          float dx = pu - prx;
          float dy = pv - pry;
          float dSq = dx * dx + dy * dy;

          if (dSq < bestDistSq) {
            bestDistSq = dSq;
            bestProjU = prx;
            bestProjV = pry;
            found = true;
          }
        }
      }
    }

    if (found) {
      // Convert projected continuous tile coordinate back to lat/lon
      double n = 16384.0;
      double x = (double)bestProjU / 4096.0;
      double y = (double)bestProjV / 4096.0;
      ptLon = (x / n) * 360.0 - 180.0;
      double lr = atan(sinh(PI * (1.0 - 2.0 * (y / n))));
      ptLat = lr * (180.0 / PI);
      return true;
    }
    return false;
  }
};

extern MapTileCache g_mapCache;
