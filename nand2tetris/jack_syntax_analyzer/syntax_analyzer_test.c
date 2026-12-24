#include "../../utest.h"
#include "syntax_analyzer.c"

UTEST(lexer, advance_happy) {
  Arena scratch = {0};

  struct {
    char const *name;
    char const *src;
    Token const *expected_tokens;
    size_t expected_tokens_len;
  } test_cases[] = {
      {
          .name = "should tokenize empty class",
          .src = "class Main {}",
          .expected_tokens =
              (Token const[]){
                  {TK_CLASS, "class", 5},
                  {TK_IDENT, "Main", 4},
                  {TK_LCURLY, "{", 1},
                  {TK_RCURLY, "}", 1},
              },
          .expected_tokens_len = 4,
      },
      {
          .name = "should tokenize field declaration",
          .src = "field int x, y;",
          .expected_tokens =
              (Token const[]){
                  {TK_FIELD, "field", 5},
                  {TK_INT, "int", 3},
                  {TK_IDENT, "x", 1},
                  {TK_COMMA, ",", 1},
                  {TK_IDENT, "y", 1},
                  {TK_SEMICOLON, ";", 1},
              },
          .expected_tokens_len = 6,
      },
      {
          .name = "should tokenize let statement with integer constant",
          .src = "let sum = a + 10;",
          .expected_tokens =
              (Token const[]){
                  {TK_LET, "let", 3},
                  {TK_IDENT, "sum", 3},
                  {TK_EQ, "=", 1},
                  {TK_IDENT, "a", 1},
                  {TK_PLUS, "+", 1},
                  {TK_INT_CONST, "10", 2},
                  {TK_SEMICOLON, ";", 1},
              },
          .expected_tokens_len = 7,
      },
      {
          .name = "should tokenize method call with string constant",
          .src = "do Output.printString(\"hello\");",
          .expected_tokens =
              (Token const[]){
                  {TK_DO, "do", 2},
                  {TK_IDENT, "Output", 6},
                  {TK_DOT, ".", 1},
                  {TK_IDENT, "printString", 11},
                  {TK_LPAREN, "(", 1},
                  {TK_STR_CONST, "hello", 5},
                  {TK_RPAREN, ")", 1},
                  {TK_SEMICOLON, ";", 1},
              },
          .expected_tokens_len = 8,
      },
      {
          .name = "should tokenize if statement with array access and return",
          .src = "if (a[0] < 5) { return true; }",
          .expected_tokens =
              (Token const[]){
                  {TK_IF, "if", 2},
                  {TK_LPAREN, "(", 1},
                  {TK_IDENT, "a", 1},
                  {TK_LBRACKET, "[", 1},
                  {TK_INT_CONST, "0", 1},
                  {TK_RBRACKET, "]", 1},
                  {TK_LT, "<", 1},
                  {TK_INT_CONST, "5", 1},
                  {TK_RPAREN, ")", 1},
                  {TK_LCURLY, "{", 1},
                  {TK_RETURN, "return", 6},
                  {TK_TRUE, "true", 4},
                  {TK_SEMICOLON, ";", 1},
                  {TK_RCURLY, "}", 1},
              },
          .expected_tokens_len = 14,
      },
  };

  struct ActualTokens {
    Token *items;
    size_t count;
    size_t capacity;
  };

  size_t num_test_cases = sizeof(test_cases) / sizeof(test_cases[0]);
  for (size_t i = 0; i < num_test_cases; i++) {
    puts(test_cases[i].name);
    Lexer lexer = {.src = test_cases[i].src,
                   .src_len = strlen(test_cases[i].src),
                   .cur = 0};
    Token tok = {0};
    Error err = {0};
    struct ActualTokens actual = {0};
    while (true) {
      lexer_advance(&lexer, &scratch, &tok, &err);
      ASSERT_EQ_MSG(err.kind, ERR_UNSET, err.message);
      if (tok.kind == TK_EOF) {
        break;
      }
      arena_da_append(&scratch, &actual, tok);
    }
    ASSERT_EQ(test_cases[i].expected_tokens_len, actual.count);
    Token const *expected_tokens = test_cases[i].expected_tokens;
    for (size_t j = 0; j < actual.count; j++) {
      ASSERT_EQ(expected_tokens[j].kind, actual.items[j].kind);
      ASSERT_EQ(expected_tokens[j].len, actual.items[j].len);
      ASSERT_STRNEQ(expected_tokens[j].val, actual.items[j].val,
                    expected_tokens[j].len);
    }

    arena_reset(&scratch);
  }

  arena_free(&scratch);
}

UTEST_MAIN()