from http.server import HTTPServer, BaseHTTPRequestHandler
from urllib.parse import parse_qs
from pathlib import Path
import socket
import time
import secrets

TOKEN = secrets.token_hex(32)
SOCK = Path(__file__).resolve().parents[1] / "build/clipboard.sock"

class Handler(BaseHTTPRequestHandler):
    def page(self, message=""):
        html = f"""
        <!DOCTYPE html>
        <html lang="fr">
        <meta charset="UTF-8">
        <title>Tesseryx Clipboard</title>
        <style>
        body {{
            background: #080d18;
            color: #e2e8f0;
            font-family: Arial, sans-serif;
            max-width: 650px;
            margin: 80px auto;
            padding: 20px;
        }}
        h1 {{ color: #38bdf8; }}
        textarea {{
            box-sizing: border-box;
            width: 100%;
            height: 100px;
            background: #111827;
            color: white;
            border: 1px solid #334155;
            border-radius: 8px;
            padding: 15px;
        }}
        button {{
            background: #38bdf8;
            color: #080d18;
            padding: 12px 25px;
            border: none;
            border-radius: 8px;
            cursor: pointer;
        }}
        </style>
        <h1>TESSERYX OS</h1>
        <h2>Clipboard Manager</h2>
        <form method="POST" action="/">
            <input type="hidden" name="token" value="{TOKEN}">
            <textarea name="text" maxlength="63"
                placeholder="Colle ton texte ici"
                required></textarea>
            <p>63 caracteres ASCII maximum.</p>
            <button type="submit">Paste into Tesseryx</button>
        </form>
        <p>{message}</p>
        </html>
        """
        data = html.encode("utf-8")
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        self.page()

    def do_POST(self):
        try:
            size = int(self.headers.get("Content-Length", "0"))
            if not 0 < size <= 2048:
                self.send_error(400)
                return

            form = parse_qs(self.rfile.read(size).decode())
            if not secrets.compare_digest(
                form.get("token", [""])[0], TOKEN
            ):
                self.send_error(403)
                return

            text = form.get("text", [""])[0]

            if not 1 <= len(text) <= 63 or any(
                not 32 <= ord(c) <= 126 for c in text
            ):
                self.page("Texte invalide.")
                return

            with socket.socket(socket.AF_UNIX) as s:
                s.settimeout(3)
                s.connect(str(SOCK))

                for byte in text.encode("ascii"):
                    s.sendall(bytes([byte]))
                    time.sleep(0.03)

            self.page("Texte transmis avec succes.")

        except Exception:
            self.page("Erreur de connexion avec Tesseryx.")

print("Tesseryx Clipboard Manager: port 6081")
HTTPServer(("127.0.0.1", 6081), Handler).serve_forever()
