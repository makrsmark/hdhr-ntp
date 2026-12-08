#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#include "vendor/libhdhomerun/hdhomerun.h"

#define HDHR_IP "192.168.1.155"
#define CHRONY_SOCK_MAGIC 0x534f434b
#define TUNER0_SOCK "/var/run/chrony.tuner0.sock"
#define TUNER1_SOCK "/var/run/chrony.tuner1.sock"
#define FRAME_INTERVAL_NS 247111111L

// Matches chrony's refclock SOCK sample format.
struct chronySockSample {
    struct timeval tv;
    double offset;
    int pulse;
    int leap;
    int pad;
    int magic;
};

static void sleep_one_frame(void) {
    struct timespec remaining = {0, FRAME_INTERVAL_NS};
    while (nanosleep(&remaining, &remaining) == -1) {
        if (errno != EINTR) {
            perror("nanosleep");
            return;
        }
    }
}

static bool read_l1_bits(const unsigned char *data, size_t length,
                         size_t *position, unsigned int count, uint32_t *value) {
    if (length > SIZE_MAX / 8 || *position > length * 8 ||
        count > length * 8 - *position) {
        return false;
    }

    *value = 0;
    for (unsigned int i = 0; i < count; i++, (*position)++) {
        *value = (*value << 1) |
                 ((data[*position / 8] >> (7 - *position % 8)) & 1);
    }
    return true;
}

static bool parse_l1_time(const char *line,
                          int64_t *sec, int64_t *msec,
                          int64_t *usec, int64_t *nsec) {
    static const char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t length = strcspn(line, "\r\n");
    if (length == 0 || length % 4 != 0) {
        fprintf(stderr, "Invalid base64 L1 detail\n");
        return false;
    }

    unsigned char *data = malloc(length / 4 * 3);
    if (!data) {
        perror("malloc");
        return false;
    }

    size_t data_length = 0;
    bool valid = true;
    for (size_t i = 0; i < length && valid; i += 4) {
        uint32_t group = 0;
        unsigned int padding = 0;
        for (size_t j = 0; j < 4; j++) {
            unsigned char c = (unsigned char)line[i + j];
            const char *digit = c ? strchr(alphabet, c) : NULL;
            if (c == '=' && i + 4 == length && j >= 2) {
                padding++;
                group <<= 6;
            } else if (digit && !padding) {
                group = (group << 6) | (uint32_t)(digit - alphabet);
            } else {
                valid = false;
                break;
            }
        }
        if (valid) {
            data[data_length++] = (unsigned char)(group >> 16);
            if (padding < 2) data[data_length++] = (unsigned char)(group >> 8);
            if (padding < 1) data[data_length++] = (unsigned char)group;
        }
    }
    uint32_t flag, num_rf, seconds, milliseconds, microseconds = 0, nanoseconds = 0;
    size_t position = 5;
    if (!valid || !read_l1_bits(data, data_length, &position, 2, &flag)) {
        fprintf(stderr, "Invalid base64 or truncated L1 detail\n");
        free(data);
        return false;
    }
    if (flag == 0) {
        free(data);
        return false;
    }

    /* L1 Basic is 200 bits; L1 Detail starts with version and bonding fields. */
    position = 200 + 4;
    valid = read_l1_bits(data, data_length, &position, 3, &num_rf);
    if (valid) {
        position += 19 * num_rf;
        valid = read_l1_bits(data, data_length, &position, 32, &seconds) &&
                read_l1_bits(data, data_length, &position, 10, &milliseconds) &&
                (flag < 2 || read_l1_bits(data, data_length, &position, 10, &microseconds)) &&
                (flag < 3 || read_l1_bits(data, data_length, &position, 10, &nanoseconds));
    }
    free(data);
    if (!valid) {
        fprintf(stderr, "Truncated L1 time\n");
        return false;
    }

    *sec = seconds;
    *msec = milliseconds;
    *usec = microseconds;
    *nsec = nanoseconds;
    return true;
}

static bool write_sock_sample(const char *sock_path,
                              int64_t ref_sec, int64_t msec,
                              int64_t usec, int64_t nsec) {
    size_t path_len = strlen(sock_path);
    if (path_len >= sizeof(((struct sockaddr_un *)0)->sun_path)) {
        fprintf(stderr, "chrony SOCK path is too long: %s\n", sock_path);
        return false;
    }

    struct timespec system_time;
    if (clock_gettime(CLOCK_REALTIME, &system_time) != 0) {
        perror("clock_gettime");
        return false;
    }

    int64_t fractional_nsec = msec * 1000000LL + usec * 1000LL + nsec;
    ref_sec += fractional_nsec / 1000000000LL;
    fractional_nsec %= 1000000000LL;
    if (fractional_nsec < 0) {
        fractional_nsec += 1000000000LL;
        ref_sec -= 1;
    }

    struct chronySockSample sample = {0};
    sample.tv.tv_sec = system_time.tv_sec;
    sample.tv.tv_usec = system_time.tv_nsec / 1000L;
    sample.offset = (double)(ref_sec - (int64_t)system_time.tv_sec) +
                    (double)fractional_nsec / 1000000000.0 -
                    (double)system_time.tv_nsec / 1000000000.0;
    sample.magic = CHRONY_SOCK_MAGIC;

    struct sockaddr_un address = {0};
    address.sun_family = AF_UNIX;
    memcpy(address.sun_path, sock_path, path_len + 1);

    int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    if (fd < 0) {
        perror("socket");
        return false;
    }

    ssize_t sent = sendto(fd, &sample, sizeof(sample), 0,
                         (struct sockaddr *)&address, sizeof(address));
    int saved_errno = errno;
    close(fd);
    if (sent != (ssize_t)sizeof(sample)) {
        errno = sent < 0 ? saved_errno : EIO;
        perror("sendto chrony SOCK");
        return false;
    }
    return true;
}

static void poll_tuner(struct hdhomerun_device_t *device, int unit,
                       const char *channel, const char *sock_path) {
    char name[64];
    char *error = NULL;
    snprintf(name, sizeof(name), "/tuner%d/channel", unit);
    int result = hdhomerun_device_set_var(device, name, channel, NULL, &error);
    if (result <= 0) {
        fprintf(stderr, "Failed to set tuner%d channel to %s: %s\n",
                unit, channel, error ? error : "communication error");
        return;
    }

    snprintf(name, sizeof(name), "/tuner%d/l1detail", unit);
    int64_t sec = 0, msec = 0, usec = 0, nsec = 0;
    for (;;) {
        char *detail = NULL;
        error = NULL;
        result = hdhomerun_device_get_var(device, name, &detail, &error);
        if (result <= 0) {
            fprintf(stderr, "Failed to get tuner%d L1 detail: %s\n",
                    unit, error ? error : "communication error");
            return;
        }
        if (!detail) {
            fprintf(stderr, "Failed to get tuner%d L1 detail: empty response\n", unit);
            return;
        }
        if (parse_l1_time(detail, &sec, &msec, &usec, &nsec)) {
            break;
        }
    }

    if (write_sock_sample(sock_path, sec, msec, usec, nsec)) {
        printf("tuner%d (%s) -> chrony SOCK %s\n",
               unit, channel, sock_path);
        fflush(stdout);
    }
}

// NTP refclock implementation using sockfiles
// uses libhdhomerun to query L1 tuner details and sends them to chrony via UNIX domain sockets
// by default it polls from WHUT (channel 33) and WNUV (channel 25)
int main(int argc, char **argv) {
    const char *sock0 = TUNER0_SOCK;
    const char *sock1 = TUNER1_SOCK;
    const char *channel0 = "atsc:33";
    const char *channel1 = "atsc:25";
    if (argc == 3) {
        channel0 = argv[1];
        channel1 = argv[2];
    } else if (argc != 1) {
        fprintf(stderr, "Usage: %s [tuner0-channel tuner1-channel]\n", argv[0]);
        return 2;
    }

    struct hdhomerun_device_t *device = hdhomerun_device_create_from_str(HDHR_IP, NULL);
    if (!device) {
        fprintf(stderr, "Failed to create HDHomeRun device for %s\n", HDHR_IP);
        return 1;
    }

    for (;;) {
        poll_tuner(device, 0, channel0, sock0);
        poll_tuner(device, 1, channel1, sock1);
        sleep_one_frame();
    }
    return 0;
}