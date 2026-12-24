#ifndef AMIWORK_CHECKOUT_H
#define AMIWORK_CHECKOUT_H

#include "archive.h"
#include "ami_http.h"
#include "ami_net.h"

#define CHECKOUT_MAX_REDIRECTS 5U

typedef enum CheckoutState {
    CHECKOUT_IDLE = 0,
    CHECKOUT_DOWNLOAD,
    CHECKOUT_EXTRACT,
    CHECKOUT_DONE,
    CHECKOUT_ERROR
} CheckoutState;

typedef struct Checkout {
    CheckoutState state;
    an_net network;
    const ami_transport *io;
    ah_operation http;
    ArchiveJob archive;
    ArchiveResult result;
    char destination[1024];
    char zip_path[1024];
    char current_url[AMI_URL_MAX];
    char error[512];
    void *file;
    unsigned long bytes_done;
    unsigned long entries_done;
    unsigned long entries_total;
    unsigned long bytes_this_slice;
    unsigned redirects;
    int http_active;
    int archive_active;
    int native_network;
    int network_open;
    int cancelled;
    int file_failed;
} Checkout;

int checkout_start(Checkout *job, const char *repository, const char *destination);
int checkout_start_with_io(Checkout *job, const char *repository, const char *destination,
                           const ami_transport *io, const char *zip_path);
CheckoutState checkout_poll(Checkout *job);
void checkout_cancel(Checkout *job);
void checkout_free(Checkout *job);

#endif
