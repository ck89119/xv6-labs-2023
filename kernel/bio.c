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

struct {
  struct spinlock locks[NBUCKET];
  char lock_names[NBUCKET][16];
  struct buf buf[NBUF];

  // Linked list of all buffers, through prev/next.
  // Sorted by how recently the buffer was used.
  // head.next is most recent, head.prev is least.
  struct buf heads[NBUCKET];
} bcache;

void
binit(void)
{
  int bufs_per_bucket = NBUF / NBUCKET;
  int bufs_remained = NBUF % NBUCKET;
  struct buf *b;
  int idx = 0;

  for (int bucket_no = 0; bucket_no < NBUCKET; ++bucket_no) {
    snprintf(bcache.lock_names[bucket_no], sizeof(bcache.lock_names[bucket_no]), "bcache %d", bucket_no);
    initlock(&bcache.locks[bucket_no], bcache.lock_names[bucket_no]);

    struct buf *head = &bcache.heads[bucket_no];
    head->prev = head;
    head->next = head;
    for (int j = 0; j < bufs_per_bucket; ++j) {
      b = &bcache.buf[idx++];
      b->next = head->next;
      b->prev = head;
      initsleeplock(&b->lock, "buffer");
      head->next->prev = b;
      head->next = b;
    }

    if (bucket_no < bufs_remained) {
      b = &bcache.buf[idx++];
      b->next = head->next;
      b->prev = head;
      initsleeplock(&b->lock, "buffer");
      head->next->prev = b;
      head->next = b;
    }
  }
}

// Look through buffer cache for block on device dev.
// If not found, allocate a buffer.
// In either case, return locked buffer.
static struct buf*
bget(uint dev, uint blockno)
{
  struct buf *b;
  uint bucket_no = blockno % NBUCKET;
  struct spinlock *lock = &bcache.locks[bucket_no];
  struct buf *head = &bcache.heads[bucket_no];

  acquire(lock);

  // Is the block already cached?
  for (b = head->next; b != head; b = b->next) {
    if (b->dev == dev && b->blockno == blockno) {
      b->refcnt++;
      release(lock);
      acquiresleep(&b->lock);
      return b;
    }
  }
  release(lock);

  // Not cached.
  struct buf *found = nullptr;

  for (int i = 0; i < NBUCKET && !found; ++i) {
    lock = &bcache.locks[(bucket_no + i) % NBUCKET];
    head = &bcache.heads[(bucket_no + i) % NBUCKET];

    acquire(lock);
    for (b = head->next; b != head && !found; b = b->next) {
      if (b->refcnt == 0) {
        found = b;
        b->dev = dev;
        b->blockno = blockno;
        b->valid = 0;
        b->refcnt = 1;
        b->prev->next = b->next;
        b->next->prev = b->prev;
        acquiresleep(&b->lock);
      }
    }
    release(lock);
  }

  if (!found) {
    panic("bget: no buffers");
  }

  // insert the find buf into origin head
  lock = &bcache.locks[bucket_no];
  head = &bcache.heads[bucket_no];

  acquire(lock);

  found->next = head->next;
  found->prev = head;
  head->next->prev = found;
  head->next = found;

  release(lock);

  return found;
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

  b->refcnt--;
}

void
bpin(struct buf *b) {
  b->refcnt++;
}

void
bunpin(struct buf *b) {
  b->refcnt--;
}
