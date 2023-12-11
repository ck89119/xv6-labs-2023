#include "kernel/param.h"
#include "kernel/types.h"
#include "user/user.h"

int main(int argc, char *argv[]) {
    char *new_argv[MAXARG];
    for (int i = 1; i < argc; ++i) {
        new_argv[i-1] = argv[i];
    }

    int n;
    char buf[1024];
    int c = argc - 1;
    char *arg = malloc(1024 * sizeof(char));
    int arg_len = 0;

    while ((n = read(0, buf, sizeof(buf))) > 0) {
        for (int i = 0; i < n; ++i) {
            if (buf[i] == ' ' || buf[i] == '\n') {
                arg[arg_len] = 0;    
                new_argv[c++] = arg;
                arg = malloc(1024 * sizeof(char));
                arg_len = 0;

                if (buf[i] == '\n') {
                    if (fork() == 0) {
                        new_argv[c] = 0;
                        exec(argv[1], new_argv);
                    } else {
                        c = argc - 1;
                        wait(0);
                    }
                }
            } else {
                arg[arg_len++] = buf[i];    
            }
        }
    }

    exit(0);
}
