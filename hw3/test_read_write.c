#include "fs.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

#define TEST_DISK "test_disk_rw.img"
#define FILE_NAME "testfile"
#define BLOCKS_AVAILABLE (MAX_BLOCKS - 10)  // Safe margin to avoid stepping on metadata

void read_superblock(const char* path, superblock* sb) {
    int fd = open(path, O_RDONLY);
    assert(fd != -1);
    assert(read(fd, sb, sizeof(*sb)) == sizeof(*sb));
    close(fd);
}

int main() {
    printf("Starting fs_write / fs_read tests...\n");

    // Step 1: Format and mount
    assert(fs_format(TEST_DISK) == 0);
    assert(fs_mount(TEST_DISK) == 0);
    printf("Disk mounted.\n");

    // Step 2: Create file and write initial content
    assert(fs_create(FILE_NAME) == 0);
    char write_data[BLOCK_SIZE * 2];  // 8KB write (needs 2 blocks)
    memset(write_data, 'A', sizeof(write_data));
    assert(fs_write(FILE_NAME, write_data, sizeof(write_data)) == 0);
    printf("Initial 8KB written.\n");

    // Step 3: Read back exact size
    char read_buffer[BLOCK_SIZE * 2] = {0};
    int bytes_read = fs_read(FILE_NAME, read_buffer, sizeof(read_buffer));
    assert(bytes_read == sizeof(write_data));
    assert(memcmp(read_buffer, write_data, bytes_read) == 0);
    printf("Read back full 8KB successfully.\n");

    // Step 4: Read less than file size
    memset(read_buffer, 0, sizeof(read_buffer));
    bytes_read = fs_read(FILE_NAME, read_buffer, 4096);
    assert(bytes_read == 4096);
    assert(memcmp(read_buffer, write_data, bytes_read) == 0);
    printf("Partial read (4KB) successful.\n");

    // Step 5: Read more than file size
    memset(read_buffer, 0, sizeof(read_buffer));
    bytes_read = fs_read(FILE_NAME, read_buffer, sizeof(read_buffer) * 2);
    assert(bytes_read == sizeof(write_data));  // Should not exceed file size
    printf("Oversized read capped correctly at file size.\n");

    // Step 6: Test overwrite frees blocks (write smaller data)
    char smaller_data[BLOCK_SIZE];  // 4KB
    memset(smaller_data, 'B', sizeof(smaller_data));
    assert(fs_write(FILE_NAME, smaller_data, sizeof(smaller_data)) == 0);
    printf("File overwritten with smaller data (4KB).\n");

    // Verify content after overwrite
    memset(read_buffer, 0, sizeof(read_buffer));
    bytes_read = fs_read(FILE_NAME, read_buffer, sizeof(read_buffer));
    assert(bytes_read == sizeof(smaller_data));
    assert(memcmp(read_buffer, smaller_data, bytes_read) == 0);
    printf("Read after overwrite confirmed new content.\n");

    // Step 7: Exhaust blocks by creating/writing big files
    char big_file[32];
    int blocks_used = 1;  // The existing test file is using 1 block

    for (int i = 0; i < MAX_FILES - 1; i++) {
        snprintf(big_file, sizeof(big_file), "big_%d", i);
        if (fs_create(big_file) != 0) break;

        char data[BLOCK_SIZE] = { 'X' };
        int res = fs_write(big_file, data, BLOCK_SIZE);
        if (res != 0) break;
        blocks_used++;
    }

    fs_unmount();

    superblock sb;
    read_superblock(TEST_DISK, &sb);
    assert(sb.free_blocks + blocks_used == MAX_BLOCKS - 10);
    printf("Superblock block count matches used blocks.\n");

    // Step 8: Remount and attempt write exceeding available space → should fail and not alter file
    assert(fs_mount(TEST_DISK) == 0);

    char huge_data[BLOCK_SIZE * (MAX_DIRECT_BLOCKS + 1)];
    memset(huge_data, 'Z', sizeof(huge_data));

    int res = fs_write(FILE_NAME, huge_data, sizeof(huge_data));  // Needs more blocks than available or direct pointers
    assert(res == -2 || res == -3);
    printf("fs_write correctly failed on oversized write.\n");

    memset(read_buffer, 0, sizeof(read_buffer));
    bytes_read = fs_read(FILE_NAME, read_buffer, sizeof(read_buffer));
    assert(bytes_read == sizeof(smaller_data));  // File content unchanged
    assert(memcmp(read_buffer, smaller_data, bytes_read) == 0);
    printf("File content unchanged after failed oversized write.\n");

    fs_unmount();
    unlink(TEST_DISK);

    printf("All fs_write / fs_read tests passed.\n");
    return 0;
}
