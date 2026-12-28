#ifndef AUTOIOT_COMMON_H
#define AUTOIOT_COMMON_H

#include <stddef.h>
#include <stdint.h>

typedef uint8_t uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef uint64_t uint64;
typedef int8_t int8;
typedef int16_t int16;
typedef int32_t int32;

typedef int32 autoiot_status_t;

#define AUTOIOT_OK             0
#define AUTOIOT_EPERM         -1
#define AUTOIOT_ENOENT        -2
#define AUTOIOT_EIO           -5
#define AUTOIOT_ENOMEM       -12
#define AUTOIOT_EBUSY        -16
#define AUTOIOT_EINVAL       -22
#define AUTOIOT_ENOTSUP      -95
#define AUTOIOT_ETIME       -110

#endif
