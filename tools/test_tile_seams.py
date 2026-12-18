"""Run with python -B tools/test_tile_seams.py after installing osmium."""
import unittest
from compile_map_tiles import split_geometry


class TileSeams(unittest.TestCase):
    def test_two_points_across_tiles(self):
        lines = split_geometry([(1.5, 3.5), (4.25, 3.5)])
        self.assertEqual(len(lines), 4)
        self.assertEqual(lines[1, 3][0][-1], (4095, 2048))
        self.assertEqual(lines[2, 3][0], [(0, 2048), (4095, 2048)])
        self.assertEqual(lines[4, 3][0][0], (0, 2048))

    def test_exact_corner(self):
        lines = split_geometry([(2.5, 2.5), (1.5, 1.5)])
        self.assertEqual(set(lines), {(2, 2), (1, 1)})

    def test_reenter(self):
        lines = split_geometry([(0.5, 0.1), (1.5, 0.1), (1.5, 0.8), (0.5, 0.8)])
        self.assertEqual(len(lines[0, 0]), 2)

    def test_park(self):
        pieces = split_geometry([(1.5, 1.5), (2.5, 1.5), (2.5, 2.5),
                                 (1.5, 2.5), (1.5, 1.5)], True)
        self.assertEqual(len(pieces), 4)
        for rings in pieces.values():
            self.assertEqual(rings[0][0], rings[0][-1])
            self.assertEqual(len(set(rings[0])), 4)


if __name__ == "__main__":
    unittest.main()
