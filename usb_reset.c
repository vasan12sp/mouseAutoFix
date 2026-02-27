#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <errno.h>
#include <string.h>
#include <linux/usbdevice_fs.h> // The Linux USB subsystem library

int main(int argc, char **argv) {
    // 1. Ensure the user provides the USB device path
    if (argc != 2) {
        printf("Usage: sudo %s /dev/bus/usb/<bus>/<dev>\n", argv[0]);
        return 1;
    }

    const char *device_path = argv[1];
    printf("[*] Opening USB device at %s...\n", device_path);

    // 2. Open the physical hardware port (use RDWR which is more compatible for ioctl)
    int fd = open(device_path, O_RDWR);
    if (fd < 0) {
        fprintf(stderr, "[-] Error opening device '%s': %s\n", device_path, strerror(errno));
        return 1;
    }

    // 3. Send the hardware reset IOCTL command to the Kernel Space
    printf("[*] Sending USBDEVFS_RESET IOCTL to the Linux kernel...\n");
    int rc = ioctl(fd, USBDEVFS_RESET, 0);

    // 4. Handle the kernel's response
    if (rc < 0) {
        fprintf(stderr, "[-] Error resetting device: %s\n", strerror(errno));
        close(fd);
        return 1;
    }

    printf("[+] Hardware Reset Successful! The kernel has reinitialized the device.\n");

    // 5. Clean up
    close(fd);
    return 0;
}