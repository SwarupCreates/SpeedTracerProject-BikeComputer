def update_activity_pill_radius():
    for base in ['firmware/src', 'schematikIO-Export/src']:
        # 1. Update quick_settings.h for Distance and Duration tiles
        qs_path = f"{base}/quick_settings.h"
        with open(qs_path, 'r', encoding='utf-8') as f:
            qs_content = f.read()

        old_dist = "display.fillRoundRect(124, topY, 108, 48, 10, uiCard());"
        new_dist = "display.fillRoundRect(124, topY, 108, 48, 24, uiCard());"
        old_dist_border = "if (!darkTheme) display.drawRoundRect(124, topY, 108, 48, 10, 0xD69A);"
        new_dist_border = "if (!darkTheme) display.drawRoundRect(124, topY, 108, 48, 24, 0xD69A);"

        old_dur = "display.fillRoundRect(124, durY, 108, 48, 10, uiCard());"
        new_dur = "display.fillRoundRect(124, durY, 108, 48, 24, uiCard());"
        old_dur_border = "if (!darkTheme) display.drawRoundRect(124, durY, 108, 48, 10, 0xD69A);"
        new_dur_border = "if (!darkTheme) display.drawRoundRect(124, durY, 108, 48, 24, 0xD69A);"

        qs_content = qs_content.replace(old_dist, new_dist)
        qs_content = qs_content.replace(old_dist_border, new_dist_border)
        qs_content = qs_content.replace(old_dur, new_dur)
        qs_content = qs_content.replace(old_dur_border, new_dur_border)

        with open(qs_path, 'w', encoding='utf-8') as f:
            f.write(qs_content)
        print(f"Updated {qs_path}")

        # 2. Update route_archive.h for Strava sync button
        ra_path = f"{base}/route_archive.h"
        with open(ra_path, 'r', encoding='utf-8') as f:
            ra_content = f.read()

        old_strava = "display.fillRoundRect(x, y, w, h, 10, stravaOrange);"
        new_strava = "display.fillRoundRect(x, y, w, h, h / 2, stravaOrange);"

        ra_content = ra_content.replace(old_strava, new_strava)

        with open(ra_path, 'w', encoding='utf-8') as f:
            f.write(ra_content)
        print(f"Updated {ra_path}")

update_activity_pill_radius()
