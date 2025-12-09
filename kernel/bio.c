// Buffer cache.
//
// The buffer cache is a linked list of buf structures holding
// cached copies of disk block contents.  Caching disk blocks
// in memory reduces the number of disk reads and also provides
// a synchronization point for disk blocks used by multiple processes.
//
// Interface:
// * To get a buffer for a particular disk block, call bread.
// * After changing buffer data, call bwrite to write it to disk.
// * When done with the buffer, call brelse.
// * Do not use the buffer after calling brelse.
// * Only one process at a time can use a buffer,
//     so do not keep them longer than necessary.


#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "riscv.h"
#include "defs.h"
#include "fs.h"
#include "buf.h"

//---------------------------------------------------------------
#define BUCKET_NUM 13

int hash(int n) {
  return n % BUCKET_NUM;
}

struct bucket
{
  struct spinlock lock;
  struct buf head;
};

struct dbcache {
  struct spinlock lock;
  struct buf buf[NBUF];
  struct bucket buckets[BUCKET_NUM];
} d_bcache;
//-------------------------------------------------------

// struct {
//   struct spinlock lock;
//   struct buf buf[NBUF];

//   // Linked list of all buffers, through prev/next.
//   // Sorted by how recently the buffer was used.
//   // head.next is most recent, head.prev is least.
//   struct buf head;
// } bcache;

void
binit(void)
{
  struct buf *b;

  // initlock(&bcache.lock, "bcache");
  initlock(&d_bcache.lock, "bcache_d");

  // ------------------------------------------------------------------------
  for (int i = 0; i < BUCKET_NUM; i++) {
    initlock(&(d_bcache.buckets[i].lock), "bcache_d");
    d_bcache.buckets[i].head.prev = &d_bcache.buckets[i].head;
    d_bcache.buckets[i].head.next = &d_bcache.buckets[i].head;
  }

  int cnt = 0;
  while (cnt < NBUF) {
    for (int i = 0; i < BUCKET_NUM; i++) {
      int idx = cnt;
      b = &d_bcache.buf[idx];
      b->next = d_bcache.buckets[i].head.next;
      b->prev = &d_bcache.buckets[i].head;
      d_bcache.buckets[i].head.next->prev = b;
      d_bcache.buckets[i].head.next = b;
      initsleeplock(&b->lock, "buffer");
      cnt++;
      if (cnt >= NBUF) {
        break;
      }
    }
  }
  // printf("buf cnt %d\n", cnt);
  //----------------------------------------------------------------------------

  // // Create linked list of buffers
  // bcache.head.prev = &bcache.head;
  // bcache.head.next = &bcache.head;
  // for(b = bcache.buf; b < bcache.buf+NBUF; b++){
  //   b->next = bcache.head.next;
  //   b->prev = &bcache.head;
  //   initsleeplock(&b->lock, "buffer");
  //   bcache.head.next->prev = b;
  //   bcache.head.next = b;
  // }
}

// Look through buffer cache for block on device dev.
// If not found, allocate a buffer.
// In either case, return locked buffer.
static struct buf*
bget(uint dev, uint blockno)
{
  // printf("bget %d, %d\n", dev, blockno);
  struct buf *b;

  
  // ----------------------------------------------------------
  // acquire(&bcache.lock);
  // release(&bcache.lock);

  int index = hash(blockno);
  acquire(&(d_bcache.buckets[index].lock));

  for (b = d_bcache.buckets[index].head.next; b != &d_bcache.buckets[index].head; b = b->next) {
    if (b->dev == dev && b->blockno == blockno) {
      b->refcnt++;
      release(&d_bcache.buckets[index].lock);
      // release(&bcache.lock);
      acquiresleep(&b->lock);
      return b;
    }
  }

  for (b = d_bcache.buckets[index].head.next; b != &d_bcache.buckets[index].head; b = b->next) {
    if (b->refcnt == 0) {
      b->dev = dev;
      b->blockno = blockno;
      b->valid = 0;
      b->refcnt = 1;
      release(&d_bcache.buckets[index].lock);
      // release(&bcache.lock);
      acquiresleep(&b->lock);
      return b;
    }
  }
  release(&d_bcache.buckets[index].lock);
  // printf("can't find cache\n");

  acquire(&d_bcache.lock);

  struct buf* unused_buf = 0;
  for (int i = 0; i < BUCKET_NUM; i++) {
    acquire(&d_bcache.buckets[i].lock);

    for (b = d_bcache.buckets[i].head.next; b != &d_bcache.buckets[i].head; b = b->next) {
      if (b->refcnt == 0) {
        unused_buf = b;
        if (i != index) {
          b->prev->next = b->next;
          b->next->prev = b->prev;
        }
        break;
      }
    }
    release(&d_bcache.buckets[i].lock); 

    if (unused_buf) {
      acquire(&d_bcache.buckets[index].lock);
      unused_buf->dev = dev;
      unused_buf->blockno = blockno;
      unused_buf->valid = 0;
      unused_buf->refcnt = 1;
      if (i != index) {
        unused_buf->next = d_bcache.buckets[index].head.next;
        unused_buf->prev = &d_bcache.buckets[index].head;
        d_bcache.buckets[index].head.next->prev = unused_buf;
        d_bcache.buckets[index].head.next = unused_buf;
      }
      release(&d_bcache.buckets[index].lock);
      break;
    }
  }

  release(&d_bcache.lock);

  if (unused_buf) {
    acquiresleep(&unused_buf->lock);
    // release(&bcache.lock);
    return unused_buf;
  }
  // release(&bcache.lock);
  // -------------------------------------------------------
  
  // acquire(&bcache.lock);

  // // Is the block already cached?
  // for(b = bcache.head.next; b != &bcache.head; b = b->next){
  //   if(b->dev == dev && b->blockno == blockno){
  //     b->refcnt++;
  //     release(&bcache.lock);
  //     acquiresleep(&b->lock);
  //     return b;
  //   }
  // }

  // // Not cached.
  // // Recycle the least recently used (LRU) unused buffer.
  // for(b = bcache.head.prev; b != &bcache.head; b = b->prev){
  //   if(b->refcnt == 0) {
  //     b->dev = dev;
  //     b->blockno = blockno;
  //     b->valid = 0;
  //     b->refcnt = 1;
  //     release(&bcache.lock);
  //     acquiresleep(&b->lock);
  //     return b;
  //   }
  // }
  panic("bget: no buffers");
}

// Return a locked buf with the contents of the indicated block.
struct buf*
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if(!b->valid) {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
}

// Write b's contents to disk.  Must be locked.
void
bwrite(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("bwrite");
  virtio_disk_rw(b, 1);
}

// Release a locked buffer.
// Move to the head of the most-recently-used list.
void
brelse(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("brelse");

  releasesleep(&b->lock);

  //----------------------------------------------------
  int index = hash(b->blockno);
  acquire(&d_bcache.buckets[index].lock);
  b->refcnt--;
  release(&d_bcache.buckets[index].lock);
  //-----------------------------------------------------

  // acquire(&bcache.lock);
  // b->refcnt--;
  // if (b->refcnt == 0) {
  //   // no one is waiting for it.
  //   b->next->prev = b->prev;
  //   b->prev->next = b->next;
  //   b->next = bcache.head.next;
  //   b->prev = &bcache.head;
  //   bcache.head.next->prev = b;
  //   bcache.head.next = b;
  // }
  
  // release(&bcache.lock);
}

void
bpin(struct buf *b) {
  //----------------------------------------------------
  int index = hash(b->blockno);
  acquire(&d_bcache.buckets[index].lock);
  b->refcnt++;
  release(&d_bcache.buckets[index].lock);
  //-----------------------------------------------------

  //
  // acquire(&bcache.lock);
  // b->refcnt++;
  // release(&bcache.lock);
}

void
bunpin(struct buf *b) {
  //----------------------------------------------------
  int index = hash(b->blockno);
  acquire(&d_bcache.buckets[index].lock);
  b->refcnt--;
  release(&d_bcache.buckets[index].lock);
  //-----------------------------------------------------

  // acquire(&bcache.lock);
  // b->refcnt--;
  // release(&bcache.lock);
}


