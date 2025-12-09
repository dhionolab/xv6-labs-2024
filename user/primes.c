#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

// #define RECUR

#define MAX_NUM 280
#define MIN_NUM 2

void do_prime(int[], int) __attribute__((noreturn));

int num;
int curr_prime;
void do_prime(int fds[], int depth) {
  close(fds[1]);
  if (depth > MAX_NUM / 2) exit(0);
  
  int p[2];
  pipe(p);

  curr_prime = 0;
  num = 0;
  while (1) {
    int cnt = read(fds[0], &num, 4);
    if (cnt != 4) {
      close(p[1]);
      close(fds[0]);
      break;
    } 
    if (curr_prime == 0) {
      curr_prime = num;
      printf("prime %d\n", curr_prime);
      continue;
    }
    if (num % curr_prime != 0) {
      write(p[1], &num, 4);
    }
  }

  int pid = fork();
  if (pid == 0) {
    do_prime(p, depth + 1);
  }
  wait(0);
  exit(0);
}

#ifdef RECUR
int
main(int argc, char *argv[])
{
  if(argc != 1){
    fprintf(2, "Usage: primes\n");
    exit(1);
  }

  int fds[2];
  pipe(fds);

  int pid = fork();
  if (pid == 0) {
    do_prime(fds, 0);
  }
  close(fds[0]);
  
  printf("prime %d\n", 2);
  for (int i = MIN_NUM; i <= MAX_NUM; i++) {
    if (i % 2 != 0) write(fds[1], &i, 4);
  }
  close(fds[1]);
  wait(0);
  exit(0);
}
#else
int
main(int argc, char *argv[])
{
  if(argc != 1){
    fprintf(2, "Usage: primes\n");
    exit(1);
  }

  int fds[4];
  int k = 0;
  int pre_k = 0;

  pre_k = k;
  k = (k + 1) % 2;
  
  pipe(fds);
  int pid = fork();
  if (pid == 0) {
    close(fds[pre_k * 2 + 1]);
    for (int i = 0; i < MAX_NUM / 2; i++) {
      // close(fds[pre_k * 2 + 1]);
      pipe(&fds[k * 2]);
      int pid = fork();
      if (pid == 0) {
        // close(fds[pre_k * 2 + 1]);
        close(fds[k * 2]);
        int num = 0;
        int curr_prime = 0;
        while (1) {
          int cnt = read(fds[pre_k * 2], &num, 4);
          if (cnt != 4) {
            close(fds[pre_k * 2]);
            break;
          } else {
            if (curr_prime == 0) {
              curr_prime = num;
              if (curr_prime <= MAX_NUM) printf("prime %d\n", curr_prime);
              if (curr_prime > MAX_NUM) {
                close(fds[pre_k * 2]);
                break;
              }
            }
            if (num % curr_prime != 0) {
              write(fds[k * 2 + 1], &num, 4);
            }
          }
        }
        close(fds[k * 2 + 1]);
        exit(0);
      } else {
        // close(fds[pre_k * 2 + 1]);
        close(fds[pre_k * 2]);
        close(fds[k * 2 + 1]);
        wait(0);
        pre_k = k;
        k = (k + 1) % 2;
      }
    }
    exit(0);
  }
  close(fds[0]);
  // printf("gggg");
  printf("prime %d\n", MIN_NUM);
  for (int i = MIN_NUM; i <= MAX_NUM; i++) {
    if (i % 2 != 0) write(fds[1], &i, 4);
  }
  // printf("first write done\n");
  close(fds[1]);
  wait(0);
  exit(0);
}
#endif

