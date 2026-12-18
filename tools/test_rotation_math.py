import math

def test_rotation():
    cardCenterX = 120
    cardCenterY = 125
    scale = 0.85
    # assume pxPerUnit = 1.0 for simplicity
    pxPerUnit = 1.0

    headings = [0, 90, 180, 270]
    for H in headings:
        rad = math.radians(H)
        cosA = math.cos(rad)
        sinA = math.sin(rad)
        cosP = cosA * pxPerUnit
        sinP = sinA * pxPerUnit

        # Point 10 units North of user: du=0, dv=-10
        # Point 10 units East of user: du=+10, dv=0
        # Point 10 units South of user: du=0, dv=+10
        # Point 10 units West of user: du=-10, dv=0

        def proj(du, dv):
            rx = cardCenterX + round(du * cosP + dv * sinP)
            ry = cardCenterY + round(-du * sinP + dv * cosP)
            return rx, ry

        print(f"--- Heading {H} deg (Course-Up) ---")
        p_north = proj(0, -10)
        p_east = proj(10, 0)
        p_south = proj(0, 10)
        p_west = proj(-10, 0)

        # In Course-Up, heading direction must always be straight UP (ry < cardCenterY, rx == cardCenterX)
        if H == 0:
            assert p_north == (cardCenterX, cardCenterY - 10), f"H=0 failed: {p_north}"
        elif H == 90:
            assert p_east == (cardCenterX, cardCenterY - 10), f"H=90 failed: {p_east}"
            assert p_north == (cardCenterX - 10, cardCenterY), f"North should be left: {p_north}"
        elif H == 180:
            assert p_south == (cardCenterX, cardCenterY - 10), f"H=180 failed: {p_south}"
            assert p_north == (cardCenterX, cardCenterY + 10), f"North should be down: {p_north}"
        elif H == 270:
            assert p_west == (cardCenterX, cardCenterY - 10), f"H=270 failed: {p_west}"
            assert p_north == (cardCenterX + 10, cardCenterY), f"North should be right: {p_north}"

        compassCoinAngle = (360.0 - H) % 360.0
        print(f"  Compass Coin points at: {compassCoinAngle} deg (Earth North)")

    print("\nAll rotation assertions passed perfectly!")

if __name__ == "__main__":
    test_rotation()
