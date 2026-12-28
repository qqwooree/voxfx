#!/usr/bin/env python3
"""A file server on a bad day, for testing the launcher: busy_server.py <folder> <port>

  /ok/<file>     as it should be
  /busy/<file>   the first two answers are "too many requests"
  /cut/<file>    as busy, and the connection breaks after every 3 MB (it can go on from any place)
"""
import collections, http.server, os, sys, threading

root, port = sys.argv[1], int(sys.argv[2])
hits, lock = collections.Counter(), threading.Lock()


class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        _, mode, name = self.path.split("/", 2)
        with lock:
            hits[self.path] += 1
            n = hits[self.path]
        if mode != "ok" and n <= 2:
            self.send_response(429)
            self.send_header("Retry-After", "1")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        with open(os.path.join(root, os.path.basename(name)), "rb") as f:
            data = f.read()
        wanted = self.headers.get("Range")
        start = int(wanted[6:-1]) if wanted else 0
        self.send_response(206 if wanted else 200)
        if wanted:
            self.send_header("Content-Range", f"bytes {start}-{len(data) - 1}/{len(data)}")
        self.send_header("Content-Length", str(len(data) - start))
        self.end_headers()
        self.wfile.write(data[start:start + 3_000_000] if mode == "cut" else data[start:])


http.server.ThreadingHTTPServer(("127.0.0.1", port), Handler).serve_forever()
