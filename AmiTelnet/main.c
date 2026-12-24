#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <proto/exec.h>
#include <proto/dos.h>

#include "ami_net.h"
#include "telnet.h"

#define AMI_TELNET_VERSION "1.0.0"
#define NETWORK_BUFFER_SIZE 4096
#define INPUT_BUFFER_SIZE 512

typedef struct {
    an_net network;
    int network_open;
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

static int interrupted(void);

static int send_all(client_context *client, const unsigned char *data, size_t length)
{
    size_t offset = 0;
    while (offset < length) {
        int result = an_write(&client->network, data + offset, length - offset);
        if (result == AMI_WANT_WRITE || result == AMI_WANT_READ) {
            if (interrupted()) {
                client->failed = 1;
                return -1;
            }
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
    client_context client;
    tn_state telnet;
    unsigned char network[NETWORK_BUFFER_SIZE];
    int interactive_input;
    int status = 1;
    int state;

    memset(&client, 0, sizeof(client));
    if (!an_open(&client.network)) {
        fprintf(stderr, "AmiTelnet: cannot open bsdsocket.library v4+; start your TCP/IP stack.\n");
        return 1;
    }
    client.network_open = 1;
    if (!an_connect_start(&client.network, hostname, port)) {
        fprintf(stderr, "AmiTelnet: cannot start connection to '%s'.\n", hostname);
        goto cleanup;
    }

    printf("AmiTelnet: connecting to %s:%u... (Ctrl-C to quit)\n", hostname, (unsigned)port);
    for (;;) {
        state = an_poll(&client.network);
        if (state == AMI_READY) break;
        if (state == AMI_ERROR || interrupted()) {
            fprintf(stderr, "AmiTelnet: connection failed or was interrupted (state %d, runtime %d, error %ld).\n",
                    state, (int)client.network.state, client.network.error);
            goto cleanup;
        }
    }

    printf("AmiTelnet: connected.\r\n");
    tn_init(&telnet, 80, 24);
    interactive_input = IsInteractive(Input());

    for (;;) {
        int received;

        if (interrupted()) {
            printf("\r\nAmiTelnet: interrupted.\r\n");
            status = 0;
            break;
        }

        received = an_read(&client.network, network, sizeof(network));
        if (received == AMI_EOF) {
            printf("\r\nAmiTelnet: connection closed by remote host.\r\n");
            status = 0;
            break;
        }
        if (received == AMI_ERROR) {
            fprintf(stderr, "AmiTelnet: receive failed (error %ld).\n", client.network.error);
            break;
        }
        if (received > 0 && tn_receive(&telnet, network, (size_t)received,
                                       display_sink, reply_sink, &client) != 0) {
            fprintf(stderr, "AmiTelnet: console or send failure.\n");
            break;
        }
        if (client.failed) break;

        if (WaitForChar(Input(), interactive_input ? 50000 : 1000) > 0 || !interactive_input) {
            unsigned char input[INPUT_BUFFER_SIZE];
            unsigned char encoded[INPUT_BUFFER_SIZE * 2];
            LONG count = Read(Input(), input, sizeof(input));
            size_t encoded_length;
            size_t i;

            if (count < 0) {
                fprintf(stderr, "AmiTelnet: console read failed.\n");
                break;
            }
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
                fprintf(stderr, "AmiTelnet: send failed (error %ld).\n", client.network.error);
                break;
            }
        }
    }

cleanup:
    if (client.network_open) an_close(&client.network);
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
