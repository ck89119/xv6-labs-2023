#include "kernel/types.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
    if (argc < 2) {
        exit(1);
    }

    int a = atoi(argv[1]);  
    sleep(a);
    exit(0);
}
