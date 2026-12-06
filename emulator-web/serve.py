#!/usr/bin/env python3
"""Serve emulator-web with an application/wasm MIME type, then open a browser."""
import http.server
import os
import webbrowser

ROOT = os.path.dirname(os.path.abspath(__file__))
os.chdir(ROOT)


class Handler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {
        **getattr(http.server.SimpleHTTPRequestHandler, "extensions_map", {}),
        ".wasm": "application/wasm",
        ".js": "text/javascript",
        ".mjs": "text/javascript",
        ".html": "text/html",
    }

    def do_GET(self):
        if self.path == "/":
            self.path = "/board.html"
        super().do_GET()

    def end_headers(self):
        self.send_header("Cache-Control", "no-cache")
        super().end_headers()


def make_server():
    for port in range(8080, 8091):
        try:
            return http.server.ThreadingHTTPServer(("127.0.0.1", port), Handler)
        except OSError:
            continue
    raise SystemExit("Could not listen on 127.0.0.1 ports 8080-8090.")


def main():
    server = make_server()
    port = server.server_port
    url = "http://127.0.0.1:%d/board.html" % port
    print("LifeRing emulator")
    print(url)
    print("Folder", ROOT)
    print("Press Ctrl+C to stop.")
    webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print()
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
