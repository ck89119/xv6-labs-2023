#include "kernel/types.h"
#include "user/user.h"

int main(int argc, char *argv[]) {
    char buf[100];

    int p1[2], p2[2];
    pipe(p1);
    pipe(p2);

    int pid = fork(); 
    if (pid == 0) {
        // child
        // receive
        close(p1[1]);
        int n = read(p1[0], buf, sizeof(buf));
        close(p1[0]);
        printf("%d: received ping\n", getpid());
        
        // send back
        close(p2[0]);
        write(p2[1], buf, n);
        close(p2[1]);
    } else {
        // parent
        // send
        close(p1[0]);
        write(p1[1], "byte", 1);
        close(p1[1]);
        
        // receive
        close(p2[1]);
        read(p2[0], buf, sizeof(buf));
        close(p2[0]);
        printf("%d: received pong\n", getpid());
    }
    exit(0);
}
