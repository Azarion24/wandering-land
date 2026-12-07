#pragma once

#include <stdbool.h>

// max size of a GPT reply returned by gpt_request_poll (including terminator)
#define GPT_RESULT_CAP 2048

#if defined(_WIN32)
typedef struct GptRequest GptRequest;
GptRequest *gpt_request_start(const char *userText, const char *apiKey);
// checks that the server is up and the key works, without spending tokens; poll result is "ok" on success
GptRequest *gpt_check_start(const char *apiKey);
bool gpt_request_poll(GptRequest *req, char *outBuf, int outCap);
// HTTP status of a finished request (0 = server unreachable); 401 means no or invalid API key
int gpt_request_http_status(GptRequest *req);
void gpt_request_free(GptRequest *req);
void gpt_reset(void);
bool gpt_server_start(void);
void gpt_server_stop(void);
#else
static inline GptRequest *gpt_request_start(const char *userText, const char *apiKey)
{
    (void)userText;
    (void)apiKey;
    return NULL;
}
static inline GptRequest *gpt_check_start(const char *apiKey)
{
    (void)apiKey;
    return NULL;
}
static inline bool gpt_request_poll(GptRequest *req, char *outBuf, int outCap)
{
    (void)req;
    if (outBuf && outCap > 0) outBuf[0] = '\0';
    return false;
}
static inline int gpt_request_http_status(GptRequest *req) { (void)req; return 0; }
static inline void gpt_request_free(GptRequest *req) { (void)req; }
static inline void gpt_reset(void) {}
static inline bool gpt_server_start(void) { return false; }
static inline void gpt_server_stop(void) {}
#endif
