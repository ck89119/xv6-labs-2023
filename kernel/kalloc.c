// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"

struct {
  struct spinlock lock;
  // 数组大小：(PHYSTOP - KERNBASE) / PGSIZE
  // 也可以直接写死一个足够大的常数，比如 32768
  int count[PHYSTOP / PGSIZE];
} pageref;

// 辅助宏：将物理地址转换为数组下标
#define PA2IDX(pa) (((uint64)pa) >> 12)

void freerange(void *pa_start, void *pa_end);

extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

struct run {
  struct run *next;
};

struct {
  struct spinlock lock;
  struct run *freelist;
} kmem;

void
kinit()
{
  initlock(&kmem.lock, "kmem");
  initlock(&pageref.lock, "pageref");
  freerange(end, (void*)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE)
    kfree(p);
}

// Free the page of physical memory pointed at by pa,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void
kfree(void *pa)
{
  struct run *r;

  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  bool need_free = false;
  acquire(&pageref.lock);
  // 只有当引用计数变为0时才真正释放内存
  if (--pageref.count[PA2IDX(pa)] <= 0) {
    need_free = true;
  }
  release(&pageref.lock);

  if (!need_free) {
    return; // 还有其他引用，不需要释放
  }

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  acquire(&kmem.lock);
  r->next = kmem.freelist;
  kmem.freelist = r;
  release(&kmem.lock);
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r;

  acquire(&kmem.lock);
  r = kmem.freelist;
  if(r) {
    kmem.freelist = r->next;

    // 增加引用计数
    uint64 pa = (uint64)r;
    acquire(&pageref.lock);
    pageref.count[PA2IDX(pa)] = 1; // 初始引用计数为 1
    release(&pageref.lock);
  }
  release(&kmem.lock);

  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}

void
kref_incr(uint64 pa) {
  acquire(&pageref.lock);
  pageref.count[PA2IDX(pa)] += 1;
  release(&pageref.lock);
}

int
kref_count(uint64 pa) {
  acquire(&pageref.lock);
  int count = pageref.count[PA2IDX(pa)];
  release(&pageref.lock);
  return count;
}
