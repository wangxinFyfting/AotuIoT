#ifndef AUTOIOT_CONFIG_LOADER_H
#define AUTOIOT_CONFIG_LOADER_H

#include "autoiot_common.h"
#include "cfg_file/autoiot_config.h"

autoiot_status_t autoiot_config_load_memory(const char *json,
                                            uint32 length,
                                            void *arena_buffer,
                                            uint32 arena_size,
                                            autoiot_config_t *config,
                                            char *error,
                                            uint32 error_size);

#endif
