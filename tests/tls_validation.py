"""Exercise the POSIX relay WebSocket upgrade with a disposable local certificate."""
import base64
import hashlib
import os
from pathlib import Path
import socket
import ssl
import subprocess
import tempfile


def check(directory, address, trusted, expected):
    cert = str(directory / "cert.pem")
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(cert, directory / "key.pem")
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen()
        listener.settimeout(5)
        env = os.environ.copy()
        env["SSL_CERT_FILE"] = cert if trusted else str(directory / "absent")
        with subprocess.Popen(["./tls_test", address, str(listener.getsockname()[1])],
                              env=env, stderr=subprocess.PIPE) as client:
            conn, _ = listener.accept()
            with conn:
                conn.settimeout(5)
                try:
                    with context.wrap_socket(conn, server_side=True) as tls:
                        request = b""
                        while b"\r\n\r\n" not in request:
                            chunk = tls.recv(1024)
                            assert chunk
                            request += chunk
                        key = request.split(b"Sec-WebSocket-Key: ")[1].split(b"\r\n")[0]
                        accept = base64.b64encode(hashlib.sha1(
                            key + b"258EAFA5-E914-47DA-95CA-C5AB0DC85B11").digest())
                        tls.sendall(b"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\n"
                                    b"Connection: Upgrade\r\nSec-WebSocket-Accept: " + accept + b"\r\n\r\n")
                        tls.recv(1)
                except ssl.SSLError:
                    assert not expected
            _, error = client.communicate(timeout=5)
            assert client.returncode == (0 if expected else 1), error
            if not expected:
                assert b"TLS" in error, error


with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "1",
                    "-subj", "/CN=localhost", "-addext", "subjectAltName=DNS:localhost",
                    "-keyout", "key.pem", "-out", "cert.pem"], cwd=root,
                   check=True, stderr=subprocess.DEVNULL)
    check(root, "wss://localhost", True, True)
    check(root, "wss://localhost", False, False)
    check(root, "wss://127.0.0.1", True, False)
    print("TLS trust and hostname checks passed")
