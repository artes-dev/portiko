"""Loopback TLS test double for the explicit cloud provider flow."""

import json
import ssl
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
import sys

work = Path(sys.argv[1])


class Handler(BaseHTTPRequestHandler):
    def do_POST(self):
        assert self.path == "/v1/chat/completions"
        assert self.headers["Authorization"] == "Bearer fixture-only"
        raw = self.rfile.read(int(self.headers["Content-Length"]))
        assert all(word not in raw for word in [b"alpha.txt", b"zeta.txt", bytes(work)])
        payload = json.loads(raw)
        assert payload["model"] == "test-model"
        assert len(payload["messages"]) == 2
        assert "creation date" in payload["messages"][1]["content"]
        content = json.dumps({"action": "number", "order": "created"})
        body = json.dumps({"choices": [{"message": {"content": content}}]}).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)
        with (work / "sent").open("a") as log:
            print("ok", file=log)


server = HTTPServer(("127.0.0.1", 0), Handler)
context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
context.load_cert_chain(work / "cert.pem", work / "key.pem")
server.socket = context.wrap_socket(server.socket, server_side=True)
(work / "config/Bloodfile/Bloodfile.conf").write_text(
    f"[General]\nmode=3\ncloudUrl=https://127.0.0.1:{server.server_port}/v1/chat/completions\ncloudModel=test-model\n"
)
server.serve_forever()
