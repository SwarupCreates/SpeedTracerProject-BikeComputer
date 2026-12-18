def update_firmware_fonts(filepath):
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()

    old_switch = """    case FONT_MICHROMA:
      return size == 0 ? smoothFont_Michroma_12 : size <= 1 ? smoothFont_Michroma_10 : size == 2 ? smoothFont_Michroma_18 : smoothFont_Michroma_28;"""

    new_switch = """    case FONT_GALANO:
      return size == 0 ? smoothFont_Galano_12 : size <= 1 ? smoothFont_Galano_10 : size == 2 ? smoothFont_Galano_18 : smoothFont_Galano_28;
    case FONT_GALANO_ITALIC:
      return size == 0 ? smoothFont_GalanoItalic_12 : size <= 1 ? smoothFont_GalanoItalic_10 : size == 2 ? smoothFont_GalanoItalic_18 : smoothFont_GalanoItalic_28;"""

    if old_switch in content:
        content = content.replace(old_switch, new_switch)
        with open(filepath, 'w', encoding='utf-8') as f:
            f.write(content)
        print(f"Updated font switch in {filepath}")
    else:
        print(f"Old font switch not found in {filepath}")

update_firmware_fonts('firmware/src/firmware.cpp')
update_firmware_fonts('schematikIO-Export/src/firmware.cpp')
