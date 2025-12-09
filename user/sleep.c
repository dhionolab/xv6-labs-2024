#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  if(argc != 2){
    fprintf(2, "Usage: sleep tickcnt\n");
    exit(1);
  }

  int tick_cnt = atoi((const char*)argv[1]);
  printf("%s", "(nothing happens for a little while)\n");
  if (sleep(tick_cnt) != 0) {
    fprintf(2, "Invalid args");
    exit(1);
  }
  exit(0);
}
