#include <assert.h>
#include <stdio.h>
#include "ami_event.h"

static int calls;
static int order[4];
static unsigned order_count;

static void tick(void *ctx)
{
    calls += *(int *)ctx;
}

static void record(void *ctx)
{
    order[order_count++] = *(int *)ctx;
}

int main(void)
{
    ae_loop loop;
    int one = 1;
    int two = 2;
    ae_id first;
    ae_id second;

    assert(!ae_init(NULL, 1));
    assert(!ae_init(&loop, 0));
    assert(ae_init(&loop, 2));
    assert(ae_after(&loop, 1, NULL, &one) == 0);

    first = ae_after(&loop, 25, tick, &one);
    second = ae_after(&loop, 10, tick, &two);
    assert(first != 0 && second != 0 && first != second);
    assert(ae_after(&loop, 1, tick, &one) == 0);
    assert(ae_due(&loop, 24) == 1);
    assert(ae_due(&loop, 25) == 2);
    assert(ae_cancel(&loop, second) == 1);
    assert(ae_cancel(&loop, second) == 0);
    assert(ae_due(&loop, 25) == 1);

    ae_step(&loop, 25);
    assert(calls == 1);
    assert(ae_cancel(&loop, first) == 0);
    assert(ae_due(&loop, 1000) == 0);

    first = ae_after(&loop, 0, record, &one);
    second = ae_after(&loop, 0, record, &two);
    assert(first != 0 && second != 0);
    ae_step(&loop, 25);
    assert(order_count == 2 && order[0] == 1 && order[1] == 2);

    ae_free(&loop);
    ae_free(&loop);
    puts("event tests passed");
    return 0;
}
