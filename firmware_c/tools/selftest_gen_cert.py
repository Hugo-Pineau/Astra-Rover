<<<<<<< HEAD
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""selftest_gen_cert.py â€” valide les deux moteurs de gen_cert.py :
  1. genere un cert avec --force-pure-python dans un dossier temporaire ;
  2. charge cert+cle PEM dans un serveur ssl local (stdlib) ;
  3. s'y connecte en TLS en verifiant la chaine avec le cert comme cacert ;
  4. refait la meme chose avec les PEM generes par openssl (s'ils existent).
Retourne 0 si tout passe."""
import os
import socket
import ssl
import subprocess
import sys
import tempfile
import threading

HERE = os.path.dirname(os.path.abspath(__file__))
GEN = os.path.join(HERE, "gen_cert.py")


def roundtrip(cert_pem, key_pem, label):
    got = []

    def server(sock):
        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        ctx.load_cert_chain(cert_pem, key_pem)
        try:
            conn, _ = sock.accept()
            with ctx.wrap_socket(conn, server_side=True) as tls:
                data = tls.recv(1024)
                got.append((tls.version(), tls.cipher()[0], data))
                tls.sendall(b"pong\n")
        except Exception as e:  # noqa
            got.append(("ERR", str(e), b""))
        finally:
            sock.close()

    srv = socket.socket()
    srv.bind(("127.0.0.1", 0))
    srv.listen(1)
    port = srv.getsockname()[1]
    t = threading.Thread(target=server, args=(srv,), daemon=True)
    t.start()

    ctx = ssl.create_default_context(cafile=cert_pem)
    ctx.check_hostname = False  # CN=astra-rover, on se connecte par IP
    with socket.create_connection(("127.0.0.1", port), timeout=10) as raw:
        with ctx.wrap_socket(raw, server_hostname="astra-rover") as tls:
            tls.sendall(b"ping\n")
            resp = tls.recv(64)
    t.join(timeout=10)
    ver, cip, data = got[0]
    ok = (ver.startswith("TLS") and resp == b"pong\n" and data == b"ping\n")
    print("  [%s] %s : version=%s cipher=%s resp=%r -> %s"
          % (label, "OK" if ok else "ECHEC", ver, cip, resp, "VALIDE" if ok else "INVALIDE"))
    return ok


def main():
    ok = True
    with tempfile.TemporaryDirectory() as td:
        cert = os.path.join(td, "cert.pem")
        key = os.path.join(td, "key.pem")
        r = subprocess.run([sys.executable, GEN, "--force-pure-python",
                            "--out-header", os.path.join(td, "tls_cert.h"),
                            "--out-cert", cert, "--out-key", key],
                           capture_output=True, text=True)
        print(r.stdout.strip())
        if r.returncode != 0:
            print(r.stderr)
            return 1
        # le header C doit contenir les tableaux DER
        h = open(os.path.join(td, "tls_cert.h")).read()
        assert "tls_cert_der" in h and "tls_key_der" in h, "header C incomplet"
        print("  header C OK (%d octets)" % len(h))
        ok &= roundtrip(cert, key, "python pur")
    cert2 = os.path.join(HERE, "astra-rover-cert.pem")
    key2 = os.path.join(HERE, "astra-rover-key.pem")
    if os.path.isfile(cert2) and os.path.isfile(key2):
        ok &= roundtrip(cert2, key2, "openssl")
    else:
        print("  (PEM openssl absents, test openssl ignore)")
    print("SELFTEST %s" % ("OK" if ok else "ECHEC"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
=======
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""selftest_gen_cert.py â€” valide les deux moteurs de gen_cert.py :
  1. genere un cert avec --force-pure-python dans un dossier temporaire ;
  2. charge cert+cle PEM dans un serveur ssl local (stdlib) ;
  3. s'y connecte en TLS en verifiant la chaine avec le cert comme cacert ;
  4. refait la meme chose avec les PEM generes par openssl (s'ils existent).
Retourne 0 si tout passe."""
import os
import socket
import ssl
import subprocess
import sys
import tempfile
import threading

HERE = os.path.dirname(os.path.abspath(__file__))
GEN = os.path.join(HERE, "gen_cert.py")


def roundtrip(cert_pem, key_pem, label):
    got = []

    def server(sock):
        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        ctx.load_cert_chain(cert_pem, key_pem)
        try:
            conn, _ = sock.accept()
            with ctx.wrap_socket(conn, server_side=True) as tls:
                data = tls.recv(1024)
                got.append((tls.version(), tls.cipher()[0], data))
                tls.sendall(b"pong\n")
        except Exception as e:  # noqa
            got.append(("ERR", str(e), b""))
        finally:
            sock.close()

    srv = socket.socket()
    srv.bind(("127.0.0.1", 0))
    srv.listen(1)
    port = srv.getsockname()[1]
    t = threading.Thread(target=server, args=(srv,), daemon=True)
    t.start()

    ctx = ssl.create_default_context(cafile=cert_pem)
    ctx.check_hostname = False  # CN=astra-rover, on se connecte par IP
    with socket.create_connection(("127.0.0.1", port), timeout=10) as raw:
        with ctx.wrap_socket(raw, server_hostname="astra-rover") as tls:
            tls.sendall(b"ping\n")
            resp = tls.recv(64)
    t.join(timeout=10)
    ver, cip, data = got[0]
    ok = (ver.startswith("TLS") and resp == b"pong\n" and data == b"ping\n")
    print("  [%s] %s : version=%s cipher=%s resp=%r -> %s"
          % (label, "OK" if ok else "ECHEC", ver, cip, resp, "VALIDE" if ok else "INVALIDE"))
    return ok


def main():
    ok = True
    with tempfile.TemporaryDirectory() as td:
        cert = os.path.join(td, "cert.pem")
        key = os.path.join(td, "key.pem")
        r = subprocess.run([sys.executable, GEN, "--force-pure-python",
                            "--out-header", os.path.join(td, "tls_cert.h"),
                            "--out-cert", cert, "--out-key", key],
                           capture_output=True, text=True)
        print(r.stdout.strip())
        if r.returncode != 0:
            print(r.stderr)
            return 1
        # le header C doit contenir les tableaux DER
        h = open(os.path.join(td, "tls_cert.h")).read()
        assert "tls_cert_der" in h and "tls_key_der" in h, "header C incomplet"
        print("  header C OK (%d octets)" % len(h))
        ok &= roundtrip(cert, key, "python pur")
    cert2 = os.path.join(HERE, "astra-rover-cert.pem")
    key2 = os.path.join(HERE, "astra-rover-key.pem")
    if os.path.isfile(cert2) and os.path.isfile(key2):
        ok &= roundtrip(cert2, key2, "openssl")
    else:
        print("  (PEM openssl absents, test openssl ignore)")
    print("SELFTEST %s" % ("OK" if ok else "ECHEC"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
