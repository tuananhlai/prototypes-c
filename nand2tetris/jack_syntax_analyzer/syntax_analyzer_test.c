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
                  {TK_CLASS, "class"},
                  {TK_IDENT, "Main"},
                  {TK_LCURLY, "{"},
                  {TK_RCURLY, "}"},
              },
          .expected_tokens_len = 4,
      },
      {
          .name = "should tokenize field declaration",
          .src = "field int x, y;",
          .expected_tokens =
              (Token const[]){
                  {TK_FIELD, "field"},
                  {TK_INT, "int"},
                  {TK_IDENT, "x"},
                  {TK_COMMA, ","},
                  {TK_IDENT, "y"},
                  {TK_SEMICOLON, ";"},
              },
          .expected_tokens_len = 6,
      },
      {
          .name = "should tokenize let statement with integer constant",
          .src = "let sum = a + 10;",
          .expected_tokens =
              (Token const[]){
                  {TK_LET, "let"},
                  {TK_IDENT, "sum"},
                  {TK_EQ, "="},
                  {TK_IDENT, "a"},
                  {TK_PLUS, "+"},
                  {TK_INT_CONST, "10"},
                  {TK_SEMICOLON, ";"},
              },
          .expected_tokens_len = 7,
      },
      {
          .name = "should tokenize method call with string constant",
          .src = "do Output.printString(\"hello\");",
          .expected_tokens =
              (Token const[]){
                  {TK_DO, "do"},
                  {TK_IDENT, "Output"},
                  {TK_DOT, "."},
                  {TK_IDENT, "printString"},
                  {TK_LPAREN, "("},
                  {TK_STR_CONST, "hello"},
                  {TK_RPAREN, ")"},
                  {TK_SEMICOLON, ";"},
              },
          .expected_tokens_len = 8,
      },
      {
          .name = "should tokenize if statement with array access and return",
          .src = "if (a[0] < 5) { return true; }",
          .expected_tokens =
              (Token const[]){
                  {TK_IF, "if"},
                  {TK_LPAREN, "("},
                  {TK_IDENT, "a"},
                  {TK_LBRACKET, "["},
                  {TK_INT_CONST, "0"},
                  {TK_RBRACKET, "]"},
                  {TK_LT, "<"},
                  {TK_INT_CONST, "5"},
                  {TK_RPAREN, ")"},
                  {TK_LCURLY, "{"},
                  {TK_RETURN, "return"},
                  {TK_TRUE, "true"},
                  {TK_SEMICOLON, ";"},
                  {TK_RCURLY, "}"},
              },
          .expected_tokens_len = 14,
      },
      {
          .name = "should ignore line comments and whitespaces",
          .src = "  var     char foo;//this is a comment",
          .expected_tokens =
              (Token const[]){
                  {TK_VAR, "var"},
                  {TK_CHAR, "char"},
                  {TK_IDENT, "foo"},
                  {TK_SEMICOLON, ";"},
              },
          .expected_tokens_len = 4,
      },
      {
          .name = "should ignore multiline comments",
          .src = "let flag/*multiline\ncomment\nexample\n*/ = false;",
          .expected_tokens =
              (Token const[]){
                  {TK_LET, "let"},
                  {TK_IDENT, "flag"},
                  {TK_EQ, "="},
                  {TK_FALSE, "false"},
                  {TK_SEMICOLON, ";"},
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
      int res = lexer_advance(&lexer, &scratch, &tok, &err);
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
      ASSERT_STREQ(expected_tokens[j].val, actual.items[j].val);
    }

    arena_reset(&scratch);
  }

  arena_free(&scratch);
}

UTEST(analyzer, analyze) {
  char const *src = "class Main {\n"
                    "field int foo;\n"
                    "static char bar;\n"
                    "function void main(){}\n"
                    "}\n";

  Lexer lexer = {
      .src = src,
      .src_len = strlen(src),
  };
  TokenStream *stream = stream_create(&lexer);
  Arena arena = {0};
  SyntaxAnalyzer sa = {
      .arena = &arena,
      .stream = stream,
  };
  Error err = {0};
  int res = analyzer_analyze_class(&sa, &err);
  ASSERT_EQ_MSG(res, 0, err.message);
  arena_free(&arena);
  stream_destroy(stream);
}

UTEST_MAIN()