#ifndef AUTOIOT_TEST_COMMON_H
#define AUTOIOT_TEST_COMMON_H

#include <stdio.h>

#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition)) {                                                     \
            (void)fprintf(stderr, "%s:%d: CHECK failed: %s\n",                \
                          __FILE__, __LINE__, #condition);                      \
            return 1;                                                           \
        }                                                                       \
    } while (0)

#endif
