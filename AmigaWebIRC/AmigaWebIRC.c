/*
 * AmigaWebIRC 1.0
 * A small native IRC client for AmigaOS 3.1, 68040+.
 * TLS is provided by AmiSSL 6.x; plain TCP is also supported.
 */

#include <sys/socket.h>
#include <sys/filio.h>
#include <netdb.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <stdarg.h>

#include <exec/types.h>
#include <exec/libraries.h>
#include <intuition/intuition.h>
#include <intuition/gadgetclass.h>
#include <libraries/gadtools.h>
#include <graphics/text.h>
#include <utility/tagitem.h>

#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/gadtools.h>
#include <proto/graphics.h>
#include <proto/dos.h>
#define __NOLIBBASE__
#include <proto/utility.h>
#undef __NOLIBBASE__
#include <proto/amissl.h>
#include <proto/amisslmaster.h>
#include <proto/socket.h>
#include <clib/alib_protos.h>

#include <amissl/amissl.h>
#include <libraries/amisslmaster.h>
#include <libraries/amissl.h>

const char stack_size[] = "$STACK:65536";

#define APP_NAME       "AmigaWebIRC 1.0"
#define MAX_LINES      160
#define LINE_SIZE      192
#define INPUT_SIZE     240
#define SERVER_SIZE    128
#define NICK_SIZE      32
#define CHANNEL_SIZE   64
#define INBUF_SIZE     4096
#define OUTBUF_SIZE    8192

#define ID_CONNECT     1
#define ID_JOIN        2
#define ID_SEND        3
#define ID_SERVER      4
#define ID_PORT        5
#define ID_NICK        6
#define ID_CHANNEL     7
#define ID_INPUT       8
#define ID_TLS         9
#define ID_DISCONNECT 10

struct IntuitionBase *IntuitionBase;
struct GfxBase *GfxBase;
struct Library *GadToolsBase;
struct Library *SocketBase;
struct Library *UtilityBase;
struct Library *AmiSSLMasterBase;
struct Library *AmiSSLBase;
struct Library *AmiSSLExtBase;

static struct Window *win;
static struct Screen *screen;
static APTR visual_info;
static struct Gadget *glist;
static struct Gadget *g_server, *g_port, *g_nick, *g_channel;
static struct Gadget *g_input, *g_tls;

static int sock = -1;
static int connected = FALSE;
static int use_tls = TRUE;
static int amissl_ready = FALSE;
static int openssl_ready = FALSE;
static int join_after_welcome = FALSE;
static SSL_CTX *ssl_ctx;
static SSL *ssl;

static char server_name[SERVER_SIZE] = "irc.libera.chat";
static char nick_name[NICK_SIZE] = "AmigaUser";
static char channel_name[CHANNEL_SIZE] = "#amiga";
static char inbuf[INBUF_SIZE];
static int inbuf_used;
static char outbuf[OUTBUF_SIZE];
static int outbuf_used;

static char lines[MAX_LINES][LINE_SIZE];
static int line_start;
static int line_count;
static int log_dirty = TRUE;
static int log_left, log_top, log_width, log_height;

static void log_line(const char *text)
{
    int i, slot;
    char clean[LINE_SIZE];

    log_dirty = TRUE;
    if (!text)
        text = "";

    for (i = 0; i < LINE_SIZE - 1 && text[i]; i++) {
        unsigned char c = (unsigned char)text[i];
        clean[i] = (c >= 32 && c != 127) ? (char)c : ' ';
    }
    clean[i] = '\0';

    if (line_count < MAX_LINES) {
        slot = (line_start + line_count) % MAX_LINES;
        line_count++;
    } else {
        slot = line_start;
        line_start = (line_start + 1) % MAX_LINES;
    }
    strcpy(lines[slot], clean);
}

static void log_printf(const char *fmt, ...)
{
    char buffer[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, ap);
    va_end(ap);
    log_line(buffer);
}

static void redraw_log(void)
{
    int i, visible, first, index, y, maxchars;
    struct RastPort *rp;

    if (!win)
        return;

    log_dirty = FALSE;
    rp = win->RPort;
    SetDrMd(rp, JAM2);
    SetAPen(rp, 1);
    SetBPen(rp, 0);
    SetFont(rp, win->WScreen->Font);

    if (log_width > 0 && log_height > 0)
        EraseRect(rp, log_left, log_top,
                  log_left + log_width - 1, log_top + log_height - 1);

    visible = log_height / 10;
    if (visible > line_count)
        visible = line_count;
    first = line_count - visible;
    maxchars = log_width / 8;
    if (maxchars >= LINE_SIZE)
        maxchars = LINE_SIZE - 1;

    for (i = 0; i < visible; i++) {
        char saved;
        char *text;
        index = (line_start + first + i) % MAX_LINES;
        text = lines[index];
        saved = text[maxchars];
        text[maxchars] = '\0';
        y = log_top + 9 + i * 10;
        Move(rp, log_left + 2, y);
        Text(rp, text, (int)strlen(text));
        text[maxchars] = saved;
    }
}

static STRPTR gadget_text(struct Gadget *g)
{
    STRPTR value = NULL;
    if (g)
        GT_GetGadgetAttrs(g, win, NULL, GTST_String, &value, TAG_DONE);
    return value ? value : (STRPTR)"";
}

static void set_gadget_text(struct Gadget *g, const char *text)
{
    if (g)
        GT_SetGadgetAttrs(g, win, NULL, GTST_String, (STRPTR)text, TAG_DONE);
}

static int tls_checked(void)
{
    ULONG checked = 0;
    if (g_tls)
        GT_GetGadgetAttrs(g_tls, win, NULL, GTCB_Checked, &checked, TAG_DONE);
    return checked ? TRUE : FALSE;
}

static void copy_setting(char *dest, size_t size, STRPTR source)
{
    strncpy(dest, (const char *)source, size - 1);
    dest[size - 1] = '\0';
}

static int init_amissl(void)
{
    if (amissl_ready)
        return TRUE;

    AmiSSLMasterBase = OpenLibrary("amisslmaster.library", AMISSLMASTER_MIN_VERSION);
    if (!AmiSSLMasterBase) {
        log_line("TLS error: install AmiSSL 6.x (amisslmaster.library not found).");
        return FALSE;
    }

    if (OpenAmiSSLTags(AMISSL_CURRENT_VERSION,
                       AmiSSL_UsesOpenSSLStructs, FALSE,
                       AmiSSL_GetAmiSSLBase, (ULONG)&AmiSSLBase,
                       AmiSSL_GetAmiSSLExtBase, (ULONG)&AmiSSLExtBase,
                       AmiSSL_SocketBase, (ULONG)SocketBase,
                       AmiSSL_ErrNoPtr, (ULONG)&errno,
                       TAG_DONE) != 0) {
        log_line("TLS error: AmiSSL initialization failed.");
        CloseLibrary(AmiSSLMasterBase);
        AmiSSLMasterBase = NULL;
        return FALSE;
    }

    if (!openssl_ready) {
        OPENSSL_init_ssl(OPENSSL_INIT_SSL_DEFAULT |
                         OPENSSL_INIT_ADD_ALL_CIPHERS |
                         OPENSSL_INIT_ADD_ALL_DIGESTS, NULL);
        openssl_ready = TRUE;
    }

    amissl_ready = TRUE;
    log_line("AmiSSL initialized; certificate verification is mandatory.");
    return TRUE;
}

static void close_connection(void)
{
    if (ssl) {
        SSL_shutdown(ssl);
        SSL_free(ssl);
        ssl = NULL;
    }
    if (ssl_ctx) {
        SSL_CTX_free(ssl_ctx);
        ssl_ctx = NULL;
    }
    if (sock >= 0) {
        CloseSocket(sock);
        sock = -1;
    }
    connected = FALSE;
    join_after_welcome = FALSE;
    inbuf_used = 0;
    outbuf_used = 0;
}

static int net_queue_bytes(const char *data, int length)
{
    if (length <= 0)
        return TRUE;
    if (length > OUTBUF_SIZE - outbuf_used) {
        log_line("Outgoing queue full; message discarded.");
        return FALSE;
    }
    memcpy(outbuf + outbuf_used, data, length);
    outbuf_used += length;
    return TRUE;
}

static int net_queuef(const char *fmt, ...)
{
    char buffer[512];
    int len;
    va_list ap;

    if (!connected)
        return FALSE;

    va_start(ap, fmt);
    len = vsnprintf(buffer, sizeof(buffer) - 2, fmt, ap);
    va_end(ap);
    if (len < 0)
        return FALSE;
    if (len > (int)sizeof(buffer) - 3)
        len = (int)sizeof(buffer) - 3;
    buffer[len++] = '\r';
    buffer[len++] = '\n';
    buffer[len] = '\0';
    return net_queue_bytes(buffer, len);
}

static int net_flush(void)
{
    int written = 0;

    if (!connected || outbuf_used <= 0)
        return TRUE;

    if (ssl)
        written = SSL_write(ssl, outbuf, outbuf_used);
    else
        written = send(sock, outbuf, outbuf_used, 0);

    if (written > 0) {
        outbuf_used -= written;
        if (outbuf_used > 0)
            memmove(outbuf, outbuf + written, outbuf_used);
        return TRUE;
    }

    if (ssl) {
        int error = SSL_get_error(ssl, written);
        if (error == SSL_ERROR_WANT_READ || error == SSL_ERROR_WANT_WRITE)
            return TRUE;
    } else if (Errno() == EWOULDBLOCK || Errno() == EAGAIN) {
        return TRUE;
    }

    log_line("Connection lost while sending.");
    close_connection();
    return FALSE;
}

static void join_channel(void)
{
    if (!connected) {
        log_line("Connect to a server first.");
        return;
    }
    copy_setting(channel_name, sizeof(channel_name), gadget_text(g_channel));
    if (!channel_name[0]) {
        log_line("Enter a channel name first.");
        return;
    }
    if (channel_name[0] != '#' && channel_name[0] != '&') {
        memmove(channel_name + 1, channel_name, sizeof(channel_name) - 1);
        channel_name[0] = '#';
        channel_name[sizeof(channel_name) - 1] = '\0';
        set_gadget_text(g_channel, channel_name);
    }
    net_queuef("JOIN %s", channel_name);
    log_printf("Joining %s", channel_name);
}

static void process_irc_line(char *line)
{
    char *prefix = NULL, *command, *params, *text;
    char *nick = NULL;

    if (!line[0])
        return;

    if (!strncmp(line, "PING ", 5)) {
        net_queuef("PONG %s", line + 5);
        log_line("Server PING; PONG sent.");
        return;
    }

    if (line[0] == ':') {
        prefix = line + 1;
        command = strchr(prefix, ' ');
        if (!command) {
            log_line(line);
            return;
        }
        *command++ = '\0';
        nick = strchr(prefix, '!');
        if (nick)
            *nick = '\0';
        nick = prefix;
    } else {
        command = line;
    }

    params = strchr(command, ' ');
    if (params)
        *params++ = '\0';
    else
        params = (char *)"";

    if (!strcmp(command, "001")) {
        log_line("Server registration complete.");
        if (join_after_welcome) {
            join_after_welcome = FALSE;
            join_channel();
        }
        return;
    }

    if (!strcmp(command, "PRIVMSG") || !strcmp(command, "NOTICE")) {
        char *target = params;
        char *sep = strchr(params, ' ');
        if (sep) {
            *sep++ = '\0';
            text = sep;
            if (*text == ':')
                text++;
            if (!strcmp(command, "NOTICE"))
                log_printf("-%s- %s", nick ? nick : "server", text);
            else if (!strncmp(text, "\001ACTION ", 8)) {
                char *end;
                text += 8;
                end = strchr(text, '\001');
                if (end)
                    *end = '\0';
                log_printf("* %s %s", nick ? nick : "?", text);
            } else {
                log_printf("<%s:%s> %s", nick ? nick : "?", target, text);
            }
            return;
        }
    }

    /* Restore a readable form for numerics, JOIN/PART/KICK, and errors. */
    if (prefix) {
        char reconstructed[LINE_SIZE];
        snprintf(reconstructed, sizeof(reconstructed), "%s %s %s",
                 nick ? nick : prefix, command, params);
        log_line(reconstructed);
    } else {
        log_printf("%s %s", command, params);
    }
}

static void receive_bytes(const char *data, int length)
{
    int copy;

    while (length > 0) {
        copy = INBUF_SIZE - 1 - inbuf_used;
        if (copy > length)
            copy = length;
        memcpy(inbuf + inbuf_used, data, copy);
        inbuf_used += copy;
        data += copy;
        length -= copy;
        inbuf[inbuf_used] = '\0';

        for (;;) {
            char *newline = strchr(inbuf, '\n');
            int used;
            if (!newline)
                break;
            *newline = '\0';
            if (newline > inbuf && newline[-1] == '\r')
                newline[-1] = '\0';
            process_irc_line(inbuf);
            used = (int)(newline - inbuf) + 1;
            inbuf_used -= used;
            memmove(inbuf, inbuf + used, inbuf_used + 1);
        }

        if (inbuf_used >= INBUF_SIZE - 1) {
            log_line("Overlong IRC line discarded.");
            inbuf_used = 0;
        }
    }
}

static void net_receive(void)
{
    char buffer[1536];
    int count, rounds = 0;

    if (!connected)
        return;

    while (rounds++ < 8) {
        if (ssl)
            count = SSL_read(ssl, buffer, sizeof(buffer));
        else
            count = recv(sock, buffer, sizeof(buffer), 0);

        if (count > 0) {
            receive_bytes(buffer, count);
            continue;
        }

        if (ssl) {
            int error = SSL_get_error(ssl, count);
            if (error == SSL_ERROR_WANT_READ || error == SSL_ERROR_WANT_WRITE)
                break;
        } else if (count < 0 && (Errno() == EWOULDBLOCK || Errno() == EAGAIN)) {
            break;
        }

        log_line("Server closed the connection.");
        close_connection();
        break;
    }
}

static void connect_server(void)
{
    struct hostent *host;
    struct sockaddr_in addr;
    char port_text[16];
    long port;
    ULONG one = 1;

    if (connected)
        close_connection();

    copy_setting(server_name, sizeof(server_name), gadget_text(g_server));
    copy_setting(nick_name, sizeof(nick_name), gadget_text(g_nick));
    copy_setting(channel_name, sizeof(channel_name), gadget_text(g_channel));
    strncpy(port_text, (const char *)gadget_text(g_port), sizeof(port_text) - 1);
    port_text[sizeof(port_text) - 1] = '\0';
    port = strtol(port_text, NULL, 10);
    use_tls = tls_checked();

    if (!server_name[0] || !nick_name[0] || port < 1 || port > 65535) {
        log_line("Enter a valid server, nickname, and port (1-65535).");
        return;
    }
    if (use_tls && !init_amissl())
        return;

    log_printf("Resolving %s...", server_name);
    redraw_log();
    host = gethostbyname(server_name);
    if (!host) {
        log_line("Host lookup failed. Check your TCP/IP stack and DNS settings.");
        return;
    }

    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        log_line("Could not create a socket.");
        return;
    }

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((UWORD)port);
    addr.sin_len = (UBYTE)host->h_length;
    memcpy(&addr.sin_addr, host->h_addr, host->h_length);

    log_printf("Connecting to %s:%ld (%s)...", server_name, port,
         use_tls ? "TLS" : "plain TCP");
    redraw_log();
    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        log_line("TCP connection failed.");
        close_connection();
        return;
    }

    if (use_tls) {
        int result;
        ssl_ctx = SSL_CTX_new(TLS_client_method());
        if (!ssl_ctx) {
            log_line("TLS error: could not create SSL context.");
            close_connection();
            return;
        }
        SSL_CTX_set_min_proto_version(ssl_ctx, TLS1_2_VERSION);
        SSL_CTX_set_default_verify_paths(ssl_ctx);
        SSL_CTX_set_verify(ssl_ctx, SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT, NULL);

        ssl = SSL_new(ssl_ctx);
        if (!ssl) {
            log_line("TLS error: could not create SSL session.");
            close_connection();
            return;
        }
        SSL_set_fd(ssl, sock);
        SSL_set_tlsext_host_name(ssl, server_name);
        if (!X509_VERIFY_PARAM_set1_host(SSL_get0_param(ssl), server_name, 0)) {
            log_line("TLS error: could not configure hostname verification.");
            close_connection();
            return;
        }

        result = SSL_connect(ssl);
        if (result != 1) {
            long verify = SSL_get_verify_result(ssl);
            if (verify != X509_V_OK)
                log_printf("TLS certificate rejected: %s", X509_verify_cert_error_string(verify));
            else
                log_line("TLS handshake failed. The server may not support TLS on this port.");
            close_connection();
            return;
        }
        if (SSL_get_verify_result(ssl) != X509_V_OK) {
            log_line("TLS certificate verification failed.");
            close_connection();
            return;
        }
        log_printf("TLS connected: %s, %s", SSL_get_version(ssl), SSL_get_cipher(ssl));
    }

    if (IoctlSocket(sock, FIONBIO, (char *)&one) < 0) {
        log_line("Could not enable nonblocking socket mode.");
        close_connection();
        return;
    }

    connected = TRUE;
    join_after_welcome = TRUE;
    net_queuef("NICK %s", nick_name);
    net_queuef("USER %s 0 * :AmigaWebIRC 1.0", nick_name);
    net_flush();
    log_line("IRC registration sent.");
}

static void send_input(void)
{
    const char *input = (const char *)gadget_text(g_input);

    if (!input[0])
        return;
    if (!connected) {
        log_line("Not connected.");
        return;
    }

    if (input[0] == '/') {
        if (!strncmp(input, "/join ", 6)) {
            set_gadget_text(g_channel, input + 6);
            join_channel();
        } else if (!strncmp(input, "/nick ", 6)) {
            copy_setting(nick_name, sizeof(nick_name), (STRPTR)input + 6);
            set_gadget_text(g_nick, nick_name);
            net_queuef("NICK %s", nick_name);
        } else if (!strncmp(input, "/msg ", 5) && strchr(input + 5, ' ')) {
            net_queuef("PRIVMSG %s", input + 5);
            log_printf("-> %s", input + 5);
        } else if (!strncmp(input, "/me ", 4)) {
            net_queuef("PRIVMSG %s :\001ACTION %s\001", channel_name, input + 4);
            log_printf("* %s %s", nick_name, input + 4);
        } else if (!strncmp(input, "/raw ", 5)) {
            net_queuef("%s", input + 5);
        } else if (!strncmp(input, "/quit", 5)) {
            net_queuef("QUIT :%s", input[5] == ' ' ? input + 6 : "AmigaWebIRC");
            net_flush();
            close_connection();
        } else if (!strcmp(input, "/help")) {
            log_line("Commands: /join #channel, /msg target text, /nick name, /me action, /raw IRC, /quit [text]");
        } else {
            log_line("Unknown command. Use /help or /raw IRC-COMMAND.");
        }
    } else {
        if (!channel_name[0]) {
            log_line("Set a channel first.");
            return;
        }
        net_queuef("PRIVMSG %s :%s", channel_name, input);
        log_printf("<%s:%s> %s", nick_name, channel_name, input);
    }

    set_gadget_text(g_input, "");
    net_flush();
}

static struct Gadget *make_gadget(ULONG kind, struct Gadget *previous,
                                  WORD left, WORD top, WORD width, WORD height,
                                  char *text, ULONG id, ULONG flags,
                                  ULONG tag1, ULONG data1)
{
    struct NewGadget ng;
    memset(&ng, 0, sizeof(ng));
    ng.ng_LeftEdge = left;
    ng.ng_TopEdge = top;
    ng.ng_Width = width;
    ng.ng_Height = height;
    ng.ng_GadgetText = (UBYTE *)text;
    ng.ng_TextAttr = win->WScreen->Font;
    ng.ng_GadgetID = id;
    ng.ng_Flags = flags;
    ng.ng_VisualInfo = visual_info;
    return CreateGadget(kind, previous, &ng, tag1, data1, TAG_DONE);
}

static int open_interface(void)
{
    struct Gadget *gad = NULL;
    WORD bl, bt;

    screen = LockPubScreen(NULL);
    if (!screen)
        return FALSE;
    visual_info = GetVisualInfo(screen, TAG_DONE);
    if (!visual_info)
        return FALSE;

    win = OpenWindowTags(NULL,
        WA_PubScreen, screen,
        WA_Left, 10, WA_Top, 10,
        WA_InnerWidth, 620, WA_InnerHeight, 200,
        WA_Title, (ULONG)APP_NAME,
        WA_Flags, WFLG_DRAGBAR | WFLG_DEPTHGADGET | WFLG_CLOSEGADGET |
                  WFLG_ACTIVATE | WFLG_SMART_REFRESH | WFLG_NOCAREREFRESH,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_GADGETUP | IDCMP_REFRESHWINDOW,
        TAG_DONE);
    if (!win)
        return FALSE;

    bl = win->BorderLeft;
    bt = win->BorderTop;
    gad = (struct Gadget *)CreateContext(&glist);
    if (!gad)
        return FALSE;

    gad = make_gadget(STRING_KIND, gad, bl + 55, bt + 4, 220, 18,
                      "Server", ID_SERVER, 0, GTST_String, (ULONG)server_name);
    g_server = gad;
    if (gad) gad = make_gadget(STRING_KIND, gad, bl + 325, bt + 4, 55, 18,
                      "Port", ID_PORT, 0, GTST_String, (ULONG)"6697");
    g_port = gad;
    if (gad) gad = make_gadget(STRING_KIND, gad, bl + 435, bt + 4, 145, 18,
                      "Nick", ID_NICK, 0, GTST_String, (ULONG)nick_name);
    g_nick = gad;
    if (gad) gad = make_gadget(STRING_KIND, gad, bl + 55, bt + 26, 160, 18,
                      "Channel", ID_CHANNEL, 0, GTST_String, (ULONG)channel_name);
    g_channel = gad;
    if (gad) gad = make_gadget(BUTTON_KIND, gad, bl + 225, bt + 26, 72, 18,
                      "Connect", ID_CONNECT, 0, TAG_END, 0);
    if (gad) gad = make_gadget(BUTTON_KIND, gad, bl + 302, bt + 26, 58, 18,
                      "Join", ID_JOIN, 0, TAG_END, 0);
    if (gad) gad = make_gadget(BUTTON_KIND, gad, bl + 365, bt + 26, 82, 18,
                      "Disconnect", ID_DISCONNECT, 0, TAG_END, 0);
    if (gad) gad = make_gadget(CHECKBOX_KIND, gad, bl + 500, bt + 26, 80, 18,
                      "Use TLS", ID_TLS, PLACETEXT_RIGHT, GTCB_Checked, TRUE);
    g_tls = gad;
    if (gad) gad = make_gadget(STRING_KIND, gad, bl + 65, bt + 166, 453, 18,
                      "Message", ID_INPUT, 0, GTST_String, (ULONG)"");
    g_input = gad;
    if (gad) gad = make_gadget(BUTTON_KIND, gad, bl + 525, bt + 166, 85, 18,
                      "Send", ID_SEND, 0, TAG_END, 0);

    if (!gad)
        return FALSE;

    if (!AddGList(win, glist, 0, -1, NULL))
        return FALSE;
    RefreshGList(glist, win, NULL, -1);

    GT_SetGadgetAttrs(g_server, win, NULL, GTST_MaxChars, SERVER_SIZE - 1, TAG_DONE);
    GT_SetGadgetAttrs(g_port, win, NULL, GTST_MaxChars, 5, TAG_DONE);
    GT_SetGadgetAttrs(g_nick, win, NULL, GTST_MaxChars, NICK_SIZE - 1, TAG_DONE);
    GT_SetGadgetAttrs(g_channel, win, NULL, GTST_MaxChars, CHANNEL_SIZE - 1, TAG_DONE);
    GT_SetGadgetAttrs(g_input, win, NULL, GTST_MaxChars, INPUT_SIZE - 1, TAG_DONE);

    log_left = bl + 8;
    log_top = bt + 52;
    log_width = 604;
    log_height = 106;
    return TRUE;
}

static void layout_log(void)
{
    if (!win)
        return;
    log_left = win->BorderLeft + 8;
    log_top = win->BorderTop + 52;
    log_width = win->Width - win->BorderLeft - win->BorderRight - 16;
    log_height = win->Height - win->BorderTop - win->BorderBottom - 94;
    if (log_height < 30)
        log_height = 30;
    redraw_log();
}

static void close_interface(void)
{
    if (win) {
        if (glist)
            RemoveGList(win, glist, -1);
        if (glist)
            FreeGadgets(glist);
        glist = NULL;
        CloseWindow(win);
        win = NULL;
    }
    if (visual_info) {
        FreeVisualInfo(visual_info);
        visual_info = NULL;
    }
    if (screen) {
        UnlockPubScreen(NULL, screen);
        screen = NULL;
    }
}

int main(void)
{
    int running = TRUE;

    IntuitionBase = (struct IntuitionBase *)OpenLibrary("intuition.library", 37);
    GfxBase = (struct GfxBase *)OpenLibrary("graphics.library", 37);
    GadToolsBase = OpenLibrary("gadtools.library", 37);
    UtilityBase = OpenLibrary("utility.library", 37);
    SocketBase = OpenLibrary("bsdsocket.library", 4);

    if (!IntuitionBase || !GfxBase || !GadToolsBase || !UtilityBase || !SocketBase) {
        if (SocketBase) CloseLibrary(SocketBase);
        if (UtilityBase) CloseLibrary(UtilityBase);
        if (GadToolsBase) CloseLibrary(GadToolsBase);
        if (GfxBase) CloseLibrary((struct Library *)GfxBase);
        if (IntuitionBase) CloseLibrary((struct Library *)IntuitionBase);
        return RETURN_FAIL;
    }

    if (!open_interface()) {
        close_interface();
        CloseLibrary(SocketBase);
        CloseLibrary(UtilityBase);
        CloseLibrary(GadToolsBase);
        CloseLibrary((struct Library *)GfxBase);
        CloseLibrary((struct Library *)IntuitionBase);
        return RETURN_FAIL;
    }

    log_line("Welcome to AmigaWebIRC. TLS is on; port 6697 is the default.");
    log_line("For plain TCP, disable Use TLS and normally use port 6667.");
    log_line("Requires bsdsocket.library and, for TLS, AmiSSL 6.x.");
    layout_log();
    ActivateGadget(g_input, win, NULL);

    while (running) {
        struct IntuiMessage *msg;
        ULONG signals = 1UL << win->UserPort->mp_SigBit;

        if (connected) {
            fd_set readfds;
            struct timeval tv;
            FD_ZERO(&readfds);
            FD_SET(sock, &readfds);
            tv.tv_secs = 0;
            tv.tv_micro = 200000;
            WaitSelect(sock + 1, &readfds, NULL, NULL, &tv, &signals);
        } else {
            Wait(signals);
        }

        while ((msg = (struct IntuiMessage *)GetMsg(win->UserPort)) != NULL) {
            ULONG class = msg->Class;
            UWORD code = msg->Code;
            struct Gadget *gad = (struct Gadget *)msg->IAddress;
            ReplyMsg((struct Message *)msg);

            if (class == IDCMP_CLOSEWINDOW) {
                running = FALSE;
            } else if (class == IDCMP_REFRESHWINDOW) {
                RefreshGList(glist, win, NULL, -1);
                layout_log();
            } else if (class == IDCMP_GADGETUP) {
                switch (gad->GadgetID) {
                    case ID_CONNECT:
                        connect_server();
                        break;
                    case ID_JOIN:
                        join_channel();
                        net_flush();
                        break;
                    case ID_DISCONNECT:
                        if (connected) {
                            net_queuef("QUIT :AmigaWebIRC");
                            net_flush();
                            close_connection();
                            log_line("Disconnected.");
                        }
                        break;
                    case ID_SEND:
                    case ID_INPUT:
                        send_input();
                        ActivateGadget(g_input, win, NULL);
                        break;
                    case ID_SERVER:
                        ActivateGadget(g_port, win, NULL);
                        break;
                    case ID_PORT:
                        ActivateGadget(g_nick, win, NULL);
                        break;
                    case ID_NICK:
                        ActivateGadget(g_channel, win, NULL);
                        break;
                    case ID_CHANNEL:
                        join_channel();
                        net_flush();
                        break;
                    default:
                        break;
                }
            }
            (void)code;
        }

        if (connected) {
            net_receive();
            net_flush();
        }
        if (log_dirty)
            redraw_log();
    }

    if (connected)
        net_queuef("QUIT :AmigaWebIRC closing");
    net_flush();
    close_connection();
    close_interface();

    if (amissl_ready) {
        CloseAmiSSL();
        amissl_ready = FALSE;
    }
    if (AmiSSLMasterBase) CloseLibrary(AmiSSLMasterBase);
    if (SocketBase) CloseLibrary(SocketBase);
    if (UtilityBase) CloseLibrary(UtilityBase);
    if (GadToolsBase) CloseLibrary(GadToolsBase);
    if (GfxBase) CloseLibrary((struct Library *)GfxBase);
    if (IntuitionBase) CloseLibrary((struct Library *)IntuitionBase);
    return RETURN_OK;
}
