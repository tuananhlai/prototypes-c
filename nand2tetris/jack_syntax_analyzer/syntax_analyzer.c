#include <assert.h>
#include <complex.h>
#include <ctype.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define ARENA_IMPLEMENTATION
#include "../../arena.h"
#define STB_DS_IMPLEMENTATION
#include "../../stb_ds.h"

typedef struct {
  size_t file_id;
  size_t line;
  size_t col;
} SourceLoc;

typedef enum {
  TK_CLASS = 0,
  TK_CONSTRUCTOR,
  TK_FUNCTION,
  TK_METHOD,
  TK_FIELD,
  TK_STATIC,
  TK_VAR,
  TK_INT,
  TK_CHAR,
  TK_BOOLEAN,
  TK_VOID,
  TK_TRUE,
  TK_FALSE,
  TK_NULL,
  TK_THIS,
  TK_LET,
  TK_DO,
  TK_IF,
  TK_ELSE,
  TK_WHILE,
  TK_RETURN,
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
  TK_MINUS,
  TK_STAR,
  TK_SLASH,
  TK_AMP,
  TK_PIPE,
  TK_LT,
  TK_GT,
  TK_EQ,
  TK_TILDE,
  TK_INT_CONST,
  TK_STR_CONST,
  TK_IDENT,
  TK_EOF,
} TokenKind;

static char const *const keywords[] = {
    [TK_CLASS] = "class",
    [TK_CONSTRUCTOR] = "constructor",
    [TK_FUNCTION] = "function",
    [TK_METHOD] = "method",
    [TK_FIELD] = "field",
    [TK_STATIC] = "static",
    [TK_VAR] = "var",
    [TK_INT] = "int",
    [TK_CHAR] = "char",
    [TK_BOOLEAN] = "boolean",
    [TK_VOID] = "void",
    [TK_TRUE] = "true",
    [TK_FALSE] = "false",
    [TK_NULL] = "null",
    [TK_THIS] = "this",
    [TK_LET] = "let",
    [TK_DO] = "do",
    [TK_IF] = "if",
    [TK_ELSE] = "else",
    [TK_WHILE] = "while",
    [TK_RETURN] = "return",
};

static int keyword_to_token_kind(size_t n, char const keyword[n],
                                 TokenKind *out) {
  for (size_t i = 0; i < sizeof(keywords) / sizeof(keywords[0]); i++) {
    if (keywords[i] == nullptr)
      continue;
    if (n == strlen(keywords[i]) && strncmp(keywords[i], keyword, n) == 0) {
      *out = (TokenKind)i;
      return 0;
    }
  }

  return 1;
}
static bool is_keyword(TokenKind kind) {
  return kind < (sizeof(keywords) / sizeof(keywords[0])) &&
         keywords[kind] != nullptr;
}

static char const *const symbols[] = {
    [TK_LCURLY] = "{", [TK_RCURLY] = "}",   [TK_LPAREN] = "(",
    [TK_RPAREN] = ")", [TK_LBRACKET] = "[", [TK_RBRACKET] = "]",
    [TK_DOT] = ".",    [TK_COMMA] = ",",    [TK_SEMICOLON] = ";",
    [TK_PLUS] = "+",   [TK_MINUS] = "-",    [TK_STAR] = "*",
    [TK_SLASH] = "/",  [TK_AMP] = "&",      [TK_PIPE] = "|",
    [TK_LT] = "<",     [TK_GT] = ">",       [TK_EQ] = "=",
    [TK_TILDE] = "~",
};
static int symbol_to_token_kind(char c, TokenKind *out) {
  for (size_t i = 0; i < sizeof(symbols) / sizeof(symbols[0]); i++) {
    if (symbols[i] == nullptr)
      continue;
    if (c == symbols[i][0]) {
      *out = (TokenKind)i;
      return 0;
    }
  }
  return 1;
}
static bool is_symbol(TokenKind kind) {
  return kind < (sizeof(symbols) / sizeof(symbols[0])) &&
         symbols[kind] != nullptr;
}

static bool is_keyword_char(char c) { return c >= 'a' && c <= 'z'; }
static bool is_identifier_char(char c) { return isalnum(c) || c == '_'; }

typedef struct {
  TokenKind kind;
  size_t offset;
  size_t len;
} Token;

typedef enum {
  ERR_UNKNOWN = 0,
  ERR_LEX,
  ERR_PARSE,
} ErrorKind;

typedef struct {
  ErrorKind kind;
  SourceLoc loc;
  char message[256];
} Error;

[[gnu::format(printf, 4, 5)]]
static int error_set(Error *err, ErrorKind kind, SourceLoc loc, char const *fmt,
                     ...) {
  if (err != nullptr) {
    err->kind = kind;
    err->loc = loc;
    va_list args;
    va_start(args, fmt);
    vsnprintf(err->message, sizeof(err->message), fmt, args);
    va_end(args);
  }
  return 1;
}

typedef struct {
  char const *src;
  size_t src_len;
  size_t cur;
} Lexer;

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
  if (symbol_to_token_kind(l->src[l->cur], &kind) != 0) {
    return 1;
  }

  *out = (Token){.kind = kind, .offset = l->cur, .len = 1};
  l->cur++;
  return 0;
}

static int lexer_read_int_const(Lexer *l, Token *out, Error *out_err) {
  assert(l->cur < l->src_len);
  assert(isdigit(l->src[l->cur]));

  size_t tok_offset_end = l->cur;
  while (tok_offset_end < l->src_len && isdigit(l->src[tok_offset_end])) {
    tok_offset_end++;
  }
  if (tok_offset_end < l->src_len &&
      is_identifier_char(l->src[tok_offset_end])) {
    return error_set(out_err, ERR_LEX, (SourceLoc){0},
                     "invalid number literal: '%.*s'",
                     (int)(tok_offset_end - l->cur), l->src + l->cur);
  }
  size_t len = tok_offset_end - l->cur;
  *out = (Token){
      .kind = TK_INT_CONST,
      .offset = l->cur,
      .len = len,
  };
  l->cur = tok_offset_end;
  return 0;
}

static void lexer_read_ident(Lexer *l, Token *out) {
  assert(l->cur < l->src_len);
  assert(is_identifier_char(l->src[l->cur]));

  size_t tok_offset_end = l->cur;
  while (tok_offset_end < l->src_len &&
         is_identifier_char(l->src[tok_offset_end])) {
    tok_offset_end++;
  }
  size_t len = tok_offset_end - l->cur;
  *out = (Token){
      .kind = TK_IDENT,
      .offset = l->cur,
      .len = len,
  };
  l->cur = tok_offset_end;
}

static int lexer_read_str_const(Lexer *l, Token *out, Error *out_err) {
  assert(l->cur < l->src_len);
  assert(l->src[l->cur] == '"');

  size_t tok_offset_end = l->cur + 1;
  while (tok_offset_end < l->src_len && l->src[tok_offset_end] != '"') {
    tok_offset_end++;
  }
  if (tok_offset_end >= l->src_len) {
    return error_set(out_err, ERR_LEX, (SourceLoc){0},
                     "unclosed string literals: '%.*s'",
                     (int)(tok_offset_end - l->cur), l->src + l->cur);
  }

  size_t len =
      tok_offset_end - l->cur - 1; // exclude '"' character at either end
  *out = (Token){
      .kind = TK_STR_CONST,
      .offset = l->cur + 1,
      .len = len,
  };
  l->cur = tok_offset_end + 1; // skip the end '"' character.
  return 0;
}

int lexer_advance(Lexer *l, Token *out, Error *out_err) {
  if (l->cur + 1 < l->src_len && l->src[l->cur] == '/') {
    if (l->src[l->cur + 1] == '/') {
      l->cur += 2;

      while (l->cur < l->src_len) {
        if (l->src[l->cur] == '\n') {
          l->cur++;
          break;
        }
        l->cur++;
      }
    } else if (l->src[l->cur + 1] == '*') {
      l->cur += 2;

      while (l->cur < l->src_len) {
        if (l->cur + 1 < l->src_len && l->src[l->cur] == '*' &&
            l->src[l->cur + 1] == '/') {
          l->cur += 2;
          break;
        }
        l->cur++;
      }
    }
  }
  while (l->cur < l->src_len && isspace(l->src[l->cur])) {
    l->cur++;
  }
  if (l->cur >= l->src_len) {
    *out = (Token){.kind = TK_EOF};
    return 0;
  }

  char cur_char = l->src[l->cur];

  if (lexer_read_symbol(l, out) == 0) {
    return 0;
  }

  if (is_keyword_char(cur_char) && lexer_read_keyword(l, out) == 0) {
    return 0;
  }

  if (isdigit(cur_char)) {
    return lexer_read_int_const(l, out, out_err);
  }

  if (cur_char == '"') {
    return lexer_read_str_const(l, out, out_err);
  }

  if (is_identifier_char(cur_char)) {
    lexer_read_ident(l, out);
    return 0;
  }

  return error_set(out_err, ERR_LEX, (SourceLoc){0}, "invalid character: '%c'",
                   cur_char);
}

typedef struct {
  // TODO: grow the buffer dynamically.
  Token items[10];
  size_t start;
  size_t end;
  size_t cap;
} RingBuffer;

RingBuffer *rb_create() {
  RingBuffer *rb = malloc(sizeof(*rb));
  *rb = (RingBuffer){
      .cap = 10,
  };
  return rb;
}

size_t rb_len(RingBuffer *rb) {
  return (rb->end - rb->start + rb->cap) % rb->cap;
}

Token rb_at(RingBuffer *rb, size_t idx) {
  assert(idx >= 0 && idx < rb_len(rb));
  return rb->items[(rb->start + idx) % rb->cap];
}

void rb_push_back(RingBuffer *rb, Token tok) {
  assert(rb_len(rb) < rb->cap);
  rb->items[rb->end] = tok;
  rb->end = (rb->end + 1) % rb->cap;
}

Token rb_pop_front(RingBuffer *rb) {
  assert(rb_len(rb) > 0);
  Token retval = rb->items[rb->start];
  rb->start = (rb->start + 1) % rb->cap;
  return retval;
}

void rb_destroy(RingBuffer *rb) { free(rb); }

typedef struct {
  RingBuffer *buf;
  // Index of the next item from the buffer to be read.
  size_t buf_cur;

  Lexer *lexer;
  size_t *marks;
} TokenStream;

TokenStream *stream_create(Lexer *lexer) {
  TokenStream *s = malloc(sizeof(*s));
  s->buf = rb_create();
  s->buf_cur = 0;
  s->lexer = lexer;
  s->marks = nullptr;
  return s;
}

// Mark the current position in the buffer so that it can be reset with
// `stream_rewind`.
void stream_mark(TokenStream *s) { arrput(s->marks, s->buf_cur); }

void stream_commit(TokenStream *s) {
  arrpop(s->marks);
  if (arrlen(s->marks) == 0) {
    // when there is no mark left, we know that we don't
    // have to go back and read previous data. Therefore, we
    // can safely remove all data before the current position.
    for (size_t i = 0; i < s->buf_cur; i++) {
      rb_pop_front(s->buf);
    }
    s->buf_cur = 0;
  }
}

// Reset the buffer's current position to the latest checkpoint so that we
// can read data after that checkpoint again.
void stream_rewind(TokenStream *s) {
  size_t marked_idx = arrpop(s->marks);
  s->buf_cur = marked_idx;
}

int stream_next(TokenStream *s, Token *out, Error *out_err) {
  if (arrlen(s->marks) == 0) {
    if (rb_len(s->buf) == 0) {
      return lexer_advance(s->lexer, out, out_err);
    }

    Token tok = rb_pop_front(s->buf);
    if (out != nullptr)
      *out = tok;
    return 0;
  }

  if (s->buf_cur == rb_len(s->buf)) {
    Token tok = {0};
    if (lexer_advance(s->lexer, &tok, out_err) != 0) {
      return 1;
    }
    rb_push_back(s->buf, tok);
  }

  if (out != nullptr)
    *out = rb_at(s->buf, s->buf_cur);
  s->buf_cur++;
  return 0;
}

void stream_destroy(TokenStream *s) {
  arrfree(s->marks);
  rb_destroy(s->buf);
  free(s);
}

typedef struct {
  TokenStream *stream;
  char const *src;
  size_t src_len;
  // Indent of output XML text.
  uint32_t indent_lvl;
} SyntaxAnalyzer;

static void analyzer_print_indent(SyntaxAnalyzer *sa) {
  for (uint32_t i = 0; i < sa->indent_lvl; i++) {
    putchar(' ');
    putchar(' ');
  }
}

// Print an XML open tag, then increase the indent level for subsequent printing.
static void analyzer_open_tag(SyntaxAnalyzer *sa, char const *tag) {
  analyzer_print_indent(sa);
  printf("<%s>\n", tag);
  sa->indent_lvl++;
}

// Decrease the indent level for subsequent printing, then print an XML close tag.
static void analyzer_close_tag(SyntaxAnalyzer *sa, char const *tag) {
  sa->indent_lvl--;
  analyzer_print_indent(sa);
  printf("</%s>\n", tag);
}

static void analyzer_print(SyntaxAnalyzer *sa, Token tok) {
  char const *tag = nullptr;
  if (tok.kind == TK_IDENT)
    tag = "identifier";
  else if (tok.kind == TK_INT_CONST)
    tag = "integerConstant";
  else if (tok.kind == TK_STR_CONST)
    tag = "stringConstant";
  else if (is_symbol(tok.kind))
    tag = "symbol";
  else if (is_keyword(tok.kind))
    tag = "keyword";
  else
    assert(false && "unknown token kind");

  analyzer_print_indent(sa);
  printf("<%s> %.*s </%s>\n", tag, (int)tok.len, sa->src + tok.offset, tag);
}

// Return 0 and print the current token if its kind is `expected_kind`. Return
// non-zero value and populate out_err otherwise.
static int analyzer_expect(SyntaxAnalyzer *sa, TokenKind expected_kind,
                           Error *out_err) {
  Token tok = {0};
  if (stream_next(sa->stream, &tok, out_err) != 0)
    return 1;
  if (tok.kind != expected_kind)
    return error_set(out_err, ERR_PARSE, (SourceLoc){0},
                     "unexpected token: expected %d, got %d", expected_kind,
                     tok.kind);
  analyzer_print(sa, tok);

  return 0;
}

static int analyzer_peek(SyntaxAnalyzer *sa, Token *out, Error *out_err) {
  stream_mark(sa->stream);
  int retval = stream_next(sa->stream, out, out_err);
  stream_rewind(sa->stream);
  return retval;
}

static int analyzer_expect_type(SyntaxAnalyzer *sa, Error *out_err) {
  Token tok = {0};
  if (analyzer_peek(sa, &tok, out_err) != 0)
    return 1;
  if (tok.kind != TK_INT && tok.kind != TK_CHAR && tok.kind != TK_BOOLEAN &&
      tok.kind != TK_IDENT)
    return error_set(out_err, ERR_PARSE, (SourceLoc){0},
                     "unexpected token '%.*s'", (int)tok.len,
                     sa->src + tok.offset);
  if (stream_next(sa->stream, nullptr, out_err) != 0)
    return 1;

  analyzer_print(sa, tok);

  return 0;
}

static int analyzer_analyze_class_var_dec(SyntaxAnalyzer *sa, Error *out_err) {
  analyzer_open_tag(sa, "classVarDec");
  Token tok = {0};
  if (analyzer_peek(sa, &tok, out_err) != 0)
    return 1;
  if (tok.kind != TK_STATIC && tok.kind != TK_FIELD)
    return error_set(
        out_err, ERR_PARSE, (SourceLoc){0},
        "unexpected token: expected 'static' or 'field', got '%.*s'",
        (int)tok.len, sa->src + tok.offset);

  if (stream_next(sa->stream, nullptr, out_err) != 0)
    return 1;
  analyzer_print(sa, tok);

  if (analyzer_expect_type(sa, out_err) != 0)
    return 1;

  if (analyzer_expect(sa, TK_IDENT, out_err) != 0)
    return 1;

  while (true) {
    if (analyzer_peek(sa, &tok, out_err) != 0)
      return 1;
    if (tok.kind != TK_COMMA)
      break;

    if (stream_next(sa->stream, nullptr, out_err) != 0)
      return 1;

    if (analyzer_expect(sa, TK_IDENT, out_err) != 0)
      return 1;
  }

  if (analyzer_expect(sa, TK_SEMICOLON, out_err) != 0)
    return 1;
  analyzer_close_tag(sa, "classVarDec");
  return 0;
}

static int analyzer_analyze_var_dec(SyntaxAnalyzer *sa, Error *out_err) {
  analyzer_open_tag(sa, "varDec");
  if (analyzer_expect(sa, TK_VAR, out_err) != 0)
    return 1;
  if (analyzer_expect_type(sa, out_err) != 0)
    return 1;
  if (analyzer_expect(sa, TK_IDENT, out_err) != 0)
    return 1;

  Token tok = {0};
  while (true) {
    if (analyzer_peek(sa, &tok, out_err) != 0)
      return 1;
    if (tok.kind != TK_COMMA)
      break;
    if (analyzer_expect(sa, TK_COMMA, out_err) != 0)
      return 1;
    if (analyzer_expect(sa, TK_IDENT, out_err) != 0)
      return 1;
  }

  if (analyzer_expect(sa, TK_SEMICOLON, out_err) != 0)
    return 1;

  analyzer_close_tag(sa, "varDec");
  return 0;
}

// TODO: complete expression parsing logic.
static int analyzer_analyze_expression(SyntaxAnalyzer *sa, Error *out_err) {
  analyzer_open_tag(sa, "expression");
  if (analyzer_expect(sa, TK_IDENT, out_err) != 0)
    return 1;
  analyzer_close_tag(sa, "expression");
  return 0;
}

static int analyzer_analyze_statements(SyntaxAnalyzer *sa, Error *out_err);

static int analyzer_analyze_let_statement(SyntaxAnalyzer *sa, Error *out_err) {
  analyzer_open_tag(sa, "letStatement");
  if (analyzer_expect(sa, TK_LET, out_err) != 0)
    return 1;

  if (analyzer_expect(sa, TK_IDENT, out_err) != 0)
    return 1;

  Token tok = {0};
  if (analyzer_peek(sa, &tok, out_err) != 0)
    return 1;
  if (tok.kind == TK_LBRACKET) {
    if (analyzer_expect(sa, TK_LBRACKET, out_err) != 0)
      return 1;
    if (analyzer_analyze_expression(sa, out_err) != 0)
      return 1;
    if (analyzer_expect(sa, TK_RBRACKET, out_err) != 0)
      return 1;
  }

  if (analyzer_expect(sa, TK_EQ, out_err) != 0)
    return 1;
  if (analyzer_analyze_expression(sa, out_err) != 0)
    return 1;
  if (analyzer_expect(sa, TK_SEMICOLON, out_err) != 0)
    return 1;

  analyzer_close_tag(sa, "letStatement");
  return 0;
}

static int analyzer_analyze_if_statement(SyntaxAnalyzer *sa, Error *out_err) {
  analyzer_open_tag(sa, "ifStatement");
  if (analyzer_expect(sa, TK_IF, out_err) != 0)
    return 1;
  if (analyzer_expect(sa, TK_LPAREN, out_err) != 0)
    return 1;
  if (analyzer_analyze_expression(sa, out_err) != 0)
    return 1;
  if (analyzer_expect(sa, TK_RPAREN, out_err) != 0)
    return 1;
  if (analyzer_expect(sa, TK_LCURLY, out_err) != 0)
    return 1;
  if (analyzer_analyze_statements(sa, out_err) != 0)
    return 1;
  if (analyzer_expect(sa, TK_RCURLY, out_err) != 0)
    return 1;
  Token tok = {0};
  if (analyzer_peek(sa, &tok, out_err) != 0)
    return 1;
  if (tok.kind == TK_ELSE) {
    if (analyzer_expect(sa, TK_ELSE, out_err) != 0)
      return 1;
    if (analyzer_expect(sa, TK_LCURLY, out_err) != 0)
      return 1;
    if (analyzer_analyze_statements(sa, out_err) != 0)
      return 1;
    if (analyzer_expect(sa, TK_RCURLY, out_err) != 0)
      return 1;
  }
  analyzer_close_tag(sa, "ifStatement");
  return 0;
}

static int analyzer_analyze_while_statement(SyntaxAnalyzer *sa,
                                            Error *out_err) {
  analyzer_open_tag(sa, "whileStatement");
  if (analyzer_expect(sa, TK_WHILE, out_err) != 0)
    return 1;
  if (analyzer_expect(sa, TK_LPAREN, out_err) != 0)
    return 1;
  if (analyzer_analyze_expression(sa, out_err) != 0)
    return 1;
  if (analyzer_expect(sa, TK_RPAREN, out_err) != 0)
    return 1;
  if (analyzer_expect(sa, TK_LCURLY, out_err) != 0)
    return 1;
  if (analyzer_analyze_statements(sa, out_err) != 0)
    return 1;
  if (analyzer_expect(sa, TK_RCURLY, out_err) != 0)
    return 1;
  analyzer_close_tag(sa, "whileStatement");
  return 0;
}

static int analyzer_analyze_return_statement(SyntaxAnalyzer *sa,
                                             Error *out_err) {
  analyzer_open_tag(sa, "returnStatement");
  if (analyzer_expect(sa, TK_RETURN, out_err) != 0)
    return 1;

  Token tok = {0};
  if (analyzer_peek(sa, &tok, out_err) != 0)
    return 1;
  if (tok.kind != TK_SEMICOLON) {
    if (analyzer_analyze_expression(sa, out_err) != 0)
      return 1;
  }

  if (analyzer_expect(sa, TK_SEMICOLON, out_err) != 0)
    return 1;
  analyzer_close_tag(sa, "returnStatement");
  return 0;
}

static int analyzer_analyze_statements(SyntaxAnalyzer *sa, Error *out_err) {
  analyzer_open_tag(sa, "statements");

  Token tok = {0};
  while (true) {
    if (analyzer_peek(sa, &tok, out_err) != 0)
      return 1;

    if (tok.kind == TK_LET) {
      if (analyzer_analyze_let_statement(sa, out_err) != 0)
        return 1;
    } else if (tok.kind == TK_IF) {
      if (analyzer_analyze_if_statement(sa, out_err) != 0)
        return 1;
    } else if (tok.kind == TK_WHILE) {
      if (analyzer_analyze_while_statement(sa, out_err) != 0)
        return 1;
    } else if (tok.kind == TK_RETURN) {
      if (analyzer_analyze_return_statement(sa, out_err) != 0)
        return 1;
    } else {
      break;
    }
  }

  analyzer_close_tag(sa, "statements");
  return 0;
}

static int analyzer_analyze_subroutine_body(SyntaxAnalyzer *sa,
                                            Error *out_err) {
  analyzer_open_tag(sa, "subroutineBody");

  if (analyzer_expect(sa, TK_LCURLY, out_err) != 0)
    return 1;

  Token tok = {0};
  while (true) {
    if (analyzer_peek(sa, &tok, out_err) != 0)
      return 1;
    if (tok.kind != TK_VAR)
      break;

    if (analyzer_analyze_var_dec(sa, out_err) != 0)
      return 1;
  }

  if (analyzer_analyze_statements(sa, out_err) != 0)
    return 1;

  if (analyzer_expect(sa, TK_RCURLY, out_err) != 0)
    return 1;

  analyzer_close_tag(sa, "subroutineBody");
  return 0;
}

static int analyzer_analyze_subroutine_dec(SyntaxAnalyzer *sa, Error *out_err) {
  analyzer_open_tag(sa, "subroutineDec");
  Token tok = {0};
  if (analyzer_peek(sa, &tok, out_err) != 0)
    return 1;
  if (tok.kind != TK_CONSTRUCTOR && tok.kind != TK_FUNCTION &&
      tok.kind != TK_METHOD)
    return error_set(out_err, ERR_PARSE, (SourceLoc){0},
                     "unexpected token: expected 'constructor', 'function' or "
                     "'method'; got '%.*s'",
                     (int)tok.len, sa->src + tok.offset);

  if (stream_next(sa->stream, &tok, out_err) != 0)
    return 1;
  analyzer_print(sa, tok);

  if (analyzer_peek(sa, &tok, out_err) != 0)
    return 1;
  if (tok.kind == TK_VOID) {
    if (stream_next(sa->stream, nullptr, out_err) != 0)
      return 1;

    analyzer_print(sa, tok);
  } else if (analyzer_expect_type(sa, out_err) != 0)
    return 1;

  if (analyzer_expect(sa, TK_IDENT, out_err) != 0)
    return 1;

  if (analyzer_expect(sa, TK_LPAREN, out_err) != 0)
    return 1;

  if (analyzer_expect(sa, TK_RPAREN, out_err) != 0)
    return 1;

  if (analyzer_analyze_subroutine_body(sa, out_err) != 0)
    return 1;

  analyzer_close_tag(sa, "subroutineDec");
  return 0;
}

int analyzer_analyze_class(SyntaxAnalyzer *sa, Error *out_err) {
  analyzer_open_tag(sa, "class");
  Token tok = {0};
  if (analyzer_expect(sa, TK_CLASS, out_err) != 0)
    return 1;

  if (analyzer_expect(sa, TK_IDENT, out_err) != 0)
    return 1;

  if (analyzer_expect(sa, TK_LCURLY, out_err) != 0)
    return 1;

  while (true) {
    if (analyzer_peek(sa, &tok, out_err) != 0)
      return 1;
    if (tok.kind != TK_STATIC && tok.kind != TK_FIELD)
      break;

    if (analyzer_analyze_class_var_dec(sa, out_err) != 0)
      return 1;
  }

  while (true) {
    if (analyzer_peek(sa, &tok, out_err) != 0)
      return 1;
    if (tok.kind != TK_CONSTRUCTOR && tok.kind != TK_FUNCTION &&
        tok.kind != TK_METHOD)
      break;

    if (analyzer_analyze_subroutine_dec(sa, out_err) != 0)
      return 1;
  }

  if (analyzer_expect(sa, TK_RCURLY, out_err) != 0)
    return 1;
  analyzer_close_tag(sa, "class");
  return 0;
}