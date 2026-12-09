#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# FMPC3000: 2026 FMPC3000 contributors
"""Screenshots of the web editor against its mock device (?mock=auto), for the intro's editor scene: headless Chrome
over the DevTools protocol (stdlib only).  shoot_editor.py BASE_URL OUT_DIR   (BASE_URL serves webapp/editor/)"""
import base64, json, os, socket, struct, subprocess, sys, time, urllib.request

CHROME = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"


class WS:
    def __init__(self, url):
        host, path = url[5:].split("/", 1)
        h, p = host.split(":")
        self.s = socket.create_connection((h, int(p)))
        key = base64.b64encode(os.urandom(16)).decode()
        self.s.send(f"GET /{path} HTTP/1.1\r\nHost: {host}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                    f"Sec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n".encode())
        buf = b""
        while b"\r\n\r\n" not in buf:
            buf += self.s.recv(4096)
        self.rest, self.n = buf.split(b"\r\n\r\n", 1)[1], 0

    def _read(self, k):
        while len(self.rest) < k:
            self.rest += self.s.recv(1 << 20)
        out, self.rest = self.rest[:k], self.rest[k:]
        return out

    def call(self, method, **params):
        self.n += 1
        msg = json.dumps({"id": self.n, "method": method, "params": params}).encode()
        hdr = bytes([0x81]) + (bytes([0x80 | len(msg)]) if len(msg) < 126 else bytes([0x80 | 126]) + struct.pack(">H", len(msg)))
        mask = os.urandom(4)
        self.s.send(hdr + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(msg)))
        while True:
            b0, b1 = self._read(2)
            ln = b1 & 127
            if ln == 126:
                ln = struct.unpack(">H", self._read(2))[0]
            elif ln == 127:
                ln = struct.unpack(">Q", self._read(8))[0]
            r = json.loads(self._read(ln))
            if r.get("id") == self.n:
                return r.get("result", r)


def main(base, out):
    os.makedirs(out, exist_ok=True)
    prof = os.path.join(out, ".profile")
    ch = subprocess.Popen([CHROME, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--remote-debugging-port=9333",
                           f"--user-data-dir={prof}", "--window-size=1440,900", "about:blank"],
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        for _ in range(50):
            try:
                tabs = json.load(urllib.request.urlopen("http://127.0.0.1:9333/json"))
                break
            except OSError:
                time.sleep(0.2)
        ws = WS([t for t in tabs if t["type"] == "page"][0]["webSocketDebuggerUrl"])
        ws.call("Emulation.setDeviceMetricsOverride", width=1440, height=900, deviceScaleFactor=2, mobile=False)
        ws.call("Page.navigate", url=base + "webapp/editor/?mock=auto#sound")
        time.sleep(7)
        fix = ("document.querySelector('#mockbar')?.setAttribute('hidden', ''); "   # the mock's own buttons out
               "for (const w = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT); w.nextNode();) "
               "w.currentNode.nodeValue = w.currentNode.nodeValue.replace('1.0.0 · Hortator', '0.1.0 · FMPC3000'); ")
        # (the mock names itself as Hortator 1.0.0; a real FM-1 on FMPC3000 reports FMPC3000 0.1.0)
        for tab in ("sound", "patterns"):
            ws.call("Runtime.evaluate", expression=f"document.querySelector('[role=tab]#tab-{tab}, [role=tab][data-tab={tab}]')?.click() "
                    f"|| [...document.querySelectorAll('[role=tab]')].find(t => t.textContent.trim().toLowerCase() == '{tab}')?.click(); "
                    "window.scrollTo(0, 0)")
            time.sleep(4)
            ws.call("Runtime.evaluate", expression=fix)
            time.sleep(0.5)
            png = base64.b64decode(ws.call("Page.captureScreenshot", format="png")["data"])
            open(os.path.join(out, f"{tab}.png"), "wb").write(png)
            print("shoot_editor:", tab)
    finally:
        ch.terminate()


if __name__ == "__main__":
    main(*sys.argv[1:])
