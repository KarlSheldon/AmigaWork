#include <stdio.h>
#include <string.h>
#include "telnet.h"

typedef struct {
    unsigned char display[1024];
    size_t display_length;
    unsigned char reply[1024];
    size_t reply_length;
} capture;

static int failures;

#define CHECK(name, condition) do { \
    if (!(condition)) { \
        printf("FAIL: %s (line %d)\n", (name), __LINE__); \
        return 1; \
    } \
} while (0)

static int append_display(const unsigned char *data, size_t length, void *context)
{
    capture *c = (capture *)context;
    if (c->display_length + length > sizeof(c->display)) return -1;
    memcpy(c->display + c->display_length, data, length);
    c->display_length += length;
    return 0;
}

static int append_reply(const unsigned char *data, size_t length, void *context)
{
    capture *c = (capture *)context;
    if (c->reply_length + length > sizeof(c->reply)) return -1;
    memcpy(c->reply + c->reply_length, data, length);
    c->reply_length += length;
    return 0;
}

static int run(tn_state *state, capture *c, const unsigned char *data, size_t length)
{
    return tn_receive(state, data, length, append_display, append_reply, c);
}

static int test_plain_and_escaped_iac(void)
{
    tn_state state;
    capture c;
    const unsigned char input[] = { 'A', TN_IAC, TN_IAC, 'B' };
    memset(&c, 0, sizeof(c));
    tn_init(&state, 80, 24);
    CHECK("plain receive succeeds", run(&state, &c, input, sizeof(input)) == 0);
    CHECK("plain and escaped bytes displayed", c.display_length == 3);
    CHECK("plain data intact", c.display[0] == 'A' && c.display[1] == TN_IAC && c.display[2] == 'B');
    CHECK("plain data has no reply", c.reply_length == 0);
    return 0;
}

static int test_fragmented_negotiation(void)
{
    tn_state state;
    capture c;
    const unsigned char first[] = { 'x', TN_IAC, TN_DO };
    const unsigned char second[] = { TN_TELOPT_NAWS, 'y' };
    const unsigned char expected[] = {
        TN_IAC, TN_WILL, TN_TELOPT_NAWS,
        TN_IAC, TN_SB, TN_TELOPT_NAWS, 0, 80, 0, 24, TN_IAC, TN_SE
    };
    memset(&c, 0, sizeof(c));
    tn_init(&state, 80, 24);
    CHECK("first negotiation fragment succeeds", run(&state, &c, first, sizeof(first)) == 0);
    CHECK("first fragment displays only data", c.display_length == 1 && c.display[0] == 'x');
    CHECK("incomplete negotiation waits", c.reply_length == 0);
    CHECK("second negotiation fragment succeeds", run(&state, &c, second, sizeof(second)) == 0);
    CHECK("NAWS accepted with 80x24 report", c.reply_length == sizeof(expected) &&
          memcmp(c.reply, expected, sizeof(expected)) == 0);
    CHECK("second fragment displays data", c.display_length == 2 && c.display[1] == 'y');
    return 0;
}

static int test_unknown_options_refused(void)
{
    tn_state state;
    capture c;
    const unsigned char input[] = {
        TN_IAC, TN_DO, 99,
        TN_IAC, TN_WILL, 99,
        TN_IAC, TN_DONT, 99,
        TN_IAC, TN_WONT, 99
    };
    const unsigned char expected[] = {
        TN_IAC, TN_WONT, 99,
        TN_IAC, TN_DONT, 99,
        TN_IAC, TN_WONT, 99,
        TN_IAC, TN_DONT, 99
    };
    memset(&c, 0, sizeof(c));
    tn_init(&state, 80, 24);
    CHECK("unknown options processed", run(&state, &c, input, sizeof(input)) == 0);
    CHECK("unknown options refused symmetrically", c.reply_length == sizeof(expected) &&
          memcmp(c.reply, expected, sizeof(expected)) == 0);
    CHECK("negotiation not displayed", c.display_length == 0);
    return 0;
}

static int test_terminal_type_subnegotiation(void)
{
    tn_state state;
    capture c;
    const unsigned char input[] = {
        TN_IAC, TN_DO, TN_TELOPT_TTYPE,
        TN_IAC, TN_SB, TN_TELOPT_TTYPE, 1, TN_IAC, TN_SE
    };
    const unsigned char negotiation[] = { TN_IAC, TN_WILL, TN_TELOPT_TTYPE };
    const unsigned char terminal[] = {
        TN_IAC, TN_SB, TN_TELOPT_TTYPE, 0, 'A', 'N', 'S', 'I', TN_IAC, TN_SE
    };
    memset(&c, 0, sizeof(c));
    tn_init(&state, 80, 24);
    CHECK("terminal type negotiation succeeds", run(&state, &c, input, sizeof(input)) == 0);
    CHECK("terminal type accepted", c.reply_length >= 3 && memcmp(c.reply, negotiation, 3) == 0);
    CHECK("terminal type response present", c.reply_length == 3 + sizeof(terminal));
    CHECK("ANSI terminal reported", memcmp(c.reply + 3, terminal, sizeof(terminal)) == 0);
    CHECK("subnegotiation not displayed", c.display_length == 0);
    return 0;
}

static int test_remote_echo_state(void)
{
    tn_state state;
    capture c;
    const unsigned char on[] = { TN_IAC, TN_WILL, TN_TELOPT_ECHO };
    const unsigned char off[] = { TN_IAC, TN_WONT, TN_TELOPT_ECHO };
    memset(&c, 0, sizeof(c));
    tn_init(&state, 80, 24);
    CHECK("remote echo enabled", run(&state, &c, on, sizeof(on)) == 0 && state.remote_echo == 1);
    CHECK("remote echo disabled", run(&state, &c, off, sizeof(off)) == 0 && state.remote_echo == 0);
    return 0;
}

static int test_input_encoding(void)
{
    unsigned char output[16];
    const unsigned char input[] = { 'A', TN_IAC, '\r', '\n', 'B' };
    const unsigned char expected[] = { 'A', TN_IAC, TN_IAC, '\r', '\n', '\r', '\n', 'B' };
    size_t length = tn_encode_input(input, sizeof(input), output, sizeof(output));
    CHECK("input encoding length", length == sizeof(expected));
    CHECK("IAC and newlines encoded", length == sizeof(expected) &&
          memcmp(output, expected, sizeof(expected)) == 0);
    CHECK("bounded output", tn_encode_input(input, sizeof(input), output, 3) == 0);
    return 0;
}

int main(void)
{
    failures += test_plain_and_escaped_iac();
    failures += test_fragmented_negotiation();
    failures += test_unknown_options_refused();
    failures += test_terminal_type_subnegotiation();
    failures += test_remote_echo_state();
    failures += test_input_encoding();
    if (failures) {
        printf("%d telnet test group(s) failed.\n", failures);
        return 1;
    }
    printf("All telnet core tests passed.\n");
    return 0;
}
