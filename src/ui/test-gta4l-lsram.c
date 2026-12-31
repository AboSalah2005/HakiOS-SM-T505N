#define _GNU_SOURCE
#define HOST_TEST
#include <sys/syscall.h>
#include <dirent.h>
#define getdirentries(fd,buf,len,pos) ((void)(pos),syscall(SYS_getdents64,fd,buf,len))
#include "gta4l-lsram.c"
#include <stdlib.h>
int main(void) {
    char temp[]="/tmp/lsram-XXXXXX";
    assert(mkdtemp(temp)&&!chdir(temp));
    Store *s=calloc(1,LIMIT);
    s->magic=SIGN; s->count=2; s->used=sizeof(Store)+4100;
    strcpy(s->uuid,"FA75BA29-B64C-47AF-AB4F-75534434D1BD");
    strcpy(s->image,IMAGE);
    for(int i=0;i<6;i++)s->dirs[i]=(Owner){getuid(),getgid(),0700};
    for(int i=0;i<2;i++)s->files[i].owner=(Owner){getuid(),getgid(),0600};
    strcpy(s->files[0].name,META);s->files[0].size=4;
    strcpy(s->files[1].name,"com.apple.LaunchServices-123.csstore");s->files[1].size=4096;
    memset((char*)s+sizeof(Store),42,4100);
    s->checksum=digest(s);
    assert(!mkdir(ROOT,0700)&&!mkdir(ROOT "/mobile",0700));
    assert(restore(s));assert(!restore(s));
    Store *b=calloc(1,LIMIT);
    assert(snapshot(b)&&b->used==s->used&&!memcmp(s,b,b->used));
    b->checksum++;assert(!valid(b));b->checksum--;
    b->image[0]='X';b->checksum=digest(b);assert(!valid(b));
    strcpy(b->image,IMAGE);strcpy(b->files[1].name,"com.apple.LaunchServices-/../../bad.csstore");
    b->checksum=digest(b);assert(!valid(b));
    b->used=LIMIT+1;assert(!valid(b));
    printf("LSRAM round trip, collision, checksum, identity, traversal and length checks passed\n");
    char d[6][512],path[512];paths(s,d,0);
    for(int i=0;i<2;i++){file_path(path,d,s->files+i,i);assert(!unlink(path));}
    for(int i=5;i>=0;i--)assert(!rmdir(d[i]));
    assert(!rmdir(ROOT "/mobile")&&!rmdir(ROOT)&&!chdir("/")&&!rmdir(temp));
}
