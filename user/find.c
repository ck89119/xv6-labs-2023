#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"
#include "kernel/fcntl.h"

char* get_file_name(char *path) {
  char *p = path+strlen(path);
  while (p >= path && *p != '/') --p;
  return p + 1;
}

void
find(char *path, char *find_name) {
    int fd;
    struct dirent de;
    struct stat st;
    char *p;

    if((fd = open(path, O_RDONLY)) < 0){
        fprintf(2, "find: cannot open %s\n", path);
        return;
    }

    if(fstat(fd, &st) < 0){
        fprintf(2, "find: cannot stat %s\n", path);
        close(fd);
        return;
    }

    switch (st.type) {
        case T_DEVICE:
        case T_FILE:
            /* printf("type file, path: %s\n", path); */
            if (strcmp(get_file_name(path), find_name) == 0) {
                printf("%s\n", path);
            }
            break;

        case T_DIR:
            /* printf("type dir, path: %s\n", path); */
            p = path + strlen(path);
            *p++ = '/';
            while(read(fd, &de, sizeof(de)) == sizeof(de)){
                if (de.inum == 0) {
                    continue;
                }

                /* printf("de.name: %s\n", de.name); */
                if (strcmp(de.name, ".") == 0 || strcmp(de.name, "..") == 0) {
                    /* printf("cur dir or parent dir\n"); */
                    continue;
                }
                
                strcpy(p, de.name);
                find(path, find_name);
                *p = '\0';
            }
            break;
    }
    close(fd);
}

int
main(int argc, char *argv[])
{
    if(argc < 3){
        fprintf(2, "args count too less\n");
        exit(0);
    }

    find(argv[1], argv[2]);
    exit(0);
}
