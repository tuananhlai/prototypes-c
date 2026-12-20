#include "../../dynamic_string.h"
#include "hack_assembler.c"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
  if (argc != 2) {
    fprintf(stderr, "expect 1 argument, got %d\n", argc - 1);
    return EXIT_FAILURE;
  }

  char *asm_file_path = argv[1];
  String hack_file_path = s_init(argv[1], strlen(argv[1]));
  s_trim_suffix(&hack_file_path, ".asm");
  s_append(&hack_file_path, ".hack");

  int retval = EXIT_FAILURE;
  FILE *f = fopen(asm_file_path, "r");
  FILE *out_f = fopen(hack_file_path.data, "w");

  Assembler as = assembler_create();
  int result = assembler_run(&as, out_f, f);
  if (result == -1) {
    goto cleanup;
  }

  retval = EXIT_SUCCESS;
cleanup:
  assembler_destroy(&as);
  fclose(out_f);
  fclose(f);
  s_destroy(&hack_file_path);
  return retval;
}