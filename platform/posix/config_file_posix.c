#include "platform/posix/config_file_posix.h"

#include "cfg_file/config_loader.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AUTOIOT_CONFIG_FILE_MAX (1024u * 1024u)

static autoiot_status_t file_error(char *error,
                                   uint32 error_size,
                                   const char *message,
                                   const char *path,
                                   autoiot_status_t status)
{
    if ((error != NULL) && (error_size > 0u)) {
        (void)snprintf(error, error_size, "%s: %s", path, message);
    }
    return status;
}

autoiot_status_t autoiot_config_load_file(const char *path,
                                          autoiot_config_file_t *file,
                                          char *error,
                                          uint32 error_size)
{
    FILE *stream;
    long file_length;
    char *json = NULL;
    uint32 length;
    uint32 arena_size;
    autoiot_status_t status;

    if ((error != NULL) && (error_size > 0u)) {
        error[0] = '\0';
    }
    if ((path == NULL) || (file == NULL)) {
        return AUTOIOT_EINVAL;
    }
    memset(file, 0, sizeof(*file));
    stream = fopen(path, "rb");
    if (stream == NULL) {
        return file_error(error, error_size, "cannot open file", path,
                          AUTOIOT_ENOENT);
    }
    if ((fseek(stream, 0L, SEEK_END) != 0) ||
        ((file_length = ftell(stream)) < 0L) ||
        (fseek(stream, 0L, SEEK_SET) != 0)) {
        (void)fclose(stream);
        return file_error(error, error_size, "cannot determine file size", path,
                          AUTOIOT_EIO);
    }
    if ((file_length > (long)AUTOIOT_CONFIG_FILE_MAX) ||
        ((uint64)file_length > (UINT32_MAX - 4096u) / 16u)) {
        (void)fclose(stream);
        return file_error(error, error_size, "file is too large", path,
                          AUTOIOT_ENOMEM);
    }
    length = (uint32)file_length;
    json = (char *)malloc(length + 1u);
    arena_size = length * 16u + 4096u;
    file->arena = (uint8 *)malloc(arena_size);
    if ((json == NULL) || (file->arena == NULL)) {
        free(json);
        free(file->arena);
        file->arena = NULL;
        (void)fclose(stream);
        return file_error(error, error_size, "out of memory", path,
                          AUTOIOT_ENOMEM);
    }
    if ((length > 0u) && (fread(json, 1u, length, stream) != length)) {
        free(json);
        free(file->arena);
        file->arena = NULL;
        (void)fclose(stream);
        return file_error(error, error_size, "cannot read file", path,
                          AUTOIOT_EIO);
    }
    (void)fclose(stream);
    json[length] = '\0';
    file->arena_size = arena_size;
    status = autoiot_config_load_memory(json,
                                        length,
                                        file->arena,
                                        file->arena_size,
                                        &file->config,
                                        error,
                                        error_size);
    free(json);
    if (status != AUTOIOT_OK) {
        free(file->arena);
        file->arena = NULL;
        file->arena_size = 0u;
    }
    return status;
}

void autoiot_config_file_unload(autoiot_config_file_t *file)
{
    if (file == NULL) {
        return;
    }
    free(file->arena);
    memset(file, 0, sizeof(*file));
}
