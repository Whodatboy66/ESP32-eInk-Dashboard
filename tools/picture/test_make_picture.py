"""Tests of tools/picture/make_picture.py (no network: the downloads are stubbed). Needs Pillow.
Run: python3 -m unittest discover -s tools/picture"""
import datetime
import io
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_picture as mp  # noqa: E402
from PIL import Image  # noqa: E402


def jpeg(w, h, color=128):
    buf = io.BytesIO()
    Image.new("RGB", (w, h), (color, color, color)).save(buf, "JPEG")
    return buf.getvalue()


class MakePictureTest(unittest.TestCase):
    def test_dither_size(self):
        # 800 x 452, 1 bit, rows of 100 bytes: what the device reads straight into its screen.
        data = mp.to_epaper(Image.open(io.BytesIO(jpeg(1200, 900))))
        self.assertEqual(len(data), mp.WIDTH // 8 * mp.HEIGHT)
        self.assertEqual(len(data), 45200)

    def test_letterbox(self):
        # A tall picture: centred, white (bit 0) left and right of it; 1 = black.
        data = mp.to_epaper(Image.open(io.BytesIO(jpeg(300, 900, color=0))))
        row = data[226 * 100:227 * 100]
        self.assertEqual(row[0], 0)    # white edge
        self.assertEqual(row[50], 0xFF)  # black middle

    def test_same_day_same_choice(self):
        works = [{"id": i, "title": "T%d" % i, "artist_title": "A", "image_id": "img%d" % i, "date_display": "1900"}
                 for i in range(40)]
        day = datetime.date(2026, 12, 4)
        a = mp.choose_artwork(day, lambda page: works)
        b = mp.choose_artwork(day, lambda page: works)
        self.assertEqual(a["id"], b["id"])
        c = mp.choose_artwork(day + datetime.timedelta(days=1), lambda page: works)
        self.assertIsNotNone(c)

    def test_prefers_the_screens_shape(self):
        works = [{"id": i, "title": "T", "image_id": "x", "thumbnail": {"width": 400 if i < 15 else 1600, "height": 900}}
                 for i in range(20)]
        for d in range(10):
            w = mp.choose_artwork(datetime.date(2026, 12, 1) + datetime.timedelta(days=d), lambda start: works)
            self.assertGreaterEqual(w["id"], 15)  # one of the five landscape ones

    def test_paper_is_white(self):
        data = mp.to_epaper(Image.open(io.BytesIO(jpeg(1600, 900, color=215))))
        self.assertEqual(sum(bin(b).count("1") for b in data), 0)

    def test_own_or_museum(self):
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, "boat.jpg"), "wb") as f:
                f.write(jpeg(400, 300))
            day = datetime.date(2026, 12, 4)
            self.assertEqual(mp.pick_source({"source": "own"}, d, day), "own")
            self.assertEqual(mp.pick_source({"source": "aic"}, d, day), "aic")
            shares = [mp.pick_source({"source": "mixed", "own_share": 0.3}, d, day + datetime.timedelta(days=i))
                      for i in range(200)]
            self.assertTrue(30 <= shares.count("own") <= 90)
        with tempfile.TemporaryDirectory() as empty:  # no own pictures: always the museum
            self.assertEqual(mp.pick_source({"source": "own"}, empty, datetime.date(2026, 12, 4)), "aic")

    def test_meta(self):
        meta = mp.meta_for({"title": "Fishing Craft", "artist_title": "Adolphe Appian", "date_display": "1878"},
                           datetime.date(2026, 12, 4), "aic")
        self.assertEqual(meta["title"], "Fishing Craft")
        self.assertEqual(meta["artist"], "Adolphe Appian, 1878")
        self.assertEqual(meta["date"], "2026-12-04")
        long_title = mp.meta_for({"title": "x" * 300, "artist_title": None}, datetime.date(2026, 12, 4), "aic")
        self.assertLessEqual(len(long_title["title"]), 80)
        self.assertEqual(long_title["artist"], "")


if __name__ == "__main__":
    unittest.main()
