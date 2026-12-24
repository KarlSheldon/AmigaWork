#include <errno.h>
#include <stddef.h>

#include <proto/exec.h>
#include <proto/bsdsocket.h>
#include <proto/amissl.h>
#include <proto/amisslmaster.h>
#include <amissl/amissl.h>
#include <libraries/amisslmaster.h>
#include <libraries/amissl.h>
#include <openssl/ssl.h>
#include <openssl/x509_vfy.h>

#include "ami_net.h"

struct Library *AmiSSLMasterBase = NULL;
struct Library *AmiSSLBase = NULL;
struct Library *AmiSSLExtBase = NULL;
extern struct Library *SocketBase;

int an_tls_start(an_net *net, const char *host)
{
    SSL_CTX *context;
    SSL *ssl;
    if (!net || !net->opened || net->state != AN_READY || !host || !*host) return 0;
    if (net->tls_active) return 1;
    AmiSSLMasterBase = OpenLibrary((CONST_STRPTR)"amisslmaster.library", AMISSLMASTER_MIN_VERSION);
    if (!AmiSSLMasterBase) goto fail;
    if (OpenAmiSSLTags(AMISSL_CURRENT_VERSION,
                       AmiSSL_UsesOpenSSLStructs, FALSE,
                       AmiSSL_GetAmiSSLBase, (ULONG)&AmiSSLBase,
                       AmiSSL_GetAmiSSLExtBase, (ULONG)&AmiSSLExtBase,
                       AmiSSL_SocketBase, (ULONG)SocketBase,
                       AmiSSL_ErrNoPtr, (ULONG)&errno,
                       TAG_DONE) != 0) goto fail;
    net->tls_initialized = 1;
    OPENSSL_init_ssl(OPENSSL_INIT_SSL_DEFAULT | OPENSSL_INIT_ADD_ALL_CIPHERS |
                     OPENSSL_INIT_ADD_ALL_DIGESTS, NULL);
    context = SSL_CTX_new(TLS_client_method());
    if (!context) goto fail;
    net->ssl_context = context;
    if (SSL_CTX_set_default_verify_paths(context) != 1) goto fail;
    SSL_CTX_set_verify(context, SSL_VERIFY_PEER, NULL);
    ssl = SSL_new(context);
    if (!ssl) goto fail;
    net->ssl = ssl;
    if (SSL_set_min_proto_version(ssl, TLS1_2_VERSION) != 1 ||
        SSL_set_fd(ssl, net->socket_fd) != 1 ||
        SSL_set_tlsext_host_name(ssl, host) != 1 ||
        !X509_VERIFY_PARAM_set1_host(SSL_get0_param(ssl), host, 0)) goto fail;
    net->tls_active = 1;
    net->state = AN_TLS;
    return 1;

fail:
    an_tls_close(net);
    if (net) net->state = AN_FAILED;
    return 0;
}

int an_tls_poll(an_net *net)
{
    int result;
    int error;
    if (!net || !net->tls_active || !net->ssl) return AMI_ERROR;
    result = SSL_connect((SSL *)net->ssl);
    if (result == 1) {
        if (SSL_get_verify_result((SSL *)net->ssl) != X509_V_OK) {
            net->state = AN_FAILED;
            return AMI_ERROR;
        }
        net->state = AN_READY;
        return AMI_READY;
    }
    error = SSL_get_error((SSL *)net->ssl, result);
    if (error == SSL_ERROR_WANT_READ) return AMI_WANT_READ;
    if (error == SSL_ERROR_WANT_WRITE) return AMI_WANT_WRITE;
    net->state = AN_FAILED;
    return AMI_ERROR;
}

int an_tls_read(an_net *net, void *data, size_t capacity)
{
    int result;
    int error;
    if (!net || !net->tls_active || !net->ssl) return AMI_ERROR;
    result = SSL_read((SSL *)net->ssl, data,
                      capacity > 0x7fffffffUL ? 0x7fffffff : (int)capacity);
    if (result > 0) return result;
    error = SSL_get_error((SSL *)net->ssl, result);
    if (error == SSL_ERROR_WANT_READ) return AMI_WANT_READ;
    if (error == SSL_ERROR_WANT_WRITE) return AMI_WANT_WRITE;
    if (error == SSL_ERROR_ZERO_RETURN || result == 0) return AMI_EOF;
    return AMI_ERROR;
}

int an_tls_write(an_net *net, const void *data, size_t size)
{
    int result;
    int error;
    if (!net || !net->tls_active || !net->ssl) return AMI_ERROR;
    result = SSL_write((SSL *)net->ssl, data,
                       size > 0x7fffffffUL ? 0x7fffffff : (int)size);
    if (result > 0) return result;
    error = SSL_get_error((SSL *)net->ssl, result);
    if (error == SSL_ERROR_WANT_WRITE) return AMI_WANT_WRITE;
    if (error == SSL_ERROR_WANT_READ) return AMI_WANT_READ;
    return AMI_ERROR;
}

void an_tls_close(an_net *net)
{
    if (!net) return;
    if (net->ssl) {
        SSL_shutdown((SSL *)net->ssl);
        SSL_free((SSL *)net->ssl);
    }
    if (net->ssl_context) SSL_CTX_free((SSL_CTX *)net->ssl_context);
    if (net->tls_initialized) CloseAmiSSL();
    if (AmiSSLMasterBase) CloseLibrary(AmiSSLMasterBase);
    net->ssl = NULL;
    net->ssl_context = NULL;
    net->tls_active = 0;
    net->tls_initialized = 0;
    AmiSSLMasterBase = NULL;
    AmiSSLBase = NULL;
    AmiSSLExtBase = NULL;
}
