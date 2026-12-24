#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/filio.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <netdb.h>

#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/bsdsocket.h>
#include <dos/dostags.h>

#include "ami_net.h"

struct Library *SocketBase = NULL;
static unsigned socket_users;

typedef struct an_dns_job {
    struct Message message;
    struct MsgPort *port;
    struct Library *parent_socket;
    char host[256];
    unsigned char address[4];
    int ok;
} an_dns_job;

static an_dns_job *volatile active_dns;
static int begin_connect(an_net *net);

static void dns_entry(void)
{
    an_dns_job *job = active_dns;
    struct Library *dns_socket;
    struct hostent storage;
    struct hostent *host;
    char scratch[4096];
    LONG error = 0;
    if (!job) return;
    dns_socket = OpenLibrary((CONST_STRPTR)"bsdsocket.library", 4);
    if (dns_socket) {
        SocketBase = dns_socket;
        host = gethostbyname_r((STRPTR)job->host, &storage, scratch, sizeof(scratch), &error);
        if (host && host->h_addrtype == AF_INET && host->h_length == 4 &&
            host->h_addr_list && host->h_addr_list[0]) {
            memcpy(job->address, host->h_addr_list[0], 4);
            job->ok = 1;
        }
        SocketBase = job->parent_socket;
        CloseLibrary(dns_socket);
    }
    PutMsg(job->port, &job->message);
}

static void dns_cleanup(an_net *net)
{
    an_dns_job *job = (an_dns_job *)net->dns_job;
    if (!job) return;
    if (active_dns == job) active_dns = NULL;
    if (job->port) DeleteMsgPort(job->port);
    free(job);
    net->dns_job = NULL;
    net->dns_port = NULL;
}

static int dns_finished(an_net *net)
{
    an_dns_job *job = (an_dns_job *)net->dns_job;
    struct Message *message;
    int ok;
    if (!job) return 0;
    message = GetMsg(job->port);
    if (!message) return -1;
    ok = message == &job->message && job->ok;
    if (ok) {
        memcpy(net->address, job->address, 4);
        net->resolved = 1;
    }
    dns_cleanup(net);
    return ok;
}

static int resolve(an_net *net, const char *host, unsigned short port, int automatic)
{
    an_dns_job *job;
    in_addr_t numeric;
    size_t length;
    if (!net || !net->opened || !host || !port) return 0;
    length = strlen(host);
    if (!length || length >= sizeof(net->host) || net->dns_job) return 0;
    if (net->socket_fd >= 0) {
        CloseSocket(net->socket_fd);
        net->socket_fd = -1;
    }
    an_tls_close(net);
    strcpy(net->host, host);
    net->port = port;
    net->auto_connect = automatic;
    net->resolved = 0;
    net->error = 0;
    net->state = AN_RESOLVING;
    numeric = inet_addr((STRPTR)host);
    if (numeric != (in_addr_t)INADDR_NONE || strcmp(host, "255.255.255.255") == 0) {
        memcpy(net->address, &numeric, 4);
        net->resolved = 1;
        return 1;
    }
    if (active_dns) {
        net->state = AN_FAILED;
        return 0;
    }
    job = (an_dns_job *)calloc(1, sizeof(*job));
    if (!job) {
        net->state = AN_FAILED;
        return 0;
    }
    job->port = CreateMsgPort();
    if (!job->port) {
        free(job);
        net->state = AN_FAILED;
        return 0;
    }
    strcpy(job->host, host);
    job->parent_socket = SocketBase;
    job->message.mn_Node.ln_Type = NT_MESSAGE;
    job->message.mn_Length = sizeof(*job);
    net->dns_job = job;
    net->dns_port = job->port;
    active_dns = job;
    if (!CreateNewProcTags(NP_Entry, (ULONG)&dns_entry,
                           NP_Name, (ULONG)"AmiRuntime DNS",
                           NP_StackSize, 16384UL, TAG_DONE)) {
        dns_cleanup(net);
        net->state = AN_FAILED;
        return 0;
    }
    return 1;
}

int an_resolve_start(an_net *net, const char *host, unsigned short port)
{
    return resolve(net, host, port, 0);
}

int an_connect_start(an_net *net, const char *host, unsigned short port)
{
    return resolve(net, host, port, 1);
}

static int begin_connect(an_net *net)
{
    struct sockaddr_in address;
    ULONG nonblocking = 1;
    int result;
    if (!net || !net->opened || !net->resolved) return AMI_ERROR;
    net->socket_fd = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (net->socket_fd < 0) {
        net->error = Errno();
        net->state = AN_FAILED;
        return AMI_ERROR;
    }
    if (IoctlSocket(net->socket_fd, FIONBIO, &nonblocking) < 0) {
        net->error = Errno();
        net->state = AN_FAILED;
        return AMI_ERROR;
    }
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(net->port);
    memcpy(&address.sin_addr, net->address, 4);
    result = (int)connect(net->socket_fd, (struct sockaddr *)&address, sizeof(address));
    if (result == 0) {
        net->state = AN_READY;
        return AMI_READY;
    }
    net->error = Errno();
    if (net->error == EINPROGRESS || net->error == EWOULDBLOCK || net->error == EINTR) {
        net->state = AN_CONNECTING;
        return AMI_PENDING;
    }
    net->state = AN_FAILED;
    return AMI_ERROR;
}

int an_open(an_net *net)
{
    if (!net) return 0;
    memset(net, 0, sizeof(*net));
    net->socket_fd = -1;
    if (!SocketBase) SocketBase = OpenLibrary((CONST_STRPTR)"bsdsocket.library", 4);
    if (!SocketBase) return 0;
    ++socket_users;
    net->opened = 1;
    net->io.context = net;
    return 1;
}

int an_poll(an_net *net)
{
    if (!net || !net->opened) return AMI_ERROR;
    switch (net->state) {
    case AN_RESOLVING:
        if (!net->resolved) {
            int status = dns_finished(net);
            if (status < 0) return AMI_PENDING;
            if (!status) {
                net->state = AN_FAILED;
                return AMI_ERROR;
            }
        }
        if (net->auto_connect) return begin_connect(net);
        net->state = AN_CONNECT_READY;
        return AMI_READY;
    case AN_CONNECT_READY:
        return AMI_READY;
    case AN_CONNECTING: {
        fd_set writes;
        struct timeval timeout;
        LONG selected;
        LONG socket_error = 0;
        socklen_t error_size = sizeof(socket_error);
        FD_ZERO(&writes);
        FD_SET(net->socket_fd, &writes);
        memset(&timeout, 0, sizeof(timeout));
        selected = WaitSelect(net->socket_fd + 1, NULL, &writes, NULL, &timeout, NULL);
        if (selected < 0) {
            net->error = Errno();
            if (net->error == EINTR) return AMI_PENDING;
            if (net->error == EOPNOTSUPP) {
                selected = 1;
            } else {
                net->state = AN_FAILED;
                return AMI_ERROR;
            }
        }
        if (!selected) return AMI_PENDING;
        if (getsockopt(net->socket_fd, SOL_SOCKET, SO_ERROR, &socket_error, &error_size) < 0) {
            net->error = Errno();
            net->state = AN_FAILED;
            return AMI_ERROR;
        }
        if (socket_error == EINPROGRESS || socket_error == EWOULDBLOCK) return AMI_PENDING;
        if (socket_error) {
            net->error = socket_error;
            net->state = AN_FAILED;
            return AMI_ERROR;
        }
        net->state = AN_READY;
        return AMI_READY;
    }
    case AN_TLS:
        return an_tls_poll(net);
    case AN_READY:
        return AMI_READY;
    case AN_IDLE:
    case AN_FAILED:
    default:
        return AMI_ERROR;
    }
}

int an_read(an_net *net, void *data, size_t capacity)
{
    LONG result;
    if (!net || !net->opened || net->state != AN_READY || (!data && capacity)) return AMI_ERROR;
    if (!capacity) return 0;
    if (net->tls_active) return an_tls_read(net, data, capacity);
    result = recv(net->socket_fd, data, capacity > 0x7fffffffUL ? 0x7fffffff : (LONG)capacity, 0);
    if (result > 0) return (int)result;
    if (!result) return AMI_EOF;
    net->error = Errno();
    if (net->error == EWOULDBLOCK || net->error == EINTR) return AMI_WANT_READ;
    return AMI_ERROR;
}

int an_write(an_net *net, const void *data, size_t size)
{
    LONG result;
    if (!net || !net->opened || net->state != AN_READY || (!data && size)) return AMI_ERROR;
    if (!size) return 0;
    if (net->tls_active) return an_tls_write(net, data, size);
    result = send(net->socket_fd, (APTR)data, size > 0x7fffffffUL ? 0x7fffffff : (LONG)size, 0);
    if (result > 0) return (int)result;
    if (!result) return AMI_ERROR;
    net->error = Errno();
    if (net->error == EWOULDBLOCK || net->error == EINTR) return AMI_WANT_WRITE;
    return AMI_ERROR;
}

static int transport_resolve(void *context, const char *host, unsigned short port)
{
    return an_resolve_start((an_net *)context, host, port);
}

static int transport_connect(void *context)
{
    return begin_connect((an_net *)context) != AMI_ERROR;
}

static int transport_tls(void *context, const char *host)
{
    return an_tls_start((an_net *)context, host);
}

static int transport_poll(void *context)
{
    return an_poll((an_net *)context);
}

static int transport_read(void *context, void *data, size_t capacity)
{
    return an_read((an_net *)context, data, capacity);
}

static int transport_write(void *context, const void *data, size_t size)
{
    return an_write((an_net *)context, data, size);
}

static void transport_close(void *context)
{
    an_close((an_net *)context);
}

ami_transport *an_transport(an_net *net)
{
    if (!net || !net->opened) return NULL;
    net->io.resolve_start = transport_resolve;
    net->io.connect_start = transport_connect;
    net->io.tls_start = transport_tls;
    net->io.poll = transport_poll;
    net->io.read = transport_read;
    net->io.write = transport_write;
    net->io.close = transport_close;
    return &net->io;
}

void an_close(an_net *net)
{
    if (!net) return;
    if (net->dns_job) {
        an_dns_job *job = (an_dns_job *)net->dns_job;
        WaitPort(job->port);
        (void)GetMsg(job->port);
        dns_cleanup(net);
    }
    an_tls_close(net);
    if (net->opened && net->socket_fd >= 0) CloseSocket(net->socket_fd);
    if (net->opened && socket_users) {
        --socket_users;
        if (!socket_users && SocketBase) {
            CloseLibrary(SocketBase);
            SocketBase = NULL;
        }
    }
    memset(net, 0, sizeof(*net));
    net->socket_fd = -1;
}
