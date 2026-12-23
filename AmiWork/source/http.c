#include "http.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdarg.h>
#include <sys/socket.h>
#include <netdb.h>

#include <proto/exec.h>
#include <proto/socket.h>
#include <proto/amissl.h>
#include <proto/amisslmaster.h>
#include <amissl/amissl.h>
#include <libraries/amisslmaster.h>
#include <libraries/amissl.h>

#define HTTP_HEAD_LIMIT 32768U
#define HTTP_LINE_LIMIT 8192U
#define HTTP_REDIRECT_LIMIT 5

struct Library *SocketBase = NULL;
struct Library *AmiSSLMasterBase;
struct Library *AmiSSLBase;
struct Library *AmiSSLExtBase;

static int http_error(char *error, size_t size, const char *format, ...)
{
    va_list args;
    if (error && size) {
        va_start(args, format);
        vsnprintf(error, size, format, args);
        va_end(args);
    }
    return 0;
}

static int http_ci_equal(const char *left, const char *right)
{
    while (*left && *right) {
        unsigned char a = (unsigned char)*left++;
        unsigned char b = (unsigned char)*right++;
        if (a >= 'A' && a <= 'Z') a = (unsigned char)(a + ('a' - 'A'));
        if (b >= 'A' && b <= 'Z') b = (unsigned char)(b + ('a' - 'A'));
        if (a != b) return 0;
    }
    return *left == *right;
}

static int http_ci_contains(const char *text, const char *word)
{
    size_t length = strlen(word);
    while (*text) {
        size_t i = 0;
        while (i < length && text[i]) {
            unsigned char a = (unsigned char)text[i];
            unsigned char b = (unsigned char)word[i];
            if (a >= 'A' && a <= 'Z') a = (unsigned char)(a + ('a' - 'A'));
            if (b >= 'A' && b <= 'Z') b = (unsigned char)(b + ('a' - 'A'));
            if (a != b) break;
            ++i;
        }
        if (i == length) return 1;
        ++text;
    }
    return 0;
}

int http_parse_url(const char *text, http_url *url)
{
    const char *host_start;
    const char *host_end;
    const char *path;
    const char *port_start;
    size_t host_length;
    unsigned long port = 443;

    if (!text || !url || strncmp(text, "https://", 8) != 0)
        return 0;
    memset(url, 0, sizeof(*url));
    host_start = text + 8;
    host_end = host_start;
    while (*host_end && *host_end != '/' && *host_end != ':') {
        unsigned char ch = (unsigned char)*host_end;
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
              (ch >= '0' && ch <= '9') || ch == '.' || ch == '-'))
            return 0;
        ++host_end;
    }
    host_length = (size_t)(host_end - host_start);
    if (!host_length || host_length >= sizeof(url->host) || host_start[0] == '-' ||
        host_end[-1] == '-')
        return 0;
    memcpy(url->host, host_start, host_length);
    url->host[host_length] = '\0';
    if (*host_end == ':') {
        char *end;
        port_start = host_end + 1;
        if (!*port_start)
            return 0;
        errno = 0;
        port = strtoul(port_start, &end, 10);
        if (errno || end == port_start || *end != '/' || !*end || !port || port > 65535) {
            if (*end && *end != '/')
                return 0;
        }
        if (errno || end == port_start || (*end && *end != '/') || !port || port > 65535)
            return 0;
        host_end = end;
    }
    path = *host_end ? host_end : "/";
    if (strlen(path) >= sizeof(url->path))
        return 0;
    strcpy(url->path, path);
    url->port = (unsigned short)port;
    return 1;
}

static char *http_trim(char *text)
{
    char *end;
    while (*text == ' ' || *text == '\t')
        ++text;
    end = text + strlen(text);
    while (end > text && (end[-1] == ' ' || end[-1] == '\t'))
        --end;
    *end = '\0';
    return text;
}

int http_parse_response_head(const char *head, http_response *response)
{
    char *copy;
    char *line;
    int ok = 0;

    if (!head || !response)
        return 0;
    memset(response, 0, sizeof(*response));
    response->content_length = -1;
    copy = (char *)malloc(strlen(head) + 1U);
    if (!copy)
        return 0;
    strcpy(copy, head);
    line = copy;
    if (strncmp(line, "HTTP/1.", 7) != 0)
        goto done;
    if (sscanf(line, "HTTP/1.%*1s %d", &response->status) != 1 ||
        response->status < 100 || response->status > 999)
        goto done;
    line = strstr(line, "\r\n");
    if (!line)
        goto done;
    line += 2;
    while (*line && !(line[0] == '\r' && line[1] == '\n')) {
        char *next = strstr(line, "\r\n");
        char *name;
        char *value;
        if (!next)
            goto done;
        *next = '\0';
        name = line;
        value = strchr(name, ':');
        if (!value)
            goto done;
        *value++ = '\0';
        value = http_trim(value);
        if (http_ci_equal(name, "Content-Length")) {
            char *end;
            long length;
            errno = 0;
            length = strtol(value, &end, 10);
            if (errno || end == value || *end || length < 0)
                goto done;
            response->content_length = length;
        } else if (http_ci_equal(name, "Transfer-Encoding")) {
            if (http_ci_contains(value, "chunked"))
                response->chunked = 1;
        } else if (http_ci_equal(name, "Location")) {
            if (strlen(value) >= sizeof(response->location))
                goto done;
            strcpy(response->location, value);
        }
        line = next + 2;
    }
    ok = 1;

done:
    free(copy);
    return ok;
}

int http_parse_chunk_size(const char *line, size_t *size)
{
    char *end;
    unsigned long value;

    if (!line || !size)
        return 0;
    while (*line == ' ' || *line == '\t')
        ++line;
    if (*line == '-' || *line == '+')
        return 0;
    errno = 0;
    value = strtoul(line, &end, 16);
    if (errno || end == line || value > (unsigned long)HTTP_DOWNLOAD_LIMIT)
        return 0;
    if (*end && *end != ';' && *end != '\r')
        return 0;
    *size = (size_t)value;
    return 1;
}

typedef struct {
    int socket_fd;
    SSL_CTX *context;
    SSL *ssl;
    unsigned char buffer[8192];
    size_t position;
    size_t length;
    int eof;
} http_connection;

static void connection_close(http_connection *connection)
{
    if (connection->ssl) {
        SSL_shutdown(connection->ssl);
        SSL_free(connection->ssl);
        connection->ssl = NULL;
    }
    if (connection->context) {
        SSL_CTX_free(connection->context);
        connection->context = NULL;
    }
    if (connection->socket_fd >= 0) {
        CloseSocket(connection->socket_fd);
        connection->socket_fd = -1;
    }
}

static int tls_open(char *error, size_t error_size)
{
    SocketBase = OpenLibrary((CONST_STRPTR)"bsdsocket.library", 4);
    if (!SocketBase)
        return http_error(error, error_size, "Open bsdsocket.library v4+ first");
    AmiSSLMasterBase = OpenLibrary((CONST_STRPTR)"amisslmaster.library", AMISSLMASTER_MIN_VERSION);
    if (!AmiSSLMasterBase) {
        CloseLibrary(SocketBase);
        SocketBase = NULL;
        return http_error(error, error_size, "Install AmiSSL 6.x (amisslmaster.library)");
    }
    if (OpenAmiSSLTags(AMISSL_CURRENT_VERSION,
                       AmiSSL_UsesOpenSSLStructs, FALSE,
                       AmiSSL_GetAmiSSLBase, (ULONG)&AmiSSLBase,
                       AmiSSL_GetAmiSSLExtBase, (ULONG)&AmiSSLExtBase,
                       AmiSSL_SocketBase, (ULONG)SocketBase,
                       AmiSSL_ErrNoPtr, (ULONG)&errno,
                       TAG_DONE) != 0) {
        CloseLibrary(AmiSSLMasterBase);
        CloseLibrary(SocketBase);
        AmiSSLMasterBase = NULL;
        SocketBase = NULL;
        return http_error(error, error_size, "AmiSSL initialization failed");
    }
    OPENSSL_init_ssl(OPENSSL_INIT_SSL_DEFAULT | OPENSSL_INIT_ADD_ALL_CIPHERS |
                     OPENSSL_INIT_ADD_ALL_DIGESTS, NULL);
    return 1;
}

static void tls_close(void)
{
    CloseAmiSSL();
    if (AmiSSLMasterBase) CloseLibrary(AmiSSLMasterBase);
    if (SocketBase) CloseLibrary(SocketBase);
    AmiSSLMasterBase = NULL;
    SocketBase = NULL;
}

static int connection_open(http_connection *connection, const http_url *url,
                           char *error, size_t error_size)
{
    struct hostent *host;
    struct sockaddr_in address;

    memset(connection, 0, sizeof(*connection));
    connection->socket_fd = -1;
    host = gethostbyname((CONST_STRPTR)url->host);
    if (!host || host->h_addrtype != AF_INET || host->h_length != 4)
        return http_error(error, error_size, "Cannot resolve %s", url->host);
    connection->socket_fd = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (connection->socket_fd < 0)
        return http_error(error, error_size, "Cannot create socket");
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(url->port);
    memcpy(&address.sin_addr, host->h_addr_list[0], 4);
    if (connect(connection->socket_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        connection_close(connection);
        return http_error(error, error_size, "Cannot connect to %s:%u", url->host, url->port);
    }
    connection->context = SSL_CTX_new(TLS_client_method());
    if (!connection->context) {
        connection_close(connection);
        return http_error(error, error_size, "Cannot create TLS context");
    }
    SSL_CTX_set_min_proto_version(connection->context, TLS1_2_VERSION);
    SSL_CTX_set_default_verify_paths(connection->context);
    SSL_CTX_set_verify(connection->context, SSL_VERIFY_PEER, NULL);
    connection->ssl = SSL_new(connection->context);
    if (!connection->ssl) {
        connection_close(connection);
        return http_error(error, error_size, "Cannot create TLS session");
    }
    SSL_set_fd(connection->ssl, connection->socket_fd);
    SSL_set_tlsext_host_name(connection->ssl, url->host);
    if (!X509_VERIFY_PARAM_set1_host(SSL_get0_param(connection->ssl), url->host, 0)) {
        connection_close(connection);
        return http_error(error, error_size, "Cannot configure TLS hostname verification");
    }
    if (SSL_connect(connection->ssl) != 1 || SSL_get_verify_result(connection->ssl) != X509_V_OK) {
        long verify = SSL_get_verify_result(connection->ssl);
        connection_close(connection);
        return http_error(error, error_size, "TLS handshake/certificate failed: %s",
                          X509_verify_cert_error_string(verify));
    }
    return 1;
}

static int connection_send(http_connection *connection, const char *data, size_t length)
{
    size_t offset = 0;
    while (offset < length) {
        int result = SSL_write(connection->ssl, data + offset, (int)(length - offset));
        if (result <= 0)
            return 0;
        offset += (size_t)result;
    }
    return 1;
}

static int connection_read(http_connection *connection)
{
    int result;
    if (connection->eof)
        return 0;
    result = SSL_read(connection->ssl, connection->buffer, sizeof(connection->buffer));
    if (result <= 0) {
        if (SSL_get_error(connection->ssl, result) == SSL_ERROR_ZERO_RETURN)
            connection->eof = 1;
        else if (result == 0)
            connection->eof = 1;
        else
            return -1;
        connection->position = connection->length = 0;
        return 0;
    }
    connection->position = 0;
    connection->length = (size_t)result;
    return result;
}

static int connection_byte(http_connection *connection, unsigned char *ch)
{
    if (connection->position >= connection->length) {
        if (connection_read(connection) <= 0)
            return 0;
    }
    *ch = connection->buffer[connection->position++];
    return 1;
}

static int connection_line(http_connection *connection, char *line, size_t size)
{
    size_t used = 0;
    while (used + 1U < size) {
        unsigned char ch;
        if (!connection_byte(connection, &ch))
            return -1;
        line[used++] = (char)ch;
        if (ch == '\n') {
            line[used] = '\0';
            return (int)used;
        }
    }
    return -1;
}

static int connection_head(http_connection *connection, char *head, size_t size)
{
    size_t used = 0;
    for (;;) {
        char line[HTTP_LINE_LIMIT];
        int length = connection_line(connection, line, sizeof(line));
        if (length < 0 || used + (size_t)length + 1U > size)
            return 0;
        memcpy(head + used, line, (size_t)length);
        used += (size_t)length;
        head[used] = '\0';
        if (strcmp(line, "\r\n") == 0 || strcmp(line, "\n") == 0)
            return 1;
    }
}

int http_build_request(const http_url *url, const char *token,
                       char *request, size_t request_size,
                       char *error, size_t error_size)
{
    char host[HTTP_HOST_SIZE + 16];
    int length;
    size_t used;

    if (!url || !request || !request_size)
        return http_error(error, error_size, "Invalid HTTPS request arguments");
    if (url->port == 443)
        snprintf(host, sizeof(host), "%s", url->host);
    else
        snprintf(host, sizeof(host), "%s:%u", url->host, url->port);
    length = snprintf(request, request_size,
                      "GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: AmiWork/1.0\r\n"
                      "Accept: application/vnd.github+json,application/octet-stream;q=0.9,*/*;q=0.8\r\n"
                      "Connection: close\r\n", url->path, host);
    if (length < 0 || (size_t)length >= request_size)
        return http_error(error, error_size, "Request is too large");
    used = (size_t)length;
    if (token && *token && strcmp(url->host, "api.github.com") == 0) {
        size_t i;
        size_t token_length = strlen(token);
        if (token_length > 512U)
            return http_error(error, error_size, "GITHUB_TOKEN is too long");
        for (i = 0; i < token_length; ++i) {
            unsigned char ch = (unsigned char)token[i];
            if (ch < 33 || ch > 126)
                return http_error(error, error_size, "GITHUB_TOKEN contains invalid characters");
        }
        length = snprintf(request + used, request_size - used,
                          "Authorization: Bearer %s\r\n", token);
        if (length < 0 || (size_t)length >= request_size - used)
            return http_error(error, error_size, "Request is too large");
        used += (size_t)length;
    }
    length = snprintf(request + used, request_size - used, "\r\n");
    if (length < 0 || (size_t)length >= request_size - used)
        return http_error(error, error_size, "Request is too large");
    if (error && error_size)
        error[0] = '\0';
    return 1;
}

static int request_headers(http_connection *connection, const http_url *url,
                           char *error, size_t error_size)
{
    char request[4096];
    size_t length;

    if (!http_build_request(url, getenv("GITHUB_TOKEN"), request, sizeof(request),
                            error, error_size))
        return 0;
    length = strlen(request);
    if (!connection_send(connection, request, length))
        return http_error(error, error_size, "Failed to send HTTPS request");
    return 1;
}

static int write_bytes(http_connection *connection, FILE *file, size_t length,
                       unsigned long long *total, char *error, size_t error_size)
{
    while (length) {
        unsigned char ch;
        if (!connection_byte(connection, &ch))
            return http_error(error, error_size, "Unexpected end of HTTPS response");
        if (fputc(ch, file) == EOF)
            return http_error(error, error_size, "Cannot write download");
        ++*total;
        if (*total > HTTP_DOWNLOAD_LIMIT)
            return http_error(error, error_size, "Download exceeds 512 MiB limit");
        --length;
    }
    return 1;
}

static int write_body(http_connection *connection, const http_response *response,
                      FILE *file, char *error, size_t error_size)
{
    unsigned long long total = 0;

    if (response->chunked) {
        for (;;) {
            char line[HTTP_LINE_LIMIT];
            size_t chunk;
            if (connection_line(connection, line, sizeof(line)) < 0 ||
                !http_parse_chunk_size(line, &chunk))
                return http_error(error, error_size, "Invalid chunked response");
            if (!chunk)
                break;
            if (!write_bytes(connection, file, chunk, &total, error, error_size))
                return 0;
            if (connection_line(connection, line, sizeof(line)) < 0 ||
                (strcmp(line, "\r\n") && strcmp(line, "\n")))
                return http_error(error, error_size, "Malformed chunk terminator");
        }
        for (;;) {
            char line[HTTP_LINE_LIMIT];
            if (connection_line(connection, line, sizeof(line)) < 0)
                return http_error(error, error_size, "Invalid chunk trailer");
            if (!strcmp(line, "\r\n") || !strcmp(line, "\n"))
                break;
        }
    } else if (response->content_length >= 0) {
        if (!write_bytes(connection, file, (size_t)response->content_length,
                         &total, error, error_size))
            return 0;
    } else {
        for (;;) {
            unsigned char buffer[8192];
            size_t used = 0;
            while (used < sizeof(buffer) && connection_byte(connection, &buffer[used]))
                ++used;
            if (used && fwrite(buffer, 1, used, file) != used)
                return http_error(error, error_size, "Cannot write download");
            total += used;
            if (total > HTTP_DOWNLOAD_LIMIT)
                return http_error(error, error_size, "Download exceeds 512 MiB limit");
            if (connection->eof)
                break;
            if (!used)
                return http_error(error, error_size, "HTTPS receive failed");
        }
    }
    return 1;
}

int http_redirect_url(const http_url *base, const char *location,
                      char *output, size_t size)
{
    int result;
    if (!*location)
        return 0;
    if (!strncmp(location, "https://", 8)) {
        result = snprintf(output, size, "%s", location);
    } else if (location[0] == '/') {
        if (base->port == 443)
            result = snprintf(output, size, "https://%s%s", base->host, location);
        else
            result = snprintf(output, size, "https://%s:%u%s", base->host, base->port, location);
    } else {
        return 0;
    }
    return result >= 0 && (size_t)result < size;
}

int https_download(const char *url, const char *destination, char *error, size_t error_size)
{
    char current[HTTP_PATH_SIZE + HTTP_HOST_SIZE + 32];
    int redirects;
    int ok = 0;

    if (!url || !destination)
        return http_error(error, error_size, "Invalid download arguments");
    if (snprintf(current, sizeof(current), "%s", url) >= (int)sizeof(current))
        return http_error(error, error_size, "URL is too long");
    if (!tls_open(error, error_size))
        return 0;
    for (redirects = 0; redirects <= HTTP_REDIRECT_LIMIT; ++redirects) {
        http_url parsed;
        http_response response;
        http_connection connection;
        char head[HTTP_HEAD_LIMIT];
        FILE *file = NULL;

        if (!http_parse_url(current, &parsed)) {
            http_error(error, error_size, "Only valid HTTPS URLs are supported");
            break;
        }
        if (!connection_open(&connection, &parsed, error, error_size))
            break;
        if (!request_headers(&connection, &parsed, error, error_size)) {
            connection_close(&connection);
            break;
        }
        if (!connection_head(&connection, head, sizeof(head)) ||
            !http_parse_response_head(head, &response)) {
            connection_close(&connection);
            http_error(error, error_size, "Invalid HTTPS response");
            break;
        }
        if ((response.status == 301 || response.status == 302 || response.status == 303 ||
             response.status == 307 || response.status == 308) && response.location[0]) {
            char next[sizeof(current)];
            if (redirects == HTTP_REDIRECT_LIMIT) {
                connection_close(&connection);
                http_error(error, error_size, "Too many HTTPS redirects");
                break;
            }
            if (!http_redirect_url(&parsed, response.location, next, sizeof(next))) {
                connection_close(&connection);
                http_error(error, error_size, "Unsupported or unsafe redirect");
                break;
            }
            strcpy(current, next);
            connection_close(&connection);
            continue;
        }
        if (response.status != 200) {
            connection_close(&connection);
            http_error(error, error_size, "GitHub HTTP status %d", response.status);
            break;
        }
        file = fopen(destination, "wb");
        if (!file) {
            connection_close(&connection);
            http_error(error, error_size, "Cannot create %s", destination);
            break;
        }
        {
            int body_ok = write_body(&connection, &response, file, error, error_size);
            if (fclose(file) != 0 && body_ok) {
                http_error(error, error_size, "Cannot finish download");
                body_ok = 0;
            }
            connection_close(&connection);
            if (!body_ok)
                break;
        }
        ok = 1;
        break;
    }
    tls_close();
    return ok;
}
