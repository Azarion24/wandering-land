#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include <time.h>
#include "gpt_client.h"

static void gpt_log(const char *msg)
{
    FILE *f = fopen("gpt_client.log", "a");
    if (!f) return;
    time_t now = time(NULL);
    struct tm *tmv = localtime(&now);
    if (tmv)
        fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d %s\n",
                tmv->tm_year + 1900, tmv->tm_mon + 1, tmv->tm_mday,
                tmv->tm_hour, tmv->tm_min, tmv->tm_sec, msg);
    else
        fprintf(f, "%s\n", msg);
    fclose(f);
}

static int json_escape(const char *src, char *dst, int cap)
{
    int w = 0;
    for (int i = 0; src[i] != '\0'; i++)
    {
        char c = src[i];
        const char *rep = NULL;
        switch (c)
        {
            case '\\': rep = "\\\\"; break;
            case '\"': rep = "\\\""; break;
            case '\n': rep = "\\n"; break;
            case '\r': rep = "\\r"; break;
            case '\t': rep = "\\t"; break;
            default: break;
        }
        if (rep)
        {
            for (int j = 0; rep[j] != '\0'; j++)
            {
                if (w + 1 >= cap) return -1;
                dst[w++] = rep[j];
            }
        }
        else
        {
            if (w + 1 >= cap) return -1;
            dst[w++] = c;
        }
    }
    if (w >= cap) return -1;
    dst[w] = '\0';
    return w;
}

static bool http_post_local(const wchar_t *path, const char *body, char *outBuf, int outCap, DWORD *statusOut)
{
    if (!outBuf || outCap <= 0) return false;
    outBuf[0] = '\0';

    HINTERNET hSession = WinHttpOpen(L"GameGPT/1.0",
                                    WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME,
                                    WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return false;
    HINTERNET hConnect = WinHttpConnect(hSession, L"127.0.0.1", 8000, 0);
    if (!hConnect) { WinHttpCloseHandle(hSession); return false; }

    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"POST", path,
                                            NULL, WINHTTP_NO_REFERER,
                                            WINHTTP_DEFAULT_ACCEPT_TYPES,
                                            0);
    if (!hRequest)
    {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    // receive timeout covers the whole OpenAI round trip on the server side, which often exceeds 5s
    WinHttpSetTimeouts(hRequest, 2000, 2000, 5000, 60000);
    const wchar_t *headers = L"Content-Type: application/json\r\n";
    BOOL ok = WinHttpSendRequest(hRequest, headers, (DWORD)-1L,
                                 (LPVOID)body, (DWORD)strlen(body),
                                 (DWORD)strlen(body), 0);
    if (ok) ok = WinHttpReceiveResponse(hRequest, NULL);
    if (!ok)
    {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    DWORD status = 0;
    DWORD statusSize = sizeof(status);
    WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX);
    if (statusOut) *statusOut = status;

    DWORD total = 0;
    DWORD size = 0;
    while (WinHttpQueryDataAvailable(hRequest, &size) && size > 0)
    {
        if (total + size >= (DWORD)outCap) size = (DWORD)outCap - total - 1;
        if (size == 0) break;
        DWORD read = 0;
        if (!WinHttpReadData(hRequest, outBuf + total, size, &read) || read == 0) break;
        total += read;
    }
    outBuf[total] = '\0';

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return total > 0;
}

static bool gpt_chat(const wchar_t *path, const char *userText, const char *apiKey, char *outBuf, int outCap, DWORD *statusOut)
{
    char escaped[1024];
    if (json_escape(userText, escaped, (int)sizeof(escaped)) < 0) return false;

    char body[1300];
    if (apiKey && apiKey[0])
    {
        char keyEsc[256];
        if (json_escape(apiKey, keyEsc, (int)sizeof(keyEsc)) < 0) return false;
        snprintf(body, sizeof(body), "{\"text\":\"%s\",\"api_key\":\"%s\"}", escaped, keyEsc);
    }
    else
    {
        snprintf(body, sizeof(body), "{\"text\":\"%s\"}", escaped);
    }
    DWORD status = 0;
    bool got = http_post_local(path, body, outBuf, outCap, &status);
    if (statusOut) *statusOut = status;
    if (!got) return false;
    if (status != 200)
    {
        char tmp[512];
        snprintf(tmp, sizeof(tmp), "HTTP %lu: %.400s", (unsigned long)status, outBuf);
        snprintf(outBuf, outCap, "%s", tmp);
        return false;
    }
    return true;
}

typedef struct GptRequest {
    HANDLE thread;
    volatile LONG done;
    volatile LONG success;
    volatile LONG httpStatus; // 0 if the server could not be reached
    volatile LONG refs; // owner + worker thread; whoever releases last frees the request
    const wchar_t *path;
    char result[GPT_RESULT_CAP];
    char apiKey[320];
} GptRequest;

static PROCESS_INFORMATION gpt_proc = {0};

static void gpt_request_release(GptRequest *req)
{
    if (InterlockedDecrement(&req->refs) == 0) free(req);
}

static DWORD WINAPI gpt_thread_proc(LPVOID param)
{
    GptRequest *req = (GptRequest *)param;
    if (!req) return 0;
    DWORD status = 0;
    bool ok = gpt_chat(req->path, req->result, req->apiKey, req->result, (int)sizeof(req->result), &status);
    InterlockedExchange(&req->httpStatus, (LONG)status);
    if (ok)
    {
        InterlockedExchange(&req->success, 1);
    }
    else
    {
        InterlockedExchange(&req->success, 0);
        gpt_log(req->result[0] ? req->result : "request failed");
    }
    InterlockedExchange(&req->done, 1);
    gpt_request_release(req);
    return 0;
}

static GptRequest *gpt_start(const wchar_t *path, const char *userText, const char *apiKey)
{
    GptRequest *req = (GptRequest *)calloc(1, sizeof(GptRequest));
    if (!req) return NULL;
    req->path = path;
    snprintf(req->result, sizeof(req->result), "%s", userText);
    if (apiKey && apiKey[0])
        snprintf(req->apiKey, sizeof(req->apiKey), "%s", apiKey);
    else
        req->apiKey[0] = '\0';
    req->done = 0;
    req->success = 0;
    req->refs = 2;
    req->thread = CreateThread(NULL, 0, gpt_thread_proc, req, 0, NULL);
    if (!req->thread)
    {
        free(req);
        return NULL;
    }
    return req;
}

GptRequest *gpt_request_start(const char *userText, const char *apiKey)
{
    if (!userText || !userText[0]) return NULL;
    return gpt_start(L"/chat", userText, apiKey);
}

GptRequest *gpt_check_start(const char *apiKey)
{
    return gpt_start(L"/check", "", apiKey);
}

bool gpt_request_poll(GptRequest *req, char *outBuf, int outCap)
{
    if (!req) return false;
    if (InterlockedCompareExchange(&req->done, 0, 0) == 0) return false;
    if (outBuf && outCap > 0)
    {
        if (req->success)
            snprintf(outBuf, outCap, "%s", req->result);
        else
            outBuf[0] = '\0';
    }
    return true;
}

int gpt_request_http_status(GptRequest *req)
{
    if (!req) return 0;
    return (int)InterlockedCompareExchange(&req->httpStatus, 0, 0);
}

void gpt_request_free(GptRequest *req)
{
    if (!req) return;
    // the worker may still be waiting on the server; it keeps its own reference and frees the request when done
    if (req->thread) CloseHandle(req->thread);
    gpt_request_release(req);
}

void gpt_reset(void)
{
    char outBuf[64];
    http_post_local(L"/reset", "{\"reset\":true}", outBuf, (int)sizeof(outBuf), NULL);
}

bool gpt_server_start(void)
{
    if (gpt_proc.hProcess) return true;

    STARTUPINFOA si = {0};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {0};
    char cmdline[256] = "python gpt_server.py";
    BOOL ok = CreateProcessA(
        NULL,
        cmdline,
        NULL,
        NULL,
        FALSE,
        CREATE_NO_WINDOW,
        NULL,
        NULL,
        &si,
        &pi
    );
    if (!ok) return false;
    gpt_proc = pi;
    return true;
}

void gpt_server_stop(void)
{
    if (!gpt_proc.hProcess) return;
    TerminateProcess(gpt_proc.hProcess, 0);
    CloseHandle(gpt_proc.hThread);
    CloseHandle(gpt_proc.hProcess);
    gpt_proc.hProcess = NULL;
    gpt_proc.hThread = NULL;
}
#endif
