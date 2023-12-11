#include "kernel/types.h"
#include "user/user.h"

int main(int argc, char *argv[])
{
  char buf[100];
  int s;
  int a[100], len_a = 0;
  for (int i = 2; i <= 35; ++i) a[len_a++] = i;
  
  while (len_a > 0) {
    int pid, p1[2], n;
    pipe(p1);
    if ((pid = fork()) == 0) {
      // child
      close(p1[1]);
      int b[100], len_b = 0;
      while (n = read(p1[0], buf, sizeof(buf)), n > 0) {
        b[len_b++] = (int)buf[0];
      }
      close(p1[0]);
    
      len_a = len_b;
      for (int i = 0; i < len_a; ++i) a[i] = b[i];
    } else {
      // parent
      close(p1[0]);
      printf("prime %d\n", a[0]);
      for (int i = 1; i < len_a; ++i) {
        if (a[i] % a[0]) {
          write(p1[1], &a[i], 1); 
        }
      }
      close(p1[1]);

      wait(&s);
      exit(0);
    }
  }
  exit(0);
}
