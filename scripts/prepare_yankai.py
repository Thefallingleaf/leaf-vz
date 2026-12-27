"""Install unmodified local build assets from the official DongFangDaKai ZIP."""
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile
import argparse

url = "https://fonts.alibabadesign.com/AlimamaDongFangDaKai.zip"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("zip", type=Path, help="Download from " + url)
target = Path(__file__).resolve().parents[1] / "mod_source" / "embedded"
with ZipFile(parser.parse_args().zip) as z:
    face = z.read("AlimamaDongFangDaKai-Regular.ttf")
    notice = z.read("LICENSE.txt")
if sha256(face).hexdigest() != "43cf72cc77355fc17f8d148de871435f0beae1aacf3127076c498d3374c46598":
    parser.error("unexpected DongFangDaKai TTF")
if sha256(notice).hexdigest() != "d5c5a2e3deb6e800bdd902441904d6e3f7cf247e0f755a92124b7517aa38831a":
    parser.error("unexpected DongFangDaKai notice")
(target / "yankai.ttf").write_bytes(face)
(target / "yankai-license.txt").write_bytes(notice)
