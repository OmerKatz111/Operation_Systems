#include "fs.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define TEST_DISK "test_disk_unmount.img"
#define TEST_FILENAME "file1"

int main() {
    printf("Starting fs_unmount tests...\n");

    // Step 1: Format and mount the disk
    assert(fs_format(TEST_DISK) == 0);
    assert(fs_mount(TEST_DISK) == 0);
    printf("Disk mounted successfully.\n");

    // Step 2: Create a file and unmount
    assert(fs_create(TEST_FILENAME) == 0);
    printf("File '%s' created.\n", TEST_FILENAME);

    fs_unmount();
    printf("Disk unmounted successfully.\n");

    // Step 3: Remount and verify file exists
    assert(fs_mount(TEST_DISK) == 0);
    printf("Disk remounted successfully.\n");

    char file_list[10][MAX_FILENAME];
    int files_found = fs_list(file_list, 10);
    assert(files_found == 1);
    assert(strcmp(file_list[0], TEST_FILENAME) == 0);
    printf("File '%s' persisted after remount.\n", TEST_FILENAME);

    // Step 4: Unmount again and verify operations fail
    fs_unmount();
    printf("Disk unmounted again.\n");

    // fs_create should fail after unmount
    int res = fs_create("should_fail");
    assert(res != 0);
    printf("fs_create correctly failed after unmount.\n");

    // fs_list should also fail after unmount
    res = fs_list(file_list, 10);
    assert(res == -1);
    printf("fs_list correctly failed after unmount.\n");

    unlink(TEST_DISK);
    printf("All fs_unmount tests passed.\n");

    return 0;
}
