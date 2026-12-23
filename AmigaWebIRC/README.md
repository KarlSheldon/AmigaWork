# AmigaWebIRC 1.0

Native AmigaOS 3.1 IRC client with a GadTools/Intuition interface, TCP or TLS, SNI, CA certificate-chain and hostname verification, PING/PONG, channel join, private messages, notices, ACTION, and `/join`, `/msg`, `/nick`, `/me`, `/raw`, `/quit`, and `/help` commands.

Requirements: 68040+/FPU, `bsdsocket.library` v4+, and AmiSSL 6.x for TLS. The complete package contains `AmigaWebIRC.c`, the executable, AmiSSL runtime/SDK archives, and build instructions. The binary has been cross-compiled and target-inspected; network operation still needs testing on the intended Amiga TCP/IP stack.
