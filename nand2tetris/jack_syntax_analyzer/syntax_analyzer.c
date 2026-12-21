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
  TK_FIELD,
  TK_INT,
  TK_LET,
  TK_DO,
  TK_IF,
  TK_RETURN,
  TK_TRUE,
  TK_LCURLY,
  TK_RCURLY,
  TK_LPAREN,
  TK_RPAREN,
  TK_LBRACKET,
  TK_RBRACKET,
  TK_DOT,
  TK_COMMA,
  TK_SEMICOLON,
  TK_PLUS,
  TK_LT,
  TK_EQ,
  TK_INT_CONST,
  TK_STR_CONST,
  TK_IDENT,
} TokenKind;

static char const *const keywords[] = {
    [TK_CLASS] = "class",
    [TK_LCURLY] = "{",
    [TK_RCURLY] = "}",
};
static size_t const NUM_KEYWORDS = sizeof(keywords) / sizeof(keywords[0]);

static int keyword_to_token_kind(size_t n, char const keyword[n],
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
  ERR_EOF,
} ErrorKind;

typedef struct {
  ErrorKind kind;
  SourceLoc loc;
  char message[256];
} Error;

[[gnu::format(printf, 4, 5)]]
static void error_set(Error *err, ErrorKind kind, SourceLoc loc,
                      char const *fmt, ...) {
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

static void lexer_read_int(Lexer *l, Token *out, Error *out_err) {
  assert(l->cur < l->src_len);
  assert(isdigit(l->src[l->cur]));

  size_t tok_offset_end = l->cur;
  while (tok_offset_end < l->src_len && isdigit(l->src[tok_offset_end])) {
    tok_offset_end++;
  }
  if (tok_offset_end < l->src_len &&
      is_identifier_char(l->src[tok_offset_end])) {
    error_set(out_err, ERR_LEX, (SourceLoc){0}, "invalid number literal: '%.*s'",
              (int)(tok_offset_end - l->cur), l->src + l->cur);
    return;
  }
  *out = (Token){
      .kind = TK_INT_CONST,
      .offset = l->cur,
      .len = tok_offset_end - l->cur,
  };
  l->cur = tok_offset_end;
}

static void lexer_read_ident(Lexer *l, Token *out) {
  assert(l->cur < l->src_len);
  assert(is_identifier_char(l->src[l->cur]));

  size_t tok_offset_end = l->cur;
  while (tok_offset_end < l->src_len && is_identifier_char(l->src[tok_offset_end])) {
    tok_offset_end++;
  }
  *out = (Token){
      .kind = TK_IDENT,
      .offset = l->cur,
      .len = tok_offset_end - l->cur,
  };
  l->cur = tok_offset_end;
}

void lexer_advance(Lexer *l, Token *out, Error *out_err) {
  while (l->cur < l->src_len && isspace(l->src[l->cur])) {
    l->cur++;
  }
  if (l->cur >= l->src_len) {
    error_set(out_err, ERR_EOF, (SourceLoc){0}, "eof");
    return;
  }

  char cur_char = l->src[l->cur];

  if (lexer_read_symbol(l, out) == 0) {
    return;
  }

  if (is_keyword_char(cur_char) && lexer_read_keyword(l, out) == 0) {
    return;
  }

  if (isdigit(cur_char)) {
    lexer_read_int(l, out, out_err);
    return;
  }

  if (is_identifier_char(cur_char)) {
    lexer_read_ident(l, out);
    return;
  }

  error_set(out_err, ERR_LEX, (SourceLoc){0}, "invalid character: '%c'",
            cur_char);
}
