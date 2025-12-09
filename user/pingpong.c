#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  if(argc != 1){
    fprintf(2, "Usage: sleep\n");
    exit(1);
  }

  int fds[2];
  int fds1[2];
  if (pipe(fds) != 0) {
    exit(1);
  }
  if (pipe(fds1) != 0) {
    exit(1);
  }

  int pid = fork();
  if (pid == 0) {
    char rc;
    if (read(fds[0], &rc, 1) < 0) {
      exit(1);
    }
    printf("%d: %s %s\n", getpid(), "received", "ping");
    write(fds1[1], &rc, 1);
    exit(0);
  } 
  char c = '0';
  if (write(fds[1], &c, 1) < 0) {
    exit(1);
  }
  if (read(fds1[0], &c, 1) < 0) {
    exit(1);
  }
  printf("%d: %s %s\n", getpid(), "received", "pong");
  wait(0);
  exit(0);
}
