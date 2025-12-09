#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

#define MAX_ARGS 10

int
main(int argc, char *argv[])
{
  if (strcmp(argv[1], "-n") == 0) {
    // char* cmd = argv[2];
    int j = 0;
    char* args[MAX_ARGS];
    memset(args, 0, sizeof(args));
    for (int i = 3; i < argc; i++, j++) {
      // memcpy(args[j], argv[i], strlen(argv[i]));
      args[j] = argv[i];
    }
    int append_idx = j;
    char buf[256];
    memset(buf, 0, sizeof(buf));
    args[append_idx] = buf;
    char c;
    int t = 0;
    while (read(0, &c, 1) == 1) {
      if (c == '\n' || c == '\r' || c == ' ') {
        if (t != -1) {
          int pid = fork();
          if (pid == 0) {
            exec(args[0], args);
            exit(0);
          }
          wait(0);
          memset(buf, 0, sizeof(buf));
        }
        t = -1;
      } else {
        if (t == -1) {
          t = 0;
        }
        buf[t] = c;
        t++;
      }
    }
  } else {
    int id = 0;
    
    if (id == 0) {
      char* args[MAX_ARGS];
      memset(args, 0, sizeof(args));
      int j = 0;
      for (int i = 1; i < argc; i++, j++) {
        args[j] = argv[i];
      }
      int append_idx = j;
      char c;
      char buf[MAX_ARGS][256];
      memset(buf, 0, sizeof(buf));
      int t = 0;
      
      while (read(0, &c, 1) == 1) {
        if (c == '\n' || c == '\r' || c == ' ') {
          if (t != -1) {
            args[j] = buf[j];
          }
          if (c == '\n' || c == '\r') {
            int pid = fork();
            if (pid == 0) {
              exec(args[0], args);
            }
            wait(0);
            memset(args + append_idx, 0, (MAX_ARGS - append_idx));
            memset(buf, 0, sizeof(buf));
            j = append_idx - 1;
          }
          
          t = -1;
        } else {
          if (t == -1) {
            j++;
            t = 0;
          }
          buf[j][t] = c;
          t++;
        }
      }
    }
  }
  exit(0);
}
