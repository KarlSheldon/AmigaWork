#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../http.h"
#include "../github.h"

int main(void)
{
    http_url url;
    http_response response;
    size_t chunk;
    char output[1200];

    assert(http_parse_url("https://api.github.com/repos/o/r/zipball", &url));
    assert(strcmp(url.host, "api.github.com") == 0);
    assert(strcmp(url.path, "/repos/o/r/zipball") == 0);
    assert(url.port == 443);
    assert(http_parse_url("https://codeload.github.com:444/o/r/zip/main", &url));
    assert(url.port == 444);
    assert(strcmp(url.host, "codeload.github.com") == 0);
    assert(http_parse_url("https://github.com", &url));
    assert(strcmp(url.path, "/") == 0);
    assert(!http_parse_url("http://github.com/o/r", &url));
    assert(!http_parse_url("https://user@github.com/o/r", &url));
    assert(!http_parse_url("https://bad_host/o/r", &url));
    assert(!http_parse_url("https://github.com:99999/o/r", &url));
    assert(!http_parse_url(NULL, &url));

    assert(http_parse_response_head(
        "HTTP/1.1 200 OK\r\nContent-Length: 42\r\nX-Test: yes\r\n\r\n", &response));
    assert(response.status == 200);
    assert(response.content_length == 42);
    assert(!response.chunked);

    assert(http_parse_response_head(
        "HTTP/1.1 302 Found\r\nlocation: https://codeload.github.com/o/r/zip/main\r\n"
        "Transfer-Encoding: Chunked\r\n\r\n", &response));
    assert(response.status == 302);
    assert(response.chunked);
    assert(strcmp(response.location, "https://codeload.github.com/o/r/zip/main") == 0);

    assert(http_parse_response_head("HTTP/1.1 204 No Content\r\n\r\n", &response));
    assert(response.status == 204 && response.content_length == -1);
    assert(!http_parse_response_head("not http\r\n\r\n", &response));

    assert(http_parse_chunk_size("20;name=value\r\n", &chunk) && chunk == 32);
    assert(http_parse_chunk_size("0\r\n", &chunk) && chunk == 0);
    assert(http_parse_chunk_size("ABC\r\n", &chunk) && chunk == 2748);
    assert(!http_parse_chunk_size("xyz\r\n", &chunk));
    assert(!http_parse_chunk_size("-1\r\n", &chunk));
    assert(!http_parse_chunk_size("20junk\r\n", &chunk));

    assert(github_snapshot_url("KarlSheldon/AmigaWork", output, sizeof(output)));
    assert(strcmp(output, "https://api.github.com/repos/KarlSheldon/AmigaWork/zipball") == 0);
    assert(github_repo_info_url("owner/repo.git", output, sizeof(output)));
    assert(strcmp(output, "https://api.github.com/repos/owner/repo") == 0);
    assert(!github_snapshot_url("../bad", output, sizeof(output)));
    assert(!github_snapshot_url("missing-slash", output, sizeof(output)));
    assert(!github_snapshot_url("too/many/parts", output, sizeof(output)));
    assert(!github_snapshot_url("bad name/repo", output, sizeof(output)));

    {
        char request[4096];
        char small_request[64];
        char error[128];
        char long_token[600];
        assert(http_parse_url("https://api.github.com/repos/o/r/zipball", &url));
        assert(http_build_request(&url, "secret-token", request, sizeof(request),
                                  error, sizeof(error)));
        assert(strstr(request, "Authorization: Bearer secret-token\r\n") != NULL);
        assert(http_build_request(&url, "bad token", request, sizeof(request),
                                  error, sizeof(error)) == 0);
        memset(long_token, 'a', sizeof(long_token) - 1U);
        long_token[sizeof(long_token) - 1U] = '\0';
        assert(!http_build_request(&url, long_token, request, sizeof(request),
                                   error, sizeof(error)));
        assert(!http_build_request(&url, NULL, small_request, sizeof(small_request),
                                   error, sizeof(error)));
        assert(http_parse_url("https://codeload.github.com/o/r/zip/main", &url));
        assert(http_build_request(&url, "secret-token", request, sizeof(request),
                                  error, sizeof(error)));
        assert(strstr(request, "Authorization:") == NULL);
        assert(http_redirect_url(&url, "/next", output, sizeof(output)));
        assert(strcmp(output, "https://codeload.github.com/next") == 0);
        assert(http_redirect_url(&url, "https://api.github.com/next", output, sizeof(output)));
        assert(!http_redirect_url(&url, "http://github.com/next", output, sizeof(output)));
    }

    puts("All AmiWork HTTP/GitHub parser tests passed.");
    return 0;
}
