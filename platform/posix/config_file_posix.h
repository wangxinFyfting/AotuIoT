#ifndef AUTOIOT_CONFIG_FILE_POSIX_H
#define AUTOIOT_CONFIG_FILE_POSIX_H

#include "autoiot_common.h"
#include "cfg_file/autoiot_config.h"

typedef struct {
    autoiot_config_t config;
    uint8 *arena;
    uint32 arena_size;
} autoiot_config_file_t;

autoiot_status_t autoiot_config_load_file(const char *path,
                                          autoiot_config_file_t *file,
                                          char *error,
                                          uint32 error_size);
void autoiot_config_file_unload(autoiot_config_file_t *file);

#endif
