#include "tp_store.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

static void set_message(char* message, size_t message_size, const char* text) {
  if (message_size > 0) {
    snprintf(message, message_size, "%s", text);
  }
}

int tp_store_is_valid_name(const char* name) {
  size_t index = 0;
  int is_valid = 1;

  if (name == NULL || name[0] == '\0' || strlen(name) >= TP_NAME_SIZE) {
    is_valid = 0;
  }

  while (is_valid && name[index] != '\0') {
    if (name[index] == '\t' || name[index] == '\n' || name[index] == '\r') {
      is_valid = 0;
    }
    index++;
  }

  return is_valid;
}

int tp_store_load(TpStore* store, const char* file_path, char* message,
                  size_t message_size) {
  FILE* file = NULL;
  char line[TP_NAME_SIZE + TP_PATH_SIZE + 2];
  int success = 1;

  store->count = 0;
  file = fopen(file_path, "r");
  if (file == NULL) {
    if (errno == ENOENT) {
      file = fopen(file_path, "w");
    }
    if (file == NULL) {
      set_message(message, message_size, "Could not create the data file.");
      success = 0;
    } else {
      fclose(file);
      file = NULL;
    }
  }

  while (success && file != NULL && fgets(line, sizeof(line), file) != NULL) {
    char* separator = NULL;
    char* line_end = NULL;
    size_t path_length = 0;
    line_end = strchr(line, '\n');
    if (line_end != NULL) {
      *line_end = '\0';
    } else if (!feof(file)) {
      set_message(message, message_size,
                  "A line in the data file is too long.");
      success = 0;
    }
    if (success) {
      line_end = strchr(line, '\r');
      if (line_end != NULL && line_end[1] == '\0') {
        *line_end = '\0';
      }
    }
    if (success && line[0] != '\0') {
      separator = strchr(line, '\t');
      if (separator == NULL) {
        set_message(message, message_size, "The data file is corrupted.");
        success = 0;
      } else {
        *separator = '\0';
        path_length = strlen(separator + 1);
        if (!tp_store_is_valid_name(line) || path_length == 0 ||
            path_length >= TP_PATH_SIZE ||
            strchr(separator + 1, '\t') != NULL ||
            strchr(separator + 1, '\r') != NULL ||
            store->count >= TP_MAX_ENTRIES) {
          set_message(message, message_size,
                      "The data file contains an invalid entry.");
          success = 0;
        } else if (tp_store_find_name(store, line) >= 0) {
          set_message(message, message_size,
                      "The data file contains a duplicate name.");
          success = 0;
        } else {
          strcpy(store->entries[store->count].name, line);
          strcpy(store->entries[store->count].path, separator + 1);
          store->count++;
        }
      }
    }
  }

  if (file != NULL) {
    if (ferror(file)) {
      set_message(message, message_size, "Could not read the data file.");
      success = 0;
    }
    fclose(file);
  }
  if (success) {
    set_message(message, message_size, "");
  }
  return success;
}

int tp_store_save(const TpStore* store, const char* file_path, char* message,
                  size_t message_size) {
  FILE* file = fopen(file_path, "w");
  size_t index = 0;
  int success = 1;

  if (file == NULL) {
    set_message(message, message_size,
                "Could not open the data file for writing.");
    success = 0;
  }
  while (success && index < store->count) {
    if (fprintf(file, "%s\t%s\n", store->entries[index].name,
                store->entries[index].path) < 0) {
      set_message(message, message_size, "Could not write the data file.");
      success = 0;
    }
    index++;
  }
  if (file != NULL) {
    if (fclose(file) != 0) {
      set_message(message, message_size,
                  "Could not finish writing the data file.");
      success = 0;
    }
  }
  if (success) {
    set_message(message, message_size, "");
  }
  return success;
}

int tp_store_add(TpStore* store, const char* name, const char* path,
                 char* message, size_t message_size) {
  size_t path_length = 0;
  int success = 1;

  if (!tp_store_is_valid_name(name)) {
    set_message(message, message_size,
                "Name must be non-empty and shorter than 64 bytes.");
    success = 0;
  }
  if (success && (path == NULL || path[0] == '\0')) {
    set_message(message, message_size, "No directory path was provided.");
    success = 0;
  }
  if (success) {
    path_length = strlen(path);
    if (path_length >= TP_PATH_SIZE || strchr(path, '\t') != NULL ||
        strchr(path, '\n') != NULL || strchr(path, '\r') != NULL) {
      set_message(message, message_size,
                  "Path is too long or contains an unsupported character.");
      success = 0;
    }
  }
  if (success && tp_store_find_name(store, name) >= 0) {
    set_message(message, message_size, "That name is already in use.");
    success = 0;
  }
  if (success && store->count >= TP_MAX_ENTRIES) {
    set_message(message, message_size,
                "Limit reached: no more than 100 directories can be saved.");
    success = 0;
  }
  if (success) {
    strcpy(store->entries[store->count].name, name);
    strcpy(store->entries[store->count].path, path);
    store->count++;
    set_message(message, message_size, "Directory saved.");
  }
  return success;
}

int tp_store_find_name(const TpStore* store, const char* name) {
  size_t index = 0;
  int found_index = -1;

  while (index < store->count && found_index < 0) {
    if (strcmp(store->entries[index].name, name) == 0) {
      found_index = (int)index;
    }
    index++;
  }
  return found_index;
}

int tp_store_delete(TpStore* store, const char* name, char* message,
                    size_t message_size) {
  int found_index = tp_store_find_name(store, name);
  size_t index = 0;
  int success = 1;

  if (found_index < 0) {
    set_message(message, message_size, "No directory has that name.");
    success = 0;
  } else {
    index = (size_t)found_index;
  }
  while (success && index + 1 < store->count) {
    store->entries[index] = store->entries[index + 1];
    index++;
  }
  if (success) {
    store->count--;
    set_message(message, message_size, "Entry deleted.");
  }
  return success;
}
