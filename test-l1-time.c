#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
#define main hdhr_ntp_main
#include "hdhr-ntp.c"
#undef main

#include <assert.h>

struct hdhomerun_device_t {
    int unused;
};

static struct hdhomerun_device_t mock_device;
static int set_result = 1, get_result = 1, get_count;
static char set_name[64], set_value[64], get_name[64];
static char real_sample[] =
    "DiQwAABAAICABuAAwIhH////////AAAAABDWLjXX5pdS2gfwQIAAAABhjwAUwIJIJJAAYY8AA/SAAEAAAAABDBKGdMkgAgAAAAOdfQE5ggdAdAEOfyptHLY=";

struct hdhomerun_device_t *hdhomerun_device_create_from_str(
    const char *device_str, struct hdhomerun_debug_t *dbg) {
    (void)device_str;
    (void)dbg;
    return &mock_device;
}

int hdhomerun_device_set_var(struct hdhomerun_device_t *hd, const char *name,
                             const char *value, char **pvalue, char **perror) {
    assert(hd == &mock_device);
    assert(pvalue == NULL);
    snprintf(set_name, sizeof(set_name), "%s", name);
    snprintf(set_value, sizeof(set_value), "%s", value);
    *perror = set_result == 0 ? "set rejected" : NULL;
    return set_result;
}

int hdhomerun_device_get_var(struct hdhomerun_device_t *hd, const char *name,
                             char **pvalue, char **perror) {
    static char no_signal[] = "No signal";
    static char no_time[] = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=";
    assert(hd == &mock_device);
    snprintf(get_name, sizeof(get_name), "%s", name);
    get_count++;
    *perror = get_result == 0 ? "get rejected" : NULL;
    *pvalue = get_count <= 2 ? no_signal : get_count == 3 ? no_time : real_sample;
    return get_result;
}

static void check_sample(const char *input, enum l1_parse_result expected,
                         int64_t expected_sec, int64_t expected_msec,
                         int64_t expected_usec, int64_t expected_nsec) {
    int64_t sec = -1, msec = -1, usec = -1, nsec = -1;
    assert(parse_l1_time(input, &sec, &msec, &usec, &nsec) == expected);
    if (expected == L1_TIME_OK) {
        assert(sec == expected_sec);
        assert(msec == expected_msec);
        assert(usec == expected_usec);
        assert(nsec == expected_nsec);
    }
}

static void check_device_calls(void) {
    char directory[] = "/tmp/hdhr-sock-test-XXXXXX";
    assert(mkdtemp(directory) != NULL);
    struct sockaddr_un address = {0};
    address.sun_family = AF_UNIX;
    assert(snprintf(address.sun_path, sizeof(address.sun_path), "%s/clock.sock",
                    directory) < (int)sizeof(address.sun_path));
    int last_send_error = 0;
    assert(!write_sock_sample(address.sun_path, 1796676331, 973, 186, 603,
                              &last_send_error));
    assert(last_send_error == ENOENT);
    assert(!write_sock_sample(address.sun_path, 1796676331, 973, 186, 603,
                              &last_send_error));
    assert(last_send_error == ENOENT);
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    assert(fd >= 0);
    assert(bind(fd, (struct sockaddr *)&address, sizeof(address)) == 0);

    struct timespec start, end;
    assert(clock_gettime(CLOCK_MONOTONIC, &start) == 0);
    poll_tuner(&mock_device, 1, "atsc:25", address.sun_path, &last_send_error);
    assert(clock_gettime(CLOCK_MONOTONIC, &end) == 0);
    int64_t elapsed_ns = (int64_t)(end.tv_sec - start.tv_sec) * 1000000000LL +
                         end.tv_nsec - start.tv_nsec;
    assert(elapsed_ns >= 3 * FRAME_INTERVAL_NS);
    assert(strcmp(set_name, "/tuner1/channel") == 0);
    assert(strcmp(set_value, "atsc:25") == 0);
    assert(strcmp(get_name, "/tuner1/l1detail") == 0);
    assert(get_count == 4);
    assert(last_send_error == 0);
    struct chronySockSample sample;
    assert(recv(fd, &sample, sizeof(sample), MSG_DONTWAIT) == sizeof(sample));
    assert(sample.magic == CHRONY_SOCK_MAGIC);
    double expected_offset = (double)(1796676331LL - (int64_t)sample.tv.tv_sec) +
                             0.973186603 - (double)sample.tv.tv_usec / 1000000.0;
    assert(sample.offset - expected_offset < 0.000002);
    assert(sample.offset - expected_offset > -0.000002);

    get_count = 0;
    set_result = 0;
    poll_tuner(&mock_device, 0, "atsc:33", address.sun_path, &last_send_error);
    assert(get_count == 0);
    set_result = 1;
    get_result = -1;
    poll_tuner(&mock_device, 0, "atsc:33", address.sun_path, &last_send_error);
    assert(get_count == 1);
    get_result = 0;
    poll_tuner(&mock_device, 0, "atsc:33", address.sun_path, &last_send_error);
    assert(get_count == 2);
    assert(recv(fd, &sample, sizeof(sample), MSG_DONTWAIT) == -1);
    assert(errno == EAGAIN || errno == EWOULDBLOCK);
    assert(close(fd) == 0);
    assert(unlink(address.sun_path) == 0);
    assert(rmdir(directory) == 0);
}

int main(void) {
    check_sample("AgAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAADKp+IAPYA=\n",
                 L1_TIME_OK, 1700000000, 123, 0, 0);
    check_sample("BAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAQAAAAAAyqfiAD25AA=\n",
                 L1_TIME_OK, 1700000000, 123, 456, 0);
    check_sample("BgAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA4AAAAAAAAAAAAAAAAAAAAABlU/EAHtyMVA\r\n",
                 L1_TIME_OK, 1700000000, 123, 456, 789);
    check_sample("DiQwAABAAICABuAAwIhH////////AAAAABDWLjXX5pdS2gfwQIAAAABhjwAUwIJIJJAAYY8AA/SAAEAAAAABDBKGdMkgAgAAAAOdfQE5ggdAdAEOfyptHLY=\n",
                 L1_TIME_OK, 1796676331, 973, 186, 603);
    check_sample("BioIAAALQHQAIkYGYvEn////////AAAAABDWLjYlUOp6nF1hAQAAAARSuIEHToqaGPYGgAAACKVxAmqCVqSkAIpXEAP0gAAIDAAABgCwH54VNlQ=\n",
                 L1_TIME_OK, 1796676370, 673, 851, 851);
    check_sample("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=\n", L1_NO_TIME, 0, 0, 0, 0);
    check_sample("BgAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA4=\n", L1_TRUNCATED, 0, 0, 0, 0);
    check_sample("AA=A\n", L1_INVALID_BASE64, 0, 0, 0, 0);
    check_sample("AgAA!\n", L1_INVALID_BASE64, 0, 0, 0, 0);
    check_sample("none", L1_TRUNCATED, 0, 0, 0, 0);
    check_sample("No signal", L1_INVALID_BASE64, 0, 0, 0, 0);
    check_device_calls();
    return 0;
}
