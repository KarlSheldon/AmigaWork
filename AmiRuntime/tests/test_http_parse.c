#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ami_http.h"

static void feed_bytes(ahp *parser, const char *data, size_t size, ahp_result final)
{
    size_t i;
    for (i = 0; i < size; ++i) {
        ahp_result result = ahp_feed(parser, data + i, 1);
        if (i + 1 == size) assert(result == final);
        else assert(result == AHP_MORE);
    }
}

static void test_content_length(void)
{
    ahp parser;
    const char *response = "HTTP/1.1 200 OK\r\nContent-Length: 5 \t\r\nX-Test: yes\r\n\r\nhello";
    assert(ahp_init(&parser, 1024, 1024));
    feed_bytes(&parser, response, strlen(response), AHP_DONE);
    assert(parser.status == 200 && parser.body_size == 5);
    assert(memcmp(parser.body, "hello", 5) == 0);
    assert(ahp_feed(&parser, "x", 1) == AHP_ERROR);
    ahp_free(&parser);
}

static void test_split_headers_and_chunking(void)
{
    ahp parser;
    const char *first = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n4\r\nWi";
    const char *second = "ki\r\n5;name=value\r\npedia\r\n0\r\nX-End: yes\r\n\r\n";
    assert(ahp_init(&parser, 1024, 1024));
    assert(ahp_feed(&parser, first, strlen(first)) == AHP_MORE);
    assert(ahp_feed(&parser, second, strlen(second)) == AHP_DONE);
    assert(parser.body_size == 9 && memcmp(parser.body, "Wikipedia", 9) == 0);
    ahp_free(&parser);

    assert(ahp_init(&parser, 1024, 1024));
    feed_bytes(&parser, "HTTP/1.1 204 No Content\r\nContent-Length: 0\r\n\r\n",
               strlen("HTTP/1.1 204 No Content\r\nContent-Length: 0\r\n\r\n"), AHP_DONE);
    assert(parser.status == 204 && parser.body_size == 0);
    ahp_free(&parser);
}

static void test_eof_and_errors(void)
{
    ahp parser;
    assert(ahp_init(&parser, 1024, 16));
    feed_bytes(&parser, "HTTP/1.0 200 OK\r\n\r\nhello", strlen("HTTP/1.0 200 OK\r\n\r\nhello"), AHP_MORE);
    assert(ahp_finish(&parser) == AHP_DONE);
    assert(parser.body_size == 5 && memcmp(parser.body, "hello", 5) == 0);
    ahp_free(&parser);

    assert(ahp_init(&parser, 1024, 4));
    assert(ahp_feed(&parser, "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello",
                    strlen("HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello")) == AHP_ERROR);
    ahp_free(&parser);

    assert(ahp_init(&parser, 32, 16));
    assert(ahp_feed(&parser, "HTTP/1.1 200 OK\r\nX-Long:abcdefghijklmnopqrstuvwxyz\r\n\r\n",
                    strlen("HTTP/1.1 200 OK\r\nX-Long:abcdefghijklmnopqrstuvwxyz\r\n\r\n")) == AHP_ERROR);
    ahp_free(&parser);

    assert(ahp_init(&parser, 1024, 16));
    feed_bytes(&parser, "HTTP/1.1 200 OK\r\nContent-Length: nope\r\n\r\n",
               strlen("HTTP/1.1 200 OK\r\nContent-Length: nope\r\n\r\n"), AHP_ERROR);
    ahp_free(&parser);

    assert(ahp_init(&parser, 1024, 16));
    feed_bytes(&parser, "HTTP/1.1 200 OK\r\nTransfer-Encoding: gzip\r\n\r\n",
               strlen("HTTP/1.1 200 OK\r\nTransfer-Encoding: gzip\r\n\r\n"), AHP_ERROR);
    ahp_free(&parser);

    assert(ahp_init(&parser, 1024, 16));
    feed_bytes(&parser, "HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\na",
               strlen("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\na"), AHP_MORE);
    assert(ahp_finish(&parser) == AHP_ERROR);
    ahp_free(&parser);
}

static void test_redirect_metadata(void)
{
    ahp parser;
    const char *response = "HTTP/1.1 302 Found\r\nLocation: https://codeload.github.com/o/r/zip/main\r\nContent-Length: 0\r\n\r\n";
    assert(ahp_init(&parser, 1024, 1024));
    feed_bytes(&parser, response, strlen(response), AHP_DONE);
    assert(parser.status == 302);
    assert(strcmp(parser.location, "https://codeload.github.com/o/r/zip/main") == 0);
    ahp_free(&parser);
}

static size_t sink_size;
static int sink_write(void *context, const void *data, size_t size)
{
    unsigned char *output = (unsigned char *)context;
    memcpy(output + sink_size, data, size);
    sink_size += size;
    return 1;
}

static void test_stream_sink(void)
{
    ahp parser;
    unsigned char output[16];
    const char *response = "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello";
    sink_size = 0;
    memset(output, 0, sizeof(output));
    assert(ahp_init_stream(&parser, 1024, AH_STREAM_LIMIT, sink_write, output));
    assert(ahp_feed(&parser, response, strlen(response)) == AHP_DONE);
    assert(parser.body == NULL && parser.body_size == 5 && sink_size == 5);
    assert(memcmp(output, "hello", 5) == 0);
    ahp_free(&parser);
}

int main(void)
{
    test_content_length();
    test_split_headers_and_chunking();
    test_eof_and_errors();
    test_redirect_metadata();
    test_stream_sink();
    puts("http_parse tests passed");
    return 0;
}
