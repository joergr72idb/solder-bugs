#!/usr/bin/env python3
"""The high score server of Solder Bugs: keeps the scores of all machines in one list.

    server/scores.py [--port 6560] [--bind ADDRESS] [--file scores.json]

Only Python itself is needed. The game sends one plain HTTP request after a game and gets the list as text:

    GET /add?n=ABC&s=180&m=c64      adds a score:  "PLACE 3", then the ten best
    GET /top                        the ten best:  " 1 ABC 000180 C64" ... (at most 30 characters a line)
    GET /                           the same as a web page

For your own network: there is no password and no protection against made-up scores. Everybody who reaches
the port can add scores, but nothing else: names are 3 letters, only the best 1000 are kept.
"""
import argparse
import html
import json
import os
import re
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlsplit

KEEP = 1000
SHOWN = 10


class Scores:
    def __init__(self, path):
        self.path, self.lock, self.list = path, threading.Lock(), []
        if os.path.exists(path):
            with open(path, encoding="utf-8") as f:
                self.list = json.load(f)

    def add(self, name, score, machine):
        """returns the place (from 1): behind those who had the same score before"""
        with self.lock:
            place = sum(1 for e in self.list if e["score"] >= score)
            self.list.insert(place, {"name": name, "score": score, "machine": machine,
                                     "time": time.strftime("%Y-%m-%d %H:%M")})
            del self.list[KEEP:]
            tmp = self.path + ".new"                    # never a half-written file
            with open(tmp, "w", encoding="utf-8") as f:
                json.dump(self.list, f, indent=1)
            os.replace(tmp, self.path)
        return place + 1

    def top(self):
        with self.lock:
            return self.list[:SHOWN]


def text(entries):
    return "".join(f"{i:2} {e['name']} {e['score']:06} {e['machine'].upper()}"[:30] + "\n"
                   for i, e in enumerate(entries, 1))


def page(entries):
    rows = "".join(f"<tr><td>{i}<td>{html.escape(e['name'])}<td>{e['score']}<td>{html.escape(e['machine'])}"
                   f"<td>{html.escape(e['time'])}" for i, e in enumerate(entries, 1))
    return ("<!DOCTYPE html><html lang=en><meta charset=utf-8><meta name=viewport content='width=device-width'>"
            "<meta http-equiv=refresh content=10><title>Solder Bugs</title><style>body{background:#000;color:#eee;"
            "font:1.2em monospace;text-align:center}h1{color:#f55}table{margin:auto}td{padding:.2em .8em}"
            "tr:first-child td{color:#fd2}</style><h1>SOLDER BUGS</h1><table>"
            + (rows or "<tr><td>no scores yet") + "</table></html>")


class Handler(BaseHTTPRequestHandler):
    timeout = 10                                        # a silent client does not block for ever
    scores = None

    def do_GET(self):
        url = urlsplit(self.path)
        kind = "text/plain; charset=us-ascii"
        if url.path == "/add":
            q = parse_qs(url.query)
            name, score, machine = (q.get(k, [""])[0] for k in "nsm")
            name = name.upper()
            if not (re.fullmatch("[A-Z]{3}", name) and re.fullmatch("[0-9]{1,6}", score)
                    and re.fullmatch("[A-Za-z0-9-]{1,12}", machine)):
                return self.answer(400, kind, "BAD REQUEST\n")
            place = self.scores.add(name, int(score), machine.lower())
            print(f"{time.strftime('%H:%M:%S')} {name} {int(score)} {machine.lower()}: place {place}", flush=True)
            return self.answer(200, kind, f"PLACE {place}\n" + text(self.scores.top()))
        if url.path == "/top":
            return self.answer(200, kind, text(self.scores.top()))
        if url.path == "/":
            return self.answer(200, "text/html; charset=utf-8", page(self.scores.top()))
        return self.answer(404, kind, "NOT FOUND\n")

    def answer(self, code, kind, body):
        """HTTP/1.0 with the shortest header: the 8-bit machines read all of it"""
        data = body.encode()
        self.wfile.write(f"HTTP/1.0 {code} {'OK' if code == 200 else 'ERROR'}\r\nContent-Type: {kind}\r\n\r\n".encode()
                         + data)

    def log_message(self, *args):
        pass


def main():
    p = argparse.ArgumentParser(description="The high score server of Solder Bugs")
    p.add_argument("--port", type=int, default=6560)
    p.add_argument("--bind", default="", help="only this address of the computer (default: all)")
    p.add_argument("--file", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "scores.json"))
    a = p.parse_args()
    Handler.scores = Scores(a.file)
    with ThreadingHTTPServer((a.bind, a.port), Handler) as s:
        print(f"Solder Bugs scores on port {a.port}, kept in {a.file} (Ctrl+C ends)", flush=True)
        try:
            s.serve_forever()
        except KeyboardInterrupt:
            sys.exit(0)


if __name__ == "__main__":
    main()
