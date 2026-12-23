#ifndef AMI_NET_H
#define AMI_NET_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum ami_io_status {
    AMI_EOF = -4,
    AMI_WANT_WRITE = -3,
    AMI_WANT_READ = -2,
    AMI_ERROR = -1,
    AMI_PENDING = 0,
    AMI_READY = 1
};

typedef struct ami_transport {
    void *context;
    int (*resolve_start)(void *context, const char *host, unsigned short port);
    int (*connect_start)(void *context);
    int (*tls_start)(void *context, const char *host);
    int (*poll)(void *context);
    int (*read)(void *context, void *data, size_t capacity);
    int (*write)(void *context, const void *data, size_t size);
    void (*close)(void *context);
} ami_transport;

#ifdef __cplusplus
}
#endif
#endif
