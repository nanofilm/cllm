/*
 * Host-side unit tests for the v1 API handlers (src/api_v1.c), with no model loaded.
 */

#include <stdio.h>
#include <stddef.h>
#include "api_v1.h"
#include "kernel.h"
#include "llm.h"
#include "string.h"

// Kernel and model symbols that the handlers link against.
void serial_write(const char* data) { (void)data; }
int llm_tokenize(llm_context_t* ctx, const char* text, int* tokens, int max_tokens) {
    (void)ctx; (void)text; (void)tokens; (void)max_tokens;
    return 0;
}
int llm_detokenize(llm_context_t* ctx, const int* tokens, int token_count,
                   char* text, size_t text_size) {
    (void)ctx; (void)tokens; (void)token_count; (void)text; (void)text_size;
    return 0;
}
int llm_generate(llm_context_t* ctx, const char* prompt, int max_tokens,
                 char* output, size_t output_size) {
    (void)ctx; (void)prompt; (void)max_tokens; (void)output; (void)output_size;
    return 0;
}

typedef int (*handler_t)(http_request_t*, http_response_t*);

static int passed = 0;
static int failed = 0;

static http_request_t req;
static http_response_t res;

#define EXPECT(name, cond) do { \
    if (cond) { printf("  %-50s PASS\n", name); passed++; } \
    else { printf("  %-50s FAIL\n", name); failed++; } \
} while (0)

static int contains(const char* text, const char* part) {
    size_t n = strlen(part);
    for (; *text; text++) {
        if (strncmp(text, part, n) == 0) return 1;
    }
    return 0;
}

// POST `body` to a handler and return the status code.
static int post(handler_t handler, const char* body) {
    memset(&req, 0, sizeof(req));
    memset(&res, 0, sizeof(res));
    strncpy(req.method, "POST", sizeof(req.method) - 1);
    strncpy(req.body, body, sizeof(req.body) - 1);
    req.body_length = strlen(body);
    return handler(&req, &res) == 0 ? res.status_code : -1;
}

int main(void) {
    printf("API v1 unit tests\n");
    printf("======================\n");

    api_v1_init(NULL);

    EXPECT("completions: stream true is a 400",
           post(handle_v1_completions, "{\"prompt\":\"hi\",\"stream\":true}") == 400 &&
           contains(res.body, "\"stream_not_supported\""));
    EXPECT("completions: stream false is a 200",
           post(handle_v1_completions, "{\"prompt\":\"hi\",\"stream\":false}") == 200);
    EXPECT("completions: no stream field is a 200",
           post(handle_v1_completions, "{\"prompt\":\"hi\"}") == 200);

    EXPECT("chat: stream true is a 400",
           post(handle_v1_chat_completions,
                "{\"messages\":[{\"role\":\"user\",\"content\":\"hi\"}],\"stream\":true}") == 400 &&
           contains(res.body, "\"stream_not_supported\""));
    EXPECT("chat: stream false is a 200",
           post(handle_v1_chat_completions,
                "{\"messages\":[{\"role\":\"user\",\"content\":\"hi\"}],\"stream\":false}") == 200);
    EXPECT("chat: no stream field is a 200",
           post(handle_v1_chat_completions,
                "{\"messages\":[{\"role\":\"user\",\"content\":\"hi\"}]}") == 200);

    printf("======================\n");
    printf("Results: %d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
