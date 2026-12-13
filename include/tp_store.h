#ifndef TP_STORE_H
#define TP_STORE_H

#include <stddef.h>

#define TP_MAX_ENTRIES 100
#define TP_NAME_SIZE 64
#define TP_PATH_SIZE 1024
#define TP_MESSAGE_SIZE 256

typedef struct {
    char name[TP_NAME_SIZE];
    char path[TP_PATH_SIZE];
} TpEntry;

typedef struct {
    TpEntry entries[TP_MAX_ENTRIES];
    size_t count;
} TpStore;

int tp_store_load(TpStore *store, const char *file_path,
                  char *message, size_t message_size);
int tp_store_save(const TpStore *store, const char *file_path,
                  char *message, size_t message_size);
int tp_store_add(TpStore *store, const char *name, const char *path,
                 char *message, size_t message_size);
int tp_store_find_name(const TpStore *store, const char *name);
int tp_store_delete(TpStore *store, const char *name,
                    char *message, size_t message_size);
int tp_store_is_valid_name(const char *name);

#endif
