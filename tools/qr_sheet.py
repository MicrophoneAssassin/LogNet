# /// script
# requires-python = ">=3.12"
# dependencies = ["segno==1.6.6"]
# ///
"""Make a page to print, with a QR code that opens LogNet on this PC.

    uv run tools/qr_sheet.py
    uv run tools/qr_sheet.py --port 8046 --title "LogNet: table 2"

It writes .pio/qr/lognet-<port>.html. Open that in a browser and print it.
The code holds this PC's address, so make a new one if the address changes.
"""

import argparse
import html
import socket
from pathlib import Path

import segno

OUT = Path(__file__).resolve().parent.parent / ".pio" / "qr"

PAGE = """<!DOCTYPE html>
<html lang="en">
<meta charset="utf-8">
<title>{title}</title>
<style>
  @page {{ margin: 15mm; }}
  body {{ margin: 0 auto; max-width: 170mm; font: 16pt system-ui, sans-serif; text-align: center; color: #000; background: #fff; }}
  h1 {{ margin: 8mm 0; font: bold 40pt monospace; }}
  svg {{ display: block; width: 110mm; height: 110mm; margin: 4mm auto; }}
  p {{ margin: 5mm 0; }}
  .url {{ font: bold 20pt monospace; }}
  .line {{ display: inline-block; width: 70mm; height: 12mm; border-bottom: 1px solid #000; }}
</style>
<h1>{title}</h1>
<p><b>1.</b> Join our Wi-Fi: <span class="line"></span><br>Password: <span class="line"></span></p>
<p><b>2.</b> Scan this with your phone's camera</p>
{code}
<p class="url">{url}</p>
<p><b>3.</b> Type your name, pick a game and tap <b>Sit here</b></p>
</html>
"""


def own_address():
    """This PC's address on the home network. Nothing is sent to find it."""
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        probe.connect(("192.0.2.1", 9))
        return probe.getsockname()[0]


def main():
    parser = argparse.ArgumentParser(description="Make a QR code page for LogNet")
    parser.add_argument("--address", help="instead of this PC's own")
    parser.add_argument("--port", type=int, default=8045)
    parser.add_argument("--title", default="LogNet")
    args = parser.parse_args()

    url = f"http://{args.address or own_address()}:{args.port}/"
    code = segno.make(url, error="q", micro=False).svg_inline(border=4, omitsize=True)
    OUT.mkdir(parents=True, exist_ok=True)
    page = OUT / f"lognet-{args.port}.html"
    page.write_text(PAGE.format(title=html.escape(args.title), code=code, url=html.escape(url)), encoding="utf-8")
    print(f"{url}\n{page}")


if __name__ == "__main__":
    main()
