#include "checkout.h"

#include <stdio.h>
#include <string.h>

#include <proto/dos.h>

#include "github.h"

static int checkout_write(void *context, const void *data, size_t size)
{
    Checkout *job = (Checkout *)context;
    if (job->http.parser.status != 200U) return 1;
    if (!job->file || fwrite(data, 1, size, (FILE *)job->file) != size) {
        job->file_failed = 1;
        return 0;
    }
    job->bytes_done += (unsigned long)size;
    return 1;
}

static int stop_download(Checkout *job)
{
    int ok = 1;
    if (job->http_active) {
        ah_cancel(&job->http);
        job->http_active = 0;
        if (job->native_network) job->network_open = 0;
    }
    if (job->file) {
        if (fclose((FILE *)job->file) != 0) ok = 0;
        job->file = NULL;
    }
    return ok;
}

static void remove_archive(Checkout *job)
{
    if (job->zip_path[0]) DeleteFile((CONST_STRPTR)job->zip_path);
}

static CheckoutState checkout_fail(Checkout *job, const char *message)
{
    if (job->error[0] == 0) snprintf(job->error, sizeof(job->error), "%s", message);
    stop_download(job);
    if (job->archive_active) {
        archive_free(&job->archive);
        job->archive_active = 0;
    }
    remove_archive(job);
    job->state = CHECKOUT_ERROR;
    return CHECKOUT_ERROR;
}

static int begin_request(Checkout *job)
{
    if (job->native_network) {
        if (job->network_open) an_close(&job->network);
        job->network_open = 0;
        if (!an_open(&job->network)) {
            snprintf(job->error, sizeof(job->error), "Open bsdsocket.library v4+ first");
            return 0;
        }
        job->network_open = 1;
        job->io = an_transport(&job->network);
        if (!job->io) {
            snprintf(job->error, sizeof(job->error), "Cannot initialize network transport");
            return 0;
        }
    }
    job->file = fopen(job->zip_path, "wb");
    if (!job->file) {
        snprintf(job->error, sizeof(job->error), "Cannot create %.490s", job->zip_path);
        return 0;
    }
    job->bytes_done = 0;
    job->file_failed = 0;
    if (!ah_request_stream(&job->http, job->io, job->current_url, "GET", NULL, 0,
                           AH_STREAM_LIMIT, checkout_write, job)) {
        snprintf(job->error, sizeof(job->error), "Cannot start verified HTTPS checkout");
        return 0;
    }
    job->http_active = 1;
    job->state = CHECKOUT_DOWNLOAD;
    return 1;
}

static int redirect_url(const ami_url *next, char *url, size_t size)
{
    int length;
    if (!next->tls) return 0;
    if (next->port == 443)
        length = snprintf(url, size, "https://%s%s", next->host, next->path);
    else
        length = snprintf(url, size, "https://%s:%u%s", next->host,
                          (unsigned)next->port, next->path);
    return length >= 0 && (size_t)length < size;
}

static CheckoutState finish_download(Checkout *job)
{
    unsigned status = job->http.status;
    int redirect = status == 301U || status == 302U || status == 303U ||
                   status == 307U || status == 308U;
    if (redirect) {
        ami_url next;
        char location[AMI_URL_MAX];
        char url[AMI_URL_MAX];
        if (job->redirects >= CHECKOUT_MAX_REDIRECTS)
            return checkout_fail(job, "Too many HTTPS redirects");
        if (!job->http.parser.location[0])
            return checkout_fail(job, "HTTPS redirect has no destination");
        snprintf(location, sizeof(location), "%s", job->http.parser.location);
        if (!au_redirect(&job->http.url, location, &next) || !redirect_url(&next, url, sizeof(url)))
            return checkout_fail(job, "Unsupported or unsafe HTTPS redirect");
        ++job->redirects;
        stop_download(job);
        snprintf(job->current_url, sizeof(job->current_url), "%s", url);
        if (!begin_request(job)) return checkout_fail(job, "Cannot follow HTTPS redirect");
        return CHECKOUT_DOWNLOAD;
    }
    if (status != 200U) {
        snprintf(job->error, sizeof(job->error), "GitHub HTTP status %u", status);
        return checkout_fail(job, "Checkout HTTP request failed");
    }
    if (!stop_download(job)) return checkout_fail(job, "Cannot finish checkout download");
    if (!archive_open(&job->archive, job->zip_path, job->destination,
                      job->error, sizeof(job->error)))
        return checkout_fail(job, "Cannot open downloaded ZIP archive");
    job->archive_active = 1;
    job->entries_total = job->archive.entries_total;
    job->state = CHECKOUT_EXTRACT;
    return CHECKOUT_EXTRACT;
}

int checkout_start_with_io(Checkout *job, const char *repository, const char *destination,
                           const ami_transport *io, const char *zip_path)
{
    if (!job) return 0;
    memset(job, 0, sizeof(*job));
    job->state = CHECKOUT_IDLE;
    if (!destination || !*destination || strlen(destination) >= sizeof(job->destination) ||
        !zip_path || !*zip_path || strlen(zip_path) >= sizeof(job->zip_path) ||
        !github_snapshot_url(repository, job->current_url, sizeof(job->current_url))) {
        snprintf(job->error, sizeof(job->error), "Invalid repository or checkout destination");
        job->state = CHECKOUT_ERROR;
        return 0;
    }
    strcpy(job->destination, destination);
    strcpy(job->zip_path, zip_path);
    job->native_network = io == NULL;
    job->io = io;
    if (!begin_request(job)) {
        checkout_fail(job, "Cannot start checkout");
        return 0;
    }
    return 1;
}

int checkout_start(Checkout *job, const char *repository, const char *destination)
{
    return checkout_start_with_io(job, repository, destination, NULL, "T:amiwork-repo.zip");
}

CheckoutState checkout_poll(Checkout *job)
{
    if (!job || job->cancelled || job->state == CHECKOUT_ERROR || job->state == CHECKOUT_IDLE)
        return CHECKOUT_ERROR;
    if (job->state == CHECKOUT_DONE) return CHECKOUT_DONE;
    if (job->state == CHECKOUT_DOWNLOAD) {
        int status = ah_poll(&job->http);
        if (status == AMI_PENDING) return CHECKOUT_DOWNLOAD;
        if (status != AMI_READY) {
            if (job->file_failed) return checkout_fail(job, "Cannot write checkout download");
            return checkout_fail(job, "HTTPS checkout failed or returned invalid data");
        }
        return finish_download(job);
    }
    if (job->state == CHECKOUT_EXTRACT) {
        ArchiveSlice slice = archive_extract_slice(&job->archive, 64U, 65536U);
        job->entries_done = job->archive.entries_done;
        job->entries_total = job->archive.entries_total;
        job->bytes_this_slice = job->archive.bytes_this_slice;
        if (slice == ARCHIVE_SLICE_ERROR) {
            if (job->archive.error[0])
                snprintf(job->error, sizeof(job->error), "%s", job->archive.error);
            return checkout_fail(job, "Archive extraction failed");
        }
        if (slice == ARCHIVE_SLICE_MORE) return CHECKOUT_EXTRACT;
        job->result = job->archive.result;
        archive_free(&job->archive);
        job->archive_active = 0;
        remove_archive(job);
        job->state = CHECKOUT_DONE;
        return CHECKOUT_DONE;
    }
    return checkout_fail(job, "Invalid checkout state");
}

void checkout_cancel(Checkout *job)
{
    if (!job) return;
    job->cancelled = 1;
    if (job->state == CHECKOUT_DOWNLOAD || job->state == CHECKOUT_EXTRACT) {
        archive_cancel(&job->archive);
        checkout_fail(job, "Checkout cancelled");
    }
}

void checkout_free(Checkout *job)
{
    if (!job) return;
    stop_download(job);
    if (job->archive_active) archive_free(&job->archive);
    if (job->native_network && job->network_open) an_close(&job->network);
    remove_archive(job);
    memset(job, 0, sizeof(*job));
}
