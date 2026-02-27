#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <errno.h>
#include <string.h>
#include <signal.h>

static volatile sig_atomic_t stop_flag = 0;

static void handle_sigint(int signum) {
    (void)signum;
    stop_flag = 1;
}

/* Read exactly `count` bytes unless an error or EOF occurs.
 * Returns number of bytes read (may be 0 on EOF) or -1 on error.
 */
static ssize_t read_full(int fd, void *buf, size_t count) {
    size_t total = 0;
    char *p = (char *)buf;
    while (total < count) {
        ssize_t r = read(fd, p + total, count - total);
        if (r < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (r == 0) return 0; // EOF
        total += r;
    }
    return (ssize_t)total;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        printf("Usage: sudo %s /dev/hidrawX\n", argv[0]);
        return 1;
    }

    signal(SIGINT, handle_sigint);

    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) {
        fprintf(stderr, "[-] Error opening device '%s': %s\n", argv[1], strerror(errno));
        return 1;
    }

    uint8_t packet[7];

    printf("[+] Protocol Cracked: 7-Byte Packets Detected.\n");
    printf("[+] Intercepting stream... Move the mouse or click! (Ctrl-C to quit)\n\n");

    while (!stop_flag) {
        ssize_t bytes_read = read_full(fd, packet, sizeof(packet));
        if (bytes_read == 7) {
            int left_click  = packet[1] & 0x01;
            int right_click = (packet[1] & 0x02) >> 1;
            int mid_click   = (packet[1] & 0x04) >> 2;

            int16_t x_axis = (int16_t)((packet[3] << 8) | packet[2]);
            int16_t y_axis = (int16_t)((packet[5] << 8) | packet[4]);
            int8_t wheel = (int8_t)packet[6];

            printf("\rRAW: %02x %02x %02x %02x %02x %02x %02x | L:%d R:%d | X-Delta:%6d | Y-Delta:%6d | Wheel:%2d ",
                   packet[0], packet[1], packet[2], packet[3], packet[4], packet[5], packet[6],
                   left_click, right_click, x_axis, y_axis, wheel);
            fflush(stdout);
        } else if (bytes_read == 0) {
            fprintf(stderr, "\n[-] EOF from device (device disconnected).\n");
            break;
        } else { // -1
            fprintf(stderr, "\n[-] Read error: %s\n", strerror(errno));
            break;
        }
    }

    close(fd);
    printf("\n[+] Exiting hid_parser.\n");
    return 0;
}