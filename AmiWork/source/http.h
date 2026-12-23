#ifndef AMIWORK_HTTP_H
#define AMIWORK_HTTP_H

#include <stddef.h>

#define HTTP_HOST_SIZE 128
#define HTTP_PATH_SIZE 1024
#define HTTP_LOCATION_SIZE 1200
#define HTTP_DOWNLOAD_LIMIT (512ULL * 1024ULL * 1024ULL)

typedef struct {
    char host[HTTP_HOST_SIZE];
    char path[HTTP_PATH_SIZE];
    unsigned short port;
} http_url;

typedef struct {
    int status;
    long content_length;
    int chunked;
    char location[HTTP_LOCATION_SIZE];
} http_response;

int http_parse_url(const char *text, http_url *url);
int http_parse_response_head(const char *head, http_response *response);
int http_parse_chunk_size(const char *line, size_t *size);
int http_build_request(const http_url *url, const char *token,
                       char *request, size_t request_size,
                       char *error, size_t error_size);
int http_redirect_url(const http_url *base, const char *location,
                      char *output, size_t size);
int https_download(const char *url, const char *destination, char *error, size_t error_size);

#endif
