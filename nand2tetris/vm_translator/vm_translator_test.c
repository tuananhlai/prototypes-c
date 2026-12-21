#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../acutest.h"

#define UNIT_TEST
#include "vm_translator.c"

void test_translate() {
  struct {
    char const *name;
    char const *vm_code;
    char const *expected_hack;
    VmErrorKind expected_err;
  } test_cases[] = {
      {
          .name = "should translate 'push constant'",
          .vm_code = "push constant 7\n",
          .expected_hack = "@7\n"
                           "D=A\n"
                           "@SP\n"
                           "AM=M+1\n"
                           "A=A-1\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'push local'",
          .vm_code = "push local 2\n",
          .expected_hack = "@LCL\n"
                           "D=M\n"
                           "@2\n"
                           "A=D+A\n"
                           "D=M\n"
                           "@SP\n"
                           "AM=M+1\n"
                           "A=A-1\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'pop local'",
          .vm_code = "pop local 2\n",
          .expected_hack = "@2\n"
                           "D=A\n"
                           "@LCL\n"
                           "D=D+M\n"
                           "@R13\n"
                           "M=D\n"
                           "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "@R13\n"
                           "A=M\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'push argument'",
          .vm_code = "push argument 1\n",
          .expected_hack = "@ARG\n"
                           "D=M\n"
                           "@1\n"
                           "A=D+A\n"
                           "D=M\n"
                           "@SP\n"
                           "AM=M+1\n"
                           "A=A-1\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'pop argument'",
          .vm_code = "pop argument 1\n",
          .expected_hack = "@1\n"
                           "D=A\n"
                           "@ARG\n"
                           "D=D+M\n"
                           "@R13\n"
                           "M=D\n"
                           "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "@R13\n"
                           "A=M\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'push this'",
          .vm_code = "push this 3\n",
          .expected_hack = "@THIS\n"
                           "D=M\n"
                           "@3\n"
                           "A=D+A\n"
                           "D=M\n"
                           "@SP\n"
                           "AM=M+1\n"
                           "A=A-1\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'pop this'",
          .vm_code = "pop this 3\n",
          .expected_hack = "@3\n"
                           "D=A\n"
                           "@THIS\n"
                           "D=D+M\n"
                           "@R13\n"
                           "M=D\n"
                           "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "@R13\n"
                           "A=M\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'push that'",
          .vm_code = "push that 4\n",
          .expected_hack = "@THAT\n"
                           "D=M\n"
                           "@4\n"
                           "A=D+A\n"
                           "D=M\n"
                           "@SP\n"
                           "AM=M+1\n"
                           "A=A-1\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'pop that'",
          .vm_code = "pop that 4\n",
          .expected_hack = "@4\n"
                           "D=A\n"
                           "@THAT\n"
                           "D=D+M\n"
                           "@R13\n"
                           "M=D\n"
                           "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "@R13\n"
                           "A=M\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'push temp'",
          .vm_code = "push temp 6\n",
          .expected_hack = "@11\n"
                           "D=M\n"
                           "@SP\n"
                           "AM=M+1\n"
                           "A=A-1\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'pop temp'",
          .vm_code = "pop temp 6\n",
          .expected_hack = "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "@11\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'push pointer 0'",
          .vm_code = "push pointer 0\n",
          .expected_hack = "@THIS\n"
                           "D=M\n"
                           "@SP\n"
                           "AM=M+1\n"
                           "A=A-1\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'push pointer 1'",
          .vm_code = "push pointer 1\n",
          .expected_hack = "@THAT\n"
                           "D=M\n"
                           "@SP\n"
                           "AM=M+1\n"
                           "A=A-1\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'pop pointer 0'",
          .vm_code = "pop pointer 0\n",
          .expected_hack = "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "@THIS\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'pop pointer 1'",
          .vm_code = "pop pointer 1\n",
          .expected_hack = "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "@THAT\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'push static'",
          .vm_code = "push static 5\n",
          .expected_hack = "@Test.5\n"
                           "D=M\n"
                           "@SP\n"
                           "AM=M+1\n"
                           "A=A-1\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'pop static'",
          .vm_code = "pop static 5\n",
          .expected_hack = "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "@Test.5\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'add'",
          .vm_code = "add\n",
          .expected_hack = "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "A=A-1\n"
                           "M=D+M\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'eq'",
          .vm_code = "eq\n",
          .expected_hack = "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "@SP\n"
                           "A=M-1\n"
                           "D=M-D\n"
                           "M=-1\n"
                           "@Test$L0\n"
                           "D;JEQ\n"
                           "@SP\n"
                           "A=M-1\n"
                           "M=0\n"
                           "(Test$L0)\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'gt'",
          .vm_code = "gt\n",
          .expected_hack = "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "@SP\n"
                           "A=M-1\n"
                           "D=M-D\n"
                           "M=-1\n"
                           "@Test$L0\n"
                           "D;JGT\n"
                           "@SP\n"
                           "A=M-1\n"
                           "M=0\n"
                           "(Test$L0)\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'lt'",
          .vm_code = "lt\n",
          .expected_hack = "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "@SP\n"
                           "A=M-1\n"
                           "D=M-D\n"
                           "M=-1\n"
                           "@Test$L0\n"
                           "D;JLT\n"
                           "@SP\n"
                           "A=M-1\n"
                           "M=0\n"
                           "(Test$L0)\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'not'",
          .vm_code = "not\n",
          .expected_hack = "@SP\n"
                           "A=M-1\n"
                           "M=!M\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'neg'",
          .vm_code = "neg\n",
          .expected_hack = "@SP\n"
                           "A=M-1\n"
                           "M=-M\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'sub'",
          .vm_code = "sub\n",
          .expected_hack = "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "A=A-1\n"
                           "M=M-D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'and'",
          .vm_code = "and\n",
          .expected_hack = "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "A=A-1\n"
                           "M=D&M\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'or'",
          .vm_code = "or\n",
          .expected_hack = "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "A=A-1\n"
                           "M=D|M\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'label'",
          .vm_code = "label TEST\n",
          .expected_hack = "(TEST)\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'goto'",
          .vm_code = "goto TEST\n",
          .expected_hack = "@TEST\n"
                           "0;JMP\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          // regression test for incorrect format specifier (%*s vs %.*s)
          .name = "should not include comment in Hack ASM output",
          .vm_code = "label TEST // comment\n",
          .expected_hack = "(TEST)\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'if-goto'",
          .vm_code = "if-goto TEST\n",
          .expected_hack = "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "@TEST\n"
                           "D;JNE\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate 'call'",
          .vm_code = "call Sys.main 2",
          .expected_hack = "@$ret.0\n"
                           "D=A\n"
                           "@R13\n"
                           "M=D\n"
                           "@Sys.main\n"
                           "D=A\n"
                           "@R14\n"
                           "M=D\n"
                           "@7\n"
                           "D=A\n"
                           "@R15\n"
                           "M=D\n"
                           "@$CALL\n"
                           "0;JMP\n"
                           "($ret.0)\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should translate function declaration",
          .vm_code = "function Sys.main 2\n",
          .expected_hack = "(Sys.main)\n"
                           "@2\n"
                           "D=A\n"
                           "@R13\n"
                           "M=D\n"
                           "(Test$L0)\n"
                           "@R13\n"
                           "D=M\n"
                           "@Test$L1\n"
                           "D;JEQ\n"
                           "@SP\n"
                           "AM=M+1\n"
                           "A=A-1\n"
                           "M=0\n"
                           "@R13\n"
                           "M=M-1\n"
                           "@Test$L0\n"
                           "0;JMP\n"
                           "(Test$L1)\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name =
              "label, ifgoto, goto, return have different behavior when used "
              "inside function",
          .vm_code =
              "function Test 0\npush argument 0\nif-goto PUSH9\npush constant "
              "6\ngoto END\nlabel PUSH9\npush constant 9\nlabel "
              "END\nreturn\n",
          .expected_hack = "(Test)\n"
                           "@ARG\n"
                           "D=M\n"
                           "@0\n"
                           "A=D+A\n"
                           "D=M\n"
                           "@SP\n"
                           "AM=M+1\n"
                           "A=A-1\n"
                           "M=D\n"
                           "@SP\n"
                           "AM=M-1\n"
                           "D=M\n"
                           "@Test$PUSH9\n"
                           "D;JNE\n"
                           "@6\n"
                           "D=A\n"
                           "@SP\n"
                           "AM=M+1\n"
                           "A=A-1\n"
                           "M=D\n"
                           "@Test$END\n"
                           "0;JMP\n"
                           "(Test$PUSH9)\n"
                           "@9\n"
                           "D=A\n"
                           "@SP\n"
                           "AM=M+1\n"
                           "A=A-1\n"
                           "M=D\n"
                           "(Test$END)\n"
                           "@$RET\n"
                           "0;JMP\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should output nothing for empty input",
          .vm_code = "",
          .expected_hack = "",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should ignore comment line",
          .vm_code = "// comment",
          .expected_hack = "",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should ignore extra whitespaces",
          .vm_code = "   push     constant 999 //comment    \n",
          .expected_hack = "@999\n"
                           "D=A\n"
                           "@SP\n"
                           "AM=M+1\n"
                           "A=A-1\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name =
              "should output nothing for line with only whitespace characters",
          .vm_code = "             ",
          .expected_hack = "",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name = "should ignore comment attached to another token",
          .vm_code = "push constant 1//comment",
          .expected_hack = "@1\n"
                           "D=A\n"
                           "@SP\n"
                           "AM=M+1\n"
                           "A=A-1\n"
                           "M=D\n",
          .expected_err = VM_ERR_UNSET,
      },
      {
          .name =
              "should accept a symbol that is a prefix's of certain keyword",
          .vm_code = "label pus",
          .expected_hack = "(pus)\n",
      },
      {
          .name = "should accept a symbol whose prefix is a keyword",
          .vm_code = "label pusha",
          .expected_hack = "(pusha)\n",
      },
      {
          .name = "should return error on invalid character",
          .vm_code = "&",
          .expected_err = VM_ERR_GENERIC,
      },
      {
          .name = "should return error on invalid number literal",
          .vm_code = "1m",
          .expected_err = VM_ERR_GENERIC,
      },
      {
          .name = "should return error on invalid command token",
          .vm_code = "pointer",
          .expected_err = VM_ERR_GENERIC,
      },
      {
          .name =
              "should return error when command doesn't have enough arguments",
          .vm_code = "push",
          .expected_err = VM_ERR_GENERIC,
      },
      {
          .name = "should return error when command argument has different "
                  "type than expected",
          .vm_code = "push 1",
          .expected_err = VM_ERR_GENERIC,
      },
      {
          .name =
              "should return error if more arguments are passed than expected",
          .vm_code = "push constant 1 2",
          .expected_err = VM_ERR_GENERIC,
      },
  };
  size_t test_case_len = sizeof(test_cases) / sizeof(test_cases[0]);

  for (size_t i = 0; i < test_case_len; i++) {
    TEST_CASE(test_cases[i].name);

    FILE *in = fmemopen((void *)test_cases[i].vm_code,
                        strlen(test_cases[i].vm_code), "r");
    VmSourceFile files[] = {
        {.f = in, .symbol_prefix = "Test"},
    };
    char *out_buf = NULL;
    size_t out_len = 0;
    FILE *out = open_memstream(&out_buf, &out_len);

    VmError err = {0};
    Translator t = {0};
    translator_init(&t);
    translator_translate(&t, sizeof(files) / sizeof(files[0]), files, true, out,
                         &err);
    translator_deinit(&t);
    fclose(in);
    fclose(out);

    if (test_cases[i].expected_err != VM_ERR_UNSET) {
      TEST_CHECK_(test_cases[i].expected_err == err.kind,
                  "expected err: %d, actual: %d (%s)",
                  test_cases[i].expected_err, err.kind, err.message);
      goto loop_cleanup;
    }

    if (!TEST_CHECK_(err.kind == VM_ERR_UNSET, "unexpected err: %d (%s)",
                     err.kind, err.message)) {
      goto loop_cleanup;
    }

    TEST_CHECK_(strcmp(out_buf, test_cases[i].expected_hack) == 0,
                "expected:\n%s\nactual:\n%s", test_cases[i].expected_hack,
                out_buf);

  loop_cleanup:
    free(out_buf);
  }
}

TEST_LIST = {
    {"test translate", test_translate},
    {NULL, NULL},
};
