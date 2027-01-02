"""Puts the page, the sound code and the wasm into one file: python3 build.py drip.wasm drip.html"""
import base64, pathlib, sys

here = pathlib.Path(__file__).parent
wasm = base64.b64encode(pathlib.Path(sys.argv[1]).read_bytes()).decode()
page = (here / "page.html").read_text().replace("/*SOUND*/", (here / "sound.js").read_text()).replace("/*DSP*/", (here / "dsp.js").read_text()).replace("/*TAPES*/", (here / "tapes.js").read_text()).replace("/*WASM*/", wasm)
pathlib.Path(sys.argv[2]).write_text(page)
