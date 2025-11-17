#include "fs.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

#define TEST_DISK "test_disk_create.img"
#define TEST_FILENAME "newfile"

// Helper: Read superblock from disk directly
void read_superblock(const char* path, superblock* sb) {
    int fd = open(path, O_RDONLY);
    assert(fd != -1);

    assert(read(fd, sb, sizeof(*sb)) == sizeof(*sb));

    close(fd);
}

int main() {
    printf("Starting fs_create tests...\n");

    // Step 1: Format and mount
    assert(fs_format(TEST_DISK) == 0);
    assert(fs_mount(TEST_DISK) == 0);
    printf("Disk mounted.\n");

    // Step 2: Create a file successfully
    assert(fs_create(TEST_FILENAME) == 0);
    printf("File '%s' created.\n", TEST_FILENAME);

    // Step 3: Attempt to create duplicate file (should fail)
    assert(fs_create(TEST_FILENAME) == -1);
    printf("Duplicate file creation correctly failed.\n");

    // Step 4: Unmount and check superblock for free_inodes decrease
    fs_unmount();
    printf("Disk unmounted.\n");

    superblock sb;
    read_superblock(TEST_DISK, &sb);

    assert(sb.free_inodes == MAX_FILES - 1);
    printf("Superblock free_inodes correctly decremented: %d remaining.\n", sb.free_inodes);

    // Step 5: Remount and fill all inodes
    assert(fs_mount(TEST_DISK) == 0);
    for (int i = 0; i < MAX_FILES - 1; i++) {
        char fname[32];
        snprintf(fname, sizeof(fname), "file%d", i);
        int res = fs_create(fname);
        if (res == -2) break; // Stop if no more free inodes
    }

    // Step 6: Should fail when no free inodes left
    int res = fs_create("lastfile");
    assert(res == -2);
    printf("fs_create correctly failed when out of inodes.\n");

    fs_unmount();

    unlink(TEST_DISK);
    printf("All fs_create tests passed.\n");

    return 0;
}
