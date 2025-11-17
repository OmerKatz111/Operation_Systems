#include "fs.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

// Test disk path
#define TEST_DISK "test_disk.img"

// Helper: Corrupt the disk at a given offset
void corrupt_disk(const char* path, size_t offset) {
    int fd = open(path, O_RDWR);
    assert(fd != -1);

    char garbage[BLOCK_SIZE];
    memset(garbage, 0xFF, sizeof(garbage));  // Fill with junk

    assert(lseek(fd, offset, SEEK_SET) != -1);
    assert(write(fd, garbage, sizeof(garbage)) == sizeof(garbage));

    close(fd);
}

int main() {
    printf("Starting fs_mount tests...\n");

    // Step 1: Format the disk
    int res = fs_format(TEST_DISK);
    assert(res == 0);
    printf("Disk formatted successfully.\n");

    // Step 2: Mount the clean disk
    res = fs_mount(TEST_DISK);
    assert(res == 0);
    printf("fs_mount succeeded on valid disk.\n");

    fs_unmount();
    printf("fs_unmount completed.\n");

    // Step 3: Corrupt the superblock (block 0)
    corrupt_disk(TEST_DISK, 0);

    res = fs_mount(TEST_DISK);
    assert(res == -1);
    printf("fs_mount correctly failed on corrupted superblock.\n");

    // Optional: Corrupt block bitmap area and test
    fs_format(TEST_DISK);  // Reformat to reset
    
    // Cleanup
    unlink(TEST_DISK);
    printf("All fs_mount tests passed.\n");

    return 0;
}
