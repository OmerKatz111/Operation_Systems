#include "fs.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define TEST_DISK "test_disk_list.img"

int filename_in_list(const char* target, char list[][MAX_FILENAME], int count) {
    for (int i = 0; i < count; i++) {
        if (strcmp(target, list[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

int main() {
    printf("Starting fs_list extended tests...\n");

    // Step 1: Format and mount
    assert(fs_format(TEST_DISK) == 0);
    assert(fs_mount(TEST_DISK) == 0);
    printf("Disk mounted.\n");

    // Step 2: Create 5 sample files
    const char* files[] = { "apple", "banana", "cherry", "date", "elderberry" };
    int num_files = sizeof(files) / sizeof(files[0]);

    for (int i = 0; i < num_files; i++) {
        assert(fs_create(files[i]) == 0);
    }
    printf("Created %d sample files.\n", num_files);

    // Step 3: fs_list with more than enough space
    char listed[MAX_FILES][MAX_FILENAME];
    int listed_count = fs_list(listed, MAX_FILES);
    assert(listed_count == num_files);
    for (int i = 0; i < num_files; i++) {
        assert(filename_in_list(files[i], listed, listed_count));
    }

    // Step 4: fs_list with smaller max_files
    listed_count = fs_list(listed, 3);
    assert(listed_count == 3);
    printf("fs_list correctly limited to 3 files.\n");

    // Step 5: Unmount → Remount → Check persistence
    fs_unmount();
    assert(fs_mount(TEST_DISK) == 0);
    listed_count = fs_list(listed, MAX_FILES);
    assert(listed_count == num_files);
    printf("fs_list after remount shows %d files as expected.\n", listed_count);

    // Step 6: Delete a file, check fs_list updates
    assert(fs_delete("cherry") == 0);
    listed_count = fs_list(listed, MAX_FILES);
    assert(listed_count == num_files - 1);
    assert(!filename_in_list("cherry", listed, listed_count));
    printf("fs_list after deleting 'cherry' is correct.\n");

    // Step 7: Fill up to MAX_FILES (256) files
    int existing = listed_count;  // Files already present after deletion
    for (int i = 0; i < MAX_FILES - existing; i++) {
        char fname[32];
        snprintf(fname, sizeof(fname), "file_%d", i);
        int res = fs_create(fname);
        assert(res == 0);
    }

    listed_count = fs_list(listed, MAX_FILES);
    assert(listed_count == MAX_FILES);
    printf("fs_list correctly reports %d files at maximum capacity.\n", listed_count);

    // Step 8: Try listing with smaller buffer at full capacity
    listed_count = fs_list(listed, 10);
    assert(listed_count == 10);
    printf("fs_list returned 10 files when buffer limited to 10.\n");

    // Step 9: fs_create should now fail (full)
    int res = fs_create("one_too_many");
    assert(res == -2);
    printf("fs_create correctly failed at capacity.\n");

    fs_unmount();
    unlink(TEST_DISK);

    printf("All fs_list extended tests passed.\n");
    return 0;
}
