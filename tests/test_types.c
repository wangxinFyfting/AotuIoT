#include "autoiot_common.h"
#include "tests/test_common.h"

int main(void)
{
    CHECK(sizeof(uint8) == 1u);
    CHECK(sizeof(uint16) == 2u);
    CHECK(sizeof(uint32) == 4u);
    CHECK(sizeof(uint64) == 8u);
    CHECK(sizeof(int8) == 1u);
    CHECK(sizeof(int16) == 2u);
    CHECK(sizeof(int32) == 4u);

    CHECK((uint8)255u == 255u);
    CHECK((uint16)65535u == 65535u);
    CHECK((uint32)4294967295u == 4294967295u);
    CHECK((uint64)UINT64_MAX == UINT64_MAX);
    CHECK((int8)-1 < 0);
    CHECK((int16)-1 < 0);
    CHECK((int32)-1 < 0);

    (void)puts("fixed-width project type test passed");
    return 0;
}
