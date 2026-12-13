"""
Download official Erik Flowers Weather Icons & Google Material Symbols Rounded SVGs
into icons/weather/ and icons/material/, convert them into 8-bit anti-aliased LVGL
alpha masks (0..255), update custom_icon_masks.h in both firmware/src and
schematikIO-Export/src, and emit a visual preview sheet.
"""

import concurrent.futures
import hashlib
import io
import os
import shutil
import urllib.request
import resvg_py
from PIL import Image, ImageDraw

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
WEATHER_SVG_DIR = os.path.join(ROOT, "icons", "weather")
MATERIAL_SVG_DIR = os.path.join(ROOT, "icons", "material")

# Erik Flowers Weather Icons: (svg_filename_without_ext, c_enum_name, size_px)
WEATHER_ICONS = [
    ("wi-day-sunny",          "wiDaySunnyIcon",         32),
    ("wi-day-sunny-overcast", "wiDaySunnyOvercastIcon", 32),
    ("wi-day-cloudy",         "wiDayCloudyIcon",        32),
    ("wi-cloudy",             "wiCloudyIcon",           32),
    ("wi-cloud",              "wiCloudIcon",            32),
    ("wi-fog",                "wiFogIcon",              32),
    ("wi-sprinkle",           "wiSprinkleIcon",         32),
    ("wi-rain-mix",           "wiRainMixIcon",          32),
    ("wi-rain",               "wiRainIcon",             32),
    ("wi-showers",            "wiShowersIcon",          32),
    ("wi-snow",               "wiSnowIcon",             32),
    ("wi-day-snow",           "wiDaySnowIcon",          32),
    ("wi-sleet",              "wiSleetIcon",            32),
    ("wi-hail",               "wiHailIcon",             32),
    ("wi-thunderstorm",       "wiThunderstormIcon",     32),
    ("wi-storm-showers",      "wiStormShowersIcon",     32),
    ("wi-lightning",          "wiLightningIcon",        32),
    ("wi-night-clear",        "wiNightClearIcon",       32),
    ("wi-night-alt-cloudy",   "wiNightAltCloudyIcon",   32),
    ("wi-day-cloudy-windy",   "wiDayCloudyWindyIcon",   32),
    ("wi-raindrop",           "wiRaindropIcon",         24),
    ("wi-raindrops",          "wiRaindropsIcon",        24),
    ("wi-humidity",           "wiHumidityIcon",         24),
    ("wi-barometer",          "wiBarometerIcon",        24),
    ("wi-strong-wind",        "wiStrongWindIcon",       24),
    ("wi-wind-deg",           "wiWindDegIcon",          24),
    ("wi-thermometer",        "wiThermometerIcon",      24),
    ("wi-hot",                "wiHotIcon",              24),
    ("wi-sunrise",            "wiSunriseIcon",          24),
    ("wi-sunset",             "wiSunsetIcon",           24),
    ("wi-dust",               "wiDustIcon",             24),
    ("wi-na",                 "wiNaIcon",               24),
]

# Google Material Symbols Rounded: (symbol_name, svg_file_variant, c_enum_name, size_px)
MATERIAL_ICONS = [
    ("apps",                  "apps_48px.svg",                   "msAppsIcon",             24),
    ("home",                  "home_fill1_48px.svg",             "msHomeIcon",             24),
    ("arrow_back",            "arrow_back_48px.svg",             "msArrowBackIcon",        24),
    ("arrow_forward",         "arrow_forward_48px.svg",          "msArrowForwardIcon",     24),
    ("keyboard_arrow_down",   "keyboard_arrow_down_48px.svg",    "msArrowDownIcon",        24),
    ("keyboard_arrow_up",     "keyboard_arrow_up_48px.svg",      "msArrowUpIcon",          24),
    ("close",                 "close_48px.svg",                  "msCloseIcon",            24),
    ("check",                 "check_48px.svg",                  "msCheckIcon",            24),
    ("search",                "search_48px.svg",                 "msSearchIcon",           24),
    ("more_horiz",            "more_horiz_48px.svg",             "msMoreHorizIcon",        24),
    ("directions_bike",       "directions_bike_48px.svg",        "msBikeIcon",             32),
    ("directions_run",        "directions_run_48px.svg",         "msRunIcon",              32),
    ("directions_walk",       "directions_walk_48px.svg",        "msWalkIcon",             32),
    ("footprint",             "footprint_fill1_48px.svg",        "msFootprintIcon",        24),
    ("play_arrow",            "play_arrow_fill1_48px.svg",       "msPlayIcon",             24),
    ("pause",                 "pause_fill1_48px.svg",            "msPauseIcon",            24),
    ("stop",                  "stop_fill1_48px.svg",             "msStopIcon",             24),
    ("flag",                  "flag_fill1_48px.svg",             "msFlagIcon",             24),
    ("timer",                 "timer_48px.svg",                  "msTimerIcon",            24),
    ("speed",                 "speed_48px.svg",                  "msSpeedIcon",            24),
    ("local_fire_department", "local_fire_department_fill1_48px.svg", "msCaloriesIcon",    24),
    ("favorite",              "favorite_fill1_48px.svg",         "msHeartIcon",            24),
    ("bolt",                  "bolt_fill1_48px.svg",             "msBoltIcon",             24),
    ("landscape",             "landscape_fill1_48px.svg",        "msElevationIcon",        24),
    ("trending_up",           "trending_up_48px.svg",            "msTrendingUpIcon",       24),
    ("swap_horiz",            "swap_horiz_48px.svg",             "msSwapHorizIcon",        24),
    ("bar_chart",             "bar_chart_48px.svg",              "msBarChartIcon",         24),
    ("map",                   "map_48px.svg",                    "msMapIcon",              32),
    ("route",                 "route_48px.svg",                  "msRouteIcon",            32),
    ("explore",               "explore_48px.svg",                "msExploreIcon",          32),
    ("navigation",            "navigation_fill1_48px.svg",       "msNavigationIcon",       24),
    ("my_location",           "my_location_48px.svg",            "msMyLocationIcon",       24),
    ("location_on",           "location_on_fill1_48px.svg",      "msLocationOnIcon",       24),
    ("satellite_alt",         "satellite_alt_48px.svg",          "msSatelliteAltIcon",     32),
    ("zoom_in",               "zoom_in_48px.svg",                "msZoomInIcon",           24),
    ("zoom_out",              "zoom_out_48px.svg",               "msZoomOutIcon",          24),
    ("straighten",            "straighten_48px.svg",             "msStraightenIcon",       24),
    ("sensors",               "sensors_48px.svg",                "msSensorsIcon",          32),
    ("wifi",                  "wifi_48px.svg",                   "msWifiIcon",             24),
    ("wifi_off",              "wifi_off_48px.svg",               "msWifiOffIcon",          24),
    ("wifi_tethering",        "wifi_tethering_48px.svg",         "msHotspotIcon",          24),
    ("bluetooth",             "bluetooth_48px.svg",              "msBluetoothIcon",        24),
    ("bluetooth_disabled",    "bluetooth_disabled_48px.svg",     "msBluetoothOffIcon",     24),
    ("sync",                  "sync_48px.svg",                   "msSyncIcon",             24),
    ("cloud_upload",          "cloud_upload_fill1_48px.svg",     "msCloudUploadIcon",      24),
    ("cloud_download",        "cloud_download_fill1_48px.svg",   "msCloudDownloadIcon",    24),
    ("settings",              "settings_fill1_48px.svg",         "msSettingsIcon",         32),
    ("tune",                  "tune_48px.svg",                   "msTuneIcon",             32),
    ("brightness_6",          "brightness_6_fill1_48px.svg",     "msBrightnessIcon",       24),
    ("dark_mode",             "dark_mode_fill1_48px.svg",        "msDarkModeIcon",         24),
    ("light_mode",            "light_mode_fill1_48px.svg",       "msLightModeIcon",        24),
    ("contrast",              "contrast_48px.svg",               "msContrastIcon",         24),
    ("text_fields",           "text_fields_48px.svg",            "msTextFieldsIcon",       24),
    ("language",              "language_48px.svg",               "msLanguageIcon",         24),
    ("lock",                  "lock_fill1_48px.svg",             "msLockIcon",             24),
    ("lock_open",             "lock_open_fill1_48px.svg",        "msLockOpenIcon",         24),
    ("key",                   "key_fill1_48px.svg",              "msKeyIcon",              24),
    ("folder",                "folder_fill1_48px.svg",           "msFolderIcon",           32),
    ("description",           "description_fill1_48px.svg",      "msDescriptionIcon",      24),
    ("sd_card",               "sd_card_fill1_48px.svg",          "msSdCardIcon",           24),
    ("delete",                "delete_fill1_48px.svg",           "msDeleteIcon",           24),
    ("refresh",               "refresh_48px.svg",                "msRefreshIcon",          24),
    ("restart_alt",           "restart_alt_48px.svg",            "msRestartIcon",          24),
    ("power_settings_new",    "power_settings_new_48px.svg",     "msPowerIcon",            24),
    ("warning",               "warning_fill1_48px.svg",          "msWarningIcon",          32),
    ("info",                  "info_fill1_48px.svg",             "msInfoIcon",             24),
    ("history",               "history_48px.svg",                "msHistoryIcon",          24),
    ("schedule",              "schedule_48px.svg",               "msScheduleIcon",         24),
    ("verified",              "verified_fill1_48px.svg",         "msVerifiedIcon",         24),
    ("volume_up",             "volume_up_fill1_48px.svg",        "msVolumeUpIcon",         24),
    ("thermostat",            "thermostat_48px.svg",             "msThermometerIcon",      24),
    ("north",                 "north_48px.svg",                  "msNorthIcon",            24),
    ("keyboard_capslock",     "keyboard_capslock_48px.svg",      "msCapsLockIcon",         24),
    ("backspace",             "backspace_48px.svg",              "msBackspaceIcon",        24),
]

CUSTOM_ROOT_ICONS = [
    ("wifiConnectedIcon.svg",    "wifiConnectedIconLarge",    28),
    ("wifiDisconnectedIcon.svg", "wifiDisconnectedIconLarge", 28),
]

# Existing 16x16 enum slots whose callers ALWAYS pass explicit targetW, targetH >= 14:
# Upgrading their mask arrays in place sharpens Settings, Quick Settings, Apps, Dash cleanly.
UPGRADE_EXISTING_MASKS = {
    "allAppsIcon":     os.path.join(MATERIAL_SVG_DIR, "apps.svg"),
    "brightnessIcon":  os.path.join(MATERIAL_SVG_DIR, "brightness_6.svg"),
    "elevationIcon":   os.path.join(MATERIAL_SVG_DIR, "landscape.svg"),
    "fontIcon":        os.path.join(MATERIAL_SVG_DIR, "text_fields.svg"),
    "hotSpotIcon":     os.path.join(MATERIAL_SVG_DIR, "wifi_tethering.svg"),
    "languageIcon":    os.path.join(MATERIAL_SVG_DIR, "language.svg"),
    "locationPinIcon": os.path.join(MATERIAL_SVG_DIR, "location_on.svg"),
    "historyIcon":     os.path.join(MATERIAL_SVG_DIR, "history.svg"),
    "refreshIcon":     os.path.join(MATERIAL_SVG_DIR, "refresh.svg"),
    "sdCardIcon":      os.path.join(MATERIAL_SVG_DIR, "sd_card.svg"),
    "uploadIcon":      os.path.join(MATERIAL_SVG_DIR, "cloud_upload.svg"),
    "warningIcon":     os.path.join(MATERIAL_SVG_DIR, "warning.svg"),
}
UPGRADE_TARGET_SIZE = {
    "allAppsIcon":     24,
    "brightnessIcon":  24,
    "elevationIcon":   24,
    "fontIcon":        24,
    "hotSpotIcon":     24,
    "languageIcon":    24,
    "locationPinIcon": 24,
    "historyIcon":     24,
    "refreshIcon":     24,
    "sdCardIcon":      24,
    "uploadIcon":      24,
    "warningIcon":     32,
}


def download_svg(task):
    url, dst = task
    if os.path.exists(dst) and os.path.getsize(dst) > 64:
        return dst, "cached"
    req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
    with urllib.request.urlopen(req, timeout=20) as resp:
        data = resp.read()
    with open(dst, "wb") as f:
        f.write(data)
    return dst, "downloaded"


def svg_to_alpha_mask(svg_path, target_w, target_h=None):
    if target_h is None:
        target_h = target_w
    with open(svg_path, "r", encoding="utf-8") as f:
        svg_text = f.read()

    # Rasterize at high resolution to compute tight opaque glyph bounding box
    hi_bytes = resvg_py.svg_to_bytes(svg_string=svg_text, width=256, height=256)
    hi = Image.open(io.BytesIO(hi_bytes)).convert("RGBA")
    bbox = hi.getbbox()
    if bbox is None:
        return [0] * (target_w * target_h)

    crop = hi.crop(bbox)
    cw, ch = crop.size
    pad = 1 if min(target_w, target_h) <= 24 else 2
    avail_w = max(1, target_w - 2 * pad)
    avail_h = max(1, target_h - 2 * pad)
    scale = min(avail_w / cw, avail_h / ch)
    nw = max(1, round(cw * scale))
    nh = max(1, round(ch * scale))
    resized = crop.resize((nw, nh), Image.Resampling.LANCZOS)

    canvas = Image.new("RGBA", (target_w, target_h), (0, 0, 0, 0))
    canvas.paste(resized, ((target_w - nw) // 2, (target_h - nh) // 2))
    alpha = list(canvas.get_flattened_data(3) if hasattr(canvas, "get_flattened_data") else canvas.getdata(3))
    # Subtle contrast boost for small thin strokes while keeping anti-aliased edges smooth
    out = []
    for a in alpha:
        v = 0 if a < 6 else min(255, int(round(a)))
        out.append(v)
    return out


def format_c_array(name, mask, w, h, comment=""):
    header = f"// {comment}\n" if comment else ""
    lines = [f"{header}static const uint8_t {name}[{w * h}] = {{"]
    for row_start in range(0, len(mask), 16):
        chunk = mask[row_start:row_start + 16]
        lines.append("  " + ",".join(f"{v:3d}" for v in chunk) + ("," if row_start + 16 < len(mask) else ""))
    lines.append("};")
    return "\n".join(lines)


def split_top_level_csv(text):
    return [x.strip() for x in text.strip().split(",") if x.strip()]


def main():
    os.makedirs(WEATHER_SVG_DIR, exist_ok=True)
    os.makedirs(MATERIAL_SVG_DIR, exist_ok=True)

    tasks = []
    for svg_name, _, _ in WEATHER_ICONS:
        url = f"https://raw.githubusercontent.com/erikflowers/weather-icons/master/svg/{svg_name}.svg"
        dst = os.path.join(WEATHER_SVG_DIR, f"{svg_name}.svg")
        tasks.append((url, dst))

    for sym, fname, _, _ in MATERIAL_ICONS:
        url = f"https://raw.githubusercontent.com/google/material-design-icons/master/symbols/web/{sym}/materialsymbolsrounded/{fname}"
        dst = os.path.join(MATERIAL_SVG_DIR, f"{sym}.svg")
        tasks.append((url, dst))

    print(f"Downloading / verifying {len(tasks)} official SVGs...")
    downloaded = 0
    cached = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=16) as ex:
        for dst, status in ex.map(download_svg, tasks):
            if status == "downloaded":
                downloaded += 1
            else:
                cached += 1
    print(f"SVGs ready: {downloaded} downloaded, {cached} cached.")

    # Convert SVGs -> alpha masks
    new_masks = []  # (enum_name, array_name, mask, w, h, comment)
    for svg_name, enum_name, sz in WEATHER_ICONS:
        svg_path = os.path.join(WEATHER_SVG_DIR, f"{svg_name}.svg")
        mask = svg_to_alpha_mask(svg_path, sz, sz)
        assert max(mask) > 0, f"Empty mask for {svg_name}"
        new_masks.append((enum_name, f"{enum_name}Mask", mask, sz, sz, f"Erik Flowers {svg_name}.svg ({sz}x{sz})"))

    for sym, fname, enum_name, sz in MATERIAL_ICONS:
        svg_path = os.path.join(MATERIAL_SVG_DIR, f"{sym}.svg")
        mask = svg_to_alpha_mask(svg_path, sz, sz)
        assert max(mask) > 0, f"Empty mask for {sym}"
        new_masks.append((enum_name, f"{enum_name}Mask", mask, sz, sz, f"Material Symbols Rounded {fname} ({sz}x{sz})"))

    for svg_fname, enum_name, sz in CUSTOM_ROOT_ICONS:
        svg_path = os.path.join(ROOT, "icons", svg_fname)
        mask = svg_to_alpha_mask(svg_path, sz, sz)
        assert max(mask) > 0, f"Empty mask for {svg_fname}"
        new_masks.append((enum_name, f"{enum_name}Mask", mask, sz, sz, f"Custom Root {svg_fname} ({sz}x{sz})"))

    # Generate contact sheet PNG for visual verification
    cols = 12
    cell = 52
    rows = (len(new_masks) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * cell, rows * cell), (18, 22, 28))
    draw = ImageDraw.Draw(sheet)
    for idx, (enum_name, _, mask, w, h, _) in enumerate(new_masks):
        r, c = divmod(idx, cols)
        ox = c * cell + (cell - w) // 2
        oy = r * cell + 6
        glyph = Image.new("RGBA", (w, h), (235, 242, 250, 255))
        glyph.putalpha(Image.frombytes("L", (w, h), bytes(mask)))
        sheet.paste(glyph, (ox, oy), glyph)
        short = enum_name.replace("Icon", "")
        draw.text((c * cell + 2, r * cell + cell - 11), short[:9], fill=(140, 160, 180))
    preview_path = os.path.join(ROOT, "tools", "icon_repo_preview.png")
    sheet.save(preview_path)
    print(f"Saved preview sheet: {preview_path}")

    # Patch firmware/src/custom_icon_masks.h cleanly (idempotent: strips prior generated section if re-run)
    fw_path = os.path.join(ROOT, "firmware", "src", "custom_icon_masks.h")
    ex_path = os.path.join(ROOT, "schematikIO-Export", "src", "custom_icon_masks.h")

    with open(fw_path, "r", encoding="utf-8") as f:
        src = f.read()

    # Check if already previously enriched -> preserve base up to walkIconLarge
    enum_start = src.find("enum class CustomIcon {")
    enum_end = src.find("};", enum_start)
    enum_items = split_top_level_csv(src[enum_start + len("enum class CustomIcon {"):enum_end])

    # Keep original 65 items cleanly in case of re-run
    if "wiDaySunnyIcon" in enum_items:
        base_end_idx = enum_items.index("wiDaySunnyIcon")
        enum_items = enum_items[:base_end_idx]

    w_start = src.find("static const uint8_t customWidths[] = {")
    w_end = src.find("};", w_start)
    widths = [int(x) for x in split_top_level_csv(src[w_start + len("static const uint8_t customWidths[] = {"):w_end])[:len(enum_items)]]

    h_start = src.find("static const uint8_t customHeights[] = {")
    h_end = src.find("};", h_start)
    heights = [int(x) for x in split_top_level_csv(src[h_start + len("static const uint8_t customHeights[] = {"):h_end])[:len(enum_items)]]

    m_start = src.find("static const uint8_t *const customMasks[] = {")
    m_end = src.find("};", m_start)
    mask_ptrs = split_top_level_csv(src[m_start + len("static const uint8_t *const customMasks[] = {"):m_end])[:len(enum_items)]

    # Strip previous auto-generated marker block if re-running
    marker_begin = "// === BEGIN GENERATED WEATHER & MATERIAL ICONS ==="
    if marker_begin in src:
        idx_mb = src.index(marker_begin)
        src = src[:idx_mb] + src[m_start:]

    # Upgrade stretched 16x16 masks in place (only for callers passing explicit targetW, targetH)
    for icon_name, svg_path in UPGRADE_EXISTING_MASKS.items():
        sz = UPGRADE_TARGET_SIZE[icon_name]
        up_mask = svg_to_alpha_mask(svg_path, sz, sz)
        arr_name = f"{icon_name}Mask"
        # Replace existing array definition in src
        decl_prefix = f"static const uint8_t {arr_name}["
        idx_d = src.find(decl_prefix)
        assert idx_d != -1, f"Missing {arr_name}"
        idx_d_end = src.find("};", idx_d)
        assert idx_d_end != -1
        rep = format_c_array(arr_name, up_mask, sz, sz, f"Upgraded {icon_name} -> Material Symbols Rounded ({sz}x{sz})")
        src = src[:idx_d] + rep + src[idx_d_end + 2:]
        pos = enum_items.index(icon_name)
        widths[pos] = sz
        heights[pos] = sz

    # Build generated block for all 106 Weather + Material icons
    gen_chunks = [marker_begin]
    for enum_name, arr_name, mask, w, h, comment in new_masks:
        gen_chunks.append(format_c_array(arr_name, mask, w, h, comment))
        enum_items.append(enum_name)
        mask_ptrs.append(arr_name)
        widths.append(w)
        heights.append(h)
    gen_chunks.append("// === END GENERATED WEATHER & MATERIAL ICONS ===\n")
    gen_block = "\n\n".join(gen_chunks)

    # Re-locate anchors after upgrades
    enum_start = src.find("enum class CustomIcon {")
    enum_end = src.find("};", enum_start)
    src = src[:enum_start] + "enum class CustomIcon { " + ", ".join(enum_items) + " };" + src[enum_end + 2:]

    m_start = src.find("static const uint8_t *const customMasks[] = {")
    m_end = src.find("};", m_start)
    h_start = src.find("static const uint8_t customHeights[] = {")
    h_end = src.find("};", h_start)

    new_tables = (
        gen_block + "\n"
        + "static const uint8_t *const customMasks[] = {" + ",".join(mask_ptrs) + "};\n"
        + "static const uint8_t customWidths[] = {" + ",".join(str(x) for x in widths) + "};\n"
        + "static const uint8_t customHeights[] = {" + ",".join(str(x) for x in heights) + "};"
    )
    src = src[:m_start] + new_tables + src[h_end + 2:]

    assert len(enum_items) == len(mask_ptrs) == len(widths) == len(heights), "Array length mismatch!"

    with open(fw_path, "w", encoding="utf-8", newline="\n") as f:
        f.write(src)
    shutil.copyfile(fw_path, ex_path)

    print(f"Total CustomIcon entries: {len(enum_items)} (65 base + {len(new_masks)} new Weather & Material)")
    print("SHA256 firmware :", hashlib.sha256(open(fw_path, "rb").read()).hexdigest())
    print("SHA256 export   :", hashlib.sha256(open(ex_path, "rb").read()).hexdigest())


if __name__ == "__main__":
    main()
