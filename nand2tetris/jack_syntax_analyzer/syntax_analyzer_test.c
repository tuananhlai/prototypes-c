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
                  {TK_CLASS, 0, 5},
                  {TK_IDENT, 6, 4},
                  {TK_LCURLY, 11, 1},
                  {TK_RCURLY, 12, 1},
              },
          .expected_tokens_len = 4,
      },
      {
          .name = "should tokenize field declaration",
          .src = "field int x, y;",
          .expected_tokens =
              (Token const[]){
                  {TK_FIELD, 0, 5},
                  {TK_INT, 6, 3},
                  {TK_IDENT, 10, 1},
                  {TK_COMMA, 11, 1},
                  {TK_IDENT, 13, 1},
                  {TK_SEMICOLON, 14, 1},
              },
          .expected_tokens_len = 6,
      },
      {
          .name = "should tokenize let statement with integer constant",
          .src = "let sum = a + 10;",
          .expected_tokens =
              (Token const[]){
                  {TK_LET, 0, 3},
                  {TK_IDENT, 4, 3},
                  {TK_EQ, 8, 1},
                  {TK_IDENT, 10, 1},
                  {TK_PLUS, 12, 1},
                  {TK_INT_CONST, 14, 2},
                  {TK_SEMICOLON, 16, 1},
              },
          .expected_tokens_len = 7,
      },
      {
          .name = "should tokenize method call with string constant",
          .src = "do Output.printString(\"hello\");",
          .expected_tokens =
              (Token const[]){
                  {TK_DO, 0, 2},
                  {TK_IDENT, 3, 6},
                  {TK_DOT, 9, 1},
                  {TK_IDENT, 10, 11},
                  {TK_LPAREN, 21, 1},
                  {TK_STR_CONST, 23, 5},
                  {TK_RPAREN, 29, 1},
                  {TK_SEMICOLON, 30, 1},
              },
          .expected_tokens_len = 8,
      },
      {
          .name = "should tokenize if statement with array access and return",
          .src = "if (a[0] < 5) { return true; }",
          .expected_tokens =
              (Token const[]){
                  {TK_IF, 0, 2},
                  {TK_LPAREN, 3, 1},
                  {TK_IDENT, 4, 1},
                  {TK_LBRACKET, 5, 1},
                  {TK_INT_CONST, 6, 1},
                  {TK_RBRACKET, 7, 1},
                  {TK_LT, 9, 1},
                  {TK_INT_CONST, 11, 1},
                  {TK_RPAREN, 12, 1},
                  {TK_LCURLY, 14, 1},
                  {TK_RETURN, 16, 6},
                  {TK_TRUE, 23, 4},
                  {TK_SEMICOLON, 27, 1},
                  {TK_RCURLY, 29, 1},
              },
          .expected_tokens_len = 14,
      },
      {
          .name = "should ignore line comments and whitespaces",
          .src = "  var     char foo;//this is a comment",
          .expected_tokens =
              (Token const[]){
                  {TK_VAR, 2, 3},
                  {TK_CHAR, 10, 4},
                  {TK_IDENT, 15, 3},
                  {TK_SEMICOLON, 18, 1},
              },
          .expected_tokens_len = 4,
      },
      {
          .name = "should ignore multiline comments",
          .src = "let flag/*multiline\ncomment\nexample\n*/ = false;",
          .expected_tokens =
              (Token const[]){
                  {TK_LET, 0, 3},
                  {TK_IDENT, 4, 4},
                  {TK_EQ, 39, 1},
                  {TK_FALSE, 41, 5},
                  {TK_SEMICOLON, 46, 1},
              },
          .expected_tokens_len = 5,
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
      int res = lexer_advance(&lexer, &tok, &err);
      ASSERT_EQ_MSG(res, 0, err.message);
      if (tok.kind == TK_EOF) {
        break;
      }
      arena_da_append(&scratch, &actual, tok);
    }
    ASSERT_EQ(test_cases[i].expected_tokens_len, actual.count);
    Token const *expected_tokens = test_cases[i].expected_tokens;
    for (size_t j = 0; j < actual.count; j++) {
      ASSERT_EQ(expected_tokens[j].kind, actual.items[j].kind);
      ASSERT_EQ(expected_tokens[j].offset, actual.items[j].offset);
      ASSERT_EQ(expected_tokens[j].len, actual.items[j].len);
    }

    arena_reset(&scratch);
  }

  arena_free(&scratch);
}

UTEST(analyzer, analyze) {
  char const *src = "class Main {\n"
                    "field int foo;\n"
                    "static char bar;\n"
                    "function void main(){\n"
                    "var Array a;\n"
                    "var int i, sum;\n"
                    "let b = x;\n"
                    "let a[x] = x;\n"
                    "if(x){let c = x;}else{let d = x;}\n"
                    "while(x){let i = x; return x;}\n"
                    "return;\n"
                    "}\n"
                    "}\n";
  size_t src_len = strlen(src);

  Lexer lexer = {
      .src = src,
      .src_len = src_len,
  };
  TokenStream *stream = stream_create(&lexer);
  SyntaxAnalyzer sa = {
      .stream = stream,
      .src = src,
      .src_len = src_len,
  };
  Error err = {0};
  int res = analyzer_analyze_class(&sa, &err);
  ASSERT_EQ_MSG(res, 0, err.message);
  stream_destroy(stream);
}

UTEST_MAIN()