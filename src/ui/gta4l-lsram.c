/* A volatile cache in the explicitly reserved tail of the memory disk.
 * No UFS path or physical partition is opened. Only one MCM container is
 * accepted. A missing or inconsistent snapshot means ordinary cold boot. */
#ifdef HOST_TEST
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <dirent.h>
#include <assert.h>
#define ROOT "./test-var"
#define IMAGE "host-test-image-id"
#else
#include "mini.h"
#include "image_id.h"
#define ROOT "/private/var"
#define IMAGE GTA_IMAGE_ID
#endif
#define PARENT ROOT "/mobile/Containers/Data/InternalDaemon"
#define META ".com.apple.mobile_container_manager.metadata.plist"
#define LIMIT (32u*1024*1024)
#define OFFSET (4u*1024*1024+16384)
#define SIGN 0x4c533032u
typedef struct {uint32_t uid,gid,mode;} Owner;
typedef struct {Owner owner; uint32_t size; char name[160];} File;
typedef struct {
    uint32_t magic,used,count,checksum;
    char image[40],uuid[40];
    Owner dirs[6];
    File files[64];
} Store;
static char *cat(char *dst,const char *a,const char *b) {
    if(strlen(a)+strlen(b)>=512)return 0;
    strcpy(dst,a);strcpy(dst+strlen(a),b);return dst;
}
static int uuid_ok(const char *p){
    for(int i=0;i<36;i++)
        if(!p[i] || (i==8||i==13||i==18||i==23 ? p[i]!='-' : !strchr("0123456789abcdefABCDEF",p[i])))return 0;
    return !p[36];
}
static int lsname(const char *s) {
    if(strncmp(s,"com.apple.LaunchServices",24) && strncmp(s,"SystemDataOnly-com.apple.LaunchServices",39))return 0;
    for(const char *p=s;*p;p++)if(!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_",*p))return 0;
    return 1;
}
static int primary(const char *s) {
    return !strncmp(s,"com.apple.LaunchServices-",25) && strlen(s)>33 && !strcmp(s+strlen(s)-8,".csstore");
}
static uint32_t digest(Store *s) {
    unsigned char *p=(unsigned char*)s;
    uint32_t h=2166136261u;
    for(uint32_t i=16;i<s->used;i++) h=(h^p[i])*16777619u;
    return h^s->used^(s->count<<24);
}
static int valid(Store *s) {
    if(s->magic!=SIGN || s->count<2 || s->count>64 || s->used<sizeof(*s) || s->used>LIMIT ||
       memcmp(s->image,IMAGE,sizeof(IMAGE)) || !uuid_ok(s->uuid) || digest(s)!=s->checksum)return 0;
    uint32_t pos=sizeof(*s);int main=0;
    for(unsigned i=0;i<s->count;i++){
        File *f=s->files+i;
        if(f->name[159] || (i ? !lsname(f->name) : strcmp(f->name,META)!=0 || !f->size) || f->size>s->used-pos)return 0;
        for(unsigned j=0;j<i;j++)if(!strcmp(s->files[j].name,f->name))return 0;
        if(primary(f->name)&&f->size>=4096)main++;
        pos+=f->size;
    }
    return main==1 && pos==s->used;
}
static int paths(Store *s,char d[6][512],int staged){
    strcpy(d[0],ROOT "/mobile/Containers");
    strcpy(d[1],ROOT "/mobile/Containers/Data");
    strcpy(d[2],PARENT);
    return cat(d[3],staged ? PARENT "/.seed-" : PARENT "/",s->uuid) &&
        cat(d[4],d[3],"/Library") && cat(d[5],d[4],"/Caches");
}
static int file_path(char *dst,char d[6][512],File *f,int i) {
    char tmp[512];
    return cat(tmp,d[i?5:3],"/") && cat(dst,tmp,f->name);
}
static int restore(Store *s){
    char d[6][512],path[512],dst[512]; struct stat st;
    if(!valid(s)||!paths(s,d,1)||!cat(dst,PARENT "/",s->uuid))return 0;
    if(!lstat(dst,&st)||errno!=2)return 0;
    int made=0,files=0;
    for(int i=0;i<6;i++){
        Owner o=s->dirs[i];
        if(!lstat(d[i],&st)){
            if(i>=3 || (st.st_mode&S_IFMT)!=S_IFDIR)goto fail;
            continue;
        }
        if(errno!=2 || mkdir(d[i],0700))goto fail;
        made|=1<<i;
        if(chown(d[i],o.uid,o.gid)||chmod(d[i],o.mode&0777))goto fail;
    }
    unsigned pos=sizeof(*s);
    for(unsigned i=0;i<s->count;i++){
        File *f=s->files+i;
        if(!file_path(path,d,f,i))goto fail;
        int fd=open(path,O_CREAT|O_EXCL|O_WRONLY|O_NOFOLLOW,0600);
        if(fd<0)goto fail;
        files++;
        int bad=write(fd,(char*)s+pos,f->size)!=f->size || fchown(fd,f->owner.uid,f->owner.gid);
        if(close(fd)||bad||chmod(path,f->owner.mode&0777))goto fail;
        pos+=f->size;
    }
    if(!rename(d[3],dst))return 1;
fail:
    for(int i=0;i<files;i++)if(file_path(path,d,&s->files[i],i))unlink(path);
    for(int i=5;i>=0;i--)if(made&(1<<i))rmdir(d[i]);
    return 0;
}
static int names(const char *dir,Store *s,int scan) {
    char buf[8192] __attribute__((aligned(8)));
    off_t pos=0;
    int fd=open(dir,O_DIRECTORY|O_NOFOLLOW,0);
    if(fd<0)return scan && errno==2;
    ssize_t n;
    while((n=getdirentries(fd,buf,sizeof(buf),&pos))>0){
        for(ssize_t i=0;i<n;){
            struct dirent *de=(struct dirent*)(buf+i);
            if(de->d_reclen<22 || de->d_reclen>n-i)goto bad;
#ifndef HOST_TEST
            if(de->d_namlen+22>de->d_reclen)goto bad;
#endif
            i+=de->d_reclen;
            const char *name=de->d_name;
            if(!scan){
                if(!uuid_ok(name))continue;
                char base[512],cache[512];
                if(!cat(base,PARENT "/",name)||!cat(cache,base,"/Library/Caches"))goto bad;
                uint32_t start=s->count;
                if(!names(cache,s,1))goto bad;
                if(start<s->count){
                    if(s->uuid[0])goto bad;
                    strcpy(s->uuid,name);
                }
            }else if(lsname(name)){
                if(s->count>=64 || strlen(name)>=160)goto bad;
                strcpy(s->files[s->count++].name,name);
            }
        }
    }
    close(fd);return n==0;
bad: close(fd);return 0;
}
static Owner owner(struct stat *st){return (Owner){st->st_uid,st->st_gid,st->st_mode&0777};}
static int snapshot(Store *s){
    char d[6][512],path[512];struct stat st;
    memset(s,0,sizeof(*s));s->magic=SIGN;s->used=sizeof(*s);s->count=1;
    strcpy(s->image,IMAGE);strcpy(s->files[0].name,META);
    if(!names(PARENT,s,0)||!s->uuid[0]||!paths(s,d,0))return 0;
    for(int i=0;i<6;i++){
        if(lstat(d[i],&st)||(st.st_mode&S_IFMT)!=S_IFDIR)return 0;
        s->dirs[i]=owner(&st);
    }
    for(unsigned i=0;i<s->count;i++){
        File *f=&s->files[i];
        if(!file_path(path,d,f,i))return 0;
        int fd=open(path,O_RDONLY|O_NOFOLLOW,0);
        if(fd<0)return 0;
        if(fstat(fd,&st)||(st.st_mode&S_IFMT)!=S_IFREG||st.st_size<0||st.st_size>LIMIT-s->used||
           read(fd,(char*)s+s->used,st.st_size)!=st.st_size){close(fd);return 0;}
        close(fd);f->size=st.st_size;f->owner=owner(&st);s->used+=f->size;
    }
    s->checksum=digest(s);return valid(s);
}
#ifndef HOST_TEST
static int exact(const char *path,const char *value){
    char b[64]={0};int fd=open(path,O_RDONLY|O_NOFOLLOW,0);
    if(fd<0)return 0;
    ssize_t n=read(fd,b,63);close(fd);
    if(n>0 && b[n-1]=='\n')b[--n]=0;
    return n==(ssize_t)strlen(value)&&!strcmp(b,value);
}
static void lsram(void){
    if(!exact("/System/Library/CoreServices/HakiosImageID",IMAGE)){
        printf("LSRAM: unexpected image, cold boot\n");return;
    }
    struct {uint32_t mem,phys;uint64_t base,pages;} info={0};
    int fd=open("/dev/rmd0",O_RDWR|O_NOFOLLOW,0);
    char token[16];
    if(fd<0 || mini_syscall(SYS_ioctl,fd,0x4018645a,(long)&info,0,0,0) || info.mem!=1 ||
       info.pages!=(OFFSET+LIMIT)/4096 || pread(fd,token,16,OFFSET-16)!=16 ||
       memcmp(token,"HLSRAM24B119v001",16)){
        printf("LSRAM: memory disk unavailable errno=%d\n",errno);if(fd>=0)close(fd);return;
    }
    Store *s=mmap(NULL,LIMIT,PROT_READ|PROT_WRITE,MAP_ANON|MAP_PRIVATE,-1,0);
    if(s==MAP_FAILED){close(fd);return;}
    if(pread(fd,s,sizeof(*s),OFFSET)==sizeof(*s)&&s->magic==SIGN&&s->used<=LIMIT&&s->used>=sizeof(*s)){
        unsigned len=s->used;
        if(pread(fd,s,len,OFFSET)==len && s->used==len && restore(s)){
            printf("LSRAM: restored %u bytes in %u files\n",len,s->count);
            close(fd);munmap(s,LIMIT);return;
        }
        printf("LSRAM: reject invalid snapshot\n");
    }
    pid_t child=fork();
    if(child!=0){
        printf("LSRAM: cold boot watcher pid=%d\n",child);close(fd);munmap(s,LIMIT);return;
    }
    unsigned prev=0,ready=0;
    for(int i=0;i<240;i++){
        usleep(15000000);
        if(!exact(ROOT "/tmp/gta4l-ls-ready","LS24B119"))continue;
        if(!ready++)printf("LSRAM: SpringBoard resolved Preferences and Calculator\n");
        if(!snapshot(s)){if(i%8==0)printf("LSRAM: no complete cache, errno=%d files=%u bytes=%u\n",errno,s->count,s->used);prev=0;continue;}
        if(!prev||prev!=s->checksum){prev=s->checksum;continue;}
        unsigned len=s->used;
        s->magic=0;
        uint32_t commit=SIGN;
        if(pwrite(fd,s,len,OFFSET)==len && pwrite(fd,&commit,4,OFFSET)==4 &&
           pread(fd,s,len,OFFSET)==len && s->used==len && valid(s) && s->checksum==prev)
            printf("LSRAM: committed %u bytes checksum=%x\n",len,prev);
        else printf("LSRAM: commit failed errno=%d\n",errno);
        break;
    }
    close(fd);_exit(0);
}
#endif
