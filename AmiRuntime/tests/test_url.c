#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ami_url.h"

int main(void)
{
    ami_url url;
    ami_url redirected;

    assert(au_parse("https://Example.COM:443/a?q=1", &url));
    assert(url.tls && url.port == 443);
    assert(strcmp(url.host, "example.com") == 0);
    assert(strcmp(url.path, "/a?q=1") == 0);
    assert(au_parse("http://example.com", &url));
    assert(!url.tls && url.port == 80 && strcmp(url.path, "/") == 0);
    assert(au_parse("http://127.0.0.1:18080/value", &url));
    assert(url.port == 18080);
    assert(au_parse("https://example.com?x=1", &url));
    assert(strcmp(url.path, "/?x=1") == 0);

    assert(!au_parse("http://example.com:0/", &url));
    assert(!au_parse("http://example.com:65536/", &url));
    assert(!au_parse("http://example.com:12x/", &url));
    assert(!au_parse("ftp://example.com/", &url));
    assert(!au_parse("http://user@example.com/", &url));
    assert(!au_parse("http://exa mple.com/", &url));
    assert(!au_parse("http://example.com/a b", &url));
    assert(!au_parse(NULL, &url));
    assert(!au_parse("http://example.com/", NULL));

    assert(au_parse("https://example.com/a/b/c?q=1", &url));
    assert(au_redirect(&url, "/reset", &redirected));
    assert(strcmp(redirected.path, "/reset") == 0);
    assert(au_redirect(&url, "next", &redirected));
    assert(strcmp(redirected.path, "/a/b/next") == 0);
    assert(au_redirect(&url, "../next", &redirected));
    assert(strcmp(redirected.path, "/a/next") == 0);
    assert(au_redirect(&url, "http://other.example/x", &redirected));
    assert(strcmp(redirected.host, "other.example") == 0);
    assert(!au_redirect(&url, "http://other.example:0/x", &redirected));

    puts("url tests passed");
    return 0;
}
