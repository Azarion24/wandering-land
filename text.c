#include "text.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

Font gUiFont;
bool gUiFontLoaded = false;
// ĄąĆćĘęŁłŃńÓóŚśŹźŻż
const int gPolishCodepoints[] = { 260, 261, 262, 263, 280, 281, 321, 322, 323, 324, 211, 243, 346, 347, 377, 378, 379, 380 };
const int gPolishCodepointCount = (int)(sizeof(gPolishCodepoints) / sizeof(gPolishCodepoints[0]));

int ui_measure_text(const char *text, float fontSize)
{
    if (gUiFontLoaded)
    {
        Vector2 size = MeasureTextEx(gUiFont, text, fontSize, 1.0f);
        return (int)size.x;
    }
    return MeasureText(text, (int)fontSize);
}

void ui_draw_text(const char *text, int x, int y, float fontSize, Color col)
{
    if (gUiFontLoaded)
        DrawTextEx(gUiFont, text, (Vector2){ (float)x, (float)y }, fontSize, 1.0f, col);
    else
        DrawText(text, x, y, (int)fontSize, col);
}

void chat_sanitize(char *text)
{
    if (!text) return;
    int r = 0;
    int w = 0;
    int lastSpace = 1;
    while (text[r])
    {
        unsigned char c = (unsigned char)text[r++];
        if (c == '\r' || c == '\n' || c == '\t') c = ' ';
        if (c < 32 || c == 127) continue; // bytes >= 128 are UTF-8 (Polish letters), keep them
        if (c == ' ')
        {
            if (lastSpace) continue;
            lastSpace = 1;
        }
        else
        {
            lastSpace = 0;
        }
        text[w++] = (char)c;
    }
    while (w > 0 && text[w - 1] == ' ') w--;
    text[w] = '\0';
}

int wrap_text_lines(const char *text, int fontSize, int maxWidth, char out[][CHAT_LINE_CAP], int outCap)
{
    if (!text || maxWidth <= 0 || !out || outCap <= 0) return 0;
    int lines = 0;
    int len = (int)strlen(text);
    int start = 0;
    while (start < len && lines < outCap)
    {
        int end = start;
        int lastSpace = -1;
        char buf[512];
        int best = start;
        int overflowed = 0;
        while (end < len)
        {
            int count = end - start + 1;
            if (count >= (int)sizeof(buf)) break;
            memcpy(buf, text + start, count);
            buf[count] = '\0';
            int w = ui_measure_text(buf, (float)fontSize);
            if (w > maxWidth) { overflowed = 1; break; }
            // never cut inside a multi-byte UTF-8 character
            if (((unsigned char)text[end + 1] & 0xC0) != 0x80) best = end;
            if (text[end] == ' ') lastSpace = end;
            end++;
        }
        int cut = best;
        if (cut < start) break;
        if (overflowed && lastSpace >= start && lastSpace < cut) cut = lastSpace;
        int count = cut - start + 1;
        if (count <= 0) break;
        if (count >= (int)sizeof(buf)) count = (int)sizeof(buf) - 1;
        memcpy(out[lines], text + start, count);
        out[lines][count] = '\0';
        lines++;
        start = cut + 1;
        while (start < len && text[start] == ' ') start++;
    }
    return lines;
}

void draw_colored_prefix_line(const char *line, int x, int y, int fontSize,
                                     const char *label, Color labelCol, Color textCol)
{
    if (!line || !label) return;
    int labelLen = (int)strlen(label);
    ui_draw_text(label, x, y, (float)fontSize, labelCol);
    const char *rest = line + labelLen;
    ui_draw_text(rest, x + ui_measure_text(label, (float)fontSize), y, (float)fontSize, textCol);
}

int str_ieq(const char *a, const char *b)
{
    if (!a || !b) return 0;
    while (*a && *b)
    {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

int str_contains_ci(const char *hay, const char *needle)
{
    if (!hay || !needle || !*needle) return 0;
    int nlen = (int)strlen(needle);
    for (int i = 0; hay[i]; i++)
    {
        int j = 0;
        while (needle[j] && hay[i + j])
        {
            char a = (char)tolower((unsigned char)hay[i + j]);
            char b = (char)tolower((unsigned char)needle[j]);
            if (a != b) break;
            j++;
        }
        if (j == nlen) return 1;
    }
    return 0;
}

// UTF-8 -> ASCII with Polish letters folded (ł -> l), so keyword matching works on what the player typed
void fold_polish_ascii(const char *in, char *out, int cap)
{
    static const char folded[] = "AaCcEeLlNnOoSsZzZz";
    int w = 0;
    while (*in && w < cap - 1)
    {
        int size = 1;
        int cp = GetCodepointNext(in, &size);
        char c = '?';
        if (cp < 128) c = (char)cp;
        for (int i = 0; i < gPolishCodepointCount; i++)
            if (cp == gPolishCodepoints[i]) c = folded[i];
        out[w++] = c;
        in += size;
    }
    out[w] = '\0';
}

int sanitize_key(char *buf, int len)
{
    int w = 0;
    for (int i = 0; i < len; i++)
    {
        unsigned char c = (unsigned char)buf[i];
        if (c <= 32) continue;
        if (c > 126) continue;
        buf[w++] = (char)c;
    }
    buf[w] = '\0';
    return w;
}

void chat_push(char lines[][CHAT_MSG_CAP], int *count, const char *text)
{
    if (!lines || !count) return;
    int idx = *count;
    if (idx >= CHAT_HISTORY_CAP)
    {
        for (int i = 1; i < CHAT_HISTORY_CAP; i++)
        {
            snprintf(lines[i - 1], CHAT_MSG_CAP, "%s", lines[i]);
        }
        idx = CHAT_HISTORY_CAP - 1;
    }
    snprintf(lines[idx], CHAT_MSG_CAP, "%s", text);
    if (*count < CHAT_HISTORY_CAP) (*count)++;
}
