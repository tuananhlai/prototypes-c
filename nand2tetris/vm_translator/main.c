#define _DEFAULT_SOURCE
#include "vm_translator.c"
#include <assert.h>
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

void path_split(char const *file_path, Arena *arena, char **path,
                char **file_name) {
  size_t n = strlen(file_path);
  size_t start = n;
  while (start > 0 && file_path[start - 1] != '/') {
    start--;
  }

  size_t path_len = start;
  size_t file_name_len = n - start;

  if (path) {
    *path = arena_alloc(arena, path_len + 1);
    (*path)[path_len] = '\0';

    if (path_len)
      memcpy(*path, file_path, path_len);
  }
  if (file_name) {
    *file_name = arena_alloc(arena, file_name_len + 1);
    (*file_name)[file_name_len] = '\0';

    if (file_name_len)
      memcpy(*file_name, file_path + start, file_name_len);
  }
}

/** Split the given file name ("sample.txt") into its stem and extension. */
void splitext(char const *file_name, Arena *arena, char **basename,
              char **ext) {
  size_t n = strlen(file_name);
  size_t last_dot_idx = n;

  // . does not indicate extension if it was the first character.
  for (size_t i = 1; i < n; i++) {
    if (file_name[i] == '.')
      last_dot_idx = i;
  }

  if (basename) {
    *basename = arena_alloc(arena, last_dot_idx);
    (*basename)[last_dot_idx] = '\0';
    memcpy(*basename, file_name, last_dot_idx);
  }
  if (ext) {
    if (last_dot_idx >= n - 1) {
      *ext = "";
    } else {
      size_t ext_len = n - last_dot_idx;
      *ext = arena_alloc(arena, ext_len + 1);
      (*ext)[ext_len] = '\0';
      memcpy(*ext, file_name + last_dot_idx + 1, ext_len);
    }
  }
}

typedef struct {
  size_t id;
  char const *path;
  FILE *f;
} SourceFile;

typedef struct {
  SourceFile *items;
  size_t count;
  size_t capacity;
} SourceFileList;

/**
 * List all files with extension .vm from the given directory. The output string
 * array will be allocated from the given arena allocator.
 */
int list_vm_files(char const *dir_path, Arena *arena, SourceFileList *out) {
  DIR *dir = opendir(dir_path);
  if (dir == nullptr)
    return -1;

  // Arena mark to revert to in case of failure.
  Arena_Mark snapshot = arena_snapshot(arena);

  int retval = -1;
  char *file_path;
  struct dirent *entry;
  bool fopen_all_succeeded = true;

  while (true) {
    entry = readdir(dir);
    if (entry == nullptr)
      break;
    if (entry->d_type != DT_REG) {
      continue;
    }

    char *base_name = nullptr;
    char *ext = nullptr;
    splitext(entry->d_name, arena, &base_name, &ext);
    if (strncmp(ext, "vm", 2) == 0) {
      file_path = arena_sprintf(arena, "%s/%s", dir_path, entry->d_name);
      FILE *input_file = fopen(file_path, "r");
      if (!input_file) {
        fopen_all_succeeded = false;
        goto cleanup;
      }

      SourceFile src = {
          .id = out->count,
          .path = file_path,
          .f = input_file,
      };
      arena_da_append(arena, out, src);
    }
  }

  retval = 0;
cleanup:
  if (!fopen_all_succeeded) {
    for (size_t i = 0; i < out->count; i++) {
      fclose(out->items[i].f);
    }
    *out = (SourceFileList){0};
    arena_rewind(arena, snapshot);
  }
  closedir(dir);
  return retval;
}

int translate(SourceFileList *sources, FILE *output) {
  int res = 0;
  Translator code_translator = {0};
  VmError err = {0};

  Arena scratch = {0};
  VmSourceFile *vm_files =
      arena_alloc(&scratch, sources->count * sizeof(*vm_files));
  for (size_t i = 0; i < sources->count; i++) {
    char *file_name = nullptr;
    char *basename = nullptr;
    path_split(sources->items[i].path, &scratch, nullptr, &file_name);
    splitext(file_name, &scratch, &basename, nullptr);
    vm_files[i] = (VmSourceFile){
        .symbol_prefix = basename,
        .f = sources->items[i].f,
    };
  }

  translator_init(&code_translator);
  translator_translate(&code_translator, sources->count, vm_files, false,
                       output, &err);
  if (err.kind != VM_ERR_UNSET) {
    res = -1;

    if (err.kind == VM_ERR_IO) {
      fprintf(stderr, "%s\n", err.message);
    } else {
      SourceFile *err_src = nullptr;
      for (size_t i = 0; i < sources->count; i++) {
        if (err.loc.file_id == sources->items[i].id) {
          err_src = sources->items + i;
          break;
        }
      }
      assert(err_src != nullptr);

      fprintf(stderr, "%s:%zu:%zu: %s\n", err_src->path, err.loc.line,
              err.loc.col, err.message);
    }
  }

  translator_deinit(&code_translator);
  arena_free(&scratch);
  return res;
}

int main(int argc, char *argv[argc]) {
  if (argc != 2) {
    fprintf(stderr, "expect 1 argument, got %d\n", argc - 1);
    return EXIT_FAILURE;
  }

  char const *vm_input_path = argv[1];
  struct stat st;
  if (stat(vm_input_path, &st)) {
    perror("reading stat");
    return EXIT_FAILURE;
  }

  int retval = EXIT_FAILURE;
  Arena scratch = {0};
  SourceFileList file_list = {0};
  size_t in_files_len = 0;
  FILE *out_file = nullptr;
  int res;

  char *parent_dir = nullptr;
  char *basename = nullptr;
  path_split(vm_input_path, &scratch, &parent_dir, &basename);

  if (S_ISDIR(st.st_mode)) {
    res = list_vm_files(vm_input_path, &scratch, &file_list);
    if (res != 0)
      goto cleanup;

    char const *asm_file_path =
        arena_sprintf(&scratch, "%s/%s.asm", vm_input_path, basename);
    out_file = fopen(asm_file_path, "w");
    if (!out_file) {
      perror("open asm file for writing");
      goto cleanup;
    }
  } else if (S_ISREG(st.st_mode)) {
    FILE *in_file = fopen(vm_input_path, "r");
    if (!in_file) {
      perror("open single file");
      goto cleanup;
    }
    SourceFile src = {
        .id = 0,
        .path = vm_input_path,
        .f = in_file,
    };
    arena_da_append(&scratch, &file_list, src);

    char *filename_stem = nullptr;
    splitext(basename, &scratch, &filename_stem, nullptr);

    char const *asm_file_path =
        arena_sprintf(&scratch, "%s%s.asm", parent_dir, filename_stem);
    out_file = fopen(asm_file_path, "w");
    if (!out_file) {
      perror("open asm file for writing");
      goto cleanup;
    }
  } else {
    fprintf(stderr, "invalid input: expected directory or file, got %d\n",
            st.st_mode);
    goto cleanup;
  }

  if (translate(&file_list, out_file) != 0) {
    goto cleanup;
  }
  retval = EXIT_SUCCESS;

cleanup:
  if (out_file)
    fclose(out_file);
  for (size_t i = 0; i < in_files_len; i++) {
    fclose(file_list.items[i].f);
  }
  arena_free(&scratch);
  return retval;
}
