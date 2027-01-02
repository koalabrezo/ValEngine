"""A website with what is in a folder, on this computer, to try the workshop without the internet. Only for tests.
   python tests/fake_workshop.py <port> <folder>
Names choose how it behaves: "slow" in one sends it little by little, "cut" stops in the middle, and redirect/<name> sends to <name>, as GitHub does."""
import mimetypes, pathlib, sys, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import unquote, urlsplit

ROOT = pathlib.Path(sys.argv[2]).resolve()


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        path = unquote(urlsplit(self.path).path).lstrip("/")
        if path.startswith("redirect/"):
            self.send_response(302)
            self.send_header("Location", "/" + path[len("redirect/"):])
            self.send_header("Content-Length", "0")
            return self.end_headers()
        file = (ROOT / path).resolve()
        if file.is_dir():
            file /= "index.html"
        if not file.is_relative_to(ROOT) or not file.is_file():
            self.send_response(404)
            self.send_header("Content-Length", "0")
            return self.end_headers()
        data = file.read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", mimetypes.guess_type(file.name)[0] or "application/octet-stream")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        try:
            if "cut" in file.name:
                return self.wfile.write(data[:len(data) // 2])
            step = 1 << 16 if "slow" in file.name else len(data) or 1
            for at in range(0, len(data), step):
                self.wfile.write(data[at:at + step])
                if step < len(data):
                    time.sleep(.1)
        except OSError:
            pass  # the game stopped the download

    def log_message(self, *args):
        pass


mimetypes.add_type("text/javascript", ".js")
ThreadingHTTPServer(("127.0.0.1", int(sys.argv[1])), Handler).serve_forever()
