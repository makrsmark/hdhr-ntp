#define main hdhr_ntp_main
#include "hdhr-ntp.c"
#undef main

#include <assert.h>

static void check_sample(const char *input, bool expected,
                         int64_t expected_sec, int64_t expected_msec,
                         int64_t expected_usec, int64_t expected_nsec) {
    char path[] = "/tmp/hdhr-l1-test-XXXXXX";
    int fd = mkstemp(path);
    assert(fd >= 0);
    FILE *fp = fdopen(fd, "w");
    assert(fp != NULL);
    assert(fputs(input, fp) >= 0);
    assert(fclose(fp) == 0);

    int64_t sec = -1, msec = -1, usec = -1, nsec = -1;
    assert(parse_l1_time(path, &sec, &msec, &usec, &nsec) == expected);
    if (expected) {
        assert(sec == expected_sec);
        assert(msec == expected_msec);
        assert(usec == expected_usec);
        assert(nsec == expected_nsec);
    }
    assert(unlink(path) == 0);
}

int main(void) {
    check_sample("AgAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAADKp+IAPYA=\n",
                 true, 1700000000, 123, 0, 0);
    check_sample("BAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAQAAAAAAyqfiAD25AA=\n",
                 true, 1700000000, 123, 456, 0);
    check_sample("BgAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA4AAAAAAAAAAAAAAAAAAAAABlU/EAHtyMVA\r\n",
                 true, 1700000000, 123, 456, 789);
    check_sample("DiQwAABAAICABuAAwIhH////////AAAAABDWLjXX5pdS2gfwQIAAAABhjwAUwIJIJJAAYY8AA/SAAEAAAAABDBKGdMkgAgAAAAOdfQE5ggdAdAEOfyptHLY=\n",
                 true, 1796676331, 973, 186, 603);
    check_sample("BioIAAALQHQAIkYGYvEn////////AAAAABDWLjYlUOp6nF1hAQAAAARSuIEHToqaGPYGgAAACKVxAmqCVqSkAIpXEAP0gAAIDAAABgCwH54VNlQ=\n",
                 true, 1796676370, 673, 851, 851);
    check_sample("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=\n", false, 0, 0, 0, 0);
    check_sample("BgAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA4=\n", false, 0, 0, 0, 0);
    check_sample("AA=A\n", false, 0, 0, 0, 0);
    check_sample("AgAA!\n", false, 0, 0, 0, 0);
    return 0;
}
