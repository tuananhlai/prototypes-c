#include "../../utest.h"
#include "syntax_analyzer.c"

UTEST(lexer, lex) {
  char const *src = "class {}";

  Arena arena = {0};
  Lexer lexer = {.src = src, .src_len = strlen(src), .cur = 0};
  TokenList tokens = {0};
  Error err = {0};

  lexer_lex(&lexer, &arena, &tokens, &err);
  ASSERT_EQ(err.kind, ERR_UNSET);
  ASSERT_TRUE(tokens.count == 3);

  ASSERT_TRUE(tokens.items[0].kind == TK_CLASS);
  ASSERT_TRUE(tokens.items[0].offset == 0);
  ASSERT_TRUE(tokens.items[0].len == 5);

  ASSERT_TRUE(tokens.items[1].kind == TK_LCURLY);
  ASSERT_TRUE(tokens.items[1].offset == 6);
  ASSERT_TRUE(tokens.items[1].len == 1);

  ASSERT_TRUE(tokens.items[2].kind == TK_RCURLY);
  ASSERT_TRUE(tokens.items[2].offset == 7);
  ASSERT_TRUE(tokens.items[2].len == 1);

  arena_free(&arena);
}

UTEST_MAIN()