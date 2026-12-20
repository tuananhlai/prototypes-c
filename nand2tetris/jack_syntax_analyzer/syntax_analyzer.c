#include <assert.h>
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#define ARENA_IMPLEMENTATION
#include "../../arena.h"

typedef struct {
  size_t file_id;
  size_t line;
  size_t col;
} SourceLoc;

typedef enum {
  TK_CLASS = 0,
  TK_LCURLY,
  TK_RCURLY,
} TokenKind;

static char const *const keywords[] = {
    [TK_CLASS] = "class",
    [TK_LCURLY] = "{",
    [TK_RCURLY] = "}",
};
static const size_t NUM_KEYWORDS = sizeof(keywords) / sizeof(keywords[0]);

static int keyword_to_token_kind(size_t n, const char keyword[n],
                                 TokenKind *out) {
  for (size_t i = 0; i < NUM_KEYWORDS; i++) {
    if (keywords[i] == nullptr)
      continue;
    if (n == strlen(keywords[i]) && strncmp(keywords[i], keyword, n) == 0) {
      *out = (TokenKind)i;
      return 0;
    }
  }

  return 1;
}

static bool is_keyword_char(char c) { return c >= 'a' && c <= 'z'; }
static bool is_identifier_char(char c) { return isalnum(c) || c == '_'; }

typedef struct {
  TokenKind kind;
  size_t offset;
  size_t len;
} Token;

typedef enum {
  ERR_UNSET = 0,
  ERR_LEX,
} ErrorKind;

typedef struct {
  ErrorKind kind;
  SourceLoc loc;
  char message[256];
} Error;

[[gnu::format(printf, 4, 5)]]
static void error_set(Error *err, ErrorKind kind, SourceLoc loc,
                      const char *fmt, ...) {
  if (err == nullptr)
    return;
  assert(err->kind == ERR_UNSET);
  err->kind = kind;
  err->loc = loc;
  va_list args;
  va_start(args, fmt);
  vsnprintf(err->message, sizeof(err->message), fmt, args);
  va_end(args);
}

typedef struct {
  char const *src;
  size_t src_len;
  size_t cur;
} Lexer;

typedef struct {
  Token *items;
  size_t count;
  size_t capacity;
} TokenList;

static int lexer_read_keyword(Lexer *l, Token *out) {
  assert(l->cur < l->src_len);
  assert(is_keyword_char(l->src[l->cur]));

  size_t tok_offset_end = l->cur;
  while (l->cur < l->src_len && is_keyword_char(l->src[tok_offset_end])) {
    tok_offset_end++;
  }
  if (tok_offset_end < l->src_len &&
      is_identifier_char(l->src[tok_offset_end])) {
    return 1;
  }

  TokenKind kind;
  if (keyword_to_token_kind(tok_offset_end - l->cur, l->src + l->cur, &kind) !=
      0) {
    return 1;
  }

  *out = (Token){
      .kind = kind,
      .offset = l->cur,
      .len = tok_offset_end - l->cur,
  };
  l->cur = tok_offset_end;
  return 0;
}

static int lexer_read_symbol(Lexer *l, Token *out) {
  assert(l->cur < l->src_len);

  TokenKind kind;
  if (keyword_to_token_kind(1, l->src + l->cur, &kind) != 0) {
    return 1;
  }

  *out = (Token){.kind = kind, .offset = l->cur, .len = 1};
  l->cur++;
  return 0;
}

void lexer_lex(Lexer *l, Arena *arena, TokenList *out, Error *out_err) {
  char cur_char;
  while (l->cur < l->src_len) {
    cur_char = l->src[l->cur];

    if (isspace(cur_char)) {
      l->cur++;
      continue;
    }

    Token tok;
    if (lexer_read_symbol(l, &tok) == 0) {
      arena_da_append(arena, out, tok);
      continue;
    }

    if (is_keyword_char(cur_char) && lexer_read_keyword(l, &tok) == 0) {
      arena_da_append(arena, out, tok);
      continue;
    }

    error_set(out_err, ERR_LEX, (SourceLoc){0}, "invalid character: '%c'",
              cur_char);
    return;
  }
}