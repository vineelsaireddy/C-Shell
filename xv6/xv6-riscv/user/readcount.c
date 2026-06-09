#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fcntl.h"

int
main(int argc, char *argv[])
{
  int initial_count, final_count;
  int fd;
  char buf[100];

  // Get initial read count
  initial_count = getreadcount();
  printf("Initial read count: %d\n", initial_count);

  // Create a test file
  fd = open("testfile.txt", O_CREATE | O_WRONLY);
  if(fd < 0) {
    printf("Error: cannot create test file\n");
    exit(1);
  }
  
  // Write 100 bytes to the file
  for(int i = 0; i < 100; i++) {
    buf[i] = 'A' + (i % 26);
  }
  write(fd, buf, 100);
  close(fd);

  // Read 100 bytes from the file
  fd = open("testfile.txt", O_RDONLY);
  if(fd < 0) {
    printf("Error: cannot open test file\n");
    exit(1);
  }
  
  int bytes_read = read(fd, buf, 100);
  close(fd);

  // Get final read count
  final_count = getreadcount();
  printf("Final read count: %d\n", final_count);
  printf("Bytes read: %d\n", bytes_read);
  printf("Increase in read count: %d\n", final_count - initial_count);

  exit(0);
}