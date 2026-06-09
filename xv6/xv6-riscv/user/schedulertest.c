#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fcntl.h"

#define NFORK 10
#define IO 5

int main() {
  int n, pid;
  
  for (n = 0; n < NFORK; n++) {
    pid = fork();
    if (pid < 0)
      break;
    if (pid == 0) {
      if (n < IO) {
        pause(200); // IO-bound process
      } else {
        for (volatile int i = 0; i < 1000000000; i++) {} // CPU-bound process
      }
      // printf("\nProcess %d finished\n", n);
      exit(0);
    }
  }
  exit(0);
}