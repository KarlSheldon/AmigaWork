#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ami_net.h"

int main(void)
{
    an_net net;
    unsigned char byte = 0;
    memset(&net, 0, sizeof(net));
    an_close(&net);
    assert(an_poll(NULL) == AMI_ERROR);
    assert(an_read(NULL, &byte, 1) == AMI_ERROR);
    assert(an_write(NULL, &byte, 1) == AMI_ERROR);
    assert(!an_connect_start(NULL, "example.com", 80));
    assert(!an_resolve_start(NULL, "example.com", 80));
    assert(an_transport(NULL) == NULL);
    puts("native tests passed");
    return 0;
}
