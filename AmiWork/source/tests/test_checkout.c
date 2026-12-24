#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <proto/dos.h>

#include "../checkout.h"

#define REDIRECT_RESPONSE "HTTP/1.1 302 Found\r\nLocation: https://codeload.github.com/owner/repo/zip/main\r\nContent-Length: 4\r\n\r\njunk"

typedef struct MockTransport {
    ami_transport io;
    const unsigned char *zip;
    size_t zip_size;
    const unsigned char *response;
    size_t response_size;
    size_t read_pos;
    int polls;
    int redirect_seen;
    int download_seen;
    int closes;
} MockTransport;

static int mock_resolve(void *context, const char *host, unsigned short port)
{
    MockTransport *mock = (MockTransport *)context;
    assert(port == 443);
    mock->read_pos = 0;
    mock->polls = 1;
    if (strcmp(host, "api.github.com") == 0) {
        mock->response = (const unsigned char *)REDIRECT_RESPONSE;
        mock->response_size = sizeof(REDIRECT_RESPONSE) - 1U;
        mock->redirect_seen = 1;
    } else if (strcmp(host, "codeload.github.com") == 0) {
        mock->response = mock->zip;
        mock->response_size = mock->zip_size;
        mock->download_seen = 1;
    } else {
        return 0;
    }
    return 1;
}

static int mock_connect(void *context)
{
    ((MockTransport *)context)->polls = 1;
    return 1;
}

static int mock_tls(void *context, const char *host)
{
    MockTransport *mock = (MockTransport *)context;
    assert(host && *host);
    mock->polls = 1;
    return 1;
}

static int mock_poll(void *context)
{
    MockTransport *mock = (MockTransport *)context;
    return mock->polls ? AMI_PENDING : AMI_READY;
}

static int mock_read(void *context, void *data, size_t capacity)
{
    MockTransport *mock = (MockTransport *)context;
    size_t left = mock->response_size - mock->read_pos;
    size_t count = left < capacity ? left : capacity;
    if (!left) return AMI_EOF;
    if (count > 5U) count = 5U;
    memcpy(data, mock->response + mock->read_pos, count);
    mock->read_pos += count;
    return (int)count;
}

static int mock_write(void *context, const void *data, size_t size)
{
    MockTransport *mock = (MockTransport *)context;
    (void)data;
    mock->polls = mock->polls;
    return size > 7U ? 7 : (int)size;
}

static void mock_close(void *context)
{
    ++((MockTransport *)context)->closes;
}

static void mock_init(MockTransport *mock, const void *zip, size_t zip_size)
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
    mock->zip = (const unsigned char *)zip;
    mock->zip_size = zip_size;
}

static unsigned char *read_fixture(const char *path, size_t *size)
{
    FILE *file = fopen(path, "rb");
    unsigned char *data;
    long length;
    assert(file != NULL);
    assert(fseek(file, 0, SEEK_END) == 0);
    length = ftell(file);
    assert(length > 0);
    assert(fseek(file, 0, SEEK_SET) == 0);
    data = (unsigned char *)malloc((size_t)length + 64U);
    assert(data != NULL);
    assert(fread(data, 1, (size_t)length, file) == (size_t)length);
    assert(fclose(file) == 0);
    *size = (size_t)length;
    return data;
}

static unsigned char *zip_response(const unsigned char *zip, size_t zip_size, size_t *response_size)
{
    char header[128];
    int length = snprintf(header, sizeof(header),
                          "HTTP/1.1 200 OK\r\nContent-Length: %lu\r\n\r\n",
                          (unsigned long)zip_size);
    unsigned char *response;
    assert(length > 0 && (size_t)length < sizeof(header));
    response = (unsigned char *)malloc((size_t)length + zip_size);
    assert(response != NULL);
    memcpy(response, header, (size_t)length);
    memcpy(response + length, zip, zip_size);
    *response_size = (size_t)length + zip_size;
    return response;
}

static int file_exists(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    fclose(file);
    return 1;
}

static void advance_mock(Checkout *job, MockTransport *mock)
{
    int status = ah_poll(&job->http);
    if (status == AMI_PENDING && mock->polls) --mock->polls;
    assert(status == AMI_PENDING || status == AMI_READY || status == AMI_ERROR);
}

static void test_redirected_checkout(void)
{
    Checkout job;
    MockTransport mock;
    unsigned char *zip;
    unsigned char *response;
    size_t zip_size;
    size_t response_size;
    unsigned long guard = 0;
    CheckoutState state;

    zip = read_fixture("TEST:good.zip", &zip_size);
    response = zip_response(zip, zip_size, &response_size);
    mock_init(&mock, response, response_size);
    assert(checkout_start_with_io(&job, "owner/repo", "TEST:checkout-out",
                                  &mock.io, "TEST:checkout.zip"));
    do {
        state = checkout_poll(&job);
        advance_mock(&job, &mock);
        assert(job.bytes_this_slice <= 65536U);
        assert(job.entries_done <= job.entries_total);
        assert(++guard < 100000UL);
    } while (state == CHECKOUT_DOWNLOAD || state == CHECKOUT_EXTRACT);
    assert(state == CHECKOUT_DONE);
    assert(mock.redirect_seen && mock.download_seen);
    assert(job.result.files == 2 && job.entries_done == job.entries_total);
    assert(strcmp(job.result.root, "repo-main") == 0);
    assert(file_exists("TEST:checkout-out/repo-main/README.md"));
    assert(file_exists("TEST:checkout-out/repo-main/src/hello.c"));
    assert(!file_exists("TEST:checkout.zip"));
    checkout_cancel(&job);
    checkout_free(&job);
    checkout_free(&job);
    free(response);
    free(zip);
}

static void test_download_cancellation(void)
{
    Checkout job;
    MockTransport mock;
    const char response[] = "HTTP/1.1 200 OK\r\nContent-Length: 100\r\n\r\npartial";
    mock_init(&mock, response, sizeof(response) - 1U);
    assert(checkout_start_with_io(&job, "owner/repo", "TEST:cancel-out",
                                  &mock.io, "TEST:cancel.zip"));
    assert(checkout_poll(&job) == CHECKOUT_DOWNLOAD);
    checkout_cancel(&job);
    assert(checkout_poll(&job) == CHECKOUT_ERROR);
    checkout_free(&job);
    checkout_free(&job);
    assert(!file_exists("TEST:cancel.zip"));
}

int main(void)
{
    test_redirected_checkout();
    test_download_cancellation();
    puts("All AmiWork checkout tests passed.");
    return 0;
}
