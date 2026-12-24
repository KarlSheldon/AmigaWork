#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ami_http.h"

typedef struct mock_transport {
    ami_transport io;
    char host[AMI_HOST_MAX];
    unsigned short port;
    const char *tls_host;
    int polls;
    int writes;
    int closed;
    int tls_seen;
    const char *response;
    size_t response_size;
    size_t read_pos;
    size_t write_limit;
} mock_transport;

static int mock_resolve(void *ctx, const char *host, unsigned short port)
{
    mock_transport *mock = (mock_transport *)ctx;
    if (strlen(host) >= sizeof(mock->host)) return 0;
    strcpy(mock->host, host);
    mock->port = port;
    mock->polls = 1;
    return 1;
}

static int mock_connect(void *ctx)
{
    mock_transport *mock = (mock_transport *)ctx;
    mock->polls = 1;
    return 1;
}

static int mock_tls(void *ctx, const char *host)
{
    mock_transport *mock = (mock_transport *)ctx;
    mock->tls_host = host;
    mock->tls_seen = 1;
    mock->polls = 1;
    return 1;
}

static int mock_poll(void *ctx)
{
    mock_transport *mock = (mock_transport *)ctx;
    return mock->polls ? AMI_PENDING : AMI_READY;
}

static int mock_read(void *ctx, void *data, size_t capacity)
{
    mock_transport *mock = (mock_transport *)ctx;
    size_t left = mock->response_size - mock->read_pos;
    size_t count = left < capacity ? left : capacity;
    if (!left) return AMI_EOF;
    if (count > 3) count = 3;
    memcpy(data, mock->response + mock->read_pos, count);
    mock->read_pos += count;
    return (int)count;
}

static int mock_write(void *ctx, const void *data, size_t size)
{
    mock_transport *mock = (mock_transport *)ctx;
    size_t count = size;
    (void)data;
    if (mock->write_limit && count > mock->write_limit) count = mock->write_limit;
    if (count > 7) count = 7;
    ++mock->writes;
    return (int)count;
}

static void mock_close(void *ctx)
{
    ((mock_transport *)ctx)->closed = 1;
}

static void mock_init(mock_transport *mock, const char *response)
{
    memset(mock, 0, sizeof(*mock));
    mock->io.context = mock;
    mock->io.resolve_start = mock_resolve;
    mock->io.connect_start = mock_connect;
    mock->io.tls_start = mock_tls;
    mock->io.poll = mock_poll;
    mock->io.read = mock_read;
    mock->io.write = mock_write;
    mock->io.close = mock_close;
    mock->response = response;
    mock->response_size = strlen(response);
}

static void advance(ah_operation *op, mock_transport *mock)
{
    int guard = 0;
    while (ah_poll(op) == AMI_PENDING) {
        if (mock->polls) --mock->polls;
        assert(++guard < 10000);
    }
}

static void test_https_get(void)
{
    ah_operation op;
    mock_transport mock;
    mock_init(&mock, "HTTP/1.1 204 No Content\r\nContent-Length: 0\r\n\r\n");
    assert(ah_request(&op, &mock.io, "https://example.com/resource", "GET", NULL, 0));
    advance(&op, &mock);
    assert(op.status == 204 && op.error == AH_ERROR_NONE);
    assert(strcmp(mock.host, "example.com") == 0 && mock.port == 443 && mock.tls_seen);
    ah_cancel(&op);
    assert(mock.closed);
}

static void test_post_and_eof(void)
{
    ah_operation op;
    mock_transport mock;
    mock_init(&mock, "HTTP/1.0 200 OK\r\n\r\namiga");
    mock.write_limit = 2;
    assert(ah_request(&op, &mock.io, "http://127.0.0.1:18080/value", "POST", "abc", 3));
    advance(&op, &mock);
    assert(op.status == 200 && op.parser.body_size == 5);
    assert(memcmp(op.parser.body, "amiga", 5) == 0);
    assert(mock.writes > 1 && !mock.tls_seen);
    ah_cancel(&op);
}

static void test_errors_and_cancel(void)
{
    ah_operation op;
    mock_transport mock;
    mock_init(&mock, "not-http");
    assert(!ah_request(&op, &mock.io, "ftp://example.com/", "GET", NULL, 0));
    assert(!ah_request(&op, &mock.io, "http://example.com/", "TRACE", NULL, 0));
    assert(ah_request(&op, &mock.io, "http://example.com/", "GET", NULL, 0));
    advance(&op, &mock);
    assert(op.status == 0 && op.error == AH_ERROR_RESPONSE);
    ah_cancel(&op);

    mock_init(&mock, "HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n");
    assert(ah_request(&op, &mock.io, "https://example.com/", "GET", NULL, 0));
    assert(ah_poll(&op) == AMI_PENDING);
    ah_cancel(&op);
    assert(mock.closed);
}

static size_t operation_sink_size;
static int operation_sink_write(void *context, const void *data, size_t size)
{
    unsigned char *output = (unsigned char *)context;
    memcpy(output + operation_sink_size, data, size);
    operation_sink_size += size;
    return 1;
}

static void test_stream_request(void)
{
    ah_operation op;
    mock_transport mock;
    unsigned char output[16];
    operation_sink_size = 0;
    memset(output, 0, sizeof(output));
    mock_init(&mock, "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello");
    assert(ah_request_stream(&op, &mock.io, "http://example.com/file", "GET", NULL, 0,
                             AH_STREAM_LIMIT, operation_sink_write, output));
    advance(&op, &mock);
    assert(op.status == 200 && op.parser.body == NULL && operation_sink_size == 5);
    assert(memcmp(output, "hello", 5) == 0);
    ah_cancel(&op);
}

int main(void)
{
    test_https_get();
    test_post_and_eof();
    test_errors_and_cancel();
    test_stream_request();
    puts("http tests passed");
    return 0;
}
