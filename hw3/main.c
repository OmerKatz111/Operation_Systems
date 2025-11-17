/**
 * @file main.c
 * @brief Basic test program for the OnlyFiles filesystem
 *
 * This program demonstrates the basic functionality of the OnlyFiles filesystem
 * implementation. It performs the following operations:
 * 1. Formats a new filesystem
 * 2. Mounts the filesystem
 * 3. Creates a file
 * 4. Writes data to the file
 * 5. Reads the data back from the file
 * 6. Unmounts the filesystem
 *
 * Use this file as a starting point for testing your filesystem implementation.
 * For more thorough testing, you should extend this program or create additional
 * test programs to cover edge cases and error conditions.
 */

#include "fs.h"
#include <stdio.h>
#include <string.h>

/**
 * @brief Main function demonstrating basic filesystem operations
 * 
 * @return 0 on successful execution
 */
int main() {
    int result;
    
    // Step 1: Format a new filesystem
    // This creates a fresh 10MB disk image file called "disk.img"
    printf("Formatting filesystem...\n");
    result = fs_format("disk.img");
    if (result != 0) {
        printf("Error formatting filesystem (code: %d)\n", result);
        return 1;
    }
    
    // Step 2: Mount the filesystem
    // This opens the disk image and prepares it for operations
    printf("Mounting filesystem...\n");
    result = fs_mount("disk.img");
    if (result != 0) {
        printf("Error mounting filesystem (code: %d)\n", result);
        return 1;
    }
    
    // Step 3: Create a new file
    // This allocates an inode for a file named "file1.txt"
    printf("Creating file...\n");
    result = fs_create("file1.txt");
    if (result != 0) {
        printf("Error creating file (code: %d)\n", result);
        fs_unmount();
        return 1;
    }
    
    // Step 4: Write data to the file
    // This allocates blocks and writes the string data to the file
    printf("Writing to file...\n");
    char data[] = "Hello, filesystem!";  // Note that sizeof(data) includes the null terminator
    result = fs_write("file1.txt", data, sizeof(data));
    if (result != 0) {
        printf("Error writing to file (code: %d)\n", result);
        fs_unmount();
        return 1;
    }
    
    // Step 5: Read data from the file
    // This reads the file content into a buffer
    printf("Reading from file...\n");
    char buffer[100];  // Buffer to hold the file content
    memset(buffer, 0, sizeof(buffer));  // Initialize buffer to zeros
    
    result = fs_read("file1.txt", buffer, sizeof(buffer));
    if (result < 0) {
        printf("Error reading from file (code: %d)\n", result);
        fs_unmount();
        return 1;
    }
    
    // Display the read data
    printf("Read: %s\n", buffer);
    
    //adding test as said in the pdf
    /** 1. Create multiple files **/
printf("\nCreating multiple files...\n");
for (int i = 0; i < 5; i++) {
    char name[32];
    sprintf(name, "file%d.txt", i + 2); // file2.txt to file6.txt
    if (fs_create(name) != 0) {
        printf("Failed to create %s\n", name);
    } else {
        printf("Created %s\n", name);
    }
}

/** 2. Write files of different sizes **/
printf("\nWriting files of different sizes...\n");
for (int i = 0; i < 5; i++) {
    char name[32];
    sprintf(name, "file%d.txt", i + 2);
    char content[BLOCK_SIZE * (i + 1)];
    memset(content, 'A' + i, sizeof(content));
    int res = fs_write(name, content, sizeof(content));
    printf("Wrote %ld bytes to %s (code %d)\n", sizeof(content), name, res);
}

/** 3. Fill filesystem to capacity **/
printf("\nFilling filesystem until full...\n");
int counter = 10;
while (1) {
    char name[32];
    sprintf(name, "bigfile%d.txt", counter++);
    int res = fs_create(name);
    if (res != 0) {
        printf("Stopped creating files at %s (code %d)\n", name, res);
        break;
    }
    char buf[BLOCK_SIZE * MAX_DIRECT_BLOCKS] = {0};
    res = fs_write(name, buf, sizeof(buf));
    if (res != 0) {
        printf("Stopped writing to %s (code %d)\n", name, res);
        break;
    }
}

/** 4. Delete and reuse a file **/
printf("\nDeleting file2.txt...\n");
if (fs_delete("file2.txt") == 0) {
    printf("Deleted file2.txt\n");
}

printf("Recreating file2.txt and writing to it...\n");
if (fs_create("file2.txt") == 0) {
    char msg[] = "Reused file2.txt!";
    fs_write("file2.txt", msg, sizeof(msg));
    printf("Reused file2.txt successfully\n");
}
printf("\nListing all files in the filesystem...\n");
char filenames[100][MAX_FILENAME];  // Allocate space for up to 100 filenames
int count = fs_list(filenames, 100);
if (count >= 0) {
    printf("Found %d file(s):\n", count);
    for (int i = 0; i < count; i++) {
        printf(" - %s\n", filenames[i]);
    }
} else {
    printf("Error listing files\n");
}

/** 5. Error condition tests **/
printf("\nTesting error conditions...\n");
if (fs_read("nonexistent.txt", buffer, 10) == -1) {
    printf("Correctly failed to read nonexistent file\n");
}
if (fs_write("nonexistent.txt", buffer, 10) == -1) {
    printf("Correctly failed to write nonexistent file\n");
}
if (fs_delete("nonexistent.txt") == -1) {
    printf("Correctly failed to delete nonexistent file\n");
}


    // Step 6: Unmount the filesystem
    // This ensures all changes are written to disk and closes the file
    printf("Unmounting filesystem...\n");
    fs_unmount();
    
    printf("Test completed successfully.\n");
    return 0;
}
