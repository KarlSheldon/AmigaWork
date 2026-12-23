#ifndef AMI_HTTP_H
#define AMI_HTTP_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AH_HEADER_LIMIT 32768U
#define AH_BODY_LIMIT (16U * 1024U * 1024U)

typedef enum ahp_result {
    AHP_ERROR = -1,
    AHP_MORE = 0,
    AHP_DONE = 1
} ahp_result;

typedef enum ahp_state {
    AHP_STATE_HEADERS,
    AHP_STATE_LENGTH,
    AHP_STATE_EOF,
    AHP_STATE_CHUNK_SIZE,
    AHP_STATE_CHUNK_DATA,
    AHP_STATE_CHUNK_CR,
    AHP_STATE_CHUNK_LF,
    AHP_STATE_TRAILERS,
    AHP_STATE_DONE,
    AHP_STATE_ERROR
} ahp_state;

typedef struct ahp {
    unsigned status;
    unsigned char *body;
    size_t body_size;
    size_t body_capacity;
    size_t body_limit;
    char *head;
    size_t head_size;
    size_t head_limit;
    size_t content_length;
    int chunked;
    int eof_body;
    ahp_state state;
    size_t chunk_remaining;
    char line[1024];
    size_t line_size;
} ahp;

int ahp_init(ahp *parser, size_t header_limit, size_t body_limit);
ahp_result ahp_feed(ahp *parser, const void *data, size_t size);
ahp_result ahp_finish(ahp *parser);
void ahp_free(ahp *parser);

#ifdef __cplusplus
}
#endif
#endif
