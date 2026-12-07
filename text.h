#pragma once

#include <stdbool.h>
#include "raylib.h"

#define CHAT_LINE_CAP 360   // one wrapped line on screen
#define CHAT_MSG_CAP 2100   // one whole chat message ("WALDEMAR: " + full GPT reply)
#define CHAT_HISTORY_CAP 48 // messages kept in the chat window

// UI font with Polish letters (raylib's default font has none); falls back to the default font if not loaded
extern Font gUiFont;
extern bool gUiFontLoaded;
extern const int gPolishCodepoints[];
extern const int gPolishCodepointCount;

int ui_measure_text(const char *text, float fontSize);
void ui_draw_text(const char *text, int x, int y, float fontSize, Color col);

// collapses whitespace and drops control characters, keeps UTF-8
void chat_sanitize(char *text);
// word-wraps UTF-8 text to maxWidth pixels; returns the number of lines written to out
int wrap_text_lines(const char *text, int fontSize, int maxWidth, char out[][CHAT_LINE_CAP], int outCap);
void draw_colored_prefix_line(const char *line, int x, int y, int fontSize,
                              const char *label, Color labelCol, Color textCol);
// appends a message, dropping the oldest when the history is full
void chat_push(char lines[][CHAT_MSG_CAP], int *count, const char *text);

int str_ieq(const char *a, const char *b);
int str_contains_ci(const char *hay, const char *needle);
// UTF-8 -> ASCII with Polish letters folded (ł -> l)
void fold_polish_ascii(const char *in, char *out, int cap);
// strips whitespace and non-printable characters from a pasted API key; returns the new length
int sanitize_key(char *buf, int len);
