"""Draws the letters of the looks Remastered and Re-Game, and writes their outlines into the source of the app.

    python -B tools/letters/alphabet.py              writes app/src/main/cpp/renderer/Alphabet.inc
    python -B tools/letters/alphabet.py sheet.png    draws all of them into a picture instead

The shapes are our own drawing. A capital letter is 68 units high and stands on Y = 0, a small x is 49 units high, and Y
goes up. Every sign is a pile of simple parts. They are painted, and the edge of the paint is the outline: straight where
it is straight, smooth where it is round, and with sharp corners. Needs numpy and OpenCV.
"""
import sys
from pathlib import Path

import cv2
import numpy as np

TARGET = Path(__file__).parents[2] / 'app/src/main/cpp/renderer/Alphabet.inc'

UNIT = 8          # pixels for each unit while painting
LEFT, UP = 14, 96  # where X = 0 and Y = 0 are on the sheet, in units
WIDE, HIGH = 116, 128
STEP = .2         # the way between two points of an edge

# ---------------------------------------------------------------- tools to draw with


def path(start, *parts):
    """A line of points. A part is the next point, or three points of a curve."""
    points = [np.array(start, float)]
    for part in parts:
        here = points[-1]
        if len(part) == 2:
            points += [here + (np.array(part, float) - here) * t for t in np.linspace(0, 1, 8)[1:]]
        else:
            a, b, end = (np.array(p, float) for p in part)
            points += [(1 - t) ** 3 * here + 3 * (1 - t) ** 2 * t * a + 3 * (1 - t) * t * t * b + t ** 3 * end for t in np.linspace(0, 1, 36)[1:]]
    return points


def oval(x0, y0, x1, y1, k=.57):
    x, y, a, b = (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2, (y1 - y0) / 2
    return path((x0, y), ((x0, y + b * k), (x - a * k, y1), (x, y1)), ((x + a * k, y1), (x1, y + b * k), (x1, y)),
                ((x1, y - b * k), (x + a * k, y0), (x, y0)), ((x - a * k, y0), (x0, y - b * k), (x0, y)))


class Sign:
    def __init__(self):
        self.ink = np.zeros((HIGH * UNIT, WIDE * UNIT), np.uint8)

    @staticmethod
    def spots(points):
        return np.round(np.array([[(x + LEFT) * UNIT * 16, (UP - y) * UNIT * 16] for x, y in points])).astype(np.int32)

    def fill(self, *points):
        cv2.fillPoly(self.ink, [self.spots(points)], 255, cv2.LINE_8, 4)
        return self

    def ring(self, outer, inner):
        part = np.zeros_like(self.ink)
        cv2.fillPoly(part, [self.spots(outer)], 255, cv2.LINE_8, 4)
        cv2.fillPoly(part, [self.spots(inner)], 0, cv2.LINE_8, 4)
        self.ink |= part
        return self

    def bowl(self, x0, y0, x1, y1, side, flat):
        """A closed round stroke that is as thick as `side` at its sides and as `flat` above and below."""
        return self.ring(oval(x0, y0, x1, y1), oval(x0 + side, y0 + flat, x1 - side, y1 - flat))

    def pen(self, line, side, flat, cuts=()):
        """A stroke along a line. Each cut is a line that ends it: two points, and 0 for the start or 1 for the end."""
        line = np.array(line, float)
        way = np.gradient(line, axis=0)
        way /= np.linalg.norm(way, axis=1)[:, None] + 1e-9
        half = ((flat + (side - flat) * np.abs(way[:, 1]) ** 1.6) / 2)[:, None] * np.stack([-way[:, 1], way[:, 0]], 1)
        part = np.zeros_like(self.ink)
        for a, b, c, d in zip(line - half, (line - half)[1:], (line + half)[1:], line + half):
            cv2.fillConvexPoly(part, cv2.convexHull(self.spots([a, b, c, d])), 255, cv2.LINE_8, 4)
        y, x = np.mgrid[0:part.shape[0], 0:part.shape[1]]
        x, y = x / UNIT - LEFT, UP - y / UNIT
        for (ax, ay), (bx, by), end in cuts:
            def side_of(px, py): return np.sign((bx - ax) * (py - ay) - (by - ay) * (px - ax))
            part[(side_of(x, y) == side_of(*line[-end])) & (np.hypot(x - (ax + bx) / 2, y - (ay + by) / 2) < 13)] = 0
        self.ink |= part
        return self

    def add(self, other, dx=0, dy=0):
        self.ink |= cv2.warpAffine(other.ink, np.float32([[1, 0, dx * UNIT], [0, 1, -dy * UNIT]]), self.ink.shape[::-1])
        return self

    def without(self, x0, y0, x1, y1):
        other = Sign()
        other.ink = self.ink.copy()
        other.ink[int((UP - y1) * UNIT):int((UP - y0) * UNIT), int((x0 + LEFT) * UNIT):int((x1 + LEFT) * UNIT)] = 0
        return other

    def turned(self, x, y):
        """Upside down around a point."""
        other = Sign()
        other.ink = cv2.warpAffine(self.ink, np.float32([[-1, 0, 2 * (x + LEFT) * UNIT], [0, -1, 2 * (UP - y) * UNIT]]), self.ink.shape[::-1])
        return other

    def mirrored(self, x):
        other = Sign()
        other.ink = cv2.warpAffine(self.ink, np.float32([[-1, 0, 2 * (x + LEFT) * UNIT], [0, 1, 0]]), self.ink.shape[::-1])
        return other


# ---------------------------------------------------------------- the signs

S = {}


def capital(sign, x=0, flip=False):
    """The stem of a capital letter. It gets a little narrower on its way down."""
    return sign.fill(*((x + 12.4 - a if flip else x + a, b) for a, b in ((0, 67.6), (12.4, 67.4), (11.8, .6), (2.4, -.6))))


def small(sign, x=0, top=49.6, low=0, flip=False, width=12):
    """The stem of a small letter. Its upper end falls to the right."""
    return sign.fill((x, top + .6), (x + width, top - 1.4), (x + width - (2 if flip else .2), low + .6 * (not flip) - .5 * flip), (x + (.2 if flip else 2), low + .4 * flip - .6 * (not flip)))


def bar(sign, x0, x1, y, high=8.8, lean=1):
    return sign.fill((x0, y + high - 1.2), (x1, y + high + .5), (x1 - 2 * lean, y), (x0, y - .3))


def arch(sign, left, right):
    """The arch of n between two stems, and the right one of them."""
    half = (left + right) / 2 + .4
    return sign.fill(*path((left, 29), ((left, 37), (half - 5, 41.3), (half + 1, 41.3)), ((right - 2.4, 41.3), (right, 38), (right, 31)), (right + .8, -.7), (right + 10.2, .5),
                           (right + 11.8, 32), ((right + 11.8, 44), (right + 6.4, 49.9), (right - 2.6, 49.9)), ((half - 2, 49.9), (left + 3, 46.4), (left - 1, 41))))


def tail(sign, x):
    """A stem that ends in a little tail on the line, as in a, d and u. `x` is its left edge."""
    return sign.fill(*path((x, 30), (x + 11.6, 30), (x + 10.4, 13), ((x + 10.4, 7.8), (x + 11.8, 5), (x + 15, 2.5)), (x + 8.6, -.9), ((x + 5, 1), (x + 2.8, 3.6), (x + 1.4, 7.4))))


def dot(sign, x, y, r=7.5):
    return sign.fill(*oval(x - r, y - r, x + r, y + r, .5523))


def comma(sign, x=0, y=0):
    return sign.fill(*((a + x, b + y) for a, b in path((.2, 7.4), ((.2, 11.8), (3.2, 14.7), (7.4, 14.7)), ((12.2, 14.7), (15, 11.4), (15, 6)), ((15, -1.6), (11, -8.2), (3.8, -11.4)), (1.4, -7.2),
                                                      ((4.6, -5), (6.4, -2.6), (6.8, .2)), ((2.6, .2), (.2, 3.2), (.2, 7.4)))))


# Small letters
S['a'] = Sign().ring(path((1.4, 40.2), ((6, 46.6), (12.6, 49.9), (20.8, 49.9)), ((33.4, 49.9), (39.6, 43.8), (39.6, 32)), (39.6, 13), ((39.6, 8), (41, 5), (44.2, 2.6)), (37.8, -.9), ((34.6, .8), (32.2, 3.2), (30.8, 6.4)),
                          ((26.8, 1.6), (21.6, -.9), (15.2, -.9)), ((6, -.9), (0, 4.6), (0, 13.2)), ((0, 23.4), (9, 28.6), (28.2, 30.4)), (28.2, 32.6), ((28.2, 38.6), (25.4, 41.4), (19.6, 41.4)), ((14, 41.4), (9.6, 39), (5.8, 34.2))),
                     path((28.2, 23.2), ((16.6, 22), (11.4, 19), (11.4, 13.8)), ((11.4, 9.8), (13.8, 7.5), (18, 7.5)), ((23.6, 7.5), (28.2, 12), (28.2, 18))))
S['b'] = small(Sign(), 0, 68).bowl(.4, -.9, 46, 49.9, 11.5, 8.5)
OUTER = ((37.8, 46.8), (31.8, 49.9), (24.6, 49.9)), ((9.6, 49.9), (0, 39.8), (0, 24.4)), ((0, 9), (9.8, -.9), (24.6, -.9))
S['c'] = Sign().fill(*path((42.2, 41.6), *OUTER, ((32, -.9), (38.4, 1.8), (42.6, 6.8)), (39.4, 13.2), ((35.6, 9.8), (31, 8.1), (26, 8.1)), ((16.8, 8.1), (11.7, 14.6), (11.7, 24.6)), ((11.7, 34.4), (16.8, 40.9), (26, 40.9)),
                           ((31, 40.9), (35.2, 39.2), (38.8, 35.6))))
S['d'] = tail(small(Sign(), 32.2, 68, 14, True, 12.2).bowl(0, -.9, 44, 49.9, 11.5, 8.5), 32.4)
S['e'] = Sign().ring(path((45, 20), ((45.6, 38), (37.8, 49.9), (23.8, 49.9)), *OUTER[1:], ((32.6, -.9), (39.4, 2), (43.6, 7)), (40.2, 13.4), ((36, 9.9), (31.4, 8), (26.4, 8)), ((17.4, 8), (12.2, 12.4), (11.5, 20))),
                     path((11.7, 27.4), (33.8, 27.8), ((33.2, 36.6), (29.4, 41.7), (23, 41.7)), ((16.6, 41.7), (12.4, 36.6), (11.7, 27.4))))
S['f'] = bar(Sign().fill(*path((7.4, 30), (7.4, 50), ((7.4, 62.8), (13.6, 69), (23.8, 69)), (29, 68.2), (27.6, 60), ((21.6, 60.9), (19.3, 57.8), (19.3, 50)), (18.8, .6), (9.2, -.6))), 0, 27.6, 40.8, 8.6)
S['g'] = small(Sign().bowl(0, 5.2, 44.4, 50, 11.4, 8.1), 33, 49.6, 2, True).fill(*path((45, 14), (44.6, 4), ((44, -8.2), (35.6, -13.7), (21.4, -13.7)), ((14.6, -13.7), (8.4, -12.3), (3.2, -9.4)), (6.4, -1.6),
                                                                                      ((10.8, -4), (15.8, -5.4), (21.2, -5.4)), ((29.4, -5.4), (33.2, -2), (33.2, 5)), (33.2, 14)))
S['h'] = arch(small(Sign(), 0, 68), 12, 31)
S['ı'] = small(Sign(), 1, 49.6, width=12.2)
S['ȷ'] = Sign().fill(*path((13.2, 50.2), (25, 48.2), (23.6, 5), ((23.2, -7), (15.5, -13.5), (7, -13.5)), (.6, -11), (2.8, -4.2), ((5, -5), (6.5, -5.3), (8, -5.3)), ((11.5, -5.3), (13.2, -2.5), (13.2, 3))))
S['k'] = small(Sign(), 0, 68).fill((10, 27), (28.2, 48.9), (40, 47.2), (9, 13)).fill((14.4, 21), (23.2, 30.4), (42.2, .6), (30.4, -.9))
S['l'] = small(Sign(), 0, 68)
S['m'] = arch(arch(small(Sign(), 0, 49.6, width=11.6), 11.6, 26), 36.8, 51.6)
S['n'] = arch(small(Sign()), 12, 31)
S['o'] = Sign().bowl(0, -.9, 48, 49.9, 11.5, 8.3)
S['p'] = small(Sign(), 0, 49.6, -13.4).bowl(.4, -.9, 46, 49.9, 11.5, 8.5)
S['q'] = small(Sign(), 33.4, 49.6, -13.4, True).bowl(0, -.9, 45.2, 49.9, 11.5, 8.5)
S['r'] = small(Sign()).fill(*path((10.8, 41), ((14.6, 47.6), (19.8, 50.6), (28.2, 49.6)), (27, 39.8), ((18.8, 41), (12, 37.6), (12, 28)), (10.8, 28)))
S['s'] = Sign().pen(path((36.4, 36.4), ((31.4, 42.8), (25.6, 45.7), (19.6, 45.7)), ((11.4, 45.7), (6, 42), (6, 36)), ((6, 28.8), (12.6, 27), (19.8, 24.9)), ((27.4, 22.7), (32.8, 20.2), (32.8, 13.3)), ((32.8, 6.9), (27, 3.3), (18.8, 3.3)),
                         ((11.4, 3.3), (5, 6.2), (.2, 12.6))), 11.6, 8.5, [((37.4, 44.4), (31.2, 34.6), 0), ((-.6, 5.6), (5, 15), 1)])
S['t'] = bar(Sign().fill(*path((7.8, 63.8), (19.2, 61.8), (19.2, 14.6), ((19.2, 9.4), (21.2, 7.5), (26.6, 8.2)), (27.6, .1), ((25.8, -.6), (23.8, -.9), (21.4, -.9)), ((12.6, -.9), (7.8, 4), (7.8, 14)))), 0, 27.4, 40.8, 8.6)
S['u'] = tail(small(Sign(), 31.8, 49.6, 14, True, 12.2), 31.8).fill(*path((0, 50.2), (11.8, 48.2), (11.8, 18.4), ((11.8, 11.4), (14.6, 7.9), (20.2, 7.9)), ((26.8, 7.9), (32, 12.8), (32, 20)), (35.6, 12), ((32.4, 4), (26, -.9), (17.6, -.9)),
                                                                     ((7.4, -.9), (1.6, 5.4), (1.4, 16.4))))
S['v'] = Sign().fill((0, 47.8), (12.4, 50), (28.4, 0), (18.2, -.8)).fill((46.6, 47.8), (35, 50), (18.2, -.8), (28.4, 0))
S['w'] = Sign().fill((0, 47.8), (12, 50), (26, 0), (15.6, -.8)).fill((15.6, -.8), (26, 0), (39.6, 46.8), (29.2, 48.4)).fill((29.2, 46.8), (39.6, 48.4), (53.4, 0), (43, -.8)).fill((69, 47.8), (57.4, 50), (43, -.8), (53.4, 0))
S['x'] = Sign().fill((.4, 46.2), (13, 48.4), (45.2, .8), (33.4, -1)).fill((31.6, 48.2), (43.4, 45.8), (12.4, -.8), (-.2, 1))
S['y'] = Sign().fill((0, 47.8), (12.4, 50), (28.6, 2), (18, 2)).fill(*path((46.6, 47.8), (35.4, 50), (18, 2.4), ((15.8, -3.4), (12.4, -5.2), (4, -5)), (5.2, -13.7), ((17.4, -14.7), (23.8, -10.6), (28.6, 1.6))))
S['z'] = Sign().fill((.6, 47.2), (37.4, 48.9), (36.2, 40.8), (1.6, 39.4)).fill((23.4, 42), (38.5, 44), (12.9, 6), (.4, 6), (.4, 7.6)).fill((.4, 7.6), (37.2, 8.6), (38.6, -.1), (.4, -.6))

# Capital letters
S['A'] = Sign().fill((-.1, .3), (10.4, -.6), (34, 66.6), (22.4, 68.8)).fill((22.4, 68.8), (33.8, 67), (57.7, .3), (46, -.9)).fill((12, 25.8), (46, 26.4), (46, 18.2), (9, 17.4))
S['B'] = capital(Sign()).ring(path((4, 67.6), (23, 68), ((36.5, 68), (43, 61.8), (43, 52)), ((43, 41.5), (36, 34.4), (24, 34.4)), (8, 34.4)), path((11.9, 59.2), (22.5, 59.4), ((28.6, 59.4), (31.2, 56.6), (31.2, 51.4)), ((31.2, 45.8), (28.2, 42.2), (22, 42.2)), (11.9, 42.2)))
S['B'].ring(path((8, 41.4), (25, 41.4), ((40, 41.4), (48, 33), (48, 20.6)), ((48, 7.4), (39.4, -.5), (24.5, -.5)), (4, -.5)), path((11.8, 33.6), (23.5, 33.6), ((31.6, 33.6), (35.6, 28.6), (35.6, 20.8)), ((35.6, 12.6), (31.6, 8.4), (23.5, 8.4)), (11.8, 8.4)))
ROUND = ((48, 66.4), (40.5, 69.9), (31.4, 69.9)), ((12.4, 69.9), (0, 54.8), (0, 34.5)), ((0, 13.8), (12.2, -.9), (31.2, -.9))
INSIDE = ((20.2, 8.6), (12.9, 19), (12.9, 34.6)), ((12.9, 50.4), (20.2, 60.4), (32.8, 60.4)), ((39.6, 60.4), (45.2, 57.9), (49.4, 53.4))
S['C'] = Sign().fill(*path((53, 60.6), *ROUND, ((40.4, -.9), (48.8, 2.2), (53.8, 8)), (50.4, 15), ((45.4, 10.9), (39.6, 8.6), (32.6, 8.6)), *INSIDE))
S['D'] = capital(Sign()).ring(path((4, 67.6), (20, 68), ((42.5, 68), (55, 54.5), (55, 34.6)), ((55, 14), (42.5, -.5), (20, -.5)), (4, -.5)), path((11.9, 59), (19.6, 59), ((34.4, 59), (42, 50.4), (42, 34.6)), ((42, 18), (34.4, 8.6), (19.6, 8.6)), (11.8, 8.6)))
S['E'] = bar(bar(bar(capital(Sign()), 4, 43.5, 59), 8, 39.5, 31, 8.4), 3, 45.4, -.2, 9, -.8)
S['F'] = bar(bar(capital(Sign()), 4, 43.4, 59), 8, 38.6, 28.6, 8.6)
S['G'] = Sign().fill(*path((53, 60.6), *ROUND, ((39.4, -.9), (47.6, 1.2), (53.6, 5.2)), (54.6, 35.4), (28.2, 34.6), (28.6, 27), (42.4, 27.2), (42.1, 10.6), ((39.4, 9.3), (36.2, 8.6), (32.6, 8.6)), *INSIDE))
S['H'] = capital(capital(Sign()), 41.4, True).fill((8, 39), (46, 39.6), (46, 31), (8, 30.4))
S['I'] = capital(Sign(), 0, True)
S['J'] = Sign().fill(*path((22.6, 67.5), (35.7, 67.2), (34.2, 21), ((33.6, 6), (26, -.9), (14, -.9)), ((8, -.9), (3, 1), (-.2, 3.6)), (4.2, 11.6), ((7, 9.6), (9.6, 8.7), (13, 8.7)), ((19.4, 8.7), (22.7, 12.6), (22.7, 21))))
S['K'] = capital(Sign()).fill((9, 25.4), (34.9, 67), (47.8, 65.4), (9, 9.2)).fill((16.6, 27.6), (35.8, -.9), (49.2, .4), (23.6, 35.4))
S['L'] = bar(capital(Sign()), 3, 42, -.2, 9.2, -.8)
S['M'] = capital(capital(Sign()), 53.6, True).fill((1, 67.6), (15, 67.8), (38, 18.4), (36.4, 14), (28.4, 13.4)).fill((51, 67.8), (65, 67.6), (37.6, 13.4), (30, 14), (28.4, 18))
S['N'] = capital(capital(Sign()), 40.6, True).fill((.4, 67.6), (14, 67.8), (51.6, .4), (38.8, -.6))
S['O'] = Sign().bowl(0, -.9, 58, 69.9, 12.8, 9.4)
S['P'] = capital(Sign()).ring(path((4, 67.6), (24, 68), ((39, 68), (46.4, 60), (46.4, 48)), ((46.4, 35.6), (39, 27.8), (24, 27.8)), (8, 27.8)), path((11.9, 59.2), (23, 59.4), ((31, 59.4), (34.2, 55.4), (34.2, 48)), ((34.2, 40.4), (31, 36.2), (23, 36.2)), (11.8, 36.2)))
S['Q'] = Sign().bowl(0, -.9, 58, 69.9, 12.8, 9.4).fill((30.4, 20), (39.4, 22.6), (60, -5), (48.4, -8))
S['R'] = capital(Sign()).ring(path((4, 67.6), (23.6, 68), ((38, 68), (45.2, 60.4), (45.2, 49.4)), ((45.2, 38), (38, 30.6), (23.6, 30.6)), (8, 30.6)), path((11.9, 59.2), (22.6, 59.4), ((30.2, 59.4), (33.2, 55.8), (33.2, 49.4)), ((33.2, 42.6), (30.2, 38.8), (22.6, 38.8)), (11.8, 38.8)))
S['R'].fill((16.4, 34), (36.4, -.9), (49.9, .4), (28.4, 35))
S['S'] = Sign().pen(path((46.4, 55), ((41.2, 62.2), (35, 65.3), (27.4, 65.3)), ((16, 65.3), (8.4, 60.2), (8.4, 51.6)), ((8.4, 41.6), (17, 38.2), (26.2, 35.2)), ((36.4, 31.8), (43.8, 28.2), (43.8, 18.4)), ((43.8, 8.8), (36.2, 3.6), (24.8, 3.6)),
                         ((14.4, 3.6), (6.4, 7.6), (.4, 16.2))), 12.2, 9.2, [((47.6, 63.6), (41, 52.6), 0), ((-1, 8.4), (5.6, 19.4), 1)])
S['T'] = Sign().fill((-.1, 66.6), (50.4, 68.5), (49.2, 59.6), (1.6, 58.2)).fill((19, 62), (31, 62), (30.2, .7), (20.8, -.6))
S['U'] = Sign().fill(*path((0, 67.6), (12.4, 67.4), (13, 24), ((13.2, 13.6), (17.4, 8.5), (25, 8.5)), ((33, 8.5), (36.8, 13.8), (36.8, 24)), (36.1, 67.6), (48.3, 67.2), (46.8, 23), ((46, 7.4), (38.4, -.9), (24.6, -.9)), ((10.6, -.9), (2.4, 7.4), (1.8, 23))))
S['V'] = Sign().fill((-.1, 66.2), (12.3, 68.6), (34.4, .2), (23.8, -.9)).fill((57.4, 65.6), (45, 68), (23.8, -.9), (34.4, .2))
S['W'] = Sign().fill((0, 66.2), (12.6, 68.6), (28.6, .2), (17.8, -.9)).fill((17.8, -.9), (28.6, .2), (45, 65.2), (34, 66.8)).fill((34, 65.2), (45, 66.8), (60.6, .2), (49.8, -.9)).fill((78.6, 66.2), (66.4, 68.6), (49.8, -.9), (60.6, .2))
S['X'] = Sign().fill((1.2, 66.5), (14, 68.6), (50.6, .6), (37.4, -.9)).fill((35.2, 68), (48.4, 66.2), (12.6, -.6), (-.4, 1))
S['Y'] = Sign().fill((-.4, 66.4), (12.6, 68.4), (31, 33), (25, 25), (20.4, 26)).fill((37, 68.2), (50.2, 66.2), (30.4, 26), (25, 25), (21, 31)).fill((19.8, 34), (31, 34), (30.2, .7), (20.8, -.6))
S['Z'] = Sign().fill((1.2, 66.7), (47.2, 68.5), (45.8, 59.4), (2.4, 58.2)).fill((32.6, 60), (48.6, 64), (13.5, 7), (.6, 6), (.6, 8)).fill((.6, 8), (46.6, 9.6), (48.2, 0), (.6, -.6))

# Numbers
S['0'] = Sign().bowl(0, -.8, 46, 69.2, 11.5, 8.6)
S['1'] = Sign().fill((15, 60), (14, 68), (26.6, 68.2), (25.8, .7), (15.6, -.6)).fill((13, 68), (25, 68.2), (5.2, 45.9), (0, 54.2))
S['2'] = Sign().fill(*path((0, 54.8), ((4.6, 64), (12.4, 69.2), (22.6, 69.2)), ((36.2, 69.2), (44.2, 61.4), (44.2, 49.6)), ((44.2, 38.6), (36, 28.4), (16.6, 9)), (42.8, 9.8), (44.2, 0), (.6, -.6), (.4, 7.2), ((21.4, 26.4), (32.8, 37.4), (32.8, 48.8)),
                           ((32.8, 56.4), (28.6, 60.8), (21.9, 60.8)), ((14.8, 60.8), (9.3, 56.9), (6, 50))))
S['3'] = Sign().pen(path((1, 52), ((6, 60), (12.6, 64), (20.6, 64)), ((30.6, 64), (36.2, 59), (36.2, 51.4)), ((36.2, 43.4), (30, 38.3), (18, 38.2)), (6, 38.2)), 11.4, 8.3, [((1, 57.4), (7.4, 51.2), 0), ((13.6, 44), (14.2, 32), 1)])
S['3'].pen(path((6, 37.2), (18, 37.2), ((31.6, 37), (38.4, 30.6), (38.4, 20.4)), ((38.4, 9.4), (31, 3.6), (20, 3.6)), ((12, 3.6), (5, 7), (0, 13))), 11.5, 8.5, [((0, 8.6), (5.4, 15), 1), ((13.6, 44), (14.2, 32), 0)])
S['4'] = Sign().fill((26, 66), (27.2, 68), (38.6, 68.2), (37.8, .7), (27.6, -.6)).fill((24.2, 68), (36.6, 68.2), (13, 23), (0, 22.6), (0, 24)).fill((0, 24.8), (46.4, 25.8), (45.2, 17.2), (.6, 15.8))
S['5'] = Sign().fill(*path((8.5, 67.5), (41, 68.4), (39.6, 59.3), (18.4, 58.7), (17.4, 42), ((20, 43.3), (22.8, 43.9), (25.8, 43.9)), ((37.4, 43.9), (44.4, 36), (44.4, 23.4)), ((44.4, 8.6), (35, -.9), (20.6, -.9)), ((11.6, -.9), (4.4, 2), (-.4, 8)),
                           (5, 14.8), ((8.8, 9.9), (13.6, 7.7), (19.7, 7.7)), ((28, 7.7), (32.7, 13.4), (32.7, 22.9)), ((32.7, 31.2), (28.8, 35.6), (22.1, 35.6)), ((18.2, 35.6), (15.1, 34.3), (12.4, 31.5)), (6.4, 34.4)))
S['6'] = Sign().bowl(.2, -.9, 45.4, 44.3, 11.4, 8.7).pen(path((41, 67), ((20, 62), (6, 46), (6, 21))), 11.4, 9.6, [((34.4, 69.4), (38.6, 59.4), 0)])
S['7'] = Sign().fill((.1, 66.7), (43.7, 68.5), (41.6, 59.8), (1.2, 58.2)).fill((30.2, 61), (43.2, 66), (19.9, -.3), (7.4, -.9))
S['8'] = Sign().bowl(2.4, 34.2, 42.8, 69, 11, 8.1).bowl(0, -.9, 45.2, 40.3, 11.4, 8.4)
S['9'] = S['6'].turned(22.8, 34.1)

# Signs on the line and beside it
S['.'] = dot(Sign(), 7.5, 6.7)
S[','] = comma(Sign())
S[':'] = dot(dot(Sign(), 7.5, 6.7), 7.5, 38)
S[';'] = dot(comma(Sign()), 7.5, 38)
S['…'] = dot(dot(dot(Sign(), 7.5, 6.7), 30.5, 6.7), 53.5, 6.7)
S['·'] = dot(Sign(), 7.5, 30)
S['•'] = dot(Sign(), 13, 32, 13)
S['!'] = dot(Sign().fill((1.2, 67.6), (14, 67.4), (10.6, 20.8), (4.5, 20.4)), 7.5, 6.7)
S['?'] = dot(Sign().pen(path((1.8, 53.4), ((7.4, 61), (14, 64.7), (22, 64.7)), ((32, 64.7), (38, 60), (38, 52.2)), ((38, 43.6), (31.8, 39.8), (26.8, 35.6)), ((22.8, 32.2), (21.8, 28.4), (21.9, 19))), 11.8, 8.9,
                            [((.4, 60.2), (7, 50.4), 0), ((14, 20.6), (30, 20.6), 1)]), 22, 6.7)
S['¡'] = S['!'].turned(7.5, 27)
S['¿'] = S['?'].turned(22, 27)
S['’'] = comma(Sign(), 0, 54)
S['‘'] = S['’'].turned(7.6, 55.6)
S['”'] = comma(comma(Sign(), 0, 54), 19, 54)
S['“'] = S['”'].turned(17.1, 55.6)
S['‚'] = S[',']
S['„'] = comma(comma(Sign()), 19)
S['"'] = Sign().fill((.6, 68.4), (11.6, 68.2), (9, 46.4), (3.2, 46.2)).fill((17.6, 68.4), (28.6, 68.2), (26, 46.4), (20.2, 46.2))
S['-'] = Sign().fill((0, 31.7), (26.2, 33), (25.2, 24.6), (.8, 23.6))
S['–'] = Sign().fill((0, 31.7), (40.2, 33), (39.2, 24.6), (.8, 23.6))
S['—'] = Sign().fill((0, 31.7), (62.2, 33), (61.2, 24.6), (.8, 23.6))
S['_'] = Sign().fill((0, -5), (48, -4.6), (48, -12.4), (0, -13))
S['~'] = Sign().pen(path((1, 24), ((6, 35.6), (13, 35.4), (21, 31)), ((29, 26.6), (36, 25.4), (41, 37))), 8.6, 8.2)
S['+'] = Sign().fill((-.1, 38.4), (40.2, 39.7), (39, 30.6), (.6, 29.4)).fill((15.2, 54), (25.4, 54.6), (24.6, 14.6), (15.8, 14))
S['×'] = Sign().fill((2, 47.6), (8.8, 54), (38, 21.4), (31.2, 15)).fill((31.2, 54), (38, 47.6), (8.8, 15), (2, 21.4))
S['÷'] = dot(dot(Sign().fill((-.1, 38.4), (40.2, 39.7), (39, 30.6), (.6, 29.4)), 20, 52.4, 6.4), 20, 16.6, 6.4)
S['='] = Sign().fill((0, 47), (40.2, 48.2), (39.2, 39.8), (.6, 38.8)).fill((0, 29), (40.2, 30.2), (39.2, 21.8), (.6, 20.8))
S['<'] = Sign().fill((36.6, 56.4), (40, 48), (13.6, 34.4), (0, 31), (0, 37.6)).fill((40, 20.8), (36.6, 12.4), (0, 31), (0, 37.6), (13.6, 34.4))
S['>'] = S['<'].mirrored(20)
S['/'] = Sign().fill((23.8, 71.2), (34.6, 69.2), (10.6, -5), (-.2, -3))
S['\\'] = S['/'].mirrored(17.2)
S['|'] = Sign().fill((0, 73), (9.6, 72.6), (9.2, -11.4), (.4, -12))
S['('] = Sign().pen(path((21, 74), ((9, 62), (5.6, 48), (5.6, 29)), ((5.6, 10), (9, -4), (21, -16))), 11.4, 8.6, [((10, 72), (22, 68), 0), ((10, -14), (22, -10), 1)])
S[')'] = S['('].mirrored(10)
S['['] = Sign().fill((0, 71.4), (20.4, 71.8), (20, 63.6), (10.6, 63.2), (10.6, -4.6), (20, -5), (20.4, -13.2), (0, -12.8))
S[']'] = S['['].mirrored(10.2)
S['%'] = Sign().bowl(0, 31.6, 29, 69.4, 8.2, 6.8).bowl(40, -1.4, 69, 35.4, 8.2, 6.8).fill((45.4, 69.4), (55.2, 67), (23.8, -1.6), (14.2, .6))
S['&'] = Sign().fill((12.6, 42), (21.4, 48), (60.2, 1.2), (45.8, -.9)).pen(path((17.5, 43), ((9.6, 52), (13.6, 64), (25.4, 64)), ((37.6, 64), (39.6, 51.4), (30.4, 44.6)), (16.4, 35), ((1.4, 24.6), (3.4, 3.6), (23, 3.6)), ((37.6, 3.6), (46.6, 15), (50, 34))),
                                                                          11.2, 8.8, [((44, 32.4), (56.4, 34.4), 1)])
S['*'] = Sign().fill((13.6, 70), (21.6, 70), (20, 43.4), (15.2, 43.4)).fill((3.6, 66.4), (.2, 59.2), (29.6, 46.8), (32.2, 52)).fill((31.6, 66.4), (35, 59.2), (5.6, 46.8), (3, 52))
S['#'] = Sign().fill((14.6, 67), (23.6, 67), (15.8, 0), (6.8, 0)).fill((34.6, 67), (43.6, 67), (35.8, 0), (26.8, 0)).fill((2.4, 49.4), (51, 50), (50, 42.2), (1.4, 41.6)).fill((.4, 25.2), (49, 25.8), (48, 18), (-.6, 17.4))
S['$'] = Sign().add(S['S']).fill((22, 77.6), (30.4, 77.6), (29.6, -9.4), (21.2, -9.4))
S['€'] = Sign().add(S['C'], 6).fill((0, 46), (43.6, 46.6), (42, 39), (.4, 38.4)).fill((0, 31), (41.4, 31.6), (39.8, 24), (.4, 23.4))
S['£'] = bar(Sign().pen(path((42, 54), ((37, 61.6), (32, 64.6), (26.6, 64.6)), ((18.4, 64.6), (14.4, 59), (14.4, 49.4)), ((14.4, 36), (17.6, 20), (5.6, 4))), 11.6, 9, [((43.4, 60.6), (36.4, 50.6), 0)]).fill((2, 8.6), (42.4, 9.4), (44, .2), (0, -.6)), 2, 36, 29.4, 8.2)
S['°'] = Sign().bowl(0, 43, 26, 69.4, 7.2, 6.6)
S['«'] = Sign().fill((14.6, 44.6), (22, 42.4), (11.4, 25.2), (22, 8), (14.6, 5.8), (0, 23), (0, 27.4)).fill((33.6, 44.6), (41, 42.4), (30.4, 25.2), (41, 8), (33.6, 5.8), (19, 23), (19, 27.4))
S['»'] = S['«'].mirrored(20.5)

# Letters of other languages that are more than a letter with a sign above it
PART = S['a'].without(29, -3, 60, 14)
S['ß'] = Sign().pen(path((6.2, 30), (6.2, 46), ((6.2, 59.4), (12.8, 64.8), (22.4, 64.8)), ((32, 64.8), (37.6, 60.4), (37.6, 53.2)), ((37.6, 45.6), (27.6, 44.4), (27.6, 37.6)), ((27.6, 30.2), (42.2, 29.4), (42.2, 15.6)), ((42.2, 7.6), (37, 3.4), (29.4, 3.4)),
                         ((25, 3.4), (20.6, 4.4), (15, 7.6))), 11.6, 8.8, [((17.2, -1), (20.4, 11), 1)]).fill((.4, 46), (12, 46), (11.8, .6), (2.4, -.6))
S['æ'] = Sign().add(PART).add(S['e'], 29)
S['œ'] = Sign().add(S['o']).add(S['e'], 37)
S['ø'] = Sign().add(S['o']).fill((39.4, 56.4), (46.6, 52.4), (8.6, -7.4), (1.4, -3.4))
S['Æ'] = Sign().fill((-.1, .3), (10.8, -.6), (47, 66.4), (33.4, 68)).fill((15, 25.4), (44, 26), (44, 17.8), (11, 17)).add(S['E'], 36)
S['Œ'] = Sign().add(S['O']).add(S['E'], 43)
S['Ø'] = Sign().add(S['O']).fill((46, 77), (54.4, 72.4), (12, -8.2), (3.6, -3.6))

# Signs above a letter, around X = 30 and for small letters, and the hook below. The app puts them in their place.
MARKS = {
    '´': Sign().fill((24, 55.2), (32, 53.6), (40.4, 66), (29.4, 68.2)),
    '˙': dot(Sign(), 30, 61.2),
    '¨': dot(dot(Sign(), 19.8, 61, 6.2), 40.2, 61, 6.2),
    '^': Sign().fill((16.4, 55), (25.6, 53.6), (30, 59.4), (34.4, 53.6), (43.6, 55), (35, 67.6), (25, 67.6)),
    '˜': Sign().pen(path((16, 55.6), ((19.6, 65.4), (24.8, 65), (30, 61.6)), ((35.2, 58.2), (40.4, 57.4), (44, 67.4))), 8, 7.2),
    '˚': Sign().bowl(19.6, 53.4, 40.4, 72.8, 6, 5.4),
    '¸': Sign().add(Sign().pen(path((1.4, 1), (.4, -3.4), ((7.4, -4.4), (10, -7.4), (9.4, -11)), ((8.6, -15.4), (3.4, -17.2), (-4.4, -15.6))), 7, 6.4), 27),
}
MARKS['`'] = MARKS['´'].mirrored(30)
S.update(MARKS)

# ---------------------------------------------------------------- from paint to outlines


def blurred(points, size):
    wave = np.fft.fftfreq(len(points))
    return np.real(np.fft.ifft(np.fft.fft(points, axis=0) * np.exp(-2 * (np.pi * wave * size / STEP) ** 2)[:, None], axis=0))


def even(points):
    """The same closed line with equal steps."""
    closed = np.vstack([points, points[:1]])
    way = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(closed, axis=0).T))])
    at = np.linspace(0, way[-1], max(24, int(way[-1] / STEP)), endpoint=False)
    return np.stack([np.interp(at, way, closed[:, i]) for i in (0, 1)], 1)


def smooth(points, size):
    reach = min(len(points) - 1, int(4 * size / STEP))
    longer = np.vstack([2 * points[0] - points[reach:0:-1], points, 2 * points[-1] - points[-2:-reach - 2:-1]])
    kernel = np.exp(-.5 * (np.arange(-reach, reach + 1) * STEP / size) ** 2)
    return np.stack([np.convolve(longer[:, i], kernel / kernel.sum(), 'valid') for i in (0, 1)], 1)


def corners(line, least):
    """Where the direction changes by more than `least` within three units."""
    count, near = len(line), int(1.5 / STEP)
    way = blurred(line, .55)
    way = np.roll(way, -1, 0) - np.roll(way, 1, 0)
    turn = np.unwrap(np.arctan2(way[:, 1], way[:, 0]))
    around = round((turn[-1] - turn[0]) / (2 * np.pi)) * 2 * np.pi
    turn = np.concatenate([turn[-near:] - around, turn, turn[:near] + around])
    change = np.abs(turn[2 * near:] - turn[:-2 * near])
    found = []
    for i in np.argsort(-change):
        if change[i] < least:
            break
        if all(min(abs(i - j), count - abs(i - j)) * STEP > 3.1 for j in found):
            found.append(i)
    return sorted(found)


def outline(sign, least=.74):
    """Closed lines around the ink. Where a hole is, they go the other way round."""
    shade = cv2.GaussianBlur(sign.ink.astype(np.float32) / 255, (0, 0), UNIT)
    across, down = (cv2.Sobel(shade, cv2.CV_32F, *way, ksize=3) / 8 for way in ((1, 0), (0, 1)))
    lines = []
    for edge in cv2.findContours((shade > .5).astype(np.uint8), cv2.RETR_CCOMP, cv2.CHAIN_APPROX_NONE)[0]:
        if cv2.contourArea(edge) < 8 * UNIT * UNIT:
            continue
        x, y = edge[:, 0].T
        rest = (.5 - shade[y, x]) / (across[y, x] ** 2 + down[y, x] ** 2 + 1e-9)
        line = even(blurred(even(np.stack([(x + rest * across[y, x]) / UNIT - LEFT, UP - (y + rest * down[y, x]) / UNIT], 1)), .35))
        found = corners(line, least)
        if not found:
            lines.append(blurred(line, 1.2))
            continue
        pieces = []
        for k, i in enumerate(found):
            length = (found[(k + 1) % len(found)] - i) % len(line) or len(line)
            away = int(min(2.1 / STEP, .3 * length))
            piece = line[np.arange(i + away, i + length - away + 1) % len(line)]
            middle = piece.mean(0)
            way = np.linalg.svd(piece - middle, full_matrices=False)[2][0]
            way *= np.sign(np.dot(way, piece[-1] - piece[0])) or 1
            if np.abs((piece - middle) @ np.array([-way[1], way[0]])).max() < .42:
                ends = (piece - middle) @ way
                pieces.append((np.array([middle + way * ends[0], middle + way * ends[-1]]), way, way))
                continue
            piece = smooth(piece, min(1.2, len(piece) * STEP / 8))
            cut = min(5, len(piece) // 6)
            reach = min(len(piece) - 1, cut + int(2.4 / STEP))
            first, last = piece[reach] - piece[cut], piece[-1 - cut] - piece[-1 - reach]
            pieces.append((piece[cut:len(piece) - cut], first / np.linalg.norm(first), last / np.linalg.norm(last)))
        whole = []
        for k, i in enumerate(found):
            (before, _, out), (after, into, _) = pieces[k - 1], pieces[k]
            cross, corner = np.array([out, -into]).T, None
            if abs(np.linalg.det(cross)) > .2:
                far = np.linalg.solve(cross, after[0] - before[-1])
                corner = before[-1] + out * far[0]
                if np.hypot(*(corner - line[i])) > 3.4 or far[0] < -1.2 or far[1] > 1.2:
                    corner = None
            if corner is None:
                push = line[i] - (before[-1] + after[0]) / 2
                corner = line[i] + push / (np.linalg.norm(push) + 1e-9) * .9
            whole += [corner[None], after]
        lines.append(np.vstack(whole))
    # A few points are enough: a tenth of a unit is a sixtieth of a pixel of the DS.
    return [np.round(cv2.approxPolyDP(line.astype(np.float32), .1, True)[:, 0] * 10).astype(int) for line in lines]


def outlines():
    return {sign: outline(drawing, .5 if sign == '1' else .74) for sign, drawing in S.items()}


def strokes(lines, zoom=4):
    """How thick the strokes are at the sides of a sign, and above and below. It is the middle one of all runs of ink, in tenths of a unit."""
    page = np.zeros((130 * zoom, 130 * zoom), np.uint8)
    cv2.fillPoly(page, [np.round((line / 10 + 30) * zoom).astype(np.int32) for line in lines], 1)
    found = []
    for ink, usual, most, limits in ((page, 116, 20, (108, 136)), (page.T, 86, 15, (80, 100))):
        edges = np.diff(np.pad(ink.astype(np.int8), ((0, 0), (1, 1))), axis=1)
        runs = (np.nonzero(edges == -1)[1] - np.nonzero(edges == 1)[1]) / zoom
        runs = runs[runs < most]  # a longer one lies along a stroke
        # Some signs only have slanted strokes or ends there.
        found.append(int(np.clip(round(float(np.median(runs)) * 10), *limits)) if len(runs) else usual)
    return found


def write(target):
    rows = ['// Made by tools/letters/alphabet.py. What they are is in Alphabet.h.\n']
    for sign, lines in sorted(outlines().items(), key=lambda item: ord(item[0])):
        text = '|'.join(' '.join(f'{x} {y}' for x, y in line) for line in lines)
        side, flat = strokes(lines)
        rows.append(f'{{0x{ord(sign):04x}, {side}, {flat}, "{text}"}},\n')
    target.write_text(''.join(rows), encoding='ascii', newline='\n')
    print(f'{len(S)} signs, {sum(map(len, rows)) // 1024} KB')


def picture(target, zoom=5, across=17):
    signs = list(outlines().items())
    sheet = np.full((-(-len(signs) // across) * 100 * zoom, across * 92 * zoom), 255, np.uint8)
    for i, (_, lines) in enumerate(signs):
        points = np.vstack(lines) / 10
        x, y = (i % across * 92 + 46 - (points[:, 0].min() + points[:, 0].max()) / 2) * zoom, (i // across * 100 + 78) * zoom
        cv2.fillPoly(sheet, [np.round(np.stack([x + line[:, 0] * zoom / 10, y - line[:, 1] * zoom / 10], 1) * 16).astype(np.int32) for line in lines], 0, cv2.LINE_AA, 4)
    cv2.imencode('.png', cv2.resize(sheet, None, fx=1 / zoom * 1, fy=1 / zoom * 1, interpolation=cv2.INTER_AREA))[1].tofile(target)


if __name__ == '__main__':
    picture(sys.argv[1]) if len(sys.argv) > 1 else write(TARGET)
