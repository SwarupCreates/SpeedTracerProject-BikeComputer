import math

# Current formula:
# x = raw_0
# y = -raw_1
# heading = atan2(y, x)

# User says:
# At North: it reads 180 deg South!
# -> atan2(y, x) = 180 deg => y ≈ 0, x < 0
# So raw_0 < 0 at North. Let raw_0 = -100, raw_1 = 0.
# Current: x = -100, y = 0 => atan2(0, -100) = 180 deg!

# User says:
# When rotating toward East (clockwise):
# "it rotates toward West" (e.g. heading goes to 270 deg or decreases)
# Suppose user turned 45 deg East:
# In the current code, heading became 180 - 45 = 135 deg or 180 + 45 = 225 deg (West)?
# If it goes towards West (270 deg), heading went up to 225 deg:
# atan2(y, x) = 225 deg => y < 0, x < 0.
# Since x = raw_0 < 0, y must be negative!
# Since y = -raw_1, -raw_1 < 0 => raw_1 > 0 when turning East!

# Now let's test what happens if:
# Option 1: Both x and y inverted from raw:
# x_new = -raw_0
# y_new = raw_1
# At North (raw_0 = -100, raw_1 = 0):
# x_new = +100, y_new = 0 => atan2(0, 100) = 0 deg (North!)
# Turn 45 deg East (raw_0 = -70.7, raw_1 = +70.7):
# x_new = -(-70.7) = +70.7
# y_new = +70.7
# atan2(y_new, x_new) = atan2(70.7, 70.7) = +45 deg (EAST!)
# Turn 90 deg East (raw_0 = 0, raw_1 = +100):
# x_new = 0, y_new = 100 => atan2(100, 0) = +90 deg (EAST!)
# Turn 180 deg South (raw_0 = +100, raw_1 = 0):
# x_new = -100, y_new = 0 => atan2(0, -100) = 180 deg (SOUTH!)
# Turn 270 deg West (raw_0 = 0, raw_1 = -100):
# x_new = 0, y_new = -100 => atan2(-100, 0) = -90 deg = 270 deg (WEST!)

print("Option 1: x = -(raw[0]-off[0]), y = (raw[1]-off[1])")
for name, r0, r1 in [("North", -100, 0), ("East", 0, 100), ("South", 100, 0), ("West", 0, -100)]:
    xn = -r0
    yn = r1
    h = (math.atan2(yn, xn) * 180 / math.pi + 360) % 360
    print(f"  {name:6s}: raw=({r0:4d}, {r1:4d}) -> xn={xn:4d}, yn={yn:4d} -> Heading: {h:.1f} deg")

# What if raw_1 was negative when turning East?
# Let's check Option 2: x = -(raw[0]-off[0]), y = -(raw[1]-off[1])
print("\nOption 2: x = -(raw[0]-off[0]), y = -(raw[1]-off[1])")
# If heading decreased when turning East in current code (e.g. went from 180 to 135 deg):
# That's also rotating toward West! (On a 0-360 scale, if 180 is North, then 90 is West, 270 is East!)
# Wait! In the current code:
# If 180 was North:
# 180 + 90 = 270 (which would be East if standard, but user says it rotated toward West!)
