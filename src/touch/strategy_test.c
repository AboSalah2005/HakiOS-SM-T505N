#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <errno.h>
#include <pthread.h>
#include <sys/types.h>
#include <sched.h>
#define MIN(x,y) ((x)<(y)?(x):(y))
#define B_READ 1
#define buf_count(b) ((b)->n)
#define buf_blkno(b) ((b)->blk)
#define buf_flags(b) ((b)->read)
#define buf_setresid(b,v) ((b)->resid=(v))
#define buf_seterror(b,v) ((b)->err=(v))
#define ufs_var_bsize 4096u
#define ufs_var_bytes() (8ULL<<30)
typedef struct buf{uint64_t blk;unsigned n,read,resid,done,err,fail;bool mapped;} *buf_t;
static pthread_mutex_t mu=PTHREAD_MUTEX_INITIALIZER;
static uint8_t page[16384];
static _Thread_local buf_t owner;
static int buf_map_range(buf_t b, caddr_t *addr){
 assert(!owner && !b->mapped && !b->done);
 if(b->fail==1)return ENOMEM;
 pthread_mutex_lock(&mu);owner=b;b->mapped=true;*addr=(char*)page+4096*(b->blk%4);return 0;
}
static int buf_unmap_range(buf_t b){
 assert(owner==b && b->mapped);owner=NULL;b->mapped=false;
 pthread_mutex_unlock(&mu);return b->fail==3?EINVAL:0;
}
static int ufs_var_io(bool write,uint64_t off,uint8_t *p,uint64_t n){
 assert(owner && write==!owner->read && off==owner->blk*4096 && off+n<=ufs_var_bytes());
 assert(p==page+off%16384 && n==4096);
 sched_yield();return owner->fail==2?EIO:0;
}
static void buf_biodone(buf_t b){assert(!owner && !b->mapped && !b->done++);}
static void
ufs_var_strategy(buf_t bp)
{
	uint64_t blk = (uint64_t)buf_blkno(bp), offset, len = buf_count(bp), size = ufs_var_bytes();
	caddr_t mapped;
	int error;

	if (blk > size / ufs_var_bsize) {
		buf_seterror(bp, EINVAL);  /* reject an overflowing or negative block number */
		buf_setresid(bp, buf_count(bp));
		buf_biodone(bp);
		return;
	}
	offset = blk * ufs_var_bsize;
	if (offset >= size) {
		buf_seterror(bp, offset == size ? 0 : EINVAL);
		buf_setresid(bp, buf_count(bp));
		buf_biodone(bp);
		return;
	}
	len = MIN(len, size - offset);
	/* Sibling cluster buffers may share a UPL. Use XNU's per-UPL
     * exclusion and map only this request. Drop it on this same worker
     * before completion can commit or abort any of its pages. */
    if (len == 0) {
        error = 0;
    } else if ((error = buf_map_range(bp, &mapped)) == 0) {
        error = ufs_var_io(!(buf_flags(bp) & B_READ), offset, (uint8_t *)mapped, len);
        int unmap_error = buf_unmap_range(bp);
        if (unmap_error) {
            printf("ufs: var range unmap failed %d\n", unmap_error);
            if (!error) error = unmap_error;
        }
    }
    buf_setresid(bp, (uint32_t)(buf_count(bp) - (error ? 0 : len)));
	if (error) {
		buf_seterror(bp, error);
	}
	buf_biodone(bp);
}


static void *worker(void *arg){
 for(unsigned i=0;i<10000;i++){
 struct buf b={.blk=(uintptr_t)arg,.n=4096,.read=i%2};
 ufs_var_strategy(&b);assert(!b.err && b.done==1 && !b.resid);
 }return NULL;
}
int main(void){
 pthread_t th[4];
 for(uintptr_t i=0;i<4;i++)assert(!pthread_create(th+i,NULL,worker,(void*)i));
 for(int i=0;i<4;i++)assert(!pthread_join(th[i],NULL));
 for(unsigned i=1;i<=3;i++){
 struct buf b={.n=4096,.fail=i};ufs_var_strategy(&b);assert(b.err && b.resid==4096 && b.done==1);}
 struct buf edge[]={{.blk=UINT64_MAX,.n=4096},{.blk=2097152,.n=4096},{.blk=2097151,.n=8192},{.n=0}};
 for(int i=0;i<4;i++){ufs_var_strategy(&edge[i]);assert(edge[i].done==1);}
 assert(edge[0].err==EINVAL && !edge[1].err && edge[1].resid==4096 && edge[2].resid==4096 && !edge[3].err);
 puts("PASS 40000 requests across 4 workers with mock UPL, error paths, EOF and overflow");
}