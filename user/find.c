#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"
#include "kernel/fcntl.h"

void search_file(char* path, char* filename) {
  // printf("%s %s\n", path, filename);
  struct stat st;
  int path_size = strlen(path);
  int fd = open(path, O_RDONLY);
  fstat(fd, &st);
  if (st.type == T_DIR) {
    char next_path[path_size + DIRSIZ + 1 + 2];
    memset(next_path, 0, sizeof(next_path));
    memcpy(next_path, path, path_size);
    struct dirent de;
    while ((read(fd, &de, sizeof(de))) == sizeof(de)) {
      if (de.inum == 0 || strcmp(de.name, ".") == 0 || strcmp(de.name, "..") == 0) continue;
      int p = path_size;
      next_path[p++] = '/';
      memcpy(next_path + p, &de.name, strlen(de.name));
      search_file(next_path, filename);
      memset(next_path + path_size, 0, strlen(de.name) + 1);
    }
  } else if (st.type == T_FILE) {
    int p = path_size;
    while (p >= 0 && path[p] != '/') p--;
    if (strcmp(filename, &path[p + 1]) == 0) {
      printf("%s\n", path);
    }
  }
  close(fd);
}

int
main(int argc, char *argv[])
{
  if (argc != 3) {
    fprintf(2, "Usage: find dir filename\n");
    exit(1);
  }

  char* path = argv[1];
  char* filename = argv[2];
  search_file(path, filename);

  exit(0);
}
