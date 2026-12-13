#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tp_store.h"

#ifdef _WIN32
#include <direct.h>
#else
#include <unistd.h>
#endif

static int build_default_data_path(char* file_path, size_t file_path_size) {
  const char* base_directory = NULL;
  int written_length = -1;

#ifdef _WIN32
  base_directory = getenv("APPDATA");
  if (base_directory != NULL && base_directory[0] != '\0') {
    written_length = snprintf(file_path, file_path_size,
                              "%s\\tp\\directories.txt", base_directory);
  }
#else
  base_directory = getenv("XDG_DATA_HOME");
  if (base_directory != NULL && base_directory[0] != '\0') {
    written_length = snprintf(file_path, file_path_size,
                              "%s/tp/directories.txt", base_directory);
  } else {
    base_directory = getenv("HOME");
    if (base_directory != NULL && base_directory[0] != '\0') {
      written_length =
          snprintf(file_path, file_path_size,
                   "%s/.local/share/tp/directories.txt", base_directory);
    }
  }
#endif

  return written_length >= 0 && (size_t)written_length < file_path_size;
}

static int get_current_directory(char* directory_path, size_t path_size) {
#ifdef _WIN32
  return _getcwd(directory_path, (int)path_size) != NULL;
#else
  return getcwd(directory_path, path_size) != NULL;
#endif
}

static void print_help(void) {
  puts("Usage: tp <command>");
  puts("  --help                 Show this help");
  puts("  --list, -l             List saved directories");
  puts("  --names, -n            List numbers and names");
  puts("  --add <name>           Save the current directory");
  puts("  <name or number>       Change to a saved directory");
  puts("  --delete <name>        Delete an entry with confirmation");
  puts("  --delete -y <name>     Delete an entry without confirmation");
}

static int parse_number(const char* text, size_t* number) {
  char* end = NULL;
  unsigned long parsed_number = 0;
  int success = 1;

  if (text == NULL || text[0] == '\0') {
    success = 0;
  }
  if (success) {
    parsed_number = strtoul(text, &end, 10);
    if (*end != '\0' || parsed_number == 0 || parsed_number > TP_MAX_ENTRIES) {
      success = 0;
    }
  }
  if (success) {
    *number = (size_t)parsed_number;
  }
  return success;
}

static int show_list(const TpStore* store, int names_only) {
  size_t index = 0;

  while (index < store->count) {
    if (names_only) {
      printf("%zu\t%s\n", index + 1, store->entries[index].name);
    } else {
      printf("%zu\t%s\t%s\n", index + 1, store->entries[index].name,
             store->entries[index].path);
    }
    index++;
  }
  if (store->count == 0) {
    puts("No directories have been saved.");
  }
  return 0;
}

static int ask_for_confirmation(const char* name) {
  char answer[16];
  int confirmed = 0;

  printf("Delete '%s'? Enter y to confirm: ", name);
  if (fgets(answer, sizeof(answer), stdin) != NULL &&
      (answer[0] == 'y' || answer[0] == 'Y')) {
    confirmed = 1;
  }
  return confirmed;
}

int main(int argument_count, char* arguments[]) {
  TpStore store;
  char message[TP_MESSAGE_SIZE];
  char default_file_path[TP_PATH_SIZE];
  char current_directory[TP_PATH_SIZE];
  const char* file_path = getenv("TP_DATA_FILE");
  const char* current_path = getenv("TP_CURRENT_DIR");
  int exit_code = 0;
  int success = 1;

  if (argument_count == 2 && (strcmp(arguments[1], "--help") == 0 ||
                              strcmp(arguments[1], "-h") == 0)) {
    print_help();
    success = 0;
  }
  if (success && (file_path == NULL || file_path[0] == '\0')) {
    if (build_default_data_path(default_file_path, sizeof(default_file_path))) {
      file_path = default_file_path;
    } else {
      fputs("Error: could not determine the data file path.\n", stderr);
      exit_code = 1;
      success = 0;
    }
  }
  if (success && !tp_store_load(&store, file_path, message, sizeof(message))) {
    fprintf(stderr, "Error: %s\n", message);
    exit_code = 1;
    success = 0;
  }
  if (success && argument_count == 2 &&
      (strcmp(arguments[1], "--list") == 0 ||
       strcmp(arguments[1], "-l") == 0)) {
    exit_code = show_list(&store, 0);
  } else if (success && argument_count == 2 &&
             (strcmp(arguments[1], "--names") == 0 ||
              strcmp(arguments[1], "-n") == 0)) {
    exit_code = show_list(&store, 1);
  } else if (success && argument_count == 3 &&
             strcmp(arguments[1], "--add") == 0) {
    if ((current_path == NULL || current_path[0] == '\0') &&
        get_current_directory(current_directory, sizeof(current_directory))) {
      current_path = current_directory;
    }
    if (current_path == NULL || current_path[0] == '\0') {
      fputs("Error: could not determine the current directory.\n", stderr);
      exit_code = 1;
    } else if (!tp_store_add(&store, arguments[2], current_path, message,
                             sizeof(message))) {
      fprintf(stderr, "Error: %s\n", message);
      exit_code = 1;
    } else if (!tp_store_save(&store, file_path, message, sizeof(message))) {
      fprintf(stderr, "Error: %s\n", message);
      exit_code = 1;
    } else {
      puts(message);
    }
  } else if (success && (argument_count == 3 || argument_count == 4) &&
             strcmp(arguments[1], "--delete") == 0) {
    const char* name = arguments[2];
    int skip_confirmation = 0;
    if (argument_count == 4 && strcmp(arguments[2], "-y") == 0) {
      name = arguments[3];
      skip_confirmation = 1;
    } else if (argument_count == 4) {
      exit_code = 1;
      fputs("Error: expected only -y and a name after --delete.\n", stderr);
    } else if (strcmp(arguments[2], "-y") == 0) {
      exit_code = 1;
      fputs("Error: provide a name after --delete -y.\n", stderr);
    }
    if (exit_code == 0 && tp_store_find_name(&store, name) < 0) {
      fputs("Error: no directory has that name.\n", stderr);
      exit_code = 1;
    }
    if (exit_code == 0 && (skip_confirmation || ask_for_confirmation(name))) {
      if (!tp_store_delete(&store, name, message, sizeof(message)) ||
          !tp_store_save(&store, file_path, message, sizeof(message))) {
        fprintf(stderr, "Error: %s\n", message);
        exit_code = 1;
      } else {
        puts(message);
      }
    } else if (exit_code == 0) {
      puts("Deletion cancelled.");
    }
  } else if (success && argument_count == 2) {
    int entry_index = tp_store_find_name(&store, arguments[1]);
    size_t number = 0;
    if (entry_index < 0 && parse_number(arguments[1], &number) &&
        number <= store.count) {
      entry_index = (int)(number - 1);
    }
    if (entry_index < 0) {
      fprintf(stderr, "Error: directory '%s' was not found.\n", arguments[1]);
      exit_code = 1;
    } else {
      puts(store.entries[entry_index].path);
    }
  } else if (success) {
    fputs("Error: invalid arguments. Use tp --help.\n", stderr);
    exit_code = 1;
  }
  return exit_code;
}
