#include "fs.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

#define TEST_DISK "test_disk_delete.img"

void read_superblock(const char* path, superblock* sb) {
    int fd = open(path, O_RDONLY);
    assert(fd != -1);
    assert(read(fd, sb, sizeof(*sb)) == sizeof(*sb));
    close(fd);
}

int main() {
    printf("Starting fs_delete test (including collision and non-existent deletion)...\n");

    // Step 1: Format and mount
    assert(fs_format(TEST_DISK) == 0);
    assert(fs_mount(TEST_DISK) == 0);
    printf("Disk mounted.\n");

    // Step 2: Create and delete a file
    assert(fs_create("temp_file") == 0);
    printf("File 'temp_file' created.\n");

    assert(fs_delete("temp_file") == 0);
    printf("File 'temp_file' deleted.\n");

    // Step 3: Attempt to delete non-existent file
    int res = fs_delete("does_not_exist");
    assert(res == -1);
    printf("fs_delete correctly failed on non-existent file.\n");

    // Step 4: Create MAX_FILES (256) files
    char filenames[MAX_FILES][32];
    for (int i = 0; i < MAX_FILES; i++) {
        snprintf(filenames[i], sizeof(filenames[i]), "file_%d", i);
        res = fs_create(filenames[i]);
        assert(res == 0);
    }
    printf("256 files created.\n");

    // Step 5: Attempt name collision
    res = fs_create("file_0");  // This name already exists
    assert(res == -1);
    printf("fs_create correctly failed on name collision.\n");

    // Step 6: Try to create after hitting limit (should fail)
    res = fs_create("one_too_many");
    assert(res == -2);
    printf("fs_create failed as expected due to inode exhaustion.\n");

    // Step 7: Delete one file and verify creation success
    assert(fs_delete("file_0") == 0);
    printf("Deleted 'file_0'.\n");

    fs_unmount();

    superblock sb;
    read_superblock(TEST_DISK, &sb);
    assert(sb.free_inodes == 1);
    printf("Superblock shows free_inodes = 1 after deletion.\n");

    assert(fs_mount(TEST_DISK) == 0);
    res = fs_create("new_file_after_delete");
    assert(res == 0);
    printf("fs_create succeeded after deletion and remount.\n");

    fs_unmount();
    read_superblock(TEST_DISK, &sb);
    assert(sb.free_inodes == 0);
    printf("Final superblock confirms free_inodes = %d.\n", sb.free_inodes);

    unlink(TEST_DISK);
    printf("All fs_delete tests including collision and non-existent file passed.\n");

    return 0;
}
