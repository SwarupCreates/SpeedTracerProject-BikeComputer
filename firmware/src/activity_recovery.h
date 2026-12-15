#pragma once

// FIT is the data stream. The journal records committed prefixes after all
// three streams flush. A partial final entry cannot invalidate an earlier one.
struct RideCommit {
  uint32_t magic, sequence, fit, gpx, csv;
  uint16_t bodyCrc, footerLength;
  uint8_t footer[footerCapacity];
  uint16_t reserved, checksum;
};
static_assert(sizeof(RideCommit) == 512, "journal layout");
static uint32_t checkpointSeq, checkpointMs;
static bool recorderFault;

static uint16_t commitCrc(const RideCommit& entry) {
  uint16_t crc = 0;
  const auto* bytes = reinterpret_cast<const uint8_t*>(&entry);
  for (size_t i = 0; i < offsetof(RideCommit, checksum); ++i) crc = fitCRC(crc, bytes[i]);
  return crc;
}

static void recordingError() {
  if (recorderFault) return;
  recorderFault = true;
  ++uiRevision;
  SystemLogs::instance().logWarning("Recording storage error");
}

static void checkpointStart() {
  checkpointSeq = 0;
  checkpointMs = millis();
}

static void clearCheckpoint() {
  if (activityPath.isEmpty()) return;
  String path = companion(activityPath, ".journal");
  if (SD_MMC.exists(path)) SD_MMC.remove(path);
}

static void checkpointSample(bool force = false) {
  if (!activityFile || fitFailed) { recordingError(); return; }
  if (!force && checkpointSeq && millis() - checkpointMs < 4800) return;
  checkpointMs = millis();
  activityFile.flush();
  if (gpxFile) gpxFile.flush();
  if (samplesFile) samplesFile.flush();
  if (activityFile.getWriteError() || !gpxFile || !samplesFile ||
      gpxFile.getWriteError() || samplesFile.getWriteError()) recordingError();
  RideCommit entry = {0x31525453, ++checkpointSeq, uint32_t(activityFile.position()),
    gpxFile ? uint32_t(gpxFile.position()) : 0, samplesFile ? uint32_t(samplesFile.position()) : 0,
    fitBodyCrc, 0, {}, 0, 0};
  footerTarget = entry.footer;
  footerBytes = 0;
  fitFooter();
  footerTarget = nullptr;
  if (footerBytes > sizeof(entry.footer)) { recordingError(); return; }
  entry.footerLength = footerBytes;
  entry.checksum = commitCrc(entry);
  File out = SD_MMC.open(companion(activityPath, ".journal"), FILE_APPEND);
  if (!out || out.size() % sizeof(entry) != 0 ||
      out.write(reinterpret_cast<const uint8_t*>(&entry), sizeof(entry)) != sizeof(entry)) recordingError();
  if (out) out.close();
}

static bool recoverPrefix(const String& source, const String& destination, uint32_t length,
                          const RideCommit& entry, bool fit, bool gpx) {
  if (!length) return true;
  File in = SD_MMC.open(source, FILE_READ);
  if (!in || length > in.size() || (fit && length <= 14)) return false;
  String tmp = destination + ".part";
  if (SD_MMC.exists(destination)) return false;
  File out = SD_MMC.open(tmp, FILE_WRITE);
  if (!out) return false;
  uint8_t buf[512];
  uint16_t crc = 0;
  bool ok = true;
  if (fit) {
    length -= 14;
    uint8_t h[14] = {14, 0x10, 0xd0, 7, 0, 0, 0, 0, '.', 'F', 'I', 'T'};
    uint32_t bodyLength = length + entry.footerLength;
    memcpy(h + 4, &bodyLength, 4);
    for (int i = 0; i < 12; ++i) crc = fitCRC(crc, h[i]);
    memcpy(h + 12, &crc, 2);
    crc = 0;
    ok = in.seek(14) && out.write(h, 14) == 14;
  }
  while (ok && length) {
    size_t chunk = min(size_t(length), sizeof(buf));
    ok = in.read(buf, chunk) == chunk && out.write(buf, chunk) == chunk;
    if (fit && ok) for (size_t i = 0; i < chunk; ++i) crc = fitCRC(crc, buf[i]);
    length -= chunk;
    yield();
  }
  if (fit) {
    ok = ok && crc == entry.bodyCrc && out.write(entry.footer, entry.footerLength) == entry.footerLength;
    for (unsigned i = 0; i < entry.footerLength; ++i) crc = fitCRC(crc, entry.footer[i]);
    ok = ok && out.write(reinterpret_cast<uint8_t*>(&crc), 2) == 2;
  }
  if (gpx) {
    const char footer[] = "</trkseg></trk></gpx>\n";
    ok = ok && out.print(footer) == sizeof(footer)-1;
  }
  out.flush();
  ok = ok && !out.getWriteError();
  out.close();
  in.close();
  if (!ok) { SD_MMC.remove(tmp); return false; }
  return SD_MMC.rename(tmp, destination);
}

static void recoverCheckpoints() {
  if (!SD_MMC.exists("/activities")) return;
  File dir = SD_MMC.open("/activities");
  if (!dir) return;
  for (File file = dir.openNextFile(); file; file = dir.openNextFile()) {
    String path = file.path();
    if (!path.endsWith(".journal")) { file.close(); continue; }
    String base = companion(path, "");
    RideCommit last{};
    for (size_t count = file.size()/sizeof(last); count; --count) {
      if (file.seek((count-1)*sizeof(last)) &&
          file.read(reinterpret_cast<uint8_t*>(&last), sizeof(last)) == sizeof(last) &&
          last.magic == 0x31525453 && last.footerLength <= sizeof(last.footer) &&
          last.checksum == commitCrc(last) && last.sequence) break;
      last.sequence = 0;
    }
    file.close();
    if (!last.sequence) continue;
    String dest = base + "-recovered";
    // Keep interrupted originals for forensic/manual repair. Publish FIT last.
    // A prior attempt may have already published a companion before a reset.
    bool ok = (SD_MMC.exists(dest + ".gpx") || recoverPrefix(base + ".gpx", dest + ".gpx", last.gpx, last, false, true)) &&
      (SD_MMC.exists(dest + ".csv") || recoverPrefix(base + ".csv", dest + ".csv", last.csv, last, false, false)) &&
      (SD_MMC.exists(dest + ".fit") || recoverPrefix(base + ".fit", dest + ".fit", last.fit, last, true, false));
    if (ok) SD_MMC.rename(path, path + ".done");
    SystemLogs::instance().logWarning(ok ? "Recovered activity copy" : "Check interrupted activity");
  }
}
