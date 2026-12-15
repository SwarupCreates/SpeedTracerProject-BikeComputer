import os

def update_geprc(path):
    with open(path, "r", encoding="utf-8") as f:
        content = f.read()

    old_code = """    // GEPRC specifies CW0 flip: x remains forward, y and z are inverted.
    // Assumes module arrow points toward the bicycle front, with antenna upward.
    float x=(raw[0]-offset[0])*scale[0],y=-(raw[1]-offset[1])*scale[1];
    heading=fmodf(atan2f(y,x)*180/PI+yawOffset+declination+720,360);"""

    new_code = """    // GEPRC M1025Q specifies CW0_DEG_FLIP (sensor inverted under ceramic antenna):
    // Standard body frame: X is forward (-raw[0]), Y is right (+raw[1]), Z is down (-raw[2]).
    // Assumes module arrow points toward the bicycle front, with ceramic antenna upward.
    float x = -(raw[0] - offset[0]) * scale[0];
    float y =  (raw[1] - offset[1]) * scale[1];
    heading = fmodf(atan2f(y, x) * 180.0f / PI + yawOffset + declination + 720.0f, 360.0f);"""

    if old_code in content:
        content = content.replace(old_code, new_code, 1)
        with open(path, "w", encoding="utf-8") as f:
            f.write(content)
        print(f"Updated {path}")
    else:
        print(f"Target not found in {path}")

if __name__ == "__main__":
    update_geprc("firmware/src/geprc.h")
    update_geprc("schematikIO-Export/src/geprc.h")
