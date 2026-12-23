#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#include <proto/exec.h>
#include <proto/dos.h>
#include <sys/filio.h>
#include <proto/bsdsocket.h>

#include "telnet.h"

#define AMI_TELNET_VERSION "1.0.0"
#define NETWORK_BUFFER_SIZE 4096
#define INPUT_BUFFER_SIZE 512

struct Library *SocketBase = NULL;

typedef struct {
    int socket;
    int failed;
} client_context;

static void usage(FILE *stream)
{
    fprintf(stream,
            "Usage: AmiTelnet [-p port] [-e] host\n"
            "  -p port  TCP port (default: 23)\n"
            "  -e       always echo typed input locally\n"
            "  --help   show this help\n"
            "  --version  show version\n");
}

static int display_sink(const unsigned char *data, size_t length, void *context)
{
    client_context *client = (client_context *)context;
    LONG written = Write(Output(), (CONST APTR)data, (LONG)length);
    if (written != (LONG)length) {
        client->failed = 1;
        return -1;
    }
    return 0;
}

static int send_all(client_context *client, const unsigned char *data, size_t length)
{
    size_t offset = 0;
    while (offset < length) {
        LONG result = send(client->socket, (CONST APTR)(data + offset),
                           (LONG)(length - offset), 0);
        if (result < 0 && (Errno() == EWOULDBLOCK || Errno() == EINTR)) {
            Delay(1);
            continue;
        }
        if (result <= 0) {
            client->failed = 1;
            return -1;
        }
        offset += (size_t)result;
    }
    return 0;
}

static int reply_sink(const unsigned char *data, size_t length, void *context)
{
    return send_all((client_context *)context, data, length);
}

static int interrupted(void)
{
    return (SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C) != 0;
}

static int run_client(const char *hostname, unsigned short port, int force_echo)
{
    struct hostent *host;
    struct sockaddr_in address;
    client_context client;
    tn_state telnet;
    unsigned char network[NETWORK_BUFFER_SIZE];
    ULONG nonblocking = 1;
    int interactive_input;
    int status = 1;

    client.socket = -1;
    client.failed = 0;

    SocketBase = OpenLibrary((CONST_STRPTR)"bsdsocket.library", 4);
    if (!SocketBase) {
        fprintf(stderr, "AmiTelnet: cannot open bsdsocket.library v4+; start your TCP/IP stack.\n");
        return 1;
    }

    host = gethostbyname((CONST_STRPTR)hostname);
    if (!host || host->h_addrtype != AF_INET || host->h_length != 4 ||
        !host->h_addr_list || !host->h_addr_list[0]) {
        fprintf(stderr, "AmiTelnet: cannot resolve host '%s'.\n", hostname);
        goto cleanup;
    }

    client.socket = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (client.socket < 0) {
        fprintf(stderr, "AmiTelnet: socket failed (error %ld).\n", (long)Errno());
        goto cleanup;
    }

    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    memcpy(&address.sin_addr, host->h_addr_list[0], 4);

    printf("AmiTelnet: connecting to %s:%u... (Ctrl-C to quit)\n", hostname, (unsigned)port);
    if (connect(client.socket, (struct sockaddr *)&address, sizeof(address)) < 0) {
        fprintf(stderr, "AmiTelnet: connect failed (error %ld).\n", (long)Errno());
        goto cleanup;
    }

    printf("AmiTelnet: connected.\r\n");
    tn_init(&telnet, 80, 24);
    interactive_input = IsInteractive(Input());
    if (IoctlSocket(client.socket, FIONBIO, &nonblocking) < 0) {
        fprintf(stderr, "AmiTelnet: cannot enable non-blocking I/O (error %ld).\n",
                (long)Errno());
        goto cleanup;
    }

    for (;;) {
        LONG received;

        if (interrupted()) {
            printf("\r\nAmiTelnet: interrupted.\r\n");
            status = 0;
            break;
        }

        received = recv(client.socket, network, sizeof(network), 0);
        if (received == 0) {
            printf("\r\nAmiTelnet: connection closed by remote host.\r\n");
            status = 0;
            break;
        }
        if (received < 0) {
            LONG error = Errno();
            if (error != EWOULDBLOCK && error != EINTR) {
                fprintf(stderr, "AmiTelnet: receive failed (error %ld).\n", (long)error);
                break;
            }
        } else if (tn_receive(&telnet, network, (size_t)received,
                              display_sink, reply_sink, &client) != 0 || client.failed) {
            fprintf(stderr, "AmiTelnet: console or send failure.\n");
            break;
        }

        if (!interactive_input || WaitForChar(Input(), 50000) > 0) {
            unsigned char input[INPUT_BUFFER_SIZE];
            unsigned char encoded[INPUT_BUFFER_SIZE * 2];
            LONG count = Read(Input(), input, sizeof(input));
            size_t encoded_length;
            size_t i;

            if (count < 0) {
                fprintf(stderr, "AmiTelnet: console read failed.\n");
                break;
            }
            if (!interactive_input && count == 0) Delay(1);
            encoded_length = tn_encode_input(input, (size_t)count,
                                             encoded, sizeof(encoded));
            if (count > 0 && encoded_length == 0) {
                fprintf(stderr, "AmiTelnet: input encoding failed.\n");
                break;
            }
            if (force_echo || !telnet.remote_echo) {
                for (i = 0; i < (size_t)count; ++i) {
                    if (display_sink(input + i, 1, &client) != 0) break;
                }
            }
            if (!client.failed && send_all(&client, encoded, encoded_length) != 0) {
                fprintf(stderr, "AmiTelnet: send failed (error %ld).\n", (long)Errno());
                break;
            }
        }
    }

cleanup:
    if (client.socket >= 0) CloseSocket(client.socket);
    if (SocketBase) {
        CloseLibrary(SocketBase);
        SocketBase = NULL;
    }
    return status;
}

int main(int argc, char **argv)
{
    const char *hostname = NULL;
    unsigned long port = 23;
    int force_echo = 0;
    int i;

    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--version") == 0) {
            printf("AmiTelnet %s (68040/68060, AmigaOS 3.1)\n", AMI_TELNET_VERSION);
            return 0;
        }
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            usage(stdout);
            return 0;
        }
        if (strcmp(argv[i], "-e") == 0) {
            force_echo = 1;
            continue;
        }
        if (strcmp(argv[i], "-p") == 0) {
            char *end;
            if (++i >= argc) {
                fprintf(stderr, "AmiTelnet: -p requires a port.\n");
                return 2;
            }
            port = strtoul(argv[i], &end, 10);
            if (*argv[i] == '\0' || *end != '\0' || port == 0 || port > 65535) {
                fprintf(stderr, "AmiTelnet: invalid port '%s'.\n", argv[i]);
                return 2;
            }
            continue;
        }
        if (argv[i][0] == '-') {
            fprintf(stderr, "AmiTelnet: unknown option '%s'.\n", argv[i]);
            return 2;
        }
        if (hostname) {
            fprintf(stderr, "AmiTelnet: only one host may be specified.\n");
            return 2;
        }
        hostname = argv[i];
    }

    if (!hostname) {
        fprintf(stderr, "AmiTelnet: a host is required.\n");
        usage(stderr);
        return 2;
    }
    return run_client(hostname, (unsigned short)port, force_echo);
}
