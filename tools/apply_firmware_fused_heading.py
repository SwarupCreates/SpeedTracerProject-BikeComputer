def update_firmware_cpp(path):
    with open(path, 'r', encoding='utf-8') as f:
        c = f.read()

    # 1. Non-static s_fusedHeading
    old_fused = 'static float s_fusedHeading = 0.0f;'
    new_fused = 'float s_fusedHeading = 0.0f;'
    assert old_fused in c, f"Target {old_fused} not found in {path}"
    c = c.replace(old_fused, new_fused)

    # 2. 60 FPS condition for HOME_MAPS
    old_state = '((welcomeOpen || quickOpen) && homePage == HOME_COMPASS)'
    new_state = '((welcomeOpen || quickOpen) && (homePage == HOME_COMPASS || homePage == HOME_MAPS))'
    assert old_state in c, f"Target {old_state} not found in {path}"
    c = c.replace(old_state, new_state)

    with open(path, 'w', encoding='utf-8') as f:
        f.write(c)
    print('Updated firmware.cpp:', path)

for p in ['firmware/src/firmware.cpp', 'schematikIO-Export/src/firmware.cpp']:
    update_firmware_cpp(p)
