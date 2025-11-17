#include "fs.h"
#include <sys/types.h>
#include <sys/stat.h>

#define BITMAP_BLOCK_INDEX 1
#define INODE_BLOCK_START 2
#define INODE_BLOCK_COUNT 8
#define DATA_BLOCK_START 10

static int disk_fd = -1;
static superblock sb;
static unsigned char bitmap[MAX_BLOCKS / 8];
static void read_inode(int index, inode* node);
static void write_inode(int index, const inode* node);
static void mark_block_used(int block_num);
static void mark_block_free(int block_num);

// פונקציות עזר בעקבות תשובה שנרשמה בפיאצה
static void flush_superblock() {
    lseek(disk_fd, 0, SEEK_SET);
    write(disk_fd, &sb, sizeof(sb));
}

static void flush_bitmap() {
    lseek(disk_fd, BLOCK_SIZE * BITMAP_BLOCK_INDEX, SEEK_SET);
    write(disk_fd, bitmap, sizeof(bitmap));
}
static int is_mounted() {
    return disk_fd >= 0;
}


int fs_format(const char* disk_path) {
    if (disk_path == NULL) {
        return -1;
    }

    int fd = open(disk_path, O_CREAT | O_RDWR | O_TRUNC, 0644); //open file
    if (fd < 0) {
        perror("open");
        return -1;
    }

    if (ftruncate(fd, BLOCK_SIZE * MAX_BLOCKS) != 0) { //file size
        perror("ftruncate");
        close(fd);
        return -1;
    }

    //superblock init and put in block 0
    sb.total_blocks = MAX_BLOCKS;
    sb.block_size = BLOCK_SIZE;
    sb.free_blocks = MAX_BLOCKS - (INODE_BLOCK_START + INODE_BLOCK_COUNT);
    sb.total_inodes = MAX_FILES;
    sb.free_inodes = MAX_FILES;
    if (lseek(fd, 0, SEEK_SET) < 0 || write(fd, &sb, sizeof(sb)) != sizeof(sb)) {
        perror("write superblock");
        close(fd);
        return -1;
    }

    unsigned char bitmap[MAX_BLOCKS / 8] = {0}; ///init bitmap

    for (int i = 0; i < DATA_BLOCK_START; i++) {
        bitmap[i / 8] |= (1 << (i % 8));//blocks 0-9 used
    }

    if (lseek(fd, BLOCK_SIZE * BITMAP_BLOCK_INDEX, SEEK_SET) < 0 || write(fd, bitmap, sizeof(bitmap)) != sizeof(bitmap)) {
        perror("write bitmap");
        close(fd);
        return -1;
    }

    char zero_block[BLOCK_SIZE] = {0}; //init inode table
    for (int i = 0; i < INODE_BLOCK_COUNT; i++) {
        if (lseek(fd, BLOCK_SIZE * (INODE_BLOCK_START + i), SEEK_SET) < 0 || write(fd, zero_block, BLOCK_SIZE) != BLOCK_SIZE) {
            perror("zero inode block");
            close(fd);
            return -1;
        }
    }
    close(fd);
    return 0;
}


int fs_mount(const char* disk_path) {
    if (disk_fd >= 0) {
        fprintf(stderr, "Filesystem already mounted\n");
        return -1;
    }

    disk_fd = open(disk_path, O_RDWR); //opens the path
    if (disk_fd < 0) {
        perror("open");
        return -1;
    }


    if (lseek(disk_fd, 0, SEEK_SET) < 0 || read(disk_fd, &sb, sizeof(sb)) != sizeof(sb)) { //read superblock
        perror("read superblock");
        close(disk_fd);
        disk_fd = -1;
        return -1;
    }

    if (sb.total_blocks != MAX_BLOCKS || sb.block_size != BLOCK_SIZE || sb.total_inodes != MAX_FILES) { //validation
        fprintf(stderr, "Invalid filesystem\n");
        close(disk_fd);
        disk_fd = -1;
        return -1;
    }

    if (lseek(disk_fd, BLOCK_SIZE * BITMAP_BLOCK_INDEX, SEEK_SET) < 0 || read(disk_fd, bitmap, sizeof(bitmap)) != sizeof(bitmap)) { // load metadata
        perror("read bitmap");
        close(disk_fd);
        disk_fd = -1;
        return -1;
    }
    return 0;
}

void fs_unmount() {
    if (disk_fd < 0) {
        return;
    }
    flush_superblock();
    flush_bitmap();

    if(close(disk_fd) != 0){
        perror("close");
    }
    disk_fd = -1;
}

//helpers for create
static int find_inode(const char* filename) {
    inode node;
    for (int i = 0; i < MAX_FILES; i++) {
        read_inode(i, &node);
        if (node.used && strncmp(node.name, filename, MAX_FILENAME) == 0) {
            return i;
        }
    }
    return -1;
}

static int find_free_inode() {
    inode node;
    for (int i = 0; i < MAX_FILES; i++) {
        read_inode(i, &node);
        if (!node.used) {
            return i;
        }
    }
    return -1;
}

static void read_inode(int index, inode* node) {
    off_t offset = BLOCK_SIZE * INODE_BLOCK_START + index * sizeof(inode);
    lseek(disk_fd, offset, SEEK_SET);
    read(disk_fd, node, sizeof(inode));
}

static void write_inode(int index, const inode* node) {
    off_t offset = BLOCK_SIZE * INODE_BLOCK_START + index * sizeof(inode);
    lseek(disk_fd, offset, SEEK_SET);
    write(disk_fd, node, sizeof(inode));
}


int fs_create(const char* filename) {
    if (!is_mounted() || filename == NULL || strlen(filename) == 0 || strlen(filename) > MAX_FILENAME) {
        return -3;
    }

    if (find_inode(filename) != -1) { //exist
        return -1;
    }

    int inode_index = find_free_inode();
    if (inode_index == -1) {
        return -2;
    }

    inode new_node = {0};
    new_node.used = 1;
    strncpy(new_node.name, filename, MAX_FILENAME);
    new_node.size = 0;
    for (int i = 0; i < MAX_DIRECT_BLOCKS; i++) {
        new_node.blocks[i] = -1;
    }

    write_inode(inode_index, &new_node);
    sb.free_inodes--;
    flush_superblock();
    return 0;
}

int fs_list(char filenames[][MAX_FILENAME], int max_files) {
    if (!is_mounted() || filenames == NULL || max_files < 0) {
        return -1;
    }
    if (max_files == 0) {
        return 0;
    }

    int count = 0;
    inode node;

    for (int i = 0; i < MAX_FILES && count < max_files; i++) {
        read_inode(i, &node);
        if (node.used) {
            strncpy(filenames[count], node.name, MAX_FILENAME);
            count++;
        }
    }

    return count;
}

//helper for write
static int find_free_block() {
    for (int i = DATA_BLOCK_START; i < MAX_BLOCKS; i++) {
        if (!(bitmap[i / 8] & (1 << (i % 8)))) {
            return i;
        }
    }
    return -1;
}

int fs_write(const char* filename, const void* data, int size) {
    if (!is_mounted() || filename == NULL || data == NULL || size <= 0 || size > MAX_DIRECT_BLOCKS * BLOCK_SIZE) {
        return -3;
    }

    int inode_index = find_inode(filename);
    if (inode_index == -1) {
        return -1;
    }

    int blocks_needed = (size + BLOCK_SIZE - 1) / BLOCK_SIZE; //calculate how many blocks needed
    if (blocks_needed > MAX_DIRECT_BLOCKS) {
        return -3;
    }
    if (blocks_needed > sb.free_blocks) {
        return -2;
    }

    inode node;
    read_inode(inode_index, &node);
    inode old_inode = node; //save old inode for rollback in case of error

    // free previously allocated blocks
    for (int i = 0; i < MAX_DIRECT_BLOCKS; i++) {
        int block = node.blocks[i];
        if (block >= DATA_BLOCK_START && block < MAX_BLOCKS) {
            mark_block_free(block);
            sb.free_blocks++;
            node.blocks[i] = -1;
        }
    }

    flush_bitmap();
    flush_superblock();

    const char* data_ptr = (const char*)data;
    int written_blocks = 0;
    for (int i = 0; i < blocks_needed; i++) { //allocate blocks and write
        int block = find_free_block();
        if (block == -1) {
            //rollback on allocation failure
            for (int j = 0; j < written_blocks; j++) {
                mark_block_free(node.blocks[j]);
                sb.free_blocks++;
                node.blocks[j] = -1;
            }
            write_inode(inode_index, &old_inode); //restore old inode
            flush_bitmap();
            flush_superblock();
            return -2;
        }

        int to_write = (size - i * BLOCK_SIZE > BLOCK_SIZE) ? BLOCK_SIZE : (size - i * BLOCK_SIZE);
        if (lseek(disk_fd, block * BLOCK_SIZE, SEEK_SET) < 0 || write(disk_fd, data_ptr + i * BLOCK_SIZE, to_write) != to_write) {
            //rollback on write failure
            for (int j = 0; j < written_blocks; j++) {
                mark_block_free(node.blocks[j]);
                sb.free_blocks++;
                node.blocks[j] = -1;
            }
            write_inode(inode_index, &old_inode); //restore old inode
            flush_bitmap();
            flush_superblock();
            return -3;
        }

        mark_block_used(block);
        sb.free_blocks--;
        node.blocks[i] = block;
        written_blocks++;
    }

    //update inode size and write inode
    node.size = size;
    write_inode(inode_index, &node);

    flush_bitmap();
    flush_superblock();
    return 0;
}


int fs_read(const char* filename, void* buffer, int size) {
    if (!is_mounted() || filename == NULL || buffer == NULL || size < 0) {
        return -3;
    }

    int inode_index = find_inode(filename); //find inode
    if (inode_index == -1) {
        return -1;
    }

    inode node;
    read_inode(inode_index, &node);

    int to_read = (size < node.size) ? size : node.size;//how much to read
    char* buf_ptr = (char*)buffer;

    int bytes_read = 0;
    for (int i = 0; i < MAX_DIRECT_BLOCKS && bytes_read < to_read; i++) {
        int block = node.blocks[i];
        if (block < DATA_BLOCK_START || block >= MAX_BLOCKS) {
            break; 
        }
        //read and copy
        char temp_block[BLOCK_SIZE] = {0};
        lseek(disk_fd, block * BLOCK_SIZE, SEEK_SET);
        read(disk_fd, temp_block, BLOCK_SIZE);

        int remaining = to_read - bytes_read;
        int chunk_size = (remaining > BLOCK_SIZE) ? BLOCK_SIZE : remaining;
        memcpy(buf_ptr + bytes_read, temp_block, chunk_size);
        bytes_read += chunk_size;
    }

    return bytes_read;
}


//helpers for delete
static void mark_block_used(int block_num) {
    bitmap[block_num / 8] |= (1 << (block_num % 8));
}

static void mark_block_free(int block_num) {
    bitmap[block_num / 8] &= ~(1 << (block_num % 8));
}


int fs_delete(const char* filename) {
    if(!is_mounted() || filename == NULL || strlen(filename) == 0 || strlen(filename) >= MAX_FILENAME) {
        return -3;
    }
    int index = find_inode(filename);
    if (index == -1) {
        return -1;
    }

    inode node;
    read_inode(index, &node);

    for (int i = 0; i < MAX_DIRECT_BLOCKS; i++) {//free used blocks
        int block = node.blocks[i];
        if (block >= DATA_BLOCK_START && block < MAX_BLOCKS) {
            mark_block_free(block);
            sb.free_blocks++;
            node.blocks[i] = -1;
        }
    }

    flush_bitmap();
    node.used = 0;//free inode
    write_inode(index, &node);
    sb.free_inodes++;
    flush_superblock();
    return 0;
}