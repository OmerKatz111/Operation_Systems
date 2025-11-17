#include "fs.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

#define TEST_DISK "test_disk_create_overflow.img"

void read_superblock(const char* path, superblock* sb) {
    int fd = open(path, O_RDONLY);
    assert(fd != -1);
    assert(read(fd, sb, sizeof(*sb)) == sizeof(*sb));
    close(fd);
}

int main() {
    printf("Starting fs_create overflow persistence test...\n");

    // Step 1: Format and mount
    assert(fs_format(TEST_DISK) == 0);
    assert(fs_mount(TEST_DISK) == 0);
    printf("Disk mounted.\n");

    int success_count = 0;

    // Step 2: Create exactly MAX_FILES files
    for (int i = 0; i < MAX_FILES; i++) {
        char fname[32];
        snprintf(fname, sizeof(fname), "file_%d", i);

        int res = fs_create(fname);
        assert(res == 0);  // All should succeed
        success_count++;
    }

    printf("%d files created successfully.\n", success_count);
    assert(success_count == MAX_FILES);

    // Step 3: Try creating one extra file — must fail
    int res = fs_create("one_too_many");
    assert(res == -2);
    printf("fs_create correctly failed when no free inodes left.\n");

    // Step 4: Unmount and verify superblock free_inodes == 0
    fs_unmount();

    superblock sb;
    read_superblock(TEST_DISK, &sb);
    assert(sb.free_inodes == 0);
    printf("Superblock reports no free inodes (free_inodes = %d).\n", sb.free_inodes);

    // Step 5: Remount and check persistence
    assert(fs_mount(TEST_DISK) == 0);

    // Ensure no more files can be created even after remount
    res = fs_create("still_too_many");
    assert(res == -2);
    printf("fs_create correctly failed after remount (no inodes).\n");

    // Optional: List files to confirm they exist (sanity check)
    char filenames[MAX_FILES][MAX_FILENAME];
    int file_count = fs_list(filenames, MAX_FILES);
    assert(file_count == MAX_FILES);
    printf("fs_list confirms %d files present after remount.\n", file_count);

    fs_unmount();

    // Step 6: Final verification of superblock after second unmount
    read_superblock(TEST_DISK, &sb);
    assert(sb.free_inodes == 0);
    printf("Final superblock check confirms free_inodes = %d.\n", sb.free_inodes);

    unlink(TEST_DISK);

    printf("All fs_create overflow persistence tests passed.\n");

    return 0;
}
