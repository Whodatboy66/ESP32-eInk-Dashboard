#!/usr/bin/env python3
"""The picture of the day (stage 8 part D): a public-domain print or drawing from the Art Institute of
Chicago (open access, CC0), or one of the own pictures in pictures/own/, made into what the e-paper shows.

  python3 tools/picture/make_picture.py OUT_DIR [YYYY-MM-DD]

Writes OUT_DIR/picture.bin (800 x 452, 1 bit, rows of 100 bytes, MSB first, 1 = black: the device reads
it straight into its screen) and OUT_DIR/picture.json ({"title", "artist", "date", "source", "build"}).
The day decides the choice, so a rerun on the same day gives the same picture. Settings:
pictures/config.json ({"source": "mixed" | "own" | "aic", "own_share": 0.3}). Needs Pillow.
"""
import datetime
import hashlib
import io
import json
import os
import random
import sys
import time
import urllib.request

from PIL import Image, ImageOps

WIDTH, HEIGHT = 800, 452
HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
OWN_DIR = os.path.join(REPO, "pictures", "own")
CONFIG = os.path.join(REPO, "pictures", "config.json")
AGENT = "ESP32-eInk-Dashboard picture of the day (github.com/Whodatboy66/ESP32-eInk-Dashboard)"
AIC_SEARCH = "https://api.artic.edu/api/v1/artworks/search"
AIC_IMAGE = "https://www.artic.edu/iiif/2/%s/full/843,/0/default.jpg"
# Works that turn into black and white well: lines and hatching, not colour fields.
KINDS = ["print", "drawing", "woodcut", "etching", "engraving", "lithograph"]
MAX_ID = 250000  # the catalogue's ids reach about this far (the API serves only 1,000 hits per query, so
                 # the day picks a starting id and takes one of the next 20 matching works)
OWN_EXT = (".jpg", ".jpeg", ".png", ".webp")
PAPER = 205       # tones at or above this are paper (after the contrast stretch)
SCREEN_RATIO = WIDTH / HEIGHT


def rng_for(day, salt=""):
    seed = int(hashlib.sha256((day.isoformat() + salt).encode()).hexdigest()[:12], 16)
    return random.Random(seed)


def to_epaper(img):
    """Grayscale, fit inside 800 x 452 on white, contrast stretched, Floyd-Steinberg to 1 bit."""
    img = ImageOps.exif_transpose(img).convert("L")
    img.thumbnail((WIDTH, HEIGHT), Image.LANCZOS)
    img = ImageOps.autocontrast(img, cutoff=1)
    # The paper: light tones white (else Floyd-Steinberg turns old paper into a field of dots).
    img = img.point(lambda v: 255 if v >= PAPER else v * 255 // PAPER)
    page = Image.new("L", (WIDTH, HEIGHT), 255)
    page.paste(img, ((WIDTH - img.width) // 2, (HEIGHT - img.height) // 2))
    bw = page.convert("1")  # Floyd-Steinberg
    raw = bw.tobytes()      # 1 = white in Pillow: inverted, the device's 1 is black
    return bytes(b ^ 0xFF for b in raw)


def http_json(url, body):
    req = urllib.request.Request(url, data=json.dumps(body).encode(), method="POST",
                                 headers={"Content-Type": "application/json", "AIC-User-Agent": AGENT, "User-Agent": AGENT})
    with urllib.request.urlopen(req, timeout=30) as r:
        return json.load(r)


def http_bytes(url):
    req = urllib.request.Request(url, headers={"AIC-User-Agent": AGENT, "User-Agent": AGENT})
    with urllib.request.urlopen(req, timeout=60) as r:
        return r.read()


def aic_from(start_id):
    """The first 20 public-domain prints and drawings with a picture, from start_id on."""
    query = {"query": {"bool": {"must": [{"term": {"is_public_domain": True}},
                                          {"terms": {"classification_title.keyword": KINDS}},
                                          {"exists": {"field": "image_id"}},
                                          {"range": {"id": {"gte": start_id}}}]}},
             "sort": [{"id": "asc"}], "fields": ["id", "title", "artist_title", "image_id", "date_display", "thumbnail"], "limit": 20}
    return http_json(AIC_SEARCH, query).get("data", [])


def choose_artwork(day, fetch_from=aic_from):
    """The day's work: a starting id and an entry chosen by the date (from the start when nothing follows)."""
    r = rng_for(day, "aic")
    works = [w for w in fetch_from(r.randint(0, MAX_ID)) if w.get("image_id")]
    if not works:
        works = [w for w in fetch_from(0) if w.get("image_id")]
    if not works:
        return None
    # The five closest to the screen's shape (landscape fills it; a portrait leaves wide white sides).
    works.sort(key=lambda w: abs(aspect(w) - SCREEN_RATIO))
    return r.choice(works[:5])


def aspect(work):
    thumb = work.get("thumbnail") or {}
    w, h = thumb.get("width") or 0, thumb.get("height") or 0
    return w / h if w and h else 1.0


def own_pictures(folder):
    if not os.path.isdir(folder):
        return []
    return sorted(f for f in os.listdir(folder) if f.lower().endswith(OWN_EXT))


def pick_source(config, folder, day):
    """"own", or "aic" (the museum); "mixed" takes an own picture on own_share of the days."""
    if not own_pictures(folder):
        return "aic"
    source = config.get("source", "mixed")
    if source in ("own", "aic"):
        return source
    return "own" if rng_for(day, "source").random() < float(config.get("own_share", 0.3)) else "aic"


def meta_for(work, day, source):
    artist = work.get("artist_title") or ""
    if artist and work.get("date_display"):
        artist = "%s, %s" % (artist, work["date_display"])
    return {"title": (work.get("title") or "")[:80], "artist": artist[:80], "date": day.isoformat(), "source": source,
            "build": int(time.time())}


def make(out_dir, day):
    config = {}
    if os.path.exists(CONFIG):
        with open(CONFIG, encoding="utf-8") as f:
            config = json.load(f)
    source = pick_source(config, OWN_DIR, day)
    if source == "own":
        files = own_pictures(OWN_DIR)
        name = files[rng_for(day, "own").randrange(len(files))]
        img = Image.open(os.path.join(OWN_DIR, name))
        work = {"title": os.path.splitext(name)[0].replace("_", " "), "artist_title": ""}
    else:
        work = choose_artwork(day)
        if not work:
            raise SystemExit("no artwork found")
        img = Image.open(io.BytesIO(http_bytes(AIC_IMAGE % work["image_id"])))
    data = to_epaper(img)
    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(out_dir, "picture.bin"), "wb") as f:
        f.write(data)
    with open(os.path.join(out_dir, "picture.json"), "w", encoding="utf-8") as f:
        json.dump(meta_for(work, day, source), f, ensure_ascii=False)
    print("%s: %s (%s)" % (day, work.get("title"), source))


def main(argv):
    if not argv:
        raise SystemExit(__doc__)
    day = datetime.date.fromisoformat(argv[1]) if len(argv) > 1 else datetime.datetime.now(datetime.timezone.utc).date()
    make(argv[0], day)


if __name__ == "__main__":
    main(sys.argv[1:])
