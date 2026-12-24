#!/usr/bin/env python3
"""Static checks for native socket and TLS security policy."""
from pathlib import Path

root = Path(__file__).resolve().parents[1]
net = (root / "src/amiga_net.c").read_text()
tls = (root / "src/amiga_tls.c").read_text()

assert "gethostbyname_r" in net
assert "CreateNewProcTags" in net
assert "FIONBIO" in net
assert "EWOULDBLOCK" in net
assert "SSL_set_min_proto_version" in tls and "TLS1_2_VERSION" in tls
assert "SSL_set_tlsext_host_name" in tls
assert "X509_VERIFY_PARAM_set1_host" in tls
assert "SSL_VERIFY_PEER" in tls
assert "SSL_get_verify_result" in tls and "X509_V_OK" in tls
assert "SSL_ERROR_WANT_READ" in tls and "SSL_ERROR_WANT_WRITE" in tls
print("native TLS and resolver policy tests passed")
