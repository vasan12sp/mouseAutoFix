#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <linux/usbdevice_fs.h> // Required for USBDEVFS_RESET
#include <errno.h>
#include <string.h>
#include <signal.h>

static volatile sig_atomic_t stop_flag = 0;
static void on_sigint(int s) { (void)s; stop_flag = 1; }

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
        if (r == 0) return 0;
        total += r;
    }
    return (ssize_t)total;
}

// ---------------------------------------------------------
//      Function to execute the kernel-level USB reset
// ---------------------------------------------------------
void trigger_hardware_reset(const char *usb_path) {
    printf("\n\n[!] MACRO DETECTED: Initiating Bare-Metal Hardware Reset on %s...\n", usb_path);
    
    // Use RDWR for ioctl compatibility
    int fd = open(usb_path, O_RDWR);
    if (fd < 0) {
        fprintf(stderr, "[-] Failed to open USB physical port '%s': %s\n", usb_path, strerror(errno));
        return;
    }
    
    int rc = ioctl(fd, USBDEVFS_RESET, 0);
    if (rc < 0) {
        fprintf(stderr, "[-] IOCTL USBDEVFS_RESET Failed: %s\n", strerror(errno));
    } else {
        printf("[+] IOCTL Reset Successful! Hardware is rebooting...\n");
    }
    close(fd);
}

// ---------------------------------------------------------
//      Main function to parse the raw HID protocol
// ---------------------------------------------------------
int main(int argc, char **argv) {
    if (argc != 3) {
        printf("Usage: sudo %s <hidraw_path> <usb_bus_path>\n", argv[0]);
        printf("Example: sudo %s /dev/hidraw2 /dev/bus/usb/001/006\n", argv[0]);
        return 1;
    }

    const char *hid_path = argv[1];
    const char *usb_path = argv[2];

    signal(SIGINT, on_sigint);

    int fd = open(hid_path, O_RDONLY);
    if (fd < 0) {
        fprintf(stderr, "[-] Error opening HID device '%s': %s\n", hid_path, strerror(errno));
        return 1;
    }

    uint8_t packet[7];
    
    printf("[*] Auto-Healing Watchdog Initialized.\n");
    printf("[*] Monitoring Protocol : %s\n", hid_path);
    printf("[*] Target Reset Port   : %s\n", usb_path);
    printf("\n[====== SYSTEM ACTIVE ======]\n");
    printf("[+] TRIGGER MACRO: Press [LEFT + RIGHT + MIDDLE] clicks simultaneously to reset.\n\n");

    // Debounce/confirm: require N consecutive reports with all three buttons pressed
    const int confirm_required = 3;
    int confirm_count = 0;

    while (!stop_flag) {
        ssize_t bytes_read = read_full(fd, packet, sizeof(packet));
        if (bytes_read == 7) {
            int left_click  = packet[1] & 0x01;
            int right_click = (packet[1] & 0x02) >> 1;
            int mid_click   = (packet[1] & 0x04) >> 2;

            printf("\r[*] Live State -> L: %d | R: %d | M: %d  ", left_click, right_click, mid_click);
            fflush(stdout);

            if (left_click && right_click && mid_click) {
                confirm_count++;
                if (confirm_count >= confirm_required) {
                    trigger_hardware_reset(usb_path);
                    break;
                }
            } else {
                confirm_count = 0;
            }
        } else if (bytes_read == 0) {
            printf("\n[-] Device disconnected (EOF).\n");
            break;
        } else { // -1
            printf("\n[-] Read error: %s\n", strerror(errno));
            break;
        }
    }

    close(fd);
    printf("\n[*] Watchdog terminated safely.\n");
    return 0;
}