/* R3-LS24: overlay only the verified lsd mobile cache. The durable
 * container identity, policy and database are never replaced on disk. */
static int ls_ascii(struct bplist *b,uint64_t index,const char *want) {
    unsigned head;
    uint64_t at=bplist_object(b,index);
    size_t n=strlen(want);
    return at && (b->data[at]&240)==0x50 && bplist_count(b,at,&head)==(long)n &&
           at+head+n<=b->table && !memcmp(b->data+at+head,want,n);
}
static int ls_identity(unsigned char *bytes,size_t len) {
    struct bplist b; unsigned head;
    if(bplist_open(&b,bytes,len))return 0;
    uint64_t a=bplist_object(&b,b.top);
    if(!a || (bytes[a]&240)!=0xd0)return 0;
    long n=bplist_count(&b,a,&head);
    if(n<1||n>128||a+head+2*n*b.ref_size>b.table)return 0;
    unsigned count=0;
    for(long i=0;i<n;i++){
        unsigned char *p=bytes+a+head+i*b.ref_size;
        if(ls_ascii(&b,be_read(p,b.ref_size),"MCMMetadataIdentifier")){
            if(!ls_ascii(&b,be_read(p+n*b.ref_size,b.ref_size),"com.apple.lsd"))return 0;
            count++;
        }
    }
    return count==1;
}
static int ls_real_dir(const char *path){
    struct stat st;
    return !lstat(path,&st) && (st.st_mode&S_IFMT)==S_IFDIR;
}
static int ls_find(char dst[512]){
    static char buf[8192] __attribute__((aligned(8)));
    static unsigned char md[16384];
    char base[512],path[512];
    if(!ls_real_dir(ROOT "/mobile")||!ls_real_dir(ROOT "/mobile/Containers")||
       !ls_real_dir(ROOT "/mobile/Containers/Data")||!ls_real_dir(PARENT))return 0;
    int fd=open(PARENT,O_RDONLY|O_DIRECTORY|O_NOFOLLOW,0);
    if(fd<0)return 0;
    off_t pos=0;ssize_t n;unsigned hits=0;
    while((n=getdirentries(fd,buf,sizeof(buf),&pos))>0){
        for(ssize_t i=0;i<n;){
            struct dirent *de=(struct dirent*)(buf+i);
            if(de->d_reclen<22||de->d_reclen>n-i)goto bad;
#ifndef HOST_TEST
            if(de->d_namlen+22>de->d_reclen)goto bad;
#endif
            i+=de->d_reclen;
            if(!uuid_ok(de->d_name)||!cat(base,PARENT "/",de->d_name)||!ls_real_dir(base)||
               !cat(path,base,"/" META))continue;
            struct stat st;
            if(lstat(path,&st)||(st.st_mode&S_IFMT)!=S_IFREG||st.st_size<=0||st.st_size>sizeof(md))continue;
            int m=open(path,O_RDONLY|O_NOFOLLOW,0);
            if(m<0)continue;
            ssize_t got=read(m,md,st.st_size);close(m);
            if(got!=st.st_size||!ls_identity(md,got))continue;
            if(++hits>1||!cat(path,base,"/Library")||!ls_real_dir(path)||
               !cat(dst,path,"/Caches")||!ls_real_dir(dst))goto bad;
        }
    }
    close(fd);return n==0&&hits==1;
bad:close(fd);return 0;
}
static int ls_overlay(Store *s){
    static const char *files[]={
        "SystemDataOnly-com.apple.LaunchServices-35651614-v2.csstore",
        "com.apple.LaunchServices-35651614-v2.csstore",
        "com.apple.LaunchServicesAppProtectionStore.plist",
        "com.apple.LaunchServices.unregisteredtypes-501.db"
    };
    char dir[512],path[512];
    struct stat st;
    int aux[2]={-1,-1},ok=0;
    unsigned size[4]={4926112,5095424,0,0};
    unsigned mode[4]={0660,0660,0,0};
    if(!valid(s)||s->used!=10046159||s->checksum!=0x246df805||s->count!=5||
        !ls_identity((unsigned char*)(s+1),s->files[0].size)||
        !ls_find(dir)||lstat(dir,&st)||st.st_uid!=501||st.st_gid!=501)return 0;
    unsigned perm=st.st_mode&0777;
    uint32_t pos=sizeof(*s)+s->files[0].size+s->files[1].size;
    if(strcmp(s->files[2].name,files[0])||strcmp(s->files[3].name,files[1])||
       s->files[2].size!=size[0]||s->files[3].size!=size[1])return 0;
    /* Carry the device's own ancillary state, never the snapshot's policy. */
    for(unsigned i=2;i<4;i++){
        if(!cat(path,dir,"/")||strlen(path)+strlen(files[i])>=sizeof(path))goto done;
        strcpy(path+strlen(path),files[i]);
        int fd=open(path,O_RDONLY|O_NOFOLLOW,0);
        if(fd<0){if(errno==2)continue;goto done;}
        aux[i-2]=fd;
        if(fstat(fd,&st)||(st.st_mode&S_IFMT)!=S_IFREG||st.st_uid!=501||st.st_gid!=501||
           st.st_size<0||st.st_size>1048576)goto done;
        size[i]=st.st_size; mode[i]=st.st_mode&0777;
    }
    if(mount("ramfs",dir,0,NULL))goto done;
    if(chown(dir,501,501)||chmod(dir,perm))goto fail;
    for(unsigned i=0;i<4;i++){
        if(i>=2&&aux[i-2]<0)continue;
        if(!cat(path,dir,"/")||strlen(path)+strlen(files[i])>=sizeof(path))goto fail;
        strcpy(path+strlen(path),files[i]);
        int fd=open(path,O_CREAT|O_EXCL|O_WRONLY|O_NOFOLLOW,0600);
        if(fd<0)goto fail;
        unsigned off=0;
        static char tmp[16384];
        while(off<size[i]){
            unsigned len=size[i]-off;if(len>sizeof(tmp))len=sizeof(tmp);
            if(i>=2&&read(aux[i-2],tmp,len)!=len)break;
            if(write(fd,i<2?(char*)s+pos+off:tmp,len)!=len)break;
            off+=len;
        }
        int bad=off!=size[i]||fchown(fd,501,501);
        if(close(fd)||bad||chmod(path,mode[i]))goto fail;
        if(i<2)pos+=size[i];
    }
    ok=1;goto done;
fail:
    if(mini_syscall(159,(long)dir,0,0,0,0,0)<0)
        printf("LS24: failed to detach incomplete volatile cache\n");
done:
    for(int j=0;j<2;j++)if(aux[j]>=0)close(aux[j]);
    return ok;
}
