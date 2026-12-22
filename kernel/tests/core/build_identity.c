#include <kernel/core/identity.h>
#include <kernel/testing/test.h>

KERNEL_TEST_SUITE(build_identity, KERNEL_TEST_STAGE_BOOTED);

static bool build_identity_configuration_holds(const char *line)
{
    for (const char *start = kernel_identity_configuration(); *start != '\0'; ++start)
    {
        uint32_t length = 0u;

        while (line[length] != '\0' && start[length] == line[length])
            ++length;
        if (line[length] == '\0')
            return true;
    }
    return false;
}

/**
 * @brief An image that holds tests calls itself a debug build on both lines of its banner.
 *
 * @details The version line takes its mode from the switch that compiles the tests; the debug
 *          line comes from the debug macros of kernel/config.h, which a build has to pass.
 */
KERNEL_TEST(an_image_with_tests_reports_debug)
{
    kernel_test_check(test, build_identity_configuration_holds("KERNEL_DEBUG=Debug\n"), "KERNEL_DEBUG reads Debug");
}
