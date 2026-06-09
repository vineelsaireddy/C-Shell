/*
 * readcount.c
 * User program to test the getreadcount() system call.
 */
#include "types.h"
#include "stat.h"
#include "user.h"
#include "fcntl.h" // For O_RDONLY

int
main(int argc, char *argv[])
{
  int initial_count, final_count;
  int fd;
  char buf[100]; // Buffer to read 100 bytes

  // 1. Get initial read count
  initial_count = getreadcount();
  printf(1, "Initial global read count: %d\n", initial_count);

  // 2. Open a file to read from (e.g., the README file)
  fd = open("README", O_RDONLY);
  if (fd < 0) {
    printf(2, "readcount: cannot open README file for reading.\n");
    exit();
  }

  // 3. Read exactly 100 bytes from the file
  int bytes_read = read(fd, buf, 100);
  if (bytes_read < 0) {
    printf(2, "readcount: error reading from file.\n");
    close(fd);
    exit();
  }
  
  if (bytes_read == 0) {
     printf(1, "Warning: README file is empty or too short. Read 0 bytes.\n");
  } else if (bytes_read < 100) {
     printf(1, "Warning: README file is short. Read only %d bytes.\n", bytes_read);
  } else {
     printf(1, "Successfully read 100 bytes from README.\n");
  }

  close(fd);

  // 4. Get the final read count
  final_count = getreadcount();
  printf(1, "Final global read count: %d\n", final_count);

  // 5. Verify the increase
  int increase = final_count - initial_count;
  printf(1, "Difference: %d\n", increase);

  if (increase == bytes_read) {
    printf(1, "SUCCESS: Read count increased correctly by %d bytes.\n", bytes_read);
  } else {
    printf(2, "FAILURE: Read count increased by %d, but expected %d.\n", increase, bytes_read);
    printf(2, "This could be due to other processes reading concurrently.\n");
  }

  exit();
}