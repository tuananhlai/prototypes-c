#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define ARENA_IMPLEMENTATION
#include "../arena.h"
#define STB_DS_IMPLEMENTATION
#include "../stb_ds.h"

typedef enum {
  VM_ERR_UNSET = 0,
  VM_ERR_IO,
  VM_ERR_GENERIC,
} VmErrorKind;

typedef struct {
  // ID of the source file.
  size_t file_id;
  size_t line;
  size_t col;
} SourceLoc;

typedef struct {
  VmErrorKind kind;
  SourceLoc loc;
  char message[256];
} VmError;

[[gnu::format(printf, 4, 5)]]
void vm_error_set(VmError *err, VmErrorKind kind, SourceLoc loc,
                  char const *fmt, ...) {
  if (err == nullptr)
    return;
  assert(err->kind == VM_ERR_UNSET);
  err->kind = kind;
  err->loc = loc;
  va_list args;
  va_start(args, fmt);
  vsnprintf(err->message, sizeof(err->message), fmt, args);
  va_end(args);
}

typedef enum {
  TK_PUSH = 0,
  TK_POP,
  TK_ADD,
  TK_SUB,
  TK_NEG,
  TK_EQ,
  TK_GT,
  TK_LT,
  TK_AND,
  TK_OR,
  TK_NOT,
  TK_CONSTANT,
  TK_LOCAL,
  TK_ARGUMENT,
  TK_THIS,
  TK_THAT,
  TK_TEMP,
  TK_STATIC,
  TK_POINTER,
  TK_NUMBER,
  TK_LABEL,
  TK_IFGOTO,
  TK_GOTO,
  TK_SYMBOL,
  TK_FUNCTION,
  TK_RETURN,
  TK_CALL,
} TokenKind;

static char const *const keywords[] = {
    [TK_PUSH] = "push",
    [TK_POP] = "pop",
    [TK_ADD] = "add",
    [TK_SUB] = "sub",
    [TK_NEG] = "neg",
    [TK_EQ] = "eq",
    [TK_GT] = "gt",
    [TK_LT] = "lt",
    [TK_AND] = "and",
    [TK_OR] = "or",
    [TK_NOT] = "not",
    [TK_CONSTANT] = "constant",
    [TK_LOCAL] = "local",
    [TK_ARGUMENT] = "argument",
    [TK_THIS] = "this",
    [TK_THAT] = "that",
    [TK_TEMP] = "temp",
    [TK_STATIC] = "static",
    [TK_POINTER] = "pointer",
    [TK_LABEL] = "label",
    [TK_IFGOTO] = "if-goto",
    [TK_GOTO] = "goto",
    [TK_FUNCTION] = "function",
    [TK_RETURN] = "return",
    [TK_CALL] = "call",
};

static size_t const NUM_KEYWORDS = sizeof(keywords) / sizeof(keywords[0]);

typedef struct {
  TokenKind kind;
  size_t offset;
  size_t len;
} Token;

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

  return -1;
}

static Token token_create3(TokenKind kind, size_t len, size_t offset) {
  return (Token){
      .kind = kind,
      .offset = offset,
      .len = len,
  };
}

typedef struct {
  Token *items;
  size_t count;
  size_t capacity;
} TokenList;

typedef struct {
  // Index of the character current being processed.
  size_t cur;
  char const *vm_line;
  size_t vm_line_len;
  // Source file ID (for error reporting).
  size_t file_id;
  // Line number, start at 1. (for error reporting).
  size_t line_num;
} Lexer;

static bool is_keyword_char(char c) {
  return (c >= 'a' && c <= 'z') || c == '-';
}

static bool is_symbol_char(char c) {
  return isalnum(c) || c == '_' || c == '.' || c == ':';
}

static int lexer_read_keyword(Lexer *lexer, Token *out_token) {
  assert(lexer->cur < lexer->vm_line_len);
  assert(is_keyword_char(lexer->vm_line[lexer->cur]));

  size_t cur_tmp = lexer->cur;
  while (cur_tmp < lexer->vm_line_len &&
         is_keyword_char(lexer->vm_line[cur_tmp])) {
    cur_tmp++;
  }
  // without this if-clause, `pushA` would be parsed as two tokens.
  if (cur_tmp < lexer->vm_line_len && is_symbol_char(lexer->vm_line[cur_tmp])) {
    return -1;
  }

  TokenKind kind;
  if (keyword_to_token_kind(cur_tmp - lexer->cur, lexer->vm_line + lexer->cur,
                            &kind) != 0) {
    return -1;
  }

  *out_token = token_create3(kind, cur_tmp - lexer->cur, lexer->cur);
  lexer->cur = cur_tmp;
  return 0;
}

// Read a number token. Return 0 if a token was read, -1 otherwise.
static void lexer_read_number(Lexer *lexer, Token *out_token,
                              VmError *out_err) {
  assert(lexer->cur < lexer->vm_line_len);
  assert(isdigit((unsigned char)lexer->vm_line[lexer->cur]));

  size_t cur_tmp = lexer->cur;
  while (cur_tmp < lexer->vm_line_len &&
         isdigit((unsigned char)lexer->vm_line[cur_tmp])) {
    cur_tmp++;
  }
  // without this if-clause, `123a` would be parsed as two tokens.
  if (cur_tmp < lexer->vm_line_len && is_symbol_char(lexer->vm_line[cur_tmp])) {
    vm_error_set(out_err, VM_ERR_GENERIC,
                 (SourceLoc){lexer->file_id, lexer->line_num, lexer->cur + 1},
                 "invalid number literal '%.*s'",
                 (int)(cur_tmp + 1 - lexer->cur), lexer->vm_line + lexer->cur);
    return;
  }

  *out_token = token_create3(TK_NUMBER, cur_tmp - lexer->cur, lexer->cur);
  lexer->cur = cur_tmp;
}

static void lexer_read_symbol(Lexer *lexer, Token *out_token) {
  assert(lexer->cur < lexer->vm_line_len);
  // the first character of a symbol cannot be a digit.
  assert(!isdigit(lexer->vm_line[lexer->cur]));
  assert(is_symbol_char(lexer->vm_line[lexer->cur]));

  size_t cur_tmp = lexer->cur;
  while (cur_tmp < lexer->vm_line_len &&
         is_symbol_char(lexer->vm_line[cur_tmp])) {
    cur_tmp++;
  }

  *out_token = token_create3(TK_SYMBOL, cur_tmp - lexer->cur, lexer->cur);
  lexer->cur = cur_tmp;
}

/**
 * Convert the given VM code into a list of tokens. Memories for both the list
 * and the elements will be allocated from the given arena allocator.
 */
static void lexer_tokenize(Lexer *lexer, Arena *arena, TokenList *out_tokens,
                           VmError *out_err) {
  Token token = {0};
  char cur_char;
  while (lexer->cur < lexer->vm_line_len) {
    cur_char = lexer->vm_line[lexer->cur];

    if (isspace(cur_char)) {
      lexer->cur++;
      continue;
    }

    if (lexer->cur + 1 < lexer->vm_line_len && cur_char == '/' &&
        lexer->vm_line[lexer->cur + 1] == '/') {
      break;
    }

    if (isdigit(cur_char)) {
      lexer_read_number(lexer, &token, out_err);
      if (out_err->kind != VM_ERR_UNSET) {
        return;
      }
      arena_da_append(arena, out_tokens, token);
      continue;
    }

    if (is_keyword_char(cur_char) && lexer_read_keyword(lexer, &token) == 0) {
      arena_da_append(arena, out_tokens, token);
      continue;
    }

    if (is_symbol_char(cur_char)) {
      lexer_read_symbol(lexer, &token);
      arena_da_append(arena, out_tokens, token);
      continue;
    }

    vm_error_set(out_err, VM_ERR_GENERIC,
                 (SourceLoc){lexer->file_id, lexer->line_num, lexer->cur + 1},
                 "invalid token '%c'", cur_char);
    return;
  }
}

typedef struct {
  size_t cur;
  char const *line;
  size_t line_len;
  TokenList const *tokens;
  // Source file ID (for error reporting).
  size_t file_id;
  // Line number, start at 1. (for error reporting).
  size_t line_num;
} Parser;

typedef enum {
  MS_ARGUMENT,
  MS_LOCAL,
  MS_STATIC,
  MS_CONSTANT,
  MS_THIS,
  MS_THAT,
  MS_POINTER,
  MS_TEMP,
} MemorySegment;

typedef enum {
  CMD_PUSH,
  CMD_POP,
  CMD_ADD,
  CMD_SUB,
  CMD_AND,
  CMD_OR,
  CMD_NEG,
  CMD_NOT,
  CMD_EQ,
  CMD_GT,
  CMD_LT,
  CMD_LBL,
  CMD_GOTO,
  CMD_IFGOTO,
  CMD_FUNC,
  CMD_CALL,
  CMD_RET,
} CommandKind;

typedef struct {
  MemorySegment segment;
  size_t index;
} CommandPushArgs;

typedef struct {
  MemorySegment segment;
  size_t index;
} CommandPopArgs;

typedef struct {
  char const *symbol;
  size_t symbol_len;
} CommandLblArgs;

typedef struct {
  char const *symbol;
  size_t symbol_len;
} CommandGotoArgs;

typedef struct {
  char const *symbol;
  size_t symbol_len;
} CommandIfgotoArgs;

typedef struct {
  char const *fn_name;
  size_t fn_name_len;
  size_t n_vars;
} CommandFuncArgs;

typedef struct {
  char const *fn_name;
  size_t fn_name_len;
  size_t n_args;
} CommandCallArgs;

typedef struct {
  CommandKind kind;
  union {
    CommandPushArgs push;
    CommandPopArgs pop;
    CommandLblArgs lbl;
    CommandGotoArgs gotoz;
    CommandIfgotoArgs ifgoto;
    CommandFuncArgs func;
    CommandCallArgs call;
  } args;
} Command;

Command command_push_new(MemorySegment segment, size_t index) {
  return (Command){
      .kind = CMD_PUSH,
      .args = {.push = {segment, index}},
  };
}
Command command_pop_new(MemorySegment segment, size_t index) {
  return (Command){
      .kind = CMD_POP,
      .args = {.pop = {segment, index}},
  };
}
Command command_add_new(void) { return (Command){.kind = CMD_ADD}; }
Command command_sub_new(void) { return (Command){.kind = CMD_SUB}; }
Command command_and_new(void) { return (Command){.kind = CMD_AND}; }
Command command_or_new(void) { return (Command){.kind = CMD_OR}; }
Command command_neg_new(void) { return (Command){.kind = CMD_NEG}; }
Command command_not_new(void) { return (Command){.kind = CMD_NOT}; }
Command command_eq_new(void) { return (Command){.kind = CMD_EQ}; }
Command command_gt_new(void) { return (Command){.kind = CMD_GT}; }
Command command_lt_new(void) { return (Command){.kind = CMD_LT}; }
Command command_lbl_new(size_t symbol_len, char const symbol[symbol_len]) {
  return (Command){
      .kind = CMD_LBL,
      .args = {.lbl = {symbol, symbol_len}},
  };
}
Command command_goto_new(size_t symbol_len, char const symbol[symbol_len]) {
  return (Command){
      .kind = CMD_GOTO,
      .args = {.gotoz = {symbol, symbol_len}},
  };
}
Command command_ifgoto_new(size_t symbol_len, char const symbol[symbol_len]) {
  return (Command){
      .kind = CMD_IFGOTO,
      .args = {.ifgoto = {symbol, symbol_len}},
  };
}
Command command_func_new(size_t symbol_len, char const symbol[symbol_len],
                         size_t n_vars) {
  return (Command){
      .kind = CMD_FUNC,
      .args = {.func = {symbol, symbol_len, n_vars}},
  };
}
Command command_call_new(size_t symbol_len, char const symbol[symbol_len],
                         size_t n_args) {
  return (Command){
      .kind = CMD_CALL,
      .args = {.call = {symbol, symbol_len, n_args}},
  };
}
Command command_ret_new(void) { return (Command){.kind = CMD_RET}; }

// Hack Assembly code which pushes the value stored inside the D register
// into the stack.
static char const *hack_asm_push = "@SP\nAM=M+1\nA=A-1\nM=D\n";

static void parser_read_segment(Parser *p, MemorySegment *out_ms,
                                VmError *out_err) {
  if (p->cur >= p->tokens->count) {
    vm_error_set(out_err, VM_ERR_GENERIC,
                 (SourceLoc){p->file_id, p->line_num, p->line_len + 1},
                 "expected memory segment, got end of line");
    return;
  }

  Token cur_tok = p->tokens->items[p->cur];
  switch (cur_tok.kind) {
  case TK_CONSTANT: {
    *out_ms = MS_CONSTANT;
    break;
  }
  case TK_LOCAL: {
    *out_ms = MS_LOCAL;
    break;
  }
  case TK_ARGUMENT: {
    *out_ms = MS_ARGUMENT;
    break;
  }
  case TK_THIS: {
    *out_ms = MS_THIS;
    break;
  }
  case TK_THAT: {
    *out_ms = MS_THAT;
    break;
  }
  case TK_TEMP: {
    *out_ms = MS_TEMP;
    break;
  }
  case TK_STATIC: {
    *out_ms = MS_STATIC;
    break;
  }
  case TK_POINTER: {
    *out_ms = MS_POINTER;
    break;
  }
  default: {
    vm_error_set(out_err, VM_ERR_GENERIC,
                 (SourceLoc){p->file_id, p->line_num, cur_tok.offset + 1},
                 "expected memory segment, got '%.*s'", (int)cur_tok.len,
                 p->line + cur_tok.offset);
    return;
  }
  }

  p->cur++;
}

#define VM_NUMBER_MAX 32767

static void parser_read_number(Parser *p, size_t *out_num, VmError *out_err) {
  if (p->cur >= p->tokens->count) {
    vm_error_set(out_err, VM_ERR_GENERIC,
                 (SourceLoc){p->file_id, p->line_num, p->line_len + 1},
                 "expected number, got end of line");
    return;
  }
  Token token = p->tokens->items[p->cur];
  if (token.kind != TK_NUMBER) {
    vm_error_set(out_err, VM_ERR_GENERIC,
                 (SourceLoc){p->file_id, p->line_num, token.offset + 1},
                 "expected number, got '%.*s'", (int)token.len,
                 p->line + token.offset);
    return;
  }

  char num_str[token.len + 1];
  num_str[token.len] = '\0';
  memcpy(num_str, p->line + token.offset, token.len);

  int num = atoi(num_str);
  assert(num >= 0);
  if (num > VM_NUMBER_MAX) {
    vm_error_set(out_err, VM_ERR_GENERIC,
                 (SourceLoc){p->file_id, p->line_num, token.offset + 1},
                 "number literal '%.*s' exceeds maximum value", (int)token.len,
                 p->line + token.offset);
    return;
  }

  *out_num = num;
  p->cur++;
}

static void parser_read_eol(Parser *p, VmError *out_err) {
  if (p->cur >= p->tokens->count) {
    return;
  }

  Token cur_tok = p->tokens->items[p->cur];
  vm_error_set(out_err, VM_ERR_GENERIC,
               (SourceLoc){p->file_id, p->line_num, cur_tok.offset + 1},
               "expected end of line, got '%.*s'", (int)cur_tok.len,
               p->line + cur_tok.offset);
}

static void parser_read_symbol(Parser *p, size_t *out_n,
                               char const **out_symbol, VmError *out_err) {
  if (p->cur >= p->tokens->count) {
    vm_error_set(out_err, VM_ERR_GENERIC,
                 (SourceLoc){p->file_id, p->line_num, p->line_len + 1},
                 "expected symbol, got end of line");
    return;
  }
  Token cur_tok = p->tokens->items[p->cur];
  if (cur_tok.kind != TK_SYMBOL) {
    vm_error_set(out_err, VM_ERR_GENERIC,
                 (SourceLoc){p->file_id, p->line_num, cur_tok.offset + 1},
                 "expected symbol, got '%.*s'", (int)cur_tok.len,
                 p->line + cur_tok.offset);
    return;
  }

  *out_n = cur_tok.len;
  *out_symbol = p->line + cur_tok.offset;
  p->cur++;
}

#define TEMP_ADDR 5

static char const *hack_asm_pop = "@SP\nAM=M-1\nD=M\n";

#define FN_FRAME_SIZE 5

/**
 * Parse the list of tokens into a Command.
 */
static void parser_parse(Parser *p, Command *out_cmd, VmError *out_err) {
  if (p->tokens->count == 0) {
    return;
  }

  Token cur_tok = p->tokens->items[p->cur];
  TokenKind cur_token_kind = cur_tok.kind;
  if (cur_token_kind == TK_PUSH) {
    p->cur++;
    MemorySegment segment = {0};
    parser_read_segment(p, &segment, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    size_t index = 0;
    parser_read_number(p, &index, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    if (segment == MS_POINTER && index != 0 && index != 1) {
      Token index_tok = p->tokens->items[p->cur - 1];
      vm_error_set(
          out_err, VM_ERR_GENERIC,
          (SourceLoc){p->file_id, p->line_num, index_tok.offset + 1},
          "invalid index for pointer segment: expect 0 or 1, got '%zu'", index);
      return;
    }

    parser_read_eol(p, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    *out_cmd = command_push_new(segment, index);
    return;
  }

  if (cur_token_kind == TK_POP) {
    p->cur++;

    MemorySegment segment = {0};
    parser_read_segment(p, &segment, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    if (segment == MS_CONSTANT) {
      Token seg_tok = p->tokens->items[p->cur - 1];
      vm_error_set(out_err, VM_ERR_GENERIC,
                   (SourceLoc){p->file_id, p->line_num, seg_tok.offset + 1},
                   "cannot pop into constant segment");
      return;
    }

    size_t index = 0;
    parser_read_number(p, &index, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    if (segment == MS_POINTER && index != 0 && index != 1) {
      Token index_tok = p->tokens->items[p->cur - 1];
      vm_error_set(
          out_err, VM_ERR_GENERIC,
          (SourceLoc){p->file_id, p->line_num, index_tok.offset + 1},
          "invalid index for pointer segment: expect 0 or 1, got '%zu'", index);
      return;
    }

    parser_read_eol(p, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    *out_cmd = command_pop_new(segment, index);
    return;
  }

  if (cur_token_kind == TK_ADD || cur_token_kind == TK_SUB ||
      cur_token_kind == TK_AND || cur_token_kind == TK_OR) {
    p->cur++;

    parser_read_eol(p, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    if (cur_token_kind == TK_ADD)
      *out_cmd = command_add_new();
    else if (cur_token_kind == TK_SUB)
      *out_cmd = command_sub_new();
    else if (cur_token_kind == TK_AND)
      *out_cmd = command_and_new();
    else if (cur_token_kind == TK_OR)
      *out_cmd = command_or_new();
    else
      assert(false && "unexpected binary expression token kind");

    return;
  }

  if (cur_token_kind == TK_NEG || cur_token_kind == TK_NOT) {
    p->cur++;

    parser_read_eol(p, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    if (cur_token_kind == TK_NEG)
      *out_cmd = command_neg_new();
    else if (cur_token_kind == TK_NOT)
      *out_cmd = command_not_new();
    else
      assert(false && "unexpected unary expression token kind");

    return;
  }

  if (cur_token_kind == TK_EQ || cur_token_kind == TK_GT ||
      cur_token_kind == TK_LT) {
    p->cur++;

    parser_read_eol(p, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    if (cur_token_kind == TK_EQ)
      *out_cmd = command_eq_new();
    else if (cur_token_kind == TK_GT)
      *out_cmd = command_gt_new();
    else if (cur_token_kind == TK_LT)
      *out_cmd = command_lt_new();
    else
      assert(false && "unexpected comparison expression token kind");

    return;
  }

  if (cur_token_kind == TK_LABEL) {
    p->cur++;

    size_t n = 0;
    char const *symbol = nullptr;
    parser_read_symbol(p, &n, &symbol, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    parser_read_eol(p, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    *out_cmd = command_lbl_new(n, symbol);
    return;
  }

  if (cur_token_kind == TK_GOTO) {
    p->cur++;

    size_t n = 0;
    char const *symbol = nullptr;
    parser_read_symbol(p, &n, &symbol, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    parser_read_eol(p, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    *out_cmd = command_goto_new(n, symbol);
    return;
  }

  if (cur_token_kind == TK_IFGOTO) {
    p->cur++;

    size_t n = 0;
    char const *symbol = nullptr;
    parser_read_symbol(p, &n, &symbol, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    parser_read_eol(p, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    *out_cmd = command_ifgoto_new(n, symbol);
    return;
  }

  if (cur_token_kind == TK_CALL) {
    p->cur++;

    size_t n = 0;
    char const *symbol = nullptr;
    parser_read_symbol(p, &n, &symbol, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    size_t n_args = 0;
    parser_read_number(p, &n_args, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    parser_read_eol(p, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    *out_cmd = command_call_new(n, symbol, n_args);
    return;
  }

  if (cur_token_kind == TK_FUNCTION) {
    p->cur++;

    size_t n = 0;
    char const *symbol = nullptr;
    parser_read_symbol(p, &n, &symbol, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    size_t n_args = 0;
    parser_read_number(p, &n_args, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    parser_read_eol(p, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    *out_cmd = command_func_new(n, symbol, n_args);
    return;
  }

  if (cur_token_kind == TK_RETURN) {
    p->cur++;

    parser_read_eol(p, out_err);
    if (out_err->kind != VM_ERR_UNSET)
      return;

    *out_cmd = command_ret_new();
    return;
  }

  vm_error_set(out_err, VM_ERR_GENERIC,
               (SourceLoc){p->file_id, p->line_num, cur_tok.offset + 1},
               "invalid command '%.*s'", (int)cur_tok.len,
               p->line + cur_tok.offset);
}

/**
 * @brief Read a line from a file stream into `out`. Newline character IS NOT
 * INCLUDED. Memories will be allocated from the given arena allocator.
 * @return EOF (-1) if we reached EOF and no data were read. 0 otherwise.
 */
static int readline(FILE *fp, Arena *arena, char **out, size_t *out_len) {
  struct StringBuilder {
    char *items;
    size_t count;
    size_t capacity;
  };

  struct StringBuilder sb = {0};

  int ch;
  while (true) {
    ch = fgetc(fp);
    if (ch == '\n' || ch == EOF) {
      break;
    }
    arena_da_append(arena, &sb, ch);
  }

  if (sb.count == 0 && ch == EOF)
    return EOF;

  arena_da_append(arena, &sb, '\0');
  *out = sb.items;
  *out_len = sb.count - 1;
  return 0;
}

typedef struct {
  // Reset after parsing each line of VM code.
  Arena line_arena;
  // Prefix string for symbols within a file.
  char const *_symbol_prefix;
  // Name of the function for which we're currently processing commands.
  struct {
    char *data;
    size_t len;
    size_t cap;
  } cur_fn_name;
  // Counter used to generate unique internal labels.
  size_t label_idx;
} Translator;

void translator_init(Translator *t) {
  t->line_arena = (Arena){0};
  t->cur_fn_name.data = nullptr;
  t->cur_fn_name.len = 0;
  t->cur_fn_name.cap = 0;
}

void translator_deinit(Translator *t) {
  t->cur_fn_name.len = 0;
  t->cur_fn_name.cap = 0;
  free(t->cur_fn_name.data);
  arena_free(&t->line_arena);
}

static char const *translator_gen_label(Translator *t) {
  return arena_sprintf(&t->line_arena, "%s$L%zu", t->_symbol_prefix,
                       t->label_idx++);
}

static void translator_translate_push(Translator *t, CommandPushArgs args,
                                      char **out) {
  Arena *arena = &t->line_arena;

  switch (args.segment) {
  case MS_ARGUMENT: {
    *out = arena_sprintf(arena, "@ARG\nD=M\n@%zu\nA=D+A\nD=M\n%s", args.index,
                         hack_asm_push);
    break;
  }
  case MS_LOCAL: {
    *out = arena_sprintf(arena, "@LCL\nD=M\n@%zu\nA=D+A\nD=M\n%s", args.index,
                         hack_asm_push);
    break;
  }
  case MS_STATIC: {
    *out = arena_sprintf(arena, "@%s.%zu\nD=M\n%s", t->_symbol_prefix,
                         args.index, hack_asm_push);
    break;
  }
  case MS_CONSTANT: {
    *out = arena_sprintf(arena, "@%zu\nD=A\n%s", args.index, hack_asm_push);
    break;
  }
  case MS_THIS: {
    *out = arena_sprintf(arena, "@THIS\nD=M\n@%zu\nA=D+A\nD=M\n%s", args.index,
                         hack_asm_push);
    break;
  }
  case MS_THAT: {
    *out = arena_sprintf(arena, "@THAT\nD=M\n@%zu\nA=D+A\nD=M\n%s", args.index,
                         hack_asm_push);
    break;
  }
  case MS_POINTER: {
    assert((args.index == 0 || args.index == 1) &&
           "expected index to be '0' or '1'");
    char const *src_addr = args.index == 0 ? "THIS" : "THAT";
    *out = arena_sprintf(arena, "@%s\nD=M\n%s", src_addr, hack_asm_push);
    break;
  }
  case MS_TEMP: {
    *out = arena_sprintf(arena, "@%zu\nD=M\n%s", TEMP_ADDR + args.index,
                         hack_asm_push);
    break;
  }
  default: {
    assert(false && "unexpected memory segment encountered");
  }
  }
}

static void translator_translate_pop(Translator *t, CommandPopArgs args,
                                     char **out) {
  Arena *arena = &t->line_arena;

  switch (args.segment) {
  case MS_LOCAL:
  case MS_ARGUMENT:
  case MS_THIS:
  case MS_THAT: {
    char const *dest_addr;
    if (args.segment == MS_LOCAL)
      dest_addr = "LCL";
    else if (args.segment == MS_ARGUMENT)
      dest_addr = "ARG";
    else if (args.segment == MS_THIS)
      dest_addr = "THIS";
    else if (args.segment == MS_THAT)
      dest_addr = "THAT";
    else
      assert(false && "unexpected memory segment encountered");

    *out = arena_sprintf(arena,
                         "@%zu\nD=A\n@%s\nD=D+M\n@R13\nM=D\n%s@R13\nA=M\nM=D\n",
                         args.index, dest_addr, hack_asm_pop);
    break;
  }
  case MS_TEMP: {
    *out = arena_sprintf(arena, "%s@%zu\nM=D\n", hack_asm_pop,
                         TEMP_ADDR + args.index);
    break;
  }
  case MS_POINTER: {
    char const *dest_addr = args.index == 0 ? "THIS" : "THAT";
    *out = arena_sprintf(arena, "%s@%s\nM=D\n", hack_asm_pop, dest_addr);
    break;
  }
  case MS_STATIC: {
    *out = arena_sprintf(arena, "%s@%s.%zu\nM=D\n", hack_asm_pop,
                         t->_symbol_prefix, args.index);
    break;
  }
  default: {
    assert(false && "unexpected memory segment encountered");
  }
  }
}

static char const *translator_next_retaddr(Translator *t) {
  return arena_sprintf(&t->line_arena, "%.*s$ret.%zu", (int)t->cur_fn_name.len,
                       t->cur_fn_name.data, t->label_idx++);
}

static char const *translator_get_label(Translator *t, size_t n,
                                        char const label[n]) {
  if (t->cur_fn_name.len == 0) {
    return arena_sprintf(&t->line_arena, "%.*s", (int)n, label);
  }

  return arena_sprintf(&t->line_arena, "%s$%.*s", t->cur_fn_name.data, (int)n,
                       label);
}

static void translator_translate_cmd(Translator *t, Command cmd, char **out) {
  Arena *arena = &t->line_arena;

  switch (cmd.kind) {
  case CMD_PUSH:
    translator_translate_push(t, cmd.args.push, out);
    break;
  case CMD_POP:
    translator_translate_pop(t, cmd.args.pop, out);
    break;
  case CMD_ADD:
  case CMD_SUB:
  case CMD_AND:
  case CMD_OR: {
    char const *set_data_reg_cmd;
    if (cmd.kind == CMD_ADD)
      set_data_reg_cmd = "M=D+M";
    else if (cmd.kind == CMD_SUB)
      set_data_reg_cmd = "M=M-D";
    else if (cmd.kind == CMD_AND)
      set_data_reg_cmd = "M=D&M";
    else
      set_data_reg_cmd = "M=D|M";

    *out =
        arena_sprintf(arena, "@SP\nAM=M-1\nD=M\nA=A-1\n%s\n", set_data_reg_cmd);
    break;
  }
  case CMD_NEG:
  case CMD_NOT: {
    char const *set_data_reg_cmd;
    if (cmd.kind == CMD_NEG)
      set_data_reg_cmd = "M=-M";
    else
      set_data_reg_cmd = "M=!M";

    *out = arena_sprintf(arena, "@SP\nA=M-1\n%s\n", set_data_reg_cmd);
    break;
  }
  case CMD_EQ:
  case CMD_GT:
  case CMD_LT: {
    char const *keep_true_label = translator_gen_label(t);
    char const *conditional_jmp;
    if (cmd.kind == CMD_EQ)
      conditional_jmp = "JEQ";
    else if (cmd.kind == CMD_GT)
      conditional_jmp = "JGT";
    else
      conditional_jmp = "JLT";

    *out = arena_sprintf(arena,
                         "@SP\n"
                         "AM=M-1\n"
                         "D=M\n"
                         "@SP\n"
                         "A=M-1\n"
                         "D=M-D\n"
                         "M=-1\n"
                         "@%s\n"
                         "D;%s\n" // conditional jump command
                         "@SP\n"
                         "A=M-1\n"
                         "M=0\n"
                         "(%s)\n",
                         keep_true_label, conditional_jmp, keep_true_label);
    break;
  }
  case CMD_LBL: {
    CommandLblArgs args = cmd.args.lbl;
    *out = arena_sprintf(arena, "(%s)\n",
                         translator_get_label(t, args.symbol_len, args.symbol));
    break;
  }
  case CMD_GOTO: {
    CommandGotoArgs args = cmd.args.gotoz;
    *out = arena_sprintf(arena, "@%s\n0;JMP\n",
                         translator_get_label(t, args.symbol_len, args.symbol));
    break;
  }
  case CMD_IFGOTO: {
    CommandIfgotoArgs args = cmd.args.ifgoto;
    *out = arena_sprintf(arena,
                         "@SP\n"
                         "AM=M-1\n"
                         "D=M\n"
                         "@%s\n"
                         "D;JNE\n",
                         translator_get_label(t, args.symbol_len, args.symbol));
    break;
  }
  case CMD_CALL: {
    CommandCallArgs args = cmd.args.call;

    char const *return_addr = translator_next_retaddr(t);

    // Copy return address to R13, function instruction address to R14, ARG's
    // offset to R15, then jump to function call routine.
    *out = arena_sprintf(arena,
                         "@%s\n" // push return address, current value of LCL,
                                 // ARGS, THIS, THAT to stack
                         "D=A\n"
                         "@R13\n"
                         "M=D\n"
                         "@%.*s\n"
                         "D=A\n"
                         "@R14\n"
                         "M=D\n"
                         "@%zu\n"
                         "D=A\n"
                         "@R15\n"
                         "M=D\n"
                         "@$CALL\n"
                         "0;JMP\n"
                         "(%s)\n",
                         return_addr, (int)args.fn_name_len, args.fn_name,
                         FN_FRAME_SIZE + args.n_args, return_addr);
    break;
  }
  case CMD_FUNC: {
    CommandFuncArgs args = cmd.args.func;
    if (t->cur_fn_name.cap < args.fn_name_len + 1) {
      t->cur_fn_name.cap = args.fn_name_len + 1;
      t->cur_fn_name.data = realloc(t->cur_fn_name.data, t->cur_fn_name.cap);
    }
    t->cur_fn_name.len = args.fn_name_len;
    t->cur_fn_name.data[args.fn_name_len] = '\0';
    memcpy(t->cur_fn_name.data, args.fn_name, args.fn_name_len);

    char const *loop_label = translator_gen_label(t);
    char const *loop_end_label = translator_gen_label(t);
    if (args.n_vars == 0) {
      *out =
          arena_sprintf(arena, "(%.*s)\n", (int)args.fn_name_len, args.fn_name);
    } else if (args.n_vars == 1) {
      *out = arena_sprintf(arena,
                           "(%.*s)\n"
                           "@SP\n"
                           "AM=M+1\n"
                           "A=A-1\n"
                           "M=0\n",
                           (int)args.fn_name_len, args.fn_name);
    } else {
      *out =
          arena_sprintf(arena,
                        "(%.*s)\n"
                        "@%zu\n"
                        "D=A\n"
                        "@R13\n"
                        "M=D\n"
                        "(%s)\n" // loop start
                        "@R13\n"
                        "D=M\n"
                        "@%s\n" // loop end
                        "D;JEQ\n"
                        "@SP\n"
                        "AM=M+1\n"
                        "A=A-1\n"
                        "M=0\n"
                        "@R13\n"
                        "M=M-1\n"
                        "@%s\n" // loop start
                        "0;JMP\n"
                        "(%s)\n",
                        (int)args.fn_name_len, args.fn_name, args.n_vars,
                        loop_label, loop_end_label, loop_label, loop_end_label);
    }
    break;
  }
  case CMD_RET:
    *out = "@$RET\n0;JMP\n";
    break;
  default:
    assert(false && "unexpected command kind encountered");
  }
}

static void write_bootstrap_asm(FILE *out, VmError *out_err) {
  char const *setup_sp_asm = "@256\n"
                             "D=A\n"
                             "@SP\n"
                             "M=D\n";
  char const *return_routine_asm =
      "($RET)\n"
      "@ARG\n"
      "D=M\n"
      "@R15\n"
      "M=D\n"
      "@SP\n"
      "AM=M-1\n"
      "D=M\n"
      "@R13\n" // store result in R13
      "M=D\n"
      "@LCL\n" // *SP = *LCL
      "D=M\n"
      "@SP\n"
      "AM=D-1\n"
      "D=M\n"
      "@THAT\n"
      "M=D\n"
      "@SP\n"
      "AM=M-1\n"
      "D=M\n"
      "@THIS\n"
      "M=D\n"
      "@SP\n"
      "AM=M-1\n"
      "D=M\n"
      "@ARG\n"
      "M=D\n"
      "@SP\n"
      "AM=M-1\n"
      "D=M\n"
      "@LCL\n"
      "M=D\n"
      "@SP\n"
      "AM=M-1\n"
      "D=M\n"
      "@R14\n"
      "M=D\n"
      "@R15\n" // *SP = old *ARGS
      "D=M\n"
      "@SP\n"
      "M=D\n"
      "@R13\n" // push result from R13 to top of the stack
      "D=M\n"
      "@SP\n"
      "AM=M+1\n"
      "A=A-1\n"
      "M=D\n"
      "@R14\n" // jump to return address stored in R14
      "A=M\n"
      "0;JMP\n";
  char const *call_routine_asm =
      "($CALL)\n"
      "@R13\n" // return address
      "D=M\n"
      "@SP\n"
      "AM=M+1\n"
      "A=A-1\n"
      "M=D\n"
      "@LCL\n"
      "D=M\n"
      "@SP\n"
      "AM=M+1\n"
      "A=A-1\n"
      "M=D\n"
      "@ARG\n"
      "D=M\n"
      "@SP\n"
      "AM=M+1\n"
      "A=A-1\n"
      "M=D\n"
      "@THIS\n"
      "D=M\n"
      "@SP\n"
      "AM=M+1\n"
      "A=A-1\n"
      "M=D\n"
      "@THAT\n"
      "D=M\n"
      "@SP\n"
      "AM=M+1\n"
      "A=A-1\n"
      "M=D\n"
      "@R15\n" // *ARG = *SP - frame_size - number of arguments
      "D=M\n"
      "@SP\n"
      "D=M-D\n"
      "@ARG\n"
      "M=D\n"
      "@SP\n" // *LCL = *SP
      "D=M\n"
      "@LCL\n"
      "M=D\n"
      "@R14\n"
      "A=M\n"
      "0;JMP\n";
  char const *call_sys_init_asm = "@$SYS_INIT_RET\n"
                                  "D=A\n"
                                  "@R13\n"
                                  "@Sys.init\n"
                                  "D=A\n"
                                  "@R14\n"
                                  "M=D\n"
                                  "@R15\n"
                                  "M=0\n"
                                  "@$CALL\n"
                                  "0;JMP\n"
                                  "(SYS_INIT_RET)\n";

  if (fputs(setup_sp_asm, out) == EOF) {
    vm_error_set(out_err, VM_ERR_IO, (SourceLoc){0},
                 "cannot write initialization code: %s", strerror(errno));
    return;
  }

  if (fputs(call_sys_init_asm, out) == EOF) {
    vm_error_set(out_err, VM_ERR_IO, (SourceLoc){0},
                 "cannot write Sys.init call: %s", strerror(errno));
    return;
  }

  if (fputs(return_routine_asm, out) == EOF) {
    vm_error_set(out_err, VM_ERR_IO, (SourceLoc){0},
                 "cannot write return routine asm: %s", strerror(errno));
    return;
  }
  if (fputs(call_routine_asm, out) == EOF) {
    vm_error_set(out_err, VM_ERR_IO, (SourceLoc){0},
                 "cannot write call routine asm: %s", strerror(errno));
    return;
  }
}

typedef struct {
  FILE *f;
  // A string to be used as prefixes for label & variables within
  // the translated ASM code.
  char const *symbol_prefix;
} VmSourceFile;

/** Translate the given input files and write the result to `out`. */
void translator_translate(Translator *t, size_t in_files_len,
                          VmSourceFile in_files[in_files_len],
                          bool skip_bootstrap_asm, FILE *out,
                          VmError *out_err) {
  if (!skip_bootstrap_asm) {
    write_bootstrap_asm(out, out_err);
    if (out_err->kind != VM_ERR_UNSET) {
      return;
    }
  }

  for (size_t i = 0; i < in_files_len; i++) {
    t->_symbol_prefix = in_files[i].symbol_prefix;

    size_t line_num = 0;
    while (true) {
      arena_reset(&t->line_arena);
      char *line = nullptr;
      size_t line_len = 0;
      if (readline(in_files[i].f, &t->line_arena, &line, &line_len) == EOF) {
        break;
      }
      line_num++;

      TokenList tokens = {0};
      Lexer lexer = {
          .cur = 0,
          .vm_line = line,
          .vm_line_len = line_len,
          .file_id = i,
          .line_num = line_num,
      };
      lexer_tokenize(&lexer, &t->line_arena, &tokens, out_err);
      if (out_err->kind != VM_ERR_UNSET) {
        return;
      }

      if (tokens.count == 0)
        continue;

      Command cmd = {0};
      Parser parser = {
          .cur = 0,
          .line = line,
          .line_len = line_len,
          .tokens = &tokens,
          .file_id = i,
          .line_num = line_num,
      };
      parser_parse(&parser, &cmd, out_err);
      if (out_err->kind != VM_ERR_UNSET) {
        return;
      }

      char *hack = nullptr;
      translator_translate_cmd(t, cmd, &hack);
      if (fputs(hack, out) == EOF && ferror(out)) {
        vm_error_set(out_err, VM_ERR_IO, (SourceLoc){0},
                     "cannot write to destination: %s", strerror(errno));
        return;
      }
    }
  }
}
