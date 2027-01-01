#!/usr/bin/env python3
"""Exercise the standalone image decoder in Chromium with self-generated pixels."""
import argparse
import base64
import functools
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import shutil
import struct
import tempfile
import threading
import zlib

from playwright.sync_api import sync_playwright


def png_chunk(kind, data):
    return (struct.pack('>I', len(data)) + kind + data
            + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff))


def png_pixel():
    return (b'\x89PNG\r\n\x1a\n'
            + png_chunk(b'IHDR', struct.pack('>IIBBBBB', 1, 1, 8, 6, 0, 0, 0))
            + png_chunk(b'IDAT', zlib.compress(bytes([0, 17, 93, 201, 255])))
            + png_chunk(b'IEND', b''))


def gif_pixel():
    # One opaque indexed pixel, a two-entry palette and the LZW clear/pixel/end codes.
    return (b'GIF89a' + struct.pack('<HHBBB', 1, 1, 0x80, 0, 0)
            + bytes([23, 118, 201, 0, 0, 0]) + b'\x2c'
            + struct.pack('<HHHHB', 0, 0, 1, 1, 0)
            + bytes([2, 2, 0x44, 0x01, 0, 0x3b]))


class Handler(SimpleHTTPRequestHandler):
    extensions_map = {**SimpleHTTPRequestHandler.extensions_map,
                      '.wasm': 'application/wasm', '.mjs': 'text/javascript'}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--decoder-dir', type=Path, required=True,
                        help='Directory containing png-decoder.mjs and png-decoder.wasm')
    parser.add_argument('--browser-executable', type=Path,
                        help='Optional path to an installed Chromium executable')
    args = parser.parse_args()
    wrapper = Path(__file__).resolve().parent.parent / 'web/png-worker.mjs'
    with tempfile.TemporaryDirectory(prefix='png-worker-smoke-') as temporary:
        site = Path(temporary)
        shutil.copyfile(wrapper, site / wrapper.name)
        for name in ('png-decoder.mjs', 'png-decoder.wasm'):
            shutil.copyfile(args.decoder_dir / name, site / name)
        (site / 'index.html').write_text('<!doctype html><title>Generic image smoke</title>')
        handler = functools.partial(Handler, directory=str(site))
        with ThreadingHTTPServer(('127.0.0.1', 0), handler) as server:
            worker = threading.Thread(target=server.serve_forever, daemon=True)
            worker.start()
            try:
                with sync_playwright() as playwright:
                    options = {'headless': True, 'chromium_sandbox': True}
                    if args.browser_executable:
                        options['executable_path'] = str(args.browser_executable.resolve())
                    browser = playwright.chromium.launch(**options)
                    try:
                        page = browser.new_page()
                        page.goto(f'http://127.0.0.1:{server.server_port}/')
                        observed = page.evaluate("""async data => {
                            const send = (bytes64, width, height, gif=false) => new Promise((resolve,reject) => {
                                const w = new Worker(new URL('./png-worker.mjs', location.href), {type:'module'});
                                const end = (fn,value) => {clearTimeout(timer);w.terminate();fn(value);};
                                const timer = setTimeout(() => end(reject, new Error('Worker timeout')), 10000);
                                w.onmessage = e => end(resolve, e.data === null || e.data === false
                                    ? e.data : Array.from(e.data));
                                w.onerror = e => end(reject, new Error(e.message));
                                const bytes = Uint8Array.from(atob(bytes64), c => c.charCodeAt(0));
                                w.postMessage({bytes,width,height,gif,capacity:width*height*4});
                            });
                            return {pixel:await send(data.png,1,1),sizeMismatch:await send(data.png,2,1),
                                    gif:await send(data.gif,1,1,true)};
                        }""", {'png': base64.b64encode(png_pixel()).decode(),
                               'gif': base64.b64encode(gif_pixel()).decode()})
                        expected = {'pixel': [17, 93, 201, 255], 'sizeMismatch': None,
                                    'gif': [23, 118, 201, 255]}
                        if observed != expected:
                            raise AssertionError(f'Expected {expected}, got {observed}')
                        print('GENERIC_PNG_GIF_BROWSER_SMOKE_OK', observed)
                    finally:
                        browser.close()
            finally:
                server.shutdown()
                worker.join()


if __name__ == '__main__':
    main()
